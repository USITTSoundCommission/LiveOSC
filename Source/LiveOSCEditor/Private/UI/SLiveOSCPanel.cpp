// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#include "UI/SLiveOSCPanel.h"
#include "LiveOSCActorUtils.h"
#include "LiveOSCEditorModule.h"
#include "LiveOSCManagerActor.h"
#include "LiveOSCTypes.h"
#include "PropertyExposeSubsystem.h"
#include "UI/LiveOSCPropertyPickerTypes.h"
#include "UI/SPropertyPickerPopup.h"

#include "Camera/CameraComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ActorComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "UObject/UnrealType.h"
#include "UObject/Class.h"
#include "Editor.h"
#include "EngineUtils.h"
#include "Engine/Selection.h"
#include "FileHelpers.h"
#include "Engine/PostProcessVolume.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/AppStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "LiveOSCEditor"

DEFINE_LOG_CATEGORY_STATIC(LogLiveOSCPanel, Log, All);

// ─── colour constants ─────────────────────────────────────────────────────────
static const FLinearColor ColActive  (0.20f, 1.00f, 0.30f, 1.f);
static const FLinearColor ColInactive(0.55f, 0.55f, 0.55f, 1.f);
static const FLinearColor ColRX      (0.40f, 0.70f, 1.00f, 1.f);
static const FLinearColor ColTX      (0.40f, 1.00f, 0.50f, 1.f);
static const FLinearColor ColDim     (0.60f, 0.60f, 0.60f, 1.f);

// ─────────────────────────────────────────────────────────────────────────────
//  Property discovery helpers (file-scope)
// ─────────────────────────────────────────────────────────────────────────────

namespace
{
    FString GetPropertyCategory(FProperty* Prop, const FString& Fallback)
    {
        if (!Prop) return Fallback;
        if (Prop->HasMetaData(TEXT("Category")))
        {
            FString Meta = Prop->GetMetaData(TEXT("Category"));
            if (!Meta.IsEmpty()) return Meta;
        }
        return Fallback;
    }

    FString GetDisplayCategoryForStruct(UStruct* Struct)
    {
        if (!Struct) return TEXT("Actor");
        if (Struct->IsChildOf(ULightComponent::StaticClass()))    return TEXT("Light");
        if (Struct->IsChildOf(USkyLightComponent::StaticClass())) return TEXT("Light");
        if (Struct->IsChildOf(UAudioComponent::StaticClass()))    return TEXT("Audio");
        if (Struct->IsChildOf(UCameraComponent::StaticClass()))   return TEXT("Camera");
        if (Struct->IsChildOf(APostProcessVolume::StaticClass())) return TEXT("Post Process");
        if (Struct->IsChildOf(USceneComponent::StaticClass()))    return TEXT("Transform");
        if (Struct->IsChildOf(UActorComponent::StaticClass()))    return TEXT("Component");
        return TEXT("Actor");
    }

    bool IsBindableProperty(FProperty* Prop)
    {
        if (CastField<FFloatProperty>(Prop))  return true;
        if (CastField<FDoubleProperty>(Prop)) return true;
        if (CastField<FIntProperty>(Prop))    return true;
        if (CastField<FInt8Property>(Prop))   return true;
        if (CastField<FInt16Property>(Prop))  return true;
        if (CastField<FInt64Property>(Prop))  return true;
        if (CastField<FByteProperty>(Prop))   return true;
        if (CastField<FBoolProperty>(Prop))   return true;
        if (FStructProperty* S = CastField<FStructProperty>(Prop))
        {
            UStruct* St = S->Struct;
            if (St == TBaseStructure<FVector>::Get()      ||
                St == TBaseStructure<FRotator>::Get()     ||
                St == TBaseStructure<FLinearColor>::Get() ||
                St == TBaseStructure<FVector2D>::Get()    ||
                St == TBaseStructure<FVector4>::Get())
                return true;
        }
        return false;
    }

    void AddPropertiesFromStruct(AActor* Actor, UObject* /*Container*/, UStruct* Struct,
                                 const FString& PathPrefix,
                                 TArray<TSharedPtr<FLiveOSCPropertyCandidate>>& Result)
    {
        const FString ActorLabel  = Actor->GetActorLabel();
        const FString FallbackCat = GetDisplayCategoryForStruct(Struct);

        for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::IncludeSuper); It; ++It)
        {
            FProperty* Prop = *It;
            if (!Prop || (Prop->PropertyFlags & CPF_Edit) == 0) continue;
            if (!IsBindableProperty(Prop)) continue;

            const FString PropCat  = GetPropertyCategory(Prop, FallbackCat);
            const FString PropName = Prop->GetName();
            const FString FullPath = PathPrefix.IsEmpty() ? PropName : (PathPrefix + TEXT(".") + PropName);

            auto MakeCandidate = [&](const FString& Path) -> TSharedPtr<FLiveOSCPropertyCandidate>
            {
                auto C = MakeShared<FLiveOSCPropertyCandidate>();
                C->TargetActor      = Actor;
                C->TargetProperty   = ELiveOSCTargetProperty::GenericProperty;
                C->PropertyPath     = Path;
                C->Label            = ActorLabel + TEXT(" / ") + Path;
                C->ActorLabel       = ActorLabel;
                C->PropertyCategory = PropCat;
                return C;
            };

            if (CastField<FFloatProperty>(Prop)  || CastField<FDoubleProperty>(Prop) ||
                CastField<FIntProperty>(Prop)    || CastField<FInt8Property>(Prop)   ||
                CastField<FInt16Property>(Prop)  || CastField<FInt64Property>(Prop)  ||
                CastField<FByteProperty>(Prop)   || CastField<FBoolProperty>(Prop))
            {
                Result.Add(MakeCandidate(FullPath));
            }
            else if (FStructProperty* S = CastField<FStructProperty>(Prop))
            {
                UStruct* Inner = S->Struct;
                TArray<FName> Subs;
                if      (Inner == TBaseStructure<FVector>::Get())      Subs = { TEXT("X"), TEXT("Y"), TEXT("Z") };
                else if (Inner == TBaseStructure<FRotator>::Get())     Subs = { TEXT("Pitch"), TEXT("Yaw"), TEXT("Roll") };
                else if (Inner == TBaseStructure<FLinearColor>::Get()) Subs = { TEXT("R"), TEXT("G"), TEXT("B"), TEXT("A") };
                else if (Inner == TBaseStructure<FVector2D>::Get())    Subs = { TEXT("X"), TEXT("Y") };
                else if (Inner == TBaseStructure<FVector4>::Get())     Subs = { TEXT("X"), TEXT("Y"), TEXT("Z"), TEXT("W") };

                for (const FName& Sub : Subs)
                {
                    Result.Add(MakeCandidate(FullPath + TEXT(".") + Sub.ToString()));
                }
            }
        }
    }
} // namespace

// ─────────────────────────────────────────────────────────────────────────────
//  Construct
// ─────────────────────────────────────────────────────────────────────────────

void SLiveOSCPanel::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SNew(SBox)
        .MinDesiredWidth(520.f)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(8.f, 6.f, 8.f, 0.f)
            [
                CreateHeader()
            ]

            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 4.f, 0.f, 0.f)
            [
                CreateToolbar()
            ]

            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 4.f, 0.f, 0.f)
            [
                SNew(SSeparator).Thickness(2.f)
            ]

            + SVerticalBox::Slot()
            .FillHeight(1.f)
            [
                SNew(SScrollBox)
                + SScrollBox::Slot()
                .Padding(8.f, 8.f)
                [
                    SNew(SVerticalBox)

                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
                    [ CreateConnectionSection() ]

                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
                    [ CreateExposedPropertiesSection() ]

                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
                    [ CreateIncomingSection() ]

                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
                    [ CreateOutgoingSection() ]

                    + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 10.f)
                    [ CreateLogSection() ]
                ]
            ]
        ]
    ];

    if (ALiveOSCManagerActor* Manager = GetManager())
    {
        if (ListenIPInput)   ListenIPInput->SetText(FText::FromString(Manager->ServerConfig.ListenIP));
        if (ListenPortInput) ListenPortInput->SetValue(static_cast<float>(Manager->ServerConfig.ListenPort));
        if (TargetIPInput)   TargetIPInput->SetText(FText::FromString(Manager->ClientConfig.TargetIP));
        if (TargetPortInput) TargetPortInput->SetValue(static_cast<float>(Manager->ClientConfig.TargetPort));
    }

    Refresh();

    if (FLiveOSCEditorModule::IsAvailable())
    {
        FLiveOSCEditorModule& Module = FLiveOSCEditorModule::Get();
        Module.OnPanelOpened();
        BindingsChangedHandle = Module.OnBindingsChanged().AddSP(SharedThis(this), &SLiveOSCPanel::Refresh);
    }
}

