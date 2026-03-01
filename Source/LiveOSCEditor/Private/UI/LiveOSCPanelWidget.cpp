// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#include "UI/LiveOSCPanelWidget.h"
#include "LiveOSCManagerActor.h"
#include "LiveOSCBlueprintLibrary.h"

#include "Components/WidgetSwitcher.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/EditableTextBox.h"
#include "Components/SpinBox.h"
#include "Components/CheckBox.h"

// For actor iteration in the editor world
#include "EngineUtils.h"
#include "Components/LightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Editor.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogLiveOSCPanel, Log, All);

// ─────────────────────────────────────────────────────────────────────────────

void ULiveOSCPanelWidget::NativeConstruct()
{
    Super::NativeConstruct();

    // ── Tab navigation buttons ──
    if (Btn_TabServer)
        Btn_TabServer->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnTabServerClicked);
    if (Btn_TabTransmit)
        Btn_TabTransmit->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnTabTransmitClicked);
    if (Btn_TabReceive)
        Btn_TabReceive->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnTabReceiveClicked);
    if (Btn_TabLog)
        Btn_TabLog->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnTabLogClicked);

    // ── Server tab ──
    if (Btn_StartServer)
        Btn_StartServer->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnStartServerClicked);
    if (Btn_StopServer)
        Btn_StopServer->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnStopServerClicked);
    if (Btn_ConnectClient)
        Btn_ConnectClient->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnConnectClientClicked);

    // ── Transmit tab ──
    if (Btn_AddTransmitBinding)
        Btn_AddTransmitBinding->OnClicked.AddDynamic(
            this, &ULiveOSCPanelWidget::OnAddTransmitBindingClicked);

    // ── Receive tab ──
    if (Btn_AddReceiveBinding)
        Btn_AddReceiveBinding->OnClicked.AddDynamic(
            this, &ULiveOSCPanelWidget::OnAddReceiveBindingClicked);
    if (Btn_AutoDiscover)
        Btn_AutoDiscover->OnClicked.AddDynamic(
            this, &ULiveOSCPanelWidget::OnAutoDiscoverClicked);

    // ── Log tab ──
    if (Btn_ClearLog)
        Btn_ClearLog->OnClicked.AddDynamic(this, &ULiveOSCPanelWidget::OnClearLogClicked);

    // Pre-populate defaults into the server config inputs
    ALiveOSCManagerActor* Manager = GetManager();
    if (Manager)
    {
        if (Input_ListenIP)
            Input_ListenIP->SetText(FText::FromString(Manager->ServerConfig.ListenIP));
        if (Input_ListenPort)
            Input_ListenPort->SetValue(static_cast<float>(Manager->ServerConfig.ListenPort));
        if (Input_TargetIP)
            Input_TargetIP->SetText(FText::FromString(Manager->ClientConfig.TargetIP));
        if (Input_TargetPort)
            Input_TargetPort->SetValue(static_cast<float>(Manager->ClientConfig.TargetPort));
    }

    RefreshAll();
}

