// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCEditorModule.h"
#include "PropertyExposeSubsystem.h"
#include "UI/SLiveOSCPanel.h"
#include "UI/LiveOSCPropertyPickerTypes.h"
#include "LiveOSCManagerActor.h"
#include "LiveOSCActorUtils.h"

#include "Editor.h"
#include "IDetailTreeNode.h"
#include "PropertyEditorModule.h"
#include "PropertyEditorDelegates.h"
#include "DetailRowMenuContext.h"
#include "PropertyHandle.h"
#include "ToolMenus.h"
#include "EngineUtils.h"
#include "UObject/UnrealType.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "LevelEditor.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Styling/AppStyle.h"
#include "Editor.h"
#include "TickableEditorObject.h"

#define LOCTEXT_NAMESPACE "LiveOSCEditor"

const FName FLiveOSCEditorModule::LiveOSCTabName = TEXT("LiveOSCPanel");

/** Drives outgoing OSC transmit when in Editor (not PIE) since Editor World does not tick. */
class FLiveOSCEditorTransmitTickable : public FTickableEditorObject
{
public:
    virtual void Tick(float DeltaTime) override
    {
        if (!GEditor || GEditor->PlayWorld)
        {
            return;
        }
        UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
        if (!EditorWorld) return;

        ALiveOSCManagerActor* Manager = ALiveOSCManagerActor::GetOrSpawnManager(EditorWorld);
        if (Manager)
        {
            Manager->ProcessOutgoingTransmit(DeltaTime);
        }
    }

    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(FLiveOSCEditorTransmitTickable, STATGROUP_Tickables);
    }

    virtual bool IsTickable() const override
    {
        return GEditor != nullptr && !GEditor->PlayWorld;
    }
};

static TSharedPtr<FLiveOSCEditorTransmitTickable> GEditorTransmitTickable;
static FDelegateHandle GPIEStartedHandle;

void FLiveOSCEditorModule::StartupModule()
{
    GEditorTransmitTickable = MakeShared<FLiveOSCEditorTransmitTickable>();
    RegisterPropertyRowExtension();

    // Ensure Manager exists in PIE world when Play starts (even if level was not saved with one)
    GPIEStartedHandle = FEditorDelegates::PostPIEStarted.AddLambda([](bool)
    {
        if (GEditor && GEditor->PlayWorld)
        {
            ALiveOSCManagerActor::GetOrSpawnManager(GEditor->PlayWorld);
        }
    });

    // Defer tab and context menu registration until after all editor modules have loaded
    PostEngineInitHandle = FCoreDelegates::OnPostEngineInit.AddRaw(this, &FLiveOSCEditorModule::RegisterNomadTab);
}

void FLiveOSCEditorModule::ShutdownModule()
{
    UnregisterPropertyRowContextMenu();
    UnregisterPropertyRowExtension();
    FEditorDelegates::PostPIEStarted.Remove(GPIEStartedHandle);
    GEditorTransmitTickable.Reset();
    FCoreDelegates::OnPostEngineInit.Remove(PostEngineInitHandle);
    FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(LiveOSCTabName);
}