SLiveOSCPanel::~SLiveOSCPanel()
{
    if (FLiveOSCEditorModule::IsAvailable())
    {
        FLiveOSCEditorModule& Module = FLiveOSCEditorModule::Get();
        Module.OnBindingsChanged().Remove(BindingsChangedHandle);
        Module.OnPanelClosed();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Header
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::CreateHeader()
{
    return SNew(SHorizontalBox)

        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            SNew(STextBlock)
            .Text(LOCTEXT("Title", "LiveOSC"))
            .Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
        ]

        + SHorizontalBox::Slot().FillWidth(1.f)

        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        .Padding(0.f, 0.f, 16.f, 0.f)
        [
            SAssignNew(ServerStatusText, STextBlock)
            .Text(LOCTEXT("ServerUnknown", "○ Not listening"))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
            .ColorAndOpacity(FSlateColor(ColInactive))
        ]

        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        [
            SAssignNew(ClientStatusText, STextBlock)
            .Text(LOCTEXT("ClientUnknown", "○ Not sending"))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
            .ColorAndOpacity(FSlateColor(ColInactive))
        ];
}

TSharedRef<SWidget> SLiveOSCPanel::CreateToolbar()
{
    return SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush("Brushes.Panel"))
        .Padding(FMargin(4.f, 2.f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SNew(SButton)
                .ButtonStyle(FAppStyle::Get(), "FlatButton")
                .ToolTipText(LOCTEXT("SaveTip", "Save the level to retain LiveOSC configuration after closing the editor"))
                .OnClicked(this, &SLiveOSCPanel::OnSaveClicked)
                .ContentPadding(FMargin(6.f, 2.f))
                .Content()
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    .VAlign(VAlign_Center)
                    .Padding(0.f, 0.f, 4.f, 0.f)
                    [
                        SNew(SImage)
                        .Image(FAppStyle::GetBrush("Icons.Save"))
                        .ColorAndOpacity(FSlateColor::UseForeground())
                    ]
                    + SHorizontalBox::Slot()
                    .AutoWidth()
                    .VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                        .Text(LOCTEXT("SaveConfig", "Save"))
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                    ]
                ]
            ]
        ];
}

