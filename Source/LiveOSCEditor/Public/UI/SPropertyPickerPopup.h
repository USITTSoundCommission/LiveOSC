// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "UI/LiveOSCPropertyPickerTypes.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Input/SComboButton.h"
#include "Input/Reply.h"

/** List item: either a section header (actor name) or a property candidate. */
struct LIVEOSCEDITOR_API FLiveOSCPropertyPickerListItem
{
    bool bIsHeader = false;
    FString HeaderText;
    TSharedPtr<FLiveOSCPropertyCandidate> Candidate;
};

/** Popup widget for browsing and selecting exposed (Actor, Property) candidates to add as bindings. */
class LIVEOSCEDITOR_API SPropertyPickerPopup : public SCompoundWidget
{
public:
    DECLARE_DELEGATE_TwoParams(FOnPropertiesAdded, const TArray<TSharedPtr<FLiveOSCPropertyCandidate>>&, bool /* bIncoming */);

    SLATE_BEGIN_ARGS(SPropertyPickerPopup) {}
        SLATE_ARGUMENT(TArray<TSharedPtr<FLiveOSCPropertyCandidate>>, Candidates)
        SLATE_ARGUMENT(TArray<FString>, ActorLabelsAll)
        SLATE_ARGUMENT(TArray<FString>, ActorLabelsSelected)
        SLATE_ARGUMENT(bool, bForIncoming)
        SLATE_EVENT(FOnPropertiesAdded, OnPropertiesAdded)
        SLATE_EVENT(FSimpleDelegate, OnRequestClose)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

private:
    void OnFilterTextChanged(const FText& InText);
    void OnCategoryFilterChanged(const FString& Category);
    void OnShowMoreCategories();
    void RefreshCategoryChips();
    void OnSourceToggleChanged(bool bSelectedOnly);
    void OnActorSelectionChanged(const FString& ActorLabel);
    FReply OnAddSelectedClicked();
    FReply OnAddAllClicked();
    void RebuildFilteredList();
    TArray<FString> GetCurrentActorLabels() const;
    TArray<FString> GetUniqueCategories() const;
    TSharedRef<SWidget> CreateCategoryFilterChips();
    TSharedRef<SWidget> CreateActorComboMenu();
    TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<FLiveOSCPropertyPickerListItem> Item, const TSharedRef<STableViewBase>& OwnerTable);
    TSharedRef<ITableRow> OnGenerateActorRow(TSharedPtr<FString> Item, const TSharedRef<STableViewBase>& OwnerTable);
    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> GetSelectableCandidatesFromList() const;

    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> AllCandidates;
    TArray<TSharedPtr<FLiveOSCPropertyPickerListItem>> FilteredItems;
    TArray<FString> ActorLabelsAll;
    TArray<FString> ActorLabelsSelected;
    TArray<TSharedPtr<FString>> ActorLabelsForList;  /** Current source's labels for the actor combo */
    FString FilterText;
    FString SelectedCategory;  /** "All" = no category filter */
    FString SelectedActorLabel;  /** Selected actor for property filter */
    bool bUseSelectedActorsOnly = false;
    bool bForIncoming = true;
    FOnPropertiesAdded OnPropertiesAddedDelegate;
    FSimpleDelegate OnRequestCloseDelegate;

    TSharedPtr<SListView<TSharedPtr<FLiveOSCPropertyPickerListItem>>> ListView;
    TSharedPtr<SComboButton> ActorComboButton;
    TSharedPtr<SEditableTextBox> FilterTextBox;
    TSharedPtr<SBox> CategoryChipsContainer;
    bool bShowAllCategories = false;
    static constexpr int32 MaxVisibleCategoryChips = 12;
};