void FLiveOSCEditorModule::OnPanelOpened()
{
    bPanelOpen = true;
    if (FPropertyEditorModule* Module = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
    {
        Module->NotifyCustomizationModuleChanged();
    }
}

void FLiveOSCEditorModule::OnPanelClosed()
{
    bPanelOpen = false;
    if (FPropertyEditorModule* Module = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
    {
        Module->NotifyCustomizationModuleChanged();
    }
}

void FLiveOSCEditorModule::ToggleExposureUI(bool bEnable)
{
    if (bIsUIExtensionEnabled != bEnable)
    {
        bIsUIExtensionEnabled = bEnable;
        if (FPropertyEditorModule* Module = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
        {
            Module->NotifyCustomizationModuleChanged();
        }
    }
}

bool FLiveOSCEditorModule::CanShowPropertyExposureIcon() const
{
    return bPanelOpen && bIsUIExtensionEnabled;
}

namespace
{
    // Build a clean "Prop.Sub.Leaf" path by walking the parent handle chain with GetProperty()->GetName().
    // This avoids the garbled class-prefixed strings that GetPropertyPath() returns for inherited properties
    // (e.g. "StaticMeshComponentRelativeLocation" instead of "RelativeLocation").
    static FString BuildCleanPropertyPath(TSharedPtr<IPropertyHandle> Handle)
    {
        TArray<FString> Parts;
        TSharedPtr<IPropertyHandle> Current = Handle;
        while (Current.IsValid())
        {
            FProperty* P = Current->GetProperty();
            if (!P) break;
            Parts.Insert(P->GetName(), 0);
            Current = Current->GetParentHandle();
        }
        return FString::Join(Parts, TEXT("."));
    }

    bool IsBindableProperty(FProperty* Prop)
    {
        if (!Prop) return false;
        if (CastField<FFloatProperty>(Prop)) return true;
        if (CastField<FDoubleProperty>(Prop)) return true;
        if (CastField<FIntProperty>(Prop)) return true;
        if (CastField<FInt8Property>(Prop)) return true;
        if (CastField<FInt16Property>(Prop)) return true;
        if (CastField<FInt64Property>(Prop)) return true;
        if (CastField<FByteProperty>(Prop)) return true;
        if (CastField<FBoolProperty>(Prop)) return true;
        if (FStructProperty* S = CastField<FStructProperty>(Prop))
        {
            UStruct* St = S->Struct;
            if (St == TBaseStructure<FVector>::Get() ||
                St == TBaseStructure<FRotator>::Get() ||
                St == TBaseStructure<FLinearColor>::Get() ||
                St == TBaseStructure<FVector2D>::Get() ||
                St == TBaseStructure<FVector4>::Get())
                return true;
        }
        return false;
    }

    bool IsAllowedOwnerObject(UObject* Obj)
    {
        if (!Obj) return false;
        if (Obj->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject)) return false;
        if (Obj->GetOutermost()->HasAnyFlags(RF_Transient)) return false;
        AActor* Actor = Cast<AActor>(Obj);
        UActorComponent* Comp = Cast<UActorComponent>(Obj);
        if (Comp) Actor = Comp->GetOwner();
        if (!Actor) return false;
        if (Cast<ALiveOSCManagerActor>(Actor)) return false;
        return Actor->GetWorld() != nullptr;
    }

    bool IsPropertyExposed(AActor* Actor, const FString& PropertyPath)
    {
        if (!Actor || !GEditor) return false;
        UWorld* W = GEditor->GetEditorWorldContext().World();
        if (!W) return false;
        ALiveOSCManagerActor* Mgr = ALiveOSCManagerActor::GetOrSpawnManager(W);
        if (!Mgr) return false;
        FLiveOSCPropertyCandidate C;
        C.TargetActor = Actor;
        C.TargetProperty = ELiveOSCTargetProperty::GenericProperty;
        C.PropertyPath = PropertyPath;
        C.ActorLabel = LiveOSC_GetActorLabel(Actor);
        const FString AddrRecv = C.ToReceiveBinding().GetResolvedAddress();
        const FString AddrTrans = C.ToTransmitBinding().GetResolvedAddress();
        for (const auto& B : Mgr->ReceiveBindings) if (B.GetResolvedAddress() == AddrRecv) return true;
        for (const auto& B : Mgr->TransmitBindings) if (B.GetResolvedAddress() == AddrTrans) return true;
        return false;
    }

    void RemoveBinding(ALiveOSCManagerActor* Mgr, const FLiveOSCPropertyCandidate& C)
    {
        const FString AddrRecv = C.ToReceiveBinding().GetResolvedAddress();
        const FString AddrTrans = C.ToTransmitBinding().GetResolvedAddress();
        Mgr->ReceiveBindings.RemoveAll([&AddrRecv](const FLiveOSCReceiveBinding& B) { return B.GetResolvedAddress() == AddrRecv; });
        Mgr->TransmitBindings.RemoveAll([&AddrTrans](const FLiveOSCTransmitBinding& B) { return B.GetResolvedAddress() == AddrTrans; });
    }
}

void FLiveOSCEditorModule::RegisterPropertyRowExtension()
{
    FPropertyEditorModule& Module = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
    Module.GetGlobalRowExtensionDelegate().AddRaw(this, &FLiveOSCEditorModule::HandlePropertyExposureRowExtension);
}

void FLiveOSCEditorModule::UnregisterPropertyRowExtension()
{
    if (FPropertyEditorModule* Module = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
    {
        Module->GetGlobalRowExtensionDelegate().RemoveAll(this);
    }
}

void FLiveOSCEditorModule::RegisterPropertyRowContextMenu()
{
    if (UToolMenus* Menus = UToolMenus::Get())
    {
        if (UToolMenu* Menu = Menus->ExtendMenu(UE::PropertyEditor::RowContextMenuName))
        {
            Menu->AddDynamicSection(TEXT("LiveOSCRowContextSection"),
                FNewToolMenuDelegate::CreateRaw(const_cast<FLiveOSCEditorModule*>(this), &FLiveOSCEditorModule::FillLiveOSCRowContextSection));
        }
    }
}

void FLiveOSCEditorModule::UnregisterPropertyRowContextMenu()
{
    // Dynamic sections cannot be easily removed; the module pointer will be invalid after shutdown
}

void FLiveOSCEditorModule::FillLiveOSCRowContextSection(UToolMenu* InToolMenu) const
{
    if (!InToolMenu) return;

    const UDetailRowMenuContext* Context = InToolMenu->FindContext<UDetailRowMenuContext>();
    if (!Context || Context->PropertyHandles.IsEmpty() || !Context->PropertyHandles[0].IsValid())
        return;

    TSharedPtr<IPropertyHandle> Handle = Context->PropertyHandles[0];
    FProperty* Prop = Handle->GetProperty();
    if (!Prop || (Prop->PropertyFlags & CPF_Edit) == 0) return;
    if (!IsBindableProperty(Prop)) return;

    TArray<UObject*> OuterObjects;
    Handle->GetOuterObjects(OuterObjects);
    if (OuterObjects.Num() == 0) return;
    if (!IsAllowedOwnerObject(OuterObjects[0])) return;

    UObject* OwnerObj = OuterObjects[0];
    AActor* Actor = Cast<AActor>(OwnerObj);
    UActorComponent* Comp = Cast<UActorComponent>(OwnerObj);
    if (Comp) Actor = Comp->GetOwner();
    if (!Actor) return;

    FString PropertyPath = BuildCleanPropertyPath(Handle);
    if (PropertyPath.IsEmpty()) return;
    if (Comp) PropertyPath = Comp->GetName() + TEXT(".") + PropertyPath;

    // In UE's Details panel, right-clicking any part of a vector/rotator/color row yields the
    // struct handle directly (e.g. FVector), never a float sub-property handle.  Detect this and
    // auto-expand to individual float sub-component paths so the property resolver can bind them.
    TArray<FString> StructSubPaths;
    if (FStructProperty* SP = CastField<FStructProperty>(Prop))
    {
        UStruct* S = SP->Struct;
        TArray<FString> Subs;
        if      (S == TBaseStructure<FVector>::Get())      Subs = { TEXT("X"), TEXT("Y"), TEXT("Z") };
        else if (S == TBaseStructure<FRotator>::Get())     Subs = { TEXT("Pitch"), TEXT("Yaw"), TEXT("Roll") };
        else if (S == TBaseStructure<FLinearColor>::Get()) Subs = { TEXT("R"), TEXT("G"), TEXT("B"), TEXT("A") };
        else if (S == TBaseStructure<FVector2D>::Get())    Subs = { TEXT("X"), TEXT("Y") };
        else if (S == TBaseStructure<FVector4>::Get())     Subs = { TEXT("X"), TEXT("Y"), TEXT("Z"), TEXT("W") };
        for (const FString& Sub : Subs)
            StructSubPaths.Add(PropertyPath + TEXT(".") + Sub);
    }
    const bool bIsStruct = StructSubPaths.Num() > 0;

    auto Candidate = MakeShared<FLiveOSCPropertyCandidate>();
    Candidate->TargetActor = Actor;
    Candidate->TargetProperty = ELiveOSCTargetProperty::GenericProperty;
    Candidate->PropertyPath = bIsStruct ? StructSubPaths[0] : PropertyPath;
    Candidate->Label = Actor->GetActorLabel() + TEXT(" / ") + (bIsStruct ? StructSubPaths[0] : PropertyPath);
    Candidate->ActorLabel = LiveOSC_GetActorLabel(Actor);

    UPropertyExposeSubsystem* Subsystem = GEditor ? GEditor->GetEditorSubsystem<UPropertyExposeSubsystem>() : nullptr;
    if (!Subsystem) return;

    // For structs, use the first sub-path as the "is exposed" proxy
    const bool bInExposedList = bIsStruct
        ? Subsystem->IsPropertyExposed(OwnerObj, StructSubPaths[0])
        : Subsystem->IsPropertyExposed(OwnerObj, PropertyPath);

    TSharedPtr<FLiveOSCPropertyCandidate> CandidateCopy = Candidate;
    FToolMenuSection& Section = InToolMenu->AddSection(TEXT("LiveOSC"), LOCTEXT("LiveOSCContextSection", "LiveOSC"));

    Section.AddMenuEntry(
        TEXT("ExposeToLiveOSC"),
        bIsStruct
            ? LOCTEXT("ExposeToLiveOSCStruct", "Expose to LiveOSC (split components)")
            : LOCTEXT("ExposeToLiveOSC", "Expose to LiveOSC"),
        bIsStruct
            ? LOCTEXT("ExposeToLiveOSCStructTooltip", "Add each component (X/Y/Z, Pitch/Yaw/Roll, R/G/B/A) to the Exposed Properties list as separate float bindings.")
            : LOCTEXT("ExposeToLiveOSCTooltip", "Add this property to the Exposed Properties list. Use the LiveOSC panel to select IN and/or OUT."),
        FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Visible"),
        FUIAction(
            FExecuteAction::CreateLambda([Subsystem, OwnerObj, PropertyPath, StructSubPaths, bIsStruct]()
            {
                if (!Subsystem || !OwnerObj) return;
                if (bIsStruct)
                {
                    for (const FString& SubPath : StructSubPaths)
                        Subsystem->AddExposedProperty(OwnerObj, SubPath);
                }
                else
                {
                    Subsystem->AddExposedProperty(OwnerObj, PropertyPath);
                }
                if (FLiveOSCEditorModule::IsAvailable())
                    FLiveOSCEditorModule::Get().OnBindingsChanged().Broadcast();
            }),
            FCanExecuteAction(),
            FGetActionCheckState(),
            FIsActionButtonVisible::CreateLambda([bInExposedList]() { return !bInExposedList; })
        )
    );

    Section.AddMenuEntry(
        TEXT("UnexposeFromLiveOSC"),
        bIsStruct
            ? LOCTEXT("UnexposeFromLiveOSCStruct", "Unexpose from LiveOSC (all components)")
            : LOCTEXT("UnexposeFromLiveOSC", "Unexpose from LiveOSC"),
        bIsStruct
            ? LOCTEXT("UnexposeFromLiveOSCStructTooltip", "Remove all components from the exposed list and remove any IN/OUT bindings")
            : LOCTEXT("UnexposeFromLiveOSCTooltip", "Remove this property from the exposed list and remove any IN/OUT bindings"),
        FSlateIcon(FAppStyle::GetAppStyleSetName(), "Icons.Hidden"),
        FUIAction(
            FExecuteAction::CreateLambda([Subsystem, OwnerObj, PropertyPath, CandidateCopy, StructSubPaths, bIsStruct]()
            {
                if (!Subsystem || !OwnerObj || !GEditor) return;
                UWorld* W = GEditor->GetEditorWorldContext().World();
                ALiveOSCManagerActor* Mgr = W ? ALiveOSCManagerActor::GetOrSpawnManager(W) : nullptr;
                if (bIsStruct)
                {
                    for (const FString& SubPath : StructSubPaths)
                    {
                        Subsystem->RemoveExposedProperty(OwnerObj, SubPath);
                        if (Mgr && CandidateCopy->TargetActor.IsValid())
                        {
                            FLiveOSCPropertyCandidate SubC;
                            SubC.TargetActor = CandidateCopy->TargetActor;
                            SubC.TargetProperty = ELiveOSCTargetProperty::GenericProperty;
                            SubC.PropertyPath = SubPath;
                            SubC.ActorLabel = CandidateCopy->ActorLabel;
                            RemoveBinding(Mgr, SubC);
                        }
                    }
                }
                else
                {
                    Subsystem->RemoveExposedProperty(OwnerObj, PropertyPath);
                    if (Mgr && CandidateCopy->TargetActor.IsValid())
                        RemoveBinding(Mgr, *CandidateCopy);
                }
                if (Mgr)
                {
                    Mgr->RebuildAddressCache();
                    Mgr->MarkPackageDirty();
                }
                if (FLiveOSCEditorModule::IsAvailable())
                    FLiveOSCEditorModule::Get().OnBindingsChanged().Broadcast();
            }),
            FCanExecuteAction(),
            FGetActionCheckState(),
            FIsActionButtonVisible::CreateLambda([bInExposedList]() { return bInExposedList; })
        )
    );
}

void FLiveOSCEditorModule::HandlePropertyExposureRowExtension(const FOnGenerateGlobalRowExtensionArgs& InArgs, TArray<FPropertyRowExtensionButton>& OutExtensions)
{
    // Prefer PropertyHandle; fall back to OwnerTreeNode->CreatePropertyHandle() for rows where the engine
    // doesn't set it (e.g. some custom builder rows like Transform Location/Rotation/Scale).
    TSharedPtr<IPropertyHandle> Handle = InArgs.PropertyHandle;
    if (!Handle.IsValid() && InArgs.OwnerTreeNode.IsValid())
    {
        if (TSharedPtr<IDetailTreeNode> Node = InArgs.OwnerTreeNode.Pin())
        {
            Handle = Node->CreatePropertyHandle();
        }
    }
    if (!Handle.IsValid() || !Handle->IsValidHandle()) return;

    FProperty* Prop = Handle->GetProperty();
    if (!Prop || (Prop->PropertyFlags & CPF_Edit) == 0) return;
    if (!IsBindableProperty(Prop)) return;
    // Struct types (FVector, FRotator, etc.) are expanded to float sub-components via the
    // right-click context menu ("Expose to LiveOSC (split components)").  The per-row icon
    // is only meaningful for scalar float/int/bool properties.
    if (CastField<FStructProperty>(Prop)) return;

    TArray<UObject*> OuterObjects;
    Handle->GetOuterObjects(OuterObjects);
    if (OuterObjects.Num() == 0) return;
    if (!IsAllowedOwnerObject(OuterObjects[0])) return;

    UObject* OwnerObj = OuterObjects[0];
    AActor* Actor = Cast<AActor>(OwnerObj);
    UActorComponent* Comp = Cast<UActorComponent>(OwnerObj);
    if (Comp) Actor = Comp->GetOwner();
    if (!Actor) return;

    FString PropertyPath = BuildCleanPropertyPath(Handle);
    if (PropertyPath.IsEmpty()) return;

    if (Comp)
    {
        PropertyPath = Comp->GetName() + TEXT(".") + PropertyPath;
    }

    UPropertyExposeSubsystem* Subsystem = GEditor ? GEditor->GetEditorSubsystem<UPropertyExposeSubsystem>() : nullptr;
    if (!Subsystem) return;

    const bool bExposed = Subsystem->IsPropertyExposed(OwnerObj, PropertyPath);

    FPropertyRowExtensionButton& Btn = OutExtensions.AddDefaulted_GetRef();
    // Use editor visibility icons (eye open / eye closed) - same as Remote Control and outliner
    const FName IconName = bExposed ? "Level.VisibleIcon16x" : "Level.NotVisibleIcon16x";
    Btn.Icon = FSlateIcon(FAppStyle::GetAppStyleSetName(), IconName);
    Btn.Label = bExposed ? LOCTEXT("PropertyExposureUnexpose", "Unexpose property") : LOCTEXT("PropertyExposureExpose", "Expose property");
    Btn.ToolTip = bExposed
        ? LOCTEXT("PropertyExposureUnexposeTooltip", "Remove this property from the exposed list")
        : LOCTEXT("PropertyExposureExposeTooltip", "Add this property to the exposed list. Open Window > LiveOSC Panel to set IN/OUT bindings.");
    Btn.UIAction = FUIAction(
        FExecuteAction::CreateLambda([Subsystem, OwnerObj, PropertyPath, this]()
        {
            if (Subsystem && OwnerObj)
            {
                Subsystem->TogglePropertyExposure(OwnerObj, PropertyPath);
                if (FPropertyEditorModule* Module = FModuleManager::GetModulePtr<FPropertyEditorModule>("PropertyEditor"))
                {
                    Module->NotifyCustomizationModuleChanged();
                }
                if (FLiveOSCEditorModule::IsAvailable())
                    FLiveOSCEditorModule::Get().OnBindingsChanged().Broadcast();
            }
        }),
        FCanExecuteAction::CreateLambda([OwnerObj]() { return OwnerObj != nullptr; }),
        FGetActionCheckState::CreateLambda([Subsystem, OwnerObj, PropertyPath]()
        {
            return (Subsystem && OwnerObj && Subsystem->IsPropertyExposed(OwnerObj, PropertyPath)) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
        }),
        FIsActionButtonVisible::CreateRaw(this, &FLiveOSCEditorModule::CanShowPropertyExposureIcon)
    );
}

void FLiveOSCEditorModule::RegisterNomadTab()
{
    RegisterPropertyRowContextMenu();

    FTabSpawnerEntry& Spawner = FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
        LiveOSCTabName,
        FOnSpawnTab::CreateRaw(this, &FLiveOSCEditorModule::OnSpawnPluginTab));

    Spawner.SetDisplayName(LOCTEXT("LiveOSCTabTitle", "LiveOSC Panel"));
    Spawner.SetTooltipText(LOCTEXT("LiveOSCTabTooltip",
        "Bidirectional OSC server/client for controlling level assets"));
    Spawner.SetMenuType(ETabSpawnerMenuType::Enabled);
    Spawner.SetGroup(WorkspaceMenu::GetMenuStructure().GetLevelEditorCategory());
}

TSharedRef<SDockTab> FLiveOSCEditorModule::OnSpawnPluginTab(
    const FSpawnTabArgs& SpawnTabArgs)
{
    // Ensure the manager actor exists in the editor world
    if (GEditor)
    {
        UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
        ALiveOSCManagerActor::GetOrSpawnManager(EditorWorld);
    }

    // Built-in Slate panel — no Blueprint required.
    // For advanced customization, use ULiveOSCPanelWidget via Run Utility Widget.
    TSharedRef<SWidget> Content = SNew(SLiveOSCPanel);

    return SNew(SDockTab)
        .TabRole(ETabRole::NomadTab)
        [
            SNew(SBorder)
            .BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
            .Padding(FMargin(4.f))
            [
                Content
            ]
        ];
}

IMPLEMENT_MODULE(FLiveOSCEditorModule, LiveOSCEditor)

#undef LOCTEXT_NAMESPACE