FReply SLiveOSCPanel::OnSaveClicked()
{
    if (GEditor)
    {
        FEditorFileUtils::SaveCurrentLevel();
    }
    return FReply::Handled();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Connection section
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::CreateConnectionSection()
{
    return SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush("ToolPanel.DarkGroupBorder"))
        .Padding(10.f)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
            [ MakeSectionHeader(TEXT("Connection")) ]

            // Listen row
            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
            [
                SNew(SHorizontalBox)

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
                [
                    SNew(SBox).WidthOverride(52.f)
                    [
                        SNew(STextBlock)
                        .Text(LOCTEXT("Listen", "Listen:"))
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                        .ColorAndOpacity(FSlateColor(ColDim))
                    ]
                ]

                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SAssignNew(ListenIPInput, SEditableTextBox)
                    .Text(FText::FromString(TEXT("0.0.0.0")))
                    .ToolTipText(LOCTEXT("ListenIPTip", "IP to listen on. 0.0.0.0 = all interfaces."))
                ]

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f)
                [
                    SNew(SBox).WidthOverride(64.f)
                    [
                        SAssignNew(ListenPortInput, SSpinBox<float>)
                        .Value(8000.f)
                        .MinValue(1024.f).MaxValue(65535.f)
                        .MinSliderValue(1024.f).MaxSliderValue(65535.f)
                        .Delta(1.f)
                        .ToolTipText(LOCTEXT("ListenPortTip", "UDP port to listen on."))
                    ]
                ]

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("Start", "Start"))
                    .OnClicked(this, &SLiveOSCPanel::OnStartListeningClicked)
                ]

                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("Stop", "Stop"))
                    .OnClicked(this, &SLiveOSCPanel::OnStopListeningClicked)
                ]
            ]

            // Send row
            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f)
            [
                SNew(SHorizontalBox)

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
                [
                    SNew(SBox).WidthOverride(52.f)
                    [
                        SNew(STextBlock)
                        .Text(LOCTEXT("SendTo", "Send to:"))
                        .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                        .ColorAndOpacity(FSlateColor(ColDim))
                    ]
                ]

                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SAssignNew(TargetIPInput, SEditableTextBox)
                    .Text(FText::FromString(TEXT("127.0.0.1")))
                    .ToolTipText(LOCTEXT("TargetIPTip", "IP address of the target OSC application."))
                ]

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f)
                [
                    SNew(SBox).WidthOverride(64.f)
                    [
                        SAssignNew(TargetPortInput, SSpinBox<float>)
                        .Value(9000.f)
                        .MinValue(1024.f).MaxValue(65535.f)
                        .MinSliderValue(1024.f).MaxSliderValue(65535.f)
                        .Delta(1.f)
                        .ToolTipText(LOCTEXT("TargetPortTip", "UDP port of the target OSC application."))
                    ]
                ]

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("Connect", "Connect"))
                    .OnClicked(this, &SLiveOSCPanel::OnConnectClicked)
                ]

                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("Disconnect", "Disconnect"))
                    .OnClicked(this, &SLiveOSCPanel::OnDisconnectClicked)
                ]
            ]
        ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  Exposed Properties section
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::CreateExposedPropertiesSection()
{
    return SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush("ToolPanel.DarkGroupBorder"))
        .Padding(10.f)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
            [ MakeSectionHeader(TEXT("Exposed Properties")) ]

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("ExposedPropertiesHint", "Properties exposed via the Details Panel eye icon. Toggle IN (receive) and/or OUT (transmit) per property."))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(ColDim))
                .AutoWrapText(true)
            ]

            + SVerticalBox::Slot().AutoHeight()
            [ SAssignNew(ExposedList, SScrollBox) ]
        ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  Incoming section shell
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::CreateIncomingSection()
{
    return SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush("ToolPanel.DarkGroupBorder"))
        .Padding(10.f)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
            [
                SNew(SHorizontalBox)

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
                [ MakeSectionHeader(TEXT("Incoming")) ]

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("AutoDiscover", "Auto-Discover"))
                    .ToolTipText(LOCTEXT("AutoDiscoverTip", "Scan the level and add receive bindings for all lights, audio, and post-process volumes."))
                    .OnClicked(this, &SLiveOSCPanel::OnAutoDiscoverClicked)
                ]

                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("AddBlankIn", "+ Add blank"))
                    .ToolTipText(LOCTEXT("AddBlankInTip", "Add an empty receive binding to fill in manually."))
                    .OnClicked(this, &SLiveOSCPanel::OnAddIncomingBindingClicked)
                ]
            ]

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("IncomingHint", "Each binding listens on an OSC address and drives one actor property. Click a row to expand details."))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(ColDim))
                .AutoWrapText(true)
            ]

            + SVerticalBox::Slot().AutoHeight()
            [ SAssignNew(IncomingList, SScrollBox) ]
        ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  Outgoing section shell
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::CreateOutgoingSection()
{
    return SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush("ToolPanel.DarkGroupBorder"))
        .Padding(10.f)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 6.f)
            [
                SNew(SHorizontalBox)

                + SHorizontalBox::Slot()
                .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 10.f, 0.f)
                [ MakeSectionHeader(TEXT("Outgoing")) ]

                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("AddBlankOut", "+ Add blank"))
                    .ToolTipText(LOCTEXT("AddBlankOutTip", "Add an empty transmit binding to fill in manually."))
                    .OnClicked(this, &SLiveOSCPanel::OnAddOutgoingBindingClicked)
                ]
            ]

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("OutgoingHint", "Each binding reads one actor property and sends it as an OSC float. Connect before sending. Click a row to expand details."))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(ColDim))
                .AutoWrapText(true)
            ]

            + SVerticalBox::Slot().AutoHeight()
            [ SAssignNew(OutgoingList, SScrollBox) ]
        ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  Output Preview section
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::CreateLogSection()
{
    return SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush("ToolPanel.DarkGroupBorder"))
        .Padding(10.f)
        [
            SNew(SVerticalBox)

            + SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 4.f)
            [ MakeSectionHeader(TEXT("OSC Address Index")) ]

            + SVerticalBox::Slot()
            .AutoHeight()
            .MaxHeight(220.f)
            [ SAssignNew(PreviewList, SScrollBox) ]
        ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  Incoming binding row
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::MakeIncomingRow(int32 Idx)
{
    TWeakObjectPtr<ALiveOSCManagerActor> WeakManager(GetManager());
    const bool bExpanded = ExpandedIncoming.Contains(Idx);

    ALiveOSCManagerActor* Manager = WeakManager.Get();
    if (!Manager || !Manager->ReceiveBindings.IsValidIndex(Idx))
    {
        return MakeTextRow(TEXT("(invalid)"), ColInactive);
    }

    FLiveOSCReceiveBinding& B = Manager->ReceiveBindings[Idx];
    const FString AddrDisplay = B.CustomOSCAddress.IsEmpty()
        ? B.GetResolvedAddress()
        : B.CustomOSCAddress;

    // ── Collapsed summary row ─────────────────────────────────────────────
    TSharedRef<SHorizontalBox> SummaryRow = SNew(SHorizontalBox)

        + SHorizontalBox::Slot()
        .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
        [
            SNew(SCheckBox)
            .IsChecked(B.bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
            .ToolTipText(LOCTEXT("EnableTip", "Enable / disable this binding"))
            .OnCheckStateChanged_Lambda([WeakManager, Idx, this](ECheckBoxState S)
            {
                if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                {
                    if (Mgr->ReceiveBindings.IsValidIndex(Idx))
                    {
                        Mgr->ReceiveBindings[Idx].bEnabled = (S == ECheckBoxState::Checked);
                        Mgr->RebuildAddressCache();
                        Mgr->MarkPackageDirty();
                        RebuildIncomingList();
                    }
                }
            })
        ]

        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
        [
            SNew(SButton)
            .ButtonStyle(FAppStyle::Get(), "NoBorder")
            .ContentPadding(FMargin(2.f, 1.f))
            .ToolTipText(LOCTEXT("ExpandTip", "Click to expand / collapse binding details"))
            .OnClicked_Lambda([this, Idx]()
            {
                if (ExpandedIncoming.Contains(Idx)) ExpandedIncoming.Remove(Idx);
                else                                ExpandedIncoming.Add(Idx);
                RebuildIncomingList();
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(bExpanded ? TEXT("\u25bc") : TEXT("\u25ba")))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                ]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(AddrDisplay.IsEmpty() ? TEXT("(no address)") : AddrDisplay))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                    .ColorAndOpacity(FSlateColor(B.bEnabled ? ColRX : ColInactive))
                    .ToolTipText(FText::FromString(AddrDisplay))
                ]
            ]
        ]

        + SHorizontalBox::Slot()
        .AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(B.Label))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            .ColorAndOpacity(FSlateColor(ColDim))
        ]

        + SHorizontalBox::Slot()
        .AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)
        [
            SNew(SButton)
            .Text(LOCTEXT("Del", "X"))
            .ToolTipText(LOCTEXT("DeleteTip", "Remove this binding"))
            .OnClicked_Lambda([this, WeakManager, Idx]()
            {
                if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                {
                    if (Mgr->ReceiveBindings.IsValidIndex(Idx))
                    {
                        Mgr->ReceiveBindings.RemoveAt(Idx);
                        ExpandedIncoming.Remove(Idx);
                        Mgr->RebuildAddressCache();
                        Mgr->MarkPackageDirty();
                        RebuildIncomingList();
                    }
                }
                return FReply::Handled();
            })
        ];

    // ── Expanded detail panel ─────────────────────────────────────────────
    TSharedRef<SVerticalBox> DetailBox = SNew(SVerticalBox);

    if (bExpanded)
    {
        // Actor / Property info
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 4.f, 0.f, 2.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(FString::Printf(TEXT("Actor: %s"),
                    B.CachedActorLabel.IsEmpty() ? TEXT("(none)") : *B.CachedActorLabel)))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(ColDim))
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(STextBlock)
                .Text(FText::FromString(FString::Printf(TEXT("Property: %s"),
                    B.PropertyPath.IsEmpty()
                        ? *UEnum::GetDisplayValueAsText(B.TargetProperty).ToString()
                        : *B.PropertyPath)))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(ColDim))
            ]
        ];

        // Custom OSC address override
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 2.f, 0.f, 2.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
            [
                SNew(SBox).WidthOverride(80.f)
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("OSCAddr", "OSC address:"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f)
            [
                SNew(SEditableTextBox)
                .Text(FText::FromString(B.CustomOSCAddress))
                .HintText(FText::FromString(B.GetResolvedAddress()))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ToolTipText(LOCTEXT("CustomAddrTip", "Leave empty to use the auto-generated address. Set to override."))
                .OnTextCommitted_Lambda([WeakManager, Idx, this](const FText& T, ETextCommit::Type)
                {
                    if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                    {
                        if (Mgr->ReceiveBindings.IsValidIndex(Idx))
                        {
                            Mgr->ReceiveBindings[Idx].CustomOSCAddress = T.ToString().TrimStartAndEnd();
                            Mgr->RebuildAddressCache();
                            Mgr->MarkPackageDirty();
                            RebuildIncomingList();
                        }
                    }
                })
            ]
        ];

        // Range map
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 2.f, 0.f, 6.f)
        [
            MakeRangeMapRow(
                [WeakManager, Idx]()     -> bool  { auto* M = WeakManager.Get(); return M && M->ReceiveBindings.IsValidIndex(Idx) ? M->ReceiveBindings[Idx].RangeMap.bEnabled : false; },
                [WeakManager, Idx, this](bool V)   { if (auto* M = WeakManager.Get()) { if (M->ReceiveBindings.IsValidIndex(Idx)) { M->ReceiveBindings[Idx].RangeMap.bEnabled = V; M->MarkPackageDirty(); RebuildIncomingList(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->ReceiveBindings.IsValidIndex(Idx) ? M->ReceiveBindings[Idx].RangeMap.InMin  : 0.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->ReceiveBindings.IsValidIndex(Idx)) { M->ReceiveBindings[Idx].RangeMap.InMin  = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->ReceiveBindings.IsValidIndex(Idx) ? M->ReceiveBindings[Idx].RangeMap.InMax  : 1.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->ReceiveBindings.IsValidIndex(Idx)) { M->ReceiveBindings[Idx].RangeMap.InMax  = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->ReceiveBindings.IsValidIndex(Idx) ? M->ReceiveBindings[Idx].RangeMap.OutMin : 0.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->ReceiveBindings.IsValidIndex(Idx)) { M->ReceiveBindings[Idx].RangeMap.OutMin = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->ReceiveBindings.IsValidIndex(Idx) ? M->ReceiveBindings[Idx].RangeMap.OutMax : 1.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->ReceiveBindings.IsValidIndex(Idx)) { M->ReceiveBindings[Idx].RangeMap.OutMax = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> bool  { auto* M = WeakManager.Get(); return M && M->ReceiveBindings.IsValidIndex(Idx) ? M->ReceiveBindings[Idx].RangeMap.bClampOutput : false; },
                [WeakManager, Idx, this](bool V)   { if (auto* M = WeakManager.Get()) { if (M->ReceiveBindings.IsValidIndex(Idx)) { M->ReceiveBindings[Idx].RangeMap.bClampOutput = V; M->MarkPackageDirty(); RebuildIncomingList(); } } }
            )
        ];
    }

    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f)
        [ SummaryRow ]
        + SVerticalBox::Slot().AutoHeight()
        [ DetailBox ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  Outgoing binding row
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::MakeOutgoingRow(int32 Idx)
{
    TWeakObjectPtr<ALiveOSCManagerActor> WeakManager(GetManager());
    const bool bExpanded = ExpandedOutgoing.Contains(Idx);

    ALiveOSCManagerActor* Manager = WeakManager.Get();
    if (!Manager || !Manager->TransmitBindings.IsValidIndex(Idx))
    {
        return MakeTextRow(TEXT("(invalid)"), ColInactive);
    }

    FLiveOSCTransmitBinding& B = Manager->TransmitBindings[Idx];
    const FString AddrDisplay = B.CustomOSCAddress.IsEmpty()
        ? B.GetResolvedAddress()
        : B.CustomOSCAddress;

    // ── Collapsed summary row ─────────────────────────────────────────────
    TSharedRef<SHorizontalBox> SummaryRow = SNew(SHorizontalBox)

        + SHorizontalBox::Slot()
        .AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
        [
            SNew(SCheckBox)
            .IsChecked(B.bEnabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
            .ToolTipText(LOCTEXT("EnableTipOut", "Enable / disable this binding"))
            .OnCheckStateChanged_Lambda([WeakManager, Idx, this](ECheckBoxState S)
            {
                if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                {
                    if (Mgr->TransmitBindings.IsValidIndex(Idx))
                    {
                        Mgr->TransmitBindings[Idx].bEnabled = (S == ECheckBoxState::Checked);
                        Mgr->RebuildAddressCache();
                        Mgr->MarkPackageDirty();
                        RebuildOutgoingList();
                    }
                }
            })
        ]

        + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
        [
            SNew(SButton)
            .ButtonStyle(FAppStyle::Get(), "NoBorder")
            .ContentPadding(FMargin(2.f, 1.f))
            .ToolTipText(LOCTEXT("ExpandOutTip", "Click to expand / collapse binding details"))
            .OnClicked_Lambda([this, Idx]()
            {
                if (ExpandedOutgoing.Contains(Idx)) ExpandedOutgoing.Remove(Idx);
                else                                ExpandedOutgoing.Add(Idx);
                RebuildOutgoingList();
                return FReply::Handled();
            })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(bExpanded ? TEXT("\u25bc") : TEXT("\u25ba")))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                ]
                + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Text(FText::FromString(AddrDisplay.IsEmpty() ? TEXT("(no address)") : AddrDisplay))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                    .ColorAndOpacity(FSlateColor(B.bEnabled ? ColTX : ColInactive))
                    .ToolTipText(FText::FromString(AddrDisplay))
                ]
            ]
        ]

        + SHorizontalBox::Slot()
        .AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(B.Label))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            .ColorAndOpacity(FSlateColor(ColDim))
        ]

        + SHorizontalBox::Slot()
        .AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f, 0.f, 0.f)
        [
            SNew(SButton)
            .Text(LOCTEXT("DelOut", "X"))
            .ToolTipText(LOCTEXT("DeleteOutTip", "Remove this binding"))
            .OnClicked_Lambda([this, WeakManager, Idx]()
            {
                if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                {
                    if (Mgr->TransmitBindings.IsValidIndex(Idx))
                    {
                        Mgr->TransmitBindings.RemoveAt(Idx);
                        ExpandedOutgoing.Remove(Idx);
                        Mgr->RebuildAddressCache();
                        Mgr->MarkPackageDirty();
                        RebuildOutgoingList();
                        RebuildPreviewList();
                    }
                }
                return FReply::Handled();
            })
        ];

    // ── Expanded detail panel ─────────────────────────────────────────────
    TSharedRef<SVerticalBox> DetailBox = SNew(SVerticalBox);

    if (bExpanded)
    {
        // Actor / Property info
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 4.f, 0.f, 2.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(FString::Printf(TEXT("Actor: %s"),
                    B.CachedActorLabel.IsEmpty() ? TEXT("(none)") : *B.CachedActorLabel)))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(ColDim))
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(STextBlock)
                .Text(FText::FromString(FString::Printf(TEXT("Property: %s"),
                    B.PropertyPath.IsEmpty()
                        ? *UEnum::GetDisplayValueAsText(B.TargetProperty).ToString()
                        : *B.PropertyPath)))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(ColDim))
            ]
        ];

        // Custom OSC address
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 2.f, 0.f, 2.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
            [
                SNew(SBox).WidthOverride(80.f)
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("OSCAddrOut", "OSC address:"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                ]
            ]
            + SHorizontalBox::Slot().FillWidth(1.f)
            [
                SNew(SEditableTextBox)
                .Text(FText::FromString(B.CustomOSCAddress))
                .HintText(FText::FromString(B.GetResolvedAddress()))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .OnTextCommitted_Lambda([WeakManager, Idx, this](const FText& T, ETextCommit::Type)
                {
                    if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                    {
                        if (Mgr->TransmitBindings.IsValidIndex(Idx))
                        {
                            Mgr->TransmitBindings[Idx].CustomOSCAddress = T.ToString().TrimStartAndEnd();
                            Mgr->RebuildAddressCache();
                            Mgr->MarkPackageDirty();
                            RebuildOutgoingList();
                        }
                    }
                })
            ]
        ];

        // Transmit mode — radio buttons
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 2.f, 0.f, 2.f)
        [
            SNew(SHorizontalBox)

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
            [
                SNew(SBox).WidthOverride(80.f)
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("Transmit", "Transmit:"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                ]
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
            [
                SNew(SCheckBox)
                .Style(FAppStyle::Get(), "RadioButton")
                .IsChecked(!B.bTransmitOnlyOnChange ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([WeakManager, Idx, this](ECheckBoxState S)
                {
                    if (S == ECheckBoxState::Checked)
                    {
                        if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                        {
                            if (Mgr->TransmitBindings.IsValidIndex(Idx))
                            {
                                Mgr->TransmitBindings[Idx].bTransmitOnlyOnChange = false;
                                Mgr->MarkPackageDirty();
                                RebuildOutgoingList();
                            }
                        }
                    }
                })
                .Content()
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("Every", "Every"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                ]
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
            [
                SNew(SBox).WidthOverride(56.f)
                [
                    SNew(SSpinBox<float>)
                    .Value(B.TransmitIntervalSeconds)
                    .MinValue(0.f).MaxValue(60.f)
                    .Delta(0.05f)
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .IsEnabled(!B.bTransmitOnlyOnChange)
                    .ToolTipText(LOCTEXT("IntervalTip", "How often to send in seconds (0 = every tick)"))
                    .OnValueCommitted_Lambda([WeakManager, Idx](float V, ETextCommit::Type)
                    {
                        if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                        {
                            if (Mgr->TransmitBindings.IsValidIndex(Idx))
                            {
                                Mgr->TransmitBindings[Idx].TransmitIntervalSeconds = FMath::Max(0.f, V);
                                Mgr->MarkPackageDirty();
                            }
                        }
                    })
                ]
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(SCheckBox)
                .Style(FAppStyle::Get(), "RadioButton")
                .IsChecked(B.bTransmitOnlyOnChange ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([WeakManager, Idx, this](ECheckBoxState S)
                {
                    if (S == ECheckBoxState::Checked)
                    {
                        if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                        {
                            if (Mgr->TransmitBindings.IsValidIndex(Idx))
                            {
                                Mgr->TransmitBindings[Idx].bTransmitOnlyOnChange = true;
                                Mgr->MarkPackageDirty();
                                RebuildOutgoingList();
                            }
                        }
                    }
                })
                .Content()
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("OnlyChanged", "Only when changed"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                ]
            ]
        ];

        // Bundle group
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 2.f, 0.f, 2.f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 6.f, 0.f)
            [
                SNew(SBox).WidthOverride(80.f)
                [
                    SNew(STextBlock)
                    .Text(LOCTEXT("Bundle", "Bundle:"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                    .ToolTipText(LOCTEXT("BundleTip", "Give bindings the same group name to send them together as one OSC bundle. Leave empty to send individually."))
                ]
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SBox).WidthOverride(120.f)
                [
                    SNew(SEditableTextBox)
                    .Text(FText::FromName(B.BundleGroup))
                    .HintText(LOCTEXT("BundleHint", "group name (optional)"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .OnTextCommitted_Lambda([WeakManager, Idx, this](const FText& T, ETextCommit::Type)
                    {
                        if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                        {
                            if (Mgr->TransmitBindings.IsValidIndex(Idx))
                            {
                                FName Name(T.ToString().TrimStartAndEnd());
                                Mgr->TransmitBindings[Idx].BundleGroup = Name;
                                if (!Name.IsNone() && !Mgr->TransmitBundleConfigs.Contains(Name))
                                {
                                    FLiveOSCTransmitBundleConfig Cfg;
                                    Cfg.Label = Name.ToString();
                                    Cfg.Mode  = ELiveOSCBundleMode::MultiMessage;
                                    Mgr->TransmitBundleConfigs.Add(Name, Cfg);
                                }
                                Mgr->RebuildAddressCache();
                                Mgr->MarkPackageDirty();
                            }
                        }
                    })
                ]
            ]
        ];

        // Output range map
        DetailBox->AddSlot().AutoHeight().Padding(22.f, 2.f, 0.f, 6.f)
        [
            MakeRangeMapRow(
                [WeakManager, Idx]()     -> bool  { auto* M = WeakManager.Get(); return M && M->TransmitBindings.IsValidIndex(Idx) ? M->TransmitBindings[Idx].OutRangeMap.bEnabled : false; },
                [WeakManager, Idx, this](bool V)   { if (auto* M = WeakManager.Get()) { if (M->TransmitBindings.IsValidIndex(Idx)) { M->TransmitBindings[Idx].OutRangeMap.bEnabled = V; M->MarkPackageDirty(); RebuildOutgoingList(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->TransmitBindings.IsValidIndex(Idx) ? M->TransmitBindings[Idx].OutRangeMap.InMin  : 0.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->TransmitBindings.IsValidIndex(Idx)) { M->TransmitBindings[Idx].OutRangeMap.InMin  = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->TransmitBindings.IsValidIndex(Idx) ? M->TransmitBindings[Idx].OutRangeMap.InMax  : 1.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->TransmitBindings.IsValidIndex(Idx)) { M->TransmitBindings[Idx].OutRangeMap.InMax  = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->TransmitBindings.IsValidIndex(Idx) ? M->TransmitBindings[Idx].OutRangeMap.OutMin : 0.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->TransmitBindings.IsValidIndex(Idx)) { M->TransmitBindings[Idx].OutRangeMap.OutMin = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> float  { auto* M = WeakManager.Get(); return M && M->TransmitBindings.IsValidIndex(Idx) ? M->TransmitBindings[Idx].OutRangeMap.OutMax : 1.f; },
                [WeakManager, Idx](float V)         { if (auto* M = WeakManager.Get()) { if (M->TransmitBindings.IsValidIndex(Idx)) { M->TransmitBindings[Idx].OutRangeMap.OutMax = V; M->MarkPackageDirty(); } } },
                [WeakManager, Idx]()     -> bool  { auto* M = WeakManager.Get(); return M && M->TransmitBindings.IsValidIndex(Idx) ? M->TransmitBindings[Idx].OutRangeMap.bClampOutput : false; },
                [WeakManager, Idx, this](bool V)   { if (auto* M = WeakManager.Get()) { if (M->TransmitBindings.IsValidIndex(Idx)) { M->TransmitBindings[Idx].OutRangeMap.bClampOutput = V; M->MarkPackageDirty(); RebuildOutgoingList(); } } }
            )
        ];
    }

    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(0.f, 1.f)
        [ SummaryRow ]
        + SVerticalBox::Slot().AutoHeight()
        [ DetailBox ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  Range map row helper
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::MakeRangeMapRow(
    TFunction<bool()>      GetEnabled,
    TFunction<void(bool)>  SetEnabled,
    TFunction<float()>     GetInMin,
    TFunction<void(float)> SetInMin,
    TFunction<float()>     GetInMax,
    TFunction<void(float)> SetInMax,
    TFunction<float()>     GetOutMin,
    TFunction<void(float)> SetOutMin,
    TFunction<float()>     GetOutMax,
    TFunction<void(float)> SetOutMax,
    TFunction<bool()>      GetClampOutput,
    TFunction<void(bool)>  SetClampOutput)
{
    const float SpinW = 64.f;

    return SNew(SHorizontalBox)

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
        [
            SNew(SCheckBox)
            .IsChecked(GetEnabled() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
            .ToolTipText(LOCTEXT("RangeMapTip", "Enable range mapping. Values are remapped from [InMin,InMax] to [OutMin,OutMax]."))
            .OnCheckStateChanged_Lambda([SetEnabled](ECheckBoxState S)
            {
                SetEnabled(S == ECheckBoxState::Checked);
            })
            .Content()
            [
                SNew(STextBlock)
                .Text(LOCTEXT("MapRange", "Map range"))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            ]
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 2.f, 0.f)
        [
            SNew(SBox).WidthOverride(SpinW)
            [
                SNew(SSpinBox<float>)
                .Value_Lambda([GetInMin]() { return GetInMin(); })
                .Delta(0.01f)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .IsEnabled_Lambda([GetEnabled]() { return GetEnabled(); })
                .ToolTipText(LOCTEXT("InMinTip", "Minimum input value"))
                .OnValueCommitted_Lambda([SetInMin](float V, ETextCommit::Type) { SetInMin(V); })
            ]
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f)
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("\u2013")))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            .ColorAndOpacity(FSlateColor(ColDim))
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f, 8.f, 0.f)
        [
            SNew(SBox).WidthOverride(SpinW)
            [
                SNew(SSpinBox<float>)
                .Value_Lambda([GetInMax]() { return GetInMax(); })
                .Delta(0.01f)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .IsEnabled_Lambda([GetEnabled]() { return GetEnabled(); })
                .ToolTipText(LOCTEXT("InMaxTip", "Maximum input value"))
                .OnValueCommitted_Lambda([SetInMax](float V, ETextCommit::Type) { SetInMax(V); })
            ]
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("\u2192")))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            .ColorAndOpacity(FSlateColor(ColDim))
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 2.f, 0.f)
        [
            SNew(SBox).WidthOverride(SpinW)
            [
                SNew(SSpinBox<float>)
                .Value_Lambda([GetOutMin]() { return GetOutMin(); })
                .Delta(0.01f)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .IsEnabled_Lambda([GetEnabled]() { return GetEnabled(); })
                .ToolTipText(LOCTEXT("OutMinTip", "Minimum output value"))
                .OnValueCommitted_Lambda([SetOutMin](float V, ETextCommit::Type) { SetOutMin(V); })
            ]
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f)
        [
            SNew(STextBlock).Text(FText::FromString(TEXT("\u2013")))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            .ColorAndOpacity(FSlateColor(ColDim))
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f)
        [
            SNew(SBox).WidthOverride(SpinW)
            [
                SNew(SSpinBox<float>)
                .Value_Lambda([GetOutMax]() { return GetOutMax(); })
                .Delta(0.01f)
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .IsEnabled_Lambda([GetEnabled]() { return GetEnabled(); })
                .ToolTipText(LOCTEXT("OutMaxTip", "Maximum output value"))
                .OnValueCommitted_Lambda([SetOutMax](float V, ETextCommit::Type) { SetOutMax(V); })
            ]
        ]

        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.f, 0.f, 0.f, 0.f)
        [
            SNew(SCheckBox)
            .IsChecked_Lambda([GetClampOutput]() { return GetClampOutput() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
            .ToolTipText(LOCTEXT("ClampTip", "Clamp result to [OutMin, OutMax]"))
            .OnCheckStateChanged_Lambda([SetClampOutput](ECheckBoxState S)
            {
                SetClampOutput(S == ECheckBoxState::Checked);
            })
            .Content()
            [
                SNew(STextBlock)
                .Text(LOCTEXT("ClampOutput", "Clamp output"))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
            ]
        ];
}

// ─────────────────────────────────────────────────────────────────────────────
//  List rebuild
// ─────────────────────────────────────────────────────────────────────────────

void SLiveOSCPanel::SeedExposedListFromBindings()
{
    UPropertyExposeSubsystem* Subsystem = GEditor ? GEditor->GetEditorSubsystem<UPropertyExposeSubsystem>() : nullptr;
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Subsystem || !Manager) return;

    auto AddFromBinding = [Subsystem](AActor* Actor, const FString& PropertyPath)
    {
        if (!Actor || PropertyPath.IsEmpty()) return;
        UObject* Owner = Actor;
        FString Path = PropertyPath;
        int32 DotIdx;
        if (PropertyPath.FindChar(TEXT('.'), DotIdx))
        {
            FString CompName = PropertyPath.Left(DotIdx);
            TArray<UActorComponent*> Comps;
            Actor->GetComponents(Comps);
            for (UActorComponent* Comp : Comps)
            {
                if (Comp && Comp->GetName() == CompName)
                {
                    Owner = Comp;
                    break;
                }
            }
        }
        Subsystem->AddExposedProperty(Owner, Path);
    };

    for (const FLiveOSCReceiveBinding& B : Manager->ReceiveBindings)
    {
        if (AActor* Actor = B.TargetActor.Get())
        {
            AddFromBinding(Actor, B.PropertyPath);
        }
    }
    for (const FLiveOSCTransmitBinding& B : Manager->TransmitBindings)
    {
        if (AActor* Actor = B.TargetActor.Get())
        {
            AddFromBinding(Actor, B.PropertyPath);
        }
    }
}

void SLiveOSCPanel::RebuildExposedList()
{
    if (!ExposedList) return;

    UPropertyExposeSubsystem* Subsystem = GEditor ? GEditor->GetEditorSubsystem<UPropertyExposeSubsystem>() : nullptr;
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Subsystem)
    {
        ExposedList->ClearChildren();
        return;
    }

    SeedExposedListFromBindings();

    TArray<FPropertyExposeKey> Keys;
    Subsystem->GetAllExposedEntries(Keys);
    ExposedList->ClearChildren();

    if (Keys.Num() == 0)
    {
        ExposedList->AddSlot()
            [ MakeTextRow(TEXT("No exposed properties. Open the Details Panel, select an actor, and click the eye icon on a property."), ColDim) ];
        return;
    }

    TWeakObjectPtr<ALiveOSCManagerActor> WeakManager = Manager;
    for (const FPropertyExposeKey& Key : Keys)
    {
        UObject* Owner = FindObject<UObject>(nullptr, *Key.OwnerPath);
        if (!Owner || !IsValid(Owner))
        {
            continue;
        }

        AActor* Actor = Cast<AActor>(Owner);
        UActorComponent* Comp = Cast<UActorComponent>(Owner);
        if (Comp) Actor = Comp->GetOwner();
        if (!Actor || !IsValid(Actor)) continue;

        FLiveOSCPropertyCandidate Candidate;
        Candidate.TargetActor = Actor;
        Candidate.TargetProperty = ELiveOSCTargetProperty::GenericProperty;
        Candidate.PropertyPath = Key.PropertyPath;
        Candidate.Label = LiveOSC_GetActorLabel(Actor) + TEXT(" / ") + Key.PropertyPath;
        Candidate.ActorLabel = LiveOSC_GetActorLabel(Actor);

        const FString AddrRecv = Candidate.ToReceiveBinding().GetResolvedAddress();
        const FString AddrTrans = Candidate.ToTransmitBinding().GetResolvedAddress();
        bool bHasRecv = false, bHasTrans = false;
        if (Manager)
        {
            for (const auto& B : Manager->ReceiveBindings) if (B.GetResolvedAddress() == AddrRecv) { bHasRecv = true; break; }
            for (const auto& B : Manager->TransmitBindings) if (B.GetResolvedAddress() == AddrTrans) { bHasTrans = true; break; }
        }

        FString LabelCopy = Candidate.Label;
        TSharedRef<SWidget> Row = SNew(SHorizontalBox)

            + SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0.f, 2.f)
            [
                SNew(STextBlock)
                .Text(FText::FromString(LabelCopy))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
                .ColorAndOpacity(FSlateColor(ColDim))
                .ToolTipText(FText::FromString(LabelCopy))
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
            [
                SNew(SCheckBox)
                .IsChecked(bHasRecv ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([WeakManager, Candidate, this](ECheckBoxState S)
                {
                    if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                    {
                        const FString Addr = Candidate.ToReceiveBinding().GetResolvedAddress();
                        if (S == ECheckBoxState::Checked)
                        {
                            bool bExists = false;
                            for (const auto& B : Mgr->ReceiveBindings) if (B.GetResolvedAddress() == Addr) { bExists = true; break; }
                            if (!bExists)
                            {
                                Mgr->ReceiveBindings.Add(Candidate.ToReceiveBinding());
                            }
                        }
                        else
                        {
                            Mgr->ReceiveBindings.RemoveAll([&Addr](const FLiveOSCReceiveBinding& B) { return B.GetResolvedAddress() == Addr; });
                        }
                        Mgr->RebuildAddressCache();
                        Mgr->MarkPackageDirty();
                        Refresh();
                    }
                })
                .ToolTipText(LOCTEXT("ExposedIN", "IN: receive OSC at this address"))
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f)
            [
                SNew(SBox).WidthOverride(12.f)
                [
                    SNew(STextBlock).Text(LOCTEXT("ExposedINLabel", "IN"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                ]
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
            [
                SNew(SCheckBox)
                .IsChecked(bHasTrans ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([WeakManager, Candidate, this](ECheckBoxState S)
                {
                    if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                    {
                        const FString Addr = Candidate.ToTransmitBinding().GetResolvedAddress();
                        if (S == ECheckBoxState::Checked)
                        {
                            bool bExists = false;
                            for (const auto& B : Mgr->TransmitBindings) if (B.GetResolvedAddress() == Addr) { bExists = true; break; }
                            if (!bExists)
                            {
                                Mgr->TransmitBindings.Add(Candidate.ToTransmitBinding());
                            }
                        }
                        else
                        {
                            Mgr->TransmitBindings.RemoveAll([&Addr](const FLiveOSCTransmitBinding& B) { return B.GetResolvedAddress() == Addr; });
                        }
                        Mgr->RebuildAddressCache();
                        Mgr->MarkPackageDirty();
                        Refresh();
                    }
                })
                .ToolTipText(LOCTEXT("ExposedOUT", "OUT: transmit property value to OSC"))
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(2.f, 0.f)
            [
                SNew(SBox).WidthOverride(18.f)
                [
                    SNew(STextBlock).Text(LOCTEXT("ExposedOUTLabel", "OUT"))
                    .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                    .ColorAndOpacity(FSlateColor(ColDim))
                ]
            ]

            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f, 0.f)
            [
                SNew(SButton)
                .Text(LOCTEXT("ExposedRemove", "X"))
                .ToolTipText(LOCTEXT("ExposedRemoveTip", "Remove from exposed list"))
                .OnClicked_Lambda([Subsystem, Key, WeakManager, Candidate, this]()
                {
                    if (Subsystem)
                    {
                        Subsystem->RemoveExposedPropertyByKey(Key);
                        if (ALiveOSCManagerActor* Mgr = WeakManager.Get())
                        {
                            const FString AddrRecv = Candidate.ToReceiveBinding().GetResolvedAddress();
                            const FString AddrTrans = Candidate.ToTransmitBinding().GetResolvedAddress();
                            Mgr->ReceiveBindings.RemoveAll([&AddrRecv](const FLiveOSCReceiveBinding& B) { return B.GetResolvedAddress() == AddrRecv; });
                            Mgr->TransmitBindings.RemoveAll([&AddrTrans](const FLiveOSCTransmitBinding& B) { return B.GetResolvedAddress() == AddrTrans; });
                            Mgr->RebuildAddressCache();
                            Mgr->MarkPackageDirty();
                        }
                        if (FLiveOSCEditorModule::IsAvailable())
                            FLiveOSCEditorModule::Get().OnBindingsChanged().Broadcast();
                        Refresh();
                    }
                    return FReply::Handled();
                })
            ];


        ExposedList->AddSlot().Padding(0.f, 1.f)[ Row ];
    }
}

void SLiveOSCPanel::RebuildIncomingList()
{
    if (!IncomingList) return;
    IncomingList->ClearChildren();

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    if (Manager->ReceiveBindings.Num() == 0)
    {
        IncomingList->AddSlot()
        [ MakeTextRow(TEXT("No incoming bindings. Click Auto-Discover, or use the eye icon in the Details panel to expose properties."), ColDim) ];
        return;
    }

    for (int32 i = 0; i < Manager->ReceiveBindings.Num(); ++i)
    {
        IncomingList->AddSlot().Padding(0.f, 1.f)
        [ MakeIncomingRow(i) ];
    }
}

void SLiveOSCPanel::RebuildOutgoingList()
{
    if (!OutgoingList) return;
    OutgoingList->ClearChildren();

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    if (Manager->TransmitBindings.Num() == 0)
    {
        OutgoingList->AddSlot()
        [ MakeTextRow(TEXT("No outgoing bindings. Use the eye icon in the Details panel to expose properties."), ColDim) ];
        return;
    }

    for (int32 i = 0; i < Manager->TransmitBindings.Num(); ++i)
    {
        OutgoingList->AddSlot().Padding(0.f, 1.f)
        [ MakeOutgoingRow(i) ];
    }
}

void SLiveOSCPanel::RebuildPreviewList()
{
    if (!PreviewList) return;
    PreviewList->ClearChildren();

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager)
    {
        PreviewList->AddSlot()[ MakeTextRow(TEXT("No manager."), ColDim) ];
        return;
    }

    struct FEntry
    {
        FString Address;
        bool    bIsIn;
        bool    bEnabled;
        bool    bMapped;
        float   InMin, InMax, OutMin, OutMax;
        bool    bClamp;
    };

    TArray<FEntry> Entries;
    Entries.Reserve(Manager->ReceiveBindings.Num() + Manager->TransmitBindings.Num());

    for (const FLiveOSCReceiveBinding& B : Manager->ReceiveBindings)
    {
        FString Addr = B.GetResolvedAddress();
        if (Addr.IsEmpty()) continue;
        FEntry E;
        E.Address  = MoveTemp(Addr);
        E.bIsIn    = true;
        E.bEnabled = B.bEnabled;
        E.bMapped  = B.RangeMap.bEnabled;
        E.InMin    = B.RangeMap.InMin;   E.InMax  = B.RangeMap.InMax;
        E.OutMin   = B.RangeMap.OutMin;  E.OutMax = B.RangeMap.OutMax;
        E.bClamp   = B.RangeMap.bClampOutput;
        Entries.Add(MoveTemp(E));
    }
    for (const FLiveOSCTransmitBinding& B : Manager->TransmitBindings)
    {
        FString Addr = B.GetResolvedAddress();
        if (Addr.IsEmpty()) continue;
        FEntry E;
        E.Address  = MoveTemp(Addr);
        E.bIsIn    = false;
        E.bEnabled = B.bEnabled;
        E.bMapped  = B.OutRangeMap.bEnabled;
        E.InMin    = B.OutRangeMap.InMin;   E.InMax  = B.OutRangeMap.InMax;
        E.OutMin   = B.OutRangeMap.OutMin;  E.OutMax = B.OutRangeMap.OutMax;
        E.bClamp   = B.OutRangeMap.bClampOutput;
        Entries.Add(MoveTemp(E));
    }

    if (Entries.IsEmpty())
    {
        PreviewList->AddSlot()[ MakeTextRow(TEXT("No bindings configured."), ColDim) ];
        return;
    }

    Entries.Sort([](const FEntry& A, const FEntry& B) { return A.Address < B.Address; });

    for (const FEntry& E : Entries)
    {
        FString Range;
        if (E.bMapped)
        {
            Range = FString::Printf(TEXT("   [%.4g \u2013 %.4g] \u2192 [%.4g \u2013 %.4g]%s"),
                E.InMin, E.InMax, E.OutMin, E.OutMax,
                E.bClamp ? TEXT("  clamp") : TEXT(""));
        }
        const TCHAR* Dir = E.bIsIn ? TEXT("IN ") : TEXT("OUT");
        FString Row = FString::Printf(TEXT("%s  %s  float%s"), Dir, *E.Address, *Range);
        FLinearColor Color = !E.bEnabled ? ColDim : (E.bIsIn ? ColRX : ColTX);
        PreviewList->AddSlot()[ MakeTextRow(Row, Color) ];
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Connection status
// ─────────────────────────────────────────────────────────────────────────────

void SLiveOSCPanel::UpdateConnectionStatus()
{
    if (!ServerStatusText || !ClientStatusText) return;

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager)
    {
        ServerStatusText->SetText(LOCTEXT("NoMgrSrv", "○ No manager"));
        ClientStatusText->SetText(LOCTEXT("NoMgrCli", "○ No manager"));
        ServerStatusText->SetColorAndOpacity(FSlateColor(ColInactive));
        ClientStatusText->SetColorAndOpacity(FSlateColor(ColInactive));
        return;
    }

    const bool bListening = Manager->IsServerActive();
    const bool bConnected = Manager->IsClientActive();

    ServerStatusText->SetText(FText::FromString(
        bListening
        ? FString::Printf(TEXT("● Listening  %s:%d"), *Manager->ServerConfig.ListenIP, Manager->ServerConfig.ListenPort)
        : FString::Printf(TEXT("○ Not listening  (%s:%d)"), *Manager->ServerConfig.ListenIP, Manager->ServerConfig.ListenPort)));

    ClientStatusText->SetText(FText::FromString(
        bConnected
        ? FString::Printf(TEXT("● Sending \u2192 %s:%d"), *Manager->ClientConfig.TargetIP, Manager->ClientConfig.TargetPort)
        : FString::Printf(TEXT("○ Not sending  (%s:%d)"), *Manager->ClientConfig.TargetIP, Manager->ClientConfig.TargetPort)));

    ServerStatusText->SetColorAndOpacity(FSlateColor(bListening ? ColActive : ColInactive));
    ClientStatusText->SetColorAndOpacity(FSlateColor(bConnected ? ColActive : ColInactive));
}

// ─────────────────────────────────────────────────────────────────────────────
//  Refresh / Tick
// ─────────────────────────────────────────────────────────────────────────────

void SLiveOSCPanel::Refresh()
{
    UpdateConnectionStatus();
    RebuildExposedList();
    RebuildIncomingList();
    RebuildOutgoingList();
    RebuildPreviewList();
}

void SLiveOSCPanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

    TimeSinceLastRefresh += InDeltaTime;
    if (TimeSinceLastRefresh >= 0.25)
    {
        TimeSinceLastRefresh = 0.0;
        UpdateConnectionStatus();
        RebuildPreviewList();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Button handlers
// ─────────────────────────────────────────────────────────────────────────────

FReply SLiveOSCPanel::OnStartListeningClicked()
{
    if (ALiveOSCManagerActor* Manager = GetManager())
    {
        if (ListenIPInput)   Manager->ServerConfig.ListenIP   = ListenIPInput->GetText().ToString();
        if (ListenPortInput) Manager->ServerConfig.ListenPort = FMath::RoundToInt(ListenPortInput->GetValue());
        Manager->StartServer();
        UpdateConnectionStatus();
    }
    return FReply::Handled();
}

FReply SLiveOSCPanel::OnStopListeningClicked()
{
    if (ALiveOSCManagerActor* Manager = GetManager())
    {
        Manager->StopServer();
        UpdateConnectionStatus();
    }
    return FReply::Handled();
}

FReply SLiveOSCPanel::OnConnectClicked()
{
    if (ALiveOSCManagerActor* Manager = GetManager())
    {
        if (TargetIPInput)   Manager->ClientConfig.TargetIP   = TargetIPInput->GetText().ToString();
        if (TargetPortInput) Manager->ClientConfig.TargetPort = FMath::RoundToInt(TargetPortInput->GetValue());
        Manager->ConnectClient();
        UpdateConnectionStatus();
    }
    return FReply::Handled();
}

FReply SLiveOSCPanel::OnDisconnectClicked()
{
    if (ALiveOSCManagerActor* Manager = GetManager())
    {
        Manager->DisconnectClient();
        UpdateConnectionStatus();
    }
    return FReply::Handled();
}

FReply SLiveOSCPanel::OnAddIncomingBindingClicked()
{
    if (ALiveOSCManagerActor* Manager = GetManager())
    {
        FLiveOSCReceiveBinding B;
        B.Label = FString::Printf(TEXT("Receive_%d"), Manager->ReceiveBindings.Num());
        Manager->ReceiveBindings.Add(B);
        Manager->RebuildAddressCache();
        Manager->MarkPackageDirty();
        RebuildIncomingList();
    }
    return FReply::Handled();
}

FReply SLiveOSCPanel::OnAddOutgoingBindingClicked()
{
    if (ALiveOSCManagerActor* Manager = GetManager())
    {
        FLiveOSCTransmitBinding B;
        B.Label = FString::Printf(TEXT("Transmit_%d"), Manager->TransmitBindings.Num());
        Manager->TransmitBindings.Add(B);
        Manager->RebuildAddressCache();
        Manager->MarkPackageDirty();
        RebuildOutgoingList();
    }
    return FReply::Handled();
}

FReply SLiveOSCPanel::OnAutoDiscoverClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return FReply::Handled();

    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> Candidates = DiscoverExposedProperties();
    int32 Added = 0;
    for (const TSharedPtr<FLiveOSCPropertyCandidate>& C : Candidates)
    {
        if (!C.IsValid() || !C->TargetActor.IsValid()) continue;
        FLiveOSCReceiveBinding B = C->ToReceiveBinding();
        const FString NewAddr = B.GetResolvedAddress();
        bool bExists = false;
        for (const FLiveOSCReceiveBinding& Existing : Manager->ReceiveBindings)
        {
            if (Existing.GetResolvedAddress() == NewAddr) { bExists = true; break; }
        }
        if (!bExists) { Manager->ReceiveBindings.Add(B); ++Added; }
    }

    Manager->RebuildAddressCache();
    Manager->MarkPackageDirty();
    RebuildIncomingList();
    UE_LOG(LogLiveOSCPanel, Log, TEXT("Auto-Discover: added %d receive bindings"), Added);
    return FReply::Handled();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Property picker
// ─────────────────────────────────────────────────────────────────────────────

void SLiveOSCPanel::OpenPropertyPicker(bool bIncoming)
{
    TArray<AActor*> ActorsAll      = GetActorsForPicker(false);
    TArray<AActor*> ActorsSelected = GetActorsForPicker(true);
    TArray<FString> LabelsAll, LabelsSelected;
    for (AActor* A : ActorsAll)      { if (IsValid(A)) LabelsAll.Add(A->GetActorLabel()); }
    for (AActor* A : ActorsSelected) { if (IsValid(A)) LabelsSelected.Add(A->GetActorLabel()); }

    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> Candidates = DiscoverExposedProperties();

    TSharedRef<SWidget> PopupContent =
        SNew(SBox).WidthOverride(400.f).Padding(4.f)
        [
            SNew(SPropertyPickerPopup)
            .Candidates(Candidates)
            .ActorLabelsAll(LabelsAll)
            .ActorLabelsSelected(LabelsSelected)
            .bForIncoming(bIncoming)
            .OnPropertiesAdded(this, &SLiveOSCPanel::OnPropertiesAddedFromPicker)
            .OnRequestClose(FSimpleDelegate::CreateLambda([]() {}))
        ];

    FSlateApplication::Get().PushMenu(
        AsShared(),
        FWidgetPath(),
        PopupContent,
        FSlateApplication::Get().GetCursorPos(),
        FPopupTransitionEffect(FPopupTransitionEffect::ContextMenu));
}

void SLiveOSCPanel::OnPropertiesAddedFromPicker(
    const TArray<TSharedPtr<FLiveOSCPropertyCandidate>>& Items, bool bIncoming)
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    for (const TSharedPtr<FLiveOSCPropertyCandidate>& C : Items)
    {
        if (!C.IsValid() || !C->TargetActor.IsValid()) continue;

        if (bIncoming)
        {
            FLiveOSCReceiveBinding B = C->ToReceiveBinding();
            const FString Addr = B.GetResolvedAddress();
            bool bExists = false;
            for (const FLiveOSCReceiveBinding& E : Manager->ReceiveBindings)
                if (E.GetResolvedAddress() == Addr) { bExists = true; break; }
            if (!bExists) Manager->ReceiveBindings.Add(B);
        }
        else
        {
            FLiveOSCTransmitBinding B = C->ToTransmitBinding();
            const FString Addr = B.GetResolvedAddress();
            bool bExists = false;
            for (const FLiveOSCTransmitBinding& E : Manager->TransmitBindings)
                if (E.GetResolvedAddress() == Addr) { bExists = true; break; }
            if (!bExists) Manager->TransmitBindings.Add(B);
        }
    }

    Manager->RebuildAddressCache();
    Manager->MarkPackageDirty();
    if (bIncoming) RebuildIncomingList(); else RebuildOutgoingList();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Actor / property discovery
// ─────────────────────────────────────────────────────────────────────────────

ALiveOSCManagerActor* SLiveOSCPanel::GetManager() const
{
    if (!GEditor) return nullptr;
    // In PIE, target the PIE-world manager so Disconnect/Stop affect the live session.
    // In editor (non-PIE), target the editor-world manager which is saved with the level.
    UWorld* ActiveWorld = GEditor->PlayWorld
        ? GEditor->PlayWorld.Get()
        : GEditor->GetEditorWorldContext().World();
    if (!ActiveWorld || !IsValid(ActiveWorld)) return nullptr;
    // Refresh cache whenever the active world changes (PIE start/stop).
    if (!CachedManager.IsValid() || CachedManager->GetWorld() != ActiveWorld)
    {
        CachedManager = ALiveOSCManagerActor::GetOrSpawnManager(ActiveWorld);
    }
    return CachedManager.Get();
}

TArray<AActor*> SLiveOSCPanel::GetActorsForPicker(bool bSelectedOnly) const
{
    TArray<AActor*> Result;
    if (!GEditor) return Result;
    UWorld* W = GEditor->GetEditorWorldContext().World();
    if (!W) return Result;

    if (bSelectedOnly)
    {
        if (USelection* Sel = GEditor->GetSelectedActors())
        {
            TArray<UObject*> Objs;
            Sel->GetSelectedObjects(AActor::StaticClass(), Objs);
            for (UObject* O : Objs)
            {
                if (AActor* A = Cast<AActor>(O))
                    if (IsValid(A) && !Cast<ALiveOSCManagerActor>(A))
                        Result.Add(A);
            }
        }
    }
    else
    {
        for (TActorIterator<AActor> It(W); It; ++It)
        {
            AActor* A = *It;
            if (IsValid(A) && !Cast<ALiveOSCManagerActor>(A))
                Result.Add(A);
        }
    }
    return Result;
}

TArray<TSharedPtr<FLiveOSCPropertyCandidate>>
SLiveOSCPanel::DiscoverExposedProperties(const TArray<AActor*>* FilterActors) const
{
    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> Result;
    if (!GEditor) return Result;
    UWorld* W = GEditor->GetEditorWorldContext().World();
    if (!W) return Result;

    auto ProcessActor = [&](AActor* Actor)
    {
        if (!IsValid(Actor) || Cast<ALiveOSCManagerActor>(Actor)) return;
        AddPropertiesFromStruct(Actor, Actor, Actor->GetClass(), FString(), Result);
        TArray<UActorComponent*> Comps;
        Actor->GetComponents(Comps);
        for (UActorComponent* Comp : Comps)
        {
            if (IsValid(Comp))
                AddPropertiesFromStruct(Actor, Comp, Comp->GetClass(), Comp->GetName(), Result);
        }
    };

    if (FilterActors && FilterActors->Num() > 0)
        for (AActor* A : *FilterActors) ProcessActor(A);
    else
        for (TActorIterator<AActor> It(W); It; ++It) ProcessActor(*It);

    return Result;
}

// ─────────────────────────────────────────────────────────────────────────────
//  Utility widgets
// ─────────────────────────────────────────────────────────────────────────────

TSharedRef<SWidget> SLiveOSCPanel::MakeTextRow(const FString& Text, FLinearColor Color)
{
    return SNew(SBox)
        .Padding(FMargin(0.f, 2.f))
        [
            SNew(STextBlock)
            .Text(FText::FromString(Text))
            .ColorAndOpacity(FSlateColor(Color))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
            .AutoWrapText(true)
        ];
}

TSharedRef<SWidget> SLiveOSCPanel::MakeSectionHeader(const FString& Label)
{
    return SNew(STextBlock)
        .Text(FText::FromString(Label))
        .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10));
}

#undef LOCTEXT_NAMESPACE