void ULiveOSCPanelWidget::RefreshAll()
{
    UpdateServerStatusText();
    UpdateClientStatusText();
    RebuildTransmitList();
    RebuildReceiveList();
    RebuildLogList();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Manager access
// ─────────────────────────────────────────────────────────────────────────────

ALiveOSCManagerActor* ULiveOSCPanelWidget::GetManager()
{
    if (!CachedManager.IsValid())
    {
        if (GEditor)
        {
            UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
            CachedManager = ALiveOSCManagerActor::GetOrSpawnManager(EditorWorld);
        }
    }
    return CachedManager.Get();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Tab switching
// ─────────────────────────────────────────────────────────────────────────────

void ULiveOSCPanelWidget::OnTabServerClicked()
{
    if (Switcher_Tabs) Switcher_Tabs->SetActiveWidgetIndex(0);
    UpdateServerStatusText();
    UpdateClientStatusText();
}

void ULiveOSCPanelWidget::OnTabTransmitClicked()
{
    if (Switcher_Tabs) Switcher_Tabs->SetActiveWidgetIndex(1);
    RebuildTransmitList();
}

void ULiveOSCPanelWidget::OnTabReceiveClicked()
{
    if (Switcher_Tabs) Switcher_Tabs->SetActiveWidgetIndex(2);
    RebuildReceiveList();
}

void ULiveOSCPanelWidget::OnTabLogClicked()
{
    if (Switcher_Tabs) Switcher_Tabs->SetActiveWidgetIndex(3);
    RebuildLogList();
}

// ─────────────────────────────────────────────────────────────────────────────
//  Server tab
// ─────────────────────────────────────────────────────────────────────────────

void ULiveOSCPanelWidget::OnStartServerClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    // Read current field values into the manager config before starting
    if (Input_ListenIP)
        Manager->ServerConfig.ListenIP = Input_ListenIP->GetText().ToString();
    if (Input_ListenPort)
        Manager->ServerConfig.ListenPort = FMath::RoundToInt(Input_ListenPort->GetValue());

    Manager->StartServer();
    UpdateServerStatusText();
}

void ULiveOSCPanelWidget::OnStopServerClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    Manager->StopServer();
    UpdateServerStatusText();
}

void ULiveOSCPanelWidget::OnConnectClientClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    if (Input_TargetIP)
        Manager->ClientConfig.TargetIP = Input_TargetIP->GetText().ToString();
    if (Input_TargetPort)
        Manager->ClientConfig.TargetPort = FMath::RoundToInt(Input_TargetPort->GetValue());

    Manager->ConnectClient();
    UpdateClientStatusText();
}

void ULiveOSCPanelWidget::UpdateServerStatusText()
{
    if (!Text_ServerStatus) return;

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager)
    {
        Text_ServerStatus->SetText(FText::FromString(TEXT("No Manager Actor")));
        return;
    }

    const FString Status = Manager->IsServerActive() ? TEXT("● ACTIVE") : TEXT("○ STOPPED");
    Text_ServerStatus->SetText(FText::FromString(
        FString::Printf(TEXT("%s  (%s:%d)"),
                        *Status,
                        *Manager->ServerConfig.ListenIP,
                        Manager->ServerConfig.ListenPort)));

    Text_ServerStatus->SetColorAndOpacity(FSlateColor(
        Manager->IsServerActive()
        ? FLinearColor(0.2f, 1.f, 0.3f, 1.f)
        : FLinearColor(0.8f, 0.8f, 0.8f, 1.f)));
}

void ULiveOSCPanelWidget::UpdateClientStatusText()
{
    if (!Text_ClientStatus) return;

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager)
    {
        Text_ClientStatus->SetText(FText::FromString(TEXT("No Manager Actor")));
        return;
    }

    const FString Status = Manager->IsClientActive() ? TEXT("● CONNECTED") : TEXT("○ DISCONNECTED");
    Text_ClientStatus->SetText(FText::FromString(
        FString::Printf(TEXT("%s  (%s:%d)"),
                        *Status,
                        *Manager->ClientConfig.TargetIP,
                        Manager->ClientConfig.TargetPort)));

    Text_ClientStatus->SetColorAndOpacity(FSlateColor(
        Manager->IsClientActive()
        ? FLinearColor(0.2f, 1.f, 0.3f, 1.f)
        : FLinearColor(0.8f, 0.8f, 0.8f, 1.f)));
}

// ─────────────────────────────────────────────────────────────────────────────
//  Transmit tab
// ─────────────────────────────────────────────────────────────────────────────

void ULiveOSCPanelWidget::OnAddTransmitBindingClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    FLiveOSCTransmitBinding NewBinding;
    NewBinding.Label = FString::Printf(TEXT("Transmit_%d"), Manager->TransmitBindings.Num());
    Manager->TransmitBindings.Add(NewBinding);
    Manager->RebuildAddressCache();
    RebuildTransmitList();
}

