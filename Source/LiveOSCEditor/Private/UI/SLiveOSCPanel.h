// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Input/Reply.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "UI/LiveOSCPropertyPickerTypes.h"

class AActor;
class ALiveOSCManagerActor;
class UPropertyExposeSubsystem;

/**
 * SLiveOSCPanel
 *
 * Slate-based editor panel for LiveOSC.
 *
 * Layout (top to bottom, single scroll column):
 *   ┌─ Header ─ connection status indicators ──────────────────┐
 *   ├─ Connection ─ listen + send config ──────────────────────┤
 *   ├─ Incoming bindings ─ expandable rows ────────────────────┤
 *   ├─ Outgoing bindings ─ expandable rows ────────────────────┤
 *   └─ Output Preview ──────────────────────────────────────────┘
 *
 * Each binding row is collapsed by default (checkbox + address + label + delete).
 * Clicking the row expands it to reveal actor/property info, custom address,
 * range map (RX) or transmit options + range map (TX).
 */
class LIVEOSCEDITOR_API SLiveOSCPanel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SLiveOSCPanel) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual ~SLiveOSCPanel();

    /** Refresh connection status, binding lists, and log */
    void Refresh();

private:
    // ── Section builders ──────────────────────────────────────────────────
    TSharedRef<SWidget> CreateHeader();
    TSharedRef<SWidget> CreateToolbar();
    FReply OnSaveClicked();
    TSharedRef<SWidget> CreateConnectionSection();
    TSharedRef<SWidget> CreateExposedPropertiesSection();
    TSharedRef<SWidget> CreateIncomingSection();
    TSharedRef<SWidget> CreateOutgoingSection();
    TSharedRef<SWidget> CreateLogSection();

    // ── Connection button handlers ────────────────────────────────────────
    FReply OnStartListeningClicked();
    FReply OnStopListeningClicked();
    FReply OnConnectClicked();
    FReply OnDisconnectClicked();

    // ── Binding management ────────────────────────────────────────────────
    FReply OnAddIncomingBindingClicked();
    FReply OnAddOutgoingBindingClicked();
    FReply OnAutoDiscoverClicked();

    /** Open the property picker window for incoming or outgoing bindings */
    void OpenPropertyPicker(bool bIncoming);
    void OnPropertiesAddedFromPicker(const TArray<TSharedPtr<FLiveOSCPropertyCandidate>>& Items, bool bIncoming);

    // ── List builders ─────────────────────────────────────────────────────
    void RebuildExposedList();
    void SeedExposedListFromBindings();
    void RebuildIncomingList();
    void RebuildOutgoingList();
    void RebuildPreviewList();
    void UpdateConnectionStatus();

    /** Build one collapsed+expandable row for a receive binding at index Idx */
    TSharedRef<SWidget> MakeIncomingRow(int32 Idx);
    /** Build one collapsed+expandable row for a transmit binding at index Idx */
    TSharedRef<SWidget> MakeOutgoingRow(int32 Idx);

    // ── Row expand state ──────────────────────────────────────────────────
    /** Which incoming binding indices are currently expanded */
    TSet<int32> ExpandedIncoming;
    /** Which outgoing binding indices are currently expanded */
    TSet<int32> ExpandedOutgoing;

    // ── Helpers ───────────────────────────────────────────────────────────
    ALiveOSCManagerActor* GetManager() const;
    TArray<AActor*> GetActorsForPicker(bool bSelectedOnly) const;
    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> DiscoverExposedProperties(const TArray<AActor*>* FilterActors = nullptr) const;

    TSharedRef<SWidget> MakeTextRow(const FString& Text, FLinearColor Color = FLinearColor(0.8f, 0.8f, 0.8f, 1.f));
    TSharedRef<SWidget> MakeSectionHeader(const FString& Label);
    /** Build the 4-spinbox range map row: ☑ map [InMin]–[InMax] → [OutMin]–[OutMax] [Clamp output] */
    TSharedRef<SWidget> MakeRangeMapRow(
        TFunction<bool()>           GetEnabled,
        TFunction<void(bool)>       SetEnabled,
        TFunction<float()>          GetInMin,
        TFunction<void(float)>      SetInMin,
        TFunction<float()>          GetInMax,
        TFunction<void(float)>      SetInMax,
        TFunction<float()>          GetOutMin,
        TFunction<void(float)>      SetOutMin,
        TFunction<float()>          GetOutMax,
        TFunction<void(float)>      SetOutMax,
        TFunction<bool()>           GetClampOutput,
        TFunction<void(bool)>       SetClampOutput);

    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

    // ── Cached state ──────────────────────────────────────────────────────
    mutable TWeakObjectPtr<ALiveOSCManagerActor> CachedManager;
    double TimeSinceLastRefresh = 0.0;
    FDelegateHandle BindingsChangedHandle;

    // ── Connection section widgets ────────────────────────────────────────
    TSharedPtr<SEditableTextBox>  ListenIPInput;
    TSharedPtr<SSpinBox<float>>   ListenPortInput;
    TSharedPtr<SEditableTextBox>  TargetIPInput;
    TSharedPtr<SSpinBox<float>>   TargetPortInput;

    // ── Header status text ────────────────────────────────────────────────
    TSharedPtr<STextBlock> ServerStatusText;
    TSharedPtr<STextBlock> ClientStatusText;

    // ── Binding list containers ───────────────────────────────────────────
    TSharedPtr<SScrollBox> ExposedList;
    TSharedPtr<SScrollBox> IncomingList;
    TSharedPtr<SScrollBox> OutgoingList;

    // ── Log section ───────────────────────────────────────────────────────
    TSharedPtr<SScrollBox> PreviewList;
};
