// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EditorUtilityWidget.h"
#include "LiveOSCTypes.h"
#include "LiveOSCPanelWidget.generated.h"

// Forward declarations of UMG widget types
class UWidgetSwitcher;
class UButton;
class UTextBlock;
class UScrollBox;
class UEditableTextBox;
class USpinBox;
class UCheckBox;
class ALiveOSCManagerActor;

/**
 * ULiveOSCPanelWidget
 *
 * C++ base class for the dockable 4-tab LiveOSC editor panel.
 *
 * HOW TO USE:
 *  1. In the Content Browser, create a new Widget Blueprint.
 *  2. Reparent it to ULiveOSCPanelWidget (Graph → Class Settings → Parent Class).
 *  3. In the UMG Designer, add all named widgets listed below.
 *  4. Right-click the asset → "Run Utility Widget" to open the docked panel.
 *
 * ── Required named widgets in the Blueprint UMG layout ──────────────────────
 *
 *   WidgetSwitcher  Switcher_Tabs         (index 0=Server, 1=Transmit, 2=Receive, 3=Log)
 *
 *   // Tab nav buttons
 *   Button          Btn_TabServer
 *   Button          Btn_TabTransmit
 *   Button          Btn_TabReceive
 *   Button          Btn_TabLog
 *
 *   // Tab 0 — Server
 *   EditableTextBox Input_ListenIP
 *   SpinBox         Input_ListenPort
 *   Button          Btn_StartServer
 *   Button          Btn_StopServer
 *   TextBlock       Text_ServerStatus
 *   EditableTextBox Input_TargetIP
 *   SpinBox         Input_TargetPort
 *   Button          Btn_ConnectClient
 *   TextBlock       Text_ClientStatus
 *
 *   // Tab 1 — Transmit
 *   ScrollBox       List_TransmitBindings
 *   Button          Btn_AddTransmitBinding
 *
 *   // Tab 2 — Receive
 *   ScrollBox       List_ReceiveBindings
 *   Button          Btn_AddReceiveBinding
 *   Button          Btn_AutoDiscover
 *
 *   // Tab 3 — Log
 *   ScrollBox       List_Log
 *   Button          Btn_ClearLog
 *   CheckBox        Check_AutoScroll
 * ────────────────────────────────────────────────────────────────────────────
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class LIVEOSCEDITOR_API ULiveOSCPanelWidget : public UEditorUtilityWidget
{
    GENERATED_BODY()

public:
    virtual void NativeConstruct() override;

    /** Refresh all tabs from the current manager state */
    UFUNCTION(BlueprintCallable, CallInEditor, Category = "LiveOSC|Panel")
    void RefreshAll();

protected:

    // ── Tab navigation ───────────────────────────────────────────────────────
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UWidgetSwitcher> Switcher_Tabs;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_TabServer;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_TabTransmit;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_TabReceive;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_TabLog;

    UFUNCTION()
    void OnTabServerClicked();
    UFUNCTION()
    void OnTabTransmitClicked();
    UFUNCTION()
    void OnTabReceiveClicked();
    UFUNCTION()
    void OnTabLogClicked();

    // ── Tab 0: Server ────────────────────────────────────────────────────────
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UEditableTextBox> Input_ListenIP;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<USpinBox> Input_ListenPort;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_StartServer;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_StopServer;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Text_ServerStatus;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UEditableTextBox> Input_TargetIP;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<USpinBox> Input_TargetPort;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_ConnectClient;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Text_ClientStatus;

    UFUNCTION()
    void OnStartServerClicked();
    UFUNCTION()
    void OnStopServerClicked();
    UFUNCTION()
    void OnConnectClientClicked();

    // ── Tab 1: Transmit ──────────────────────────────────────────────────────
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UScrollBox> List_TransmitBindings;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_AddTransmitBinding;

    UFUNCTION()
    void OnAddTransmitBindingClicked();

    void RebuildTransmitList();

    // ── Tab 2: Receive ───────────────────────────────────────────────────────
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UScrollBox> List_ReceiveBindings;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_AddReceiveBinding;

    /** Scans all level actors and auto-populates ReceiveBindings */
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_AutoDiscover;

    UFUNCTION()
    void OnAddReceiveBindingClicked();
    UFUNCTION()
    void OnAutoDiscoverClicked();

    void RebuildReceiveList();

    // ── Tab 3: Log ───────────────────────────────────────────────────────────
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UScrollBox> List_Log;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UButton> Btn_ClearLog;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UCheckBox> Check_AutoScroll;

    UFUNCTION()
    void OnClearLogClicked();

    void RebuildLogList();

    // ── Shared ───────────────────────────────────────────────────────────────
    void UpdateServerStatusText();
    void UpdateClientStatusText();

private:
    TWeakObjectPtr<ALiveOSCManagerActor> CachedManager;
    ALiveOSCManagerActor* GetManager();

    /** Create a simple text row widget for the scroll box lists */
    UTextBlock* MakeTextRow(const FString& Text, FLinearColor Color = FLinearColor::White);
};