void ULiveOSCPanelWidget::RebuildTransmitList()
{
    if (!List_TransmitBindings) return;
    List_TransmitBindings->ClearChildren();

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    for (int32 i = 0; i < Manager->TransmitBindings.Num(); ++i)
    {
        const FLiveOSCTransmitBinding& B = Manager->TransmitBindings[i];
        const FString Addr = B.GetResolvedAddress();
        const FString RowText = FString::Printf(
            TEXT("[TX] %s  →  %s  (%.2fs)"),
            *B.Label,
            Addr.IsEmpty() ? TEXT("(no address)") : *Addr,
            B.TransmitIntervalSeconds);

        List_TransmitBindings->AddChild(
            MakeTextRow(RowText, FLinearColor(0.4f, 1.f, 0.5f, 1.f)));
    }

    if (Manager->TransmitBindings.Num() == 0)
    {
        List_TransmitBindings->AddChild(
            MakeTextRow(TEXT("No transmit bindings. Click '+' to add one.")));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Receive tab
// ─────────────────────────────────────────────────────────────────────────────

void ULiveOSCPanelWidget::OnAddReceiveBindingClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    FLiveOSCReceiveBinding NewBinding;
    NewBinding.Label = FString::Printf(TEXT("Receive_%d"), Manager->ReceiveBindings.Num());
    Manager->ReceiveBindings.Add(NewBinding);
    Manager->RebuildAddressCache();
    RebuildReceiveList();
}

void ULiveOSCPanelWidget::OnAutoDiscoverClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    if (!GEditor) return;
    UWorld* EditorWorld = GEditor->GetEditorWorldContext().World();
    if (!EditorWorld) return;

    int32 Added = 0;

    // Helper to add a binding if an identical address doesn't already exist
    auto AddIfNew = [&](FLiveOSCReceiveBinding& NewBinding)
    {
        const FString NewAddr = NewBinding.GetResolvedAddress();
        for (const FLiveOSCReceiveBinding& Existing : Manager->ReceiveBindings)
        {
            if (Existing.GetResolvedAddress() == NewAddr) return;
        }
        Manager->ReceiveBindings.Add(NewBinding);
        ++Added;
    };

    // Discover lights
    for (TActorIterator<AActor> It(EditorWorld); It; ++It)
    {
        AActor* Actor = *It;
        if (!IsValid(Actor)) continue;

        // Light actors
        if (Actor->FindComponentByClass<ULightComponent>())
        {
            const TArray<ELiveOSCTargetProperty> LightProps = {
                ELiveOSCTargetProperty::LightIntensity,
                ELiveOSCTargetProperty::LightColorR,
                ELiveOSCTargetProperty::LightColorG,
                ELiveOSCTargetProperty::LightColorB,
                ELiveOSCTargetProperty::LightTemperature,
            };
            for (ELiveOSCTargetProperty Prop : LightProps)
            {
                FLiveOSCReceiveBinding B;
                B.Label          = Actor->GetActorLabel() + TEXT(" / ") +
                                   UEnum::GetDisplayValueAsText(Prop).ToString();
                B.TargetActor    = Actor;
                B.TargetProperty = Prop;
                AddIfNew(B);
            }
        }

        // Audio component actors
        if (Actor->FindComponentByClass<UAudioComponent>())
        {
            for (ELiveOSCTargetProperty Prop : {
                ELiveOSCTargetProperty::AudioVolume,
                ELiveOSCTargetProperty::AudioPitch })
            {
                FLiveOSCReceiveBinding B;
                B.Label          = Actor->GetActorLabel() + TEXT(" / ") +
                                   UEnum::GetDisplayValueAsText(Prop).ToString();
                B.TargetActor    = Actor;
                B.TargetProperty = Prop;
                AddIfNew(B);
            }
        }

        // PostProcessVolume actors
        if (APostProcessVolume* PPV = Cast<APostProcessVolume>(Actor))
        {
            for (ELiveOSCTargetProperty Prop : {
                ELiveOSCTargetProperty::PPBloomIntensity,
                ELiveOSCTargetProperty::PPExposureCompensation,
                ELiveOSCTargetProperty::PPVignetteIntensity,
                ELiveOSCTargetProperty::PPMotionBlurAmount })
            {
                FLiveOSCReceiveBinding B;
                B.Label          = Actor->GetActorLabel() + TEXT(" / ") +
                                   UEnum::GetDisplayValueAsText(Prop).ToString();
                B.TargetActor    = Actor;
                B.TargetProperty = Prop;
                AddIfNew(B);
            }
        }
    }

    Manager->RebuildAddressCache();
    RebuildReceiveList();

    UE_LOG(LogLiveOSCPanel, Log, TEXT("Auto-Discover: added %d new receive bindings"), Added);
}

void ULiveOSCPanelWidget::RebuildReceiveList()
{
    if (!List_ReceiveBindings) return;
    List_ReceiveBindings->ClearChildren();

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    for (const FLiveOSCReceiveBinding& B : Manager->ReceiveBindings)
    {
        const FString Addr = B.GetResolvedAddress();
        const FString Enabled = B.bEnabled ? TEXT("[ON]") : TEXT("[OFF]");
        const FString RowText = FString::Printf(
            TEXT("%s %s  ←  %s"),
            *Enabled, Addr.IsEmpty() ? TEXT("(no address)") : *Addr, *B.Label);

        List_ReceiveBindings->AddChild(
            MakeTextRow(RowText,
                        B.bEnabled
                        ? FLinearColor(0.4f, 0.7f, 1.f, 1.f)
                        : FLinearColor(0.5f, 0.5f, 0.5f, 1.f)));
    }

    if (Manager->ReceiveBindings.Num() == 0)
    {
        List_ReceiveBindings->AddChild(
            MakeTextRow(TEXT("No receive bindings. Click 'Auto-Discover' or '+' to add.")));
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Log tab
// ─────────────────────────────────────────────────────────────────────────────

void ULiveOSCPanelWidget::OnClearLogClicked()
{
    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager) return;

    Manager->MessageLog.Empty();
    RebuildLogList();
}

void ULiveOSCPanelWidget::RebuildLogList()
{
    if (!List_Log) return;
    List_Log->ClearChildren();

    ALiveOSCManagerActor* Manager = GetManager();
    if (!Manager || Manager->MessageLog.IsEmpty())
    {
        List_Log->AddChild(MakeTextRow(TEXT("No messages yet.")));
        return;
    }

    // Show the most recent 50 entries (oldest first, so newest is at bottom)
    const int32 MaxShow   = 50;
    const int32 StartIdx  = FMath::Max(0, Manager->MessageLog.Num() - MaxShow);
    for (int32 i = StartIdx; i < Manager->MessageLog.Num(); ++i)
    {
        const FLiveOSCLogEntry& E = Manager->MessageLog[i];
        const FString RowText = FString::Printf(
            TEXT("[%s] %s  %s  %s"),
            *E.Direction, *E.Timestamp, *E.Address, *E.ValueStr);

        const FLinearColor Color =
            E.Direction == TEXT("RX")
            ? FLinearColor(0.4f, 0.7f, 1.f, 1.f)   // blue for receive
            : FLinearColor(0.4f, 1.f, 0.5f, 1.f);  // green for transmit

        List_Log->AddChild(MakeTextRow(RowText, Color));
    }

    // Auto-scroll to bottom if the checkbox is checked
    if (Check_AutoScroll && Check_AutoScroll->IsChecked())
    {
        List_Log->ScrollToEnd();
    }
}

// ─────────────────────────────────────────────────────────────────────────────
//  Utility
// ─────────────────────────────────────────────────────────────────────────────

UTextBlock* ULiveOSCPanelWidget::MakeTextRow(const FString& Text, FLinearColor Color)
{
    UTextBlock* Block = NewObject<UTextBlock>(this);
    if (!Block) return nullptr;

    Block->SetText(FText::FromString(Text));
    Block->SetColorAndOpacity(FSlateColor(Color));
    // Small padding via font size — UMG doesn't let us set margin on text blocks directly
    FSlateFontInfo Font = Block->GetFont();
    Font.Size = 9;
    Block->SetFont(Font);

    return Block;
}
