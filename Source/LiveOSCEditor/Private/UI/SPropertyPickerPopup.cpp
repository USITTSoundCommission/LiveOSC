// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "UI/SPropertyPickerPopup.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/AppStyle.h"

#define LOCTEXT_NAMESPACE "LiveOSCPropertyPicker"

void SPropertyPickerPopup::Construct(const FArguments& InArgs)
{
    AllCandidates = InArgs._Candidates;
    ActorLabelsAll = InArgs._ActorLabelsAll;
    ActorLabelsSelected = InArgs._ActorLabelsSelected;
    bForIncoming = InArgs._bForIncoming;
    OnPropertiesAddedDelegate = InArgs._OnPropertiesAdded;
    OnRequestCloseDelegate = InArgs._OnRequestClose;
    FilterText.Empty();
    SelectedCategory = TEXT("All");
    SelectedActorLabel.Empty();
    bUseSelectedActorsOnly = false;

    // Build actor list for current source
    TArray<FString> CurrentLabels = GetCurrentActorLabels();
    ActorLabelsForList.Empty();
    for (const FString& L : CurrentLabels)
    {
        ActorLabelsForList.Add(MakeShared<FString>(L));
    }
    // Pre-select if exactly one actor (either source)
    if (CurrentLabels.Num() == 1)
    {
        SelectedActorLabel = CurrentLabels[0];
    }
    else if (CurrentLabels.Num() > 0 && bUseSelectedActorsOnly)
    {
        SelectedActorLabel = CurrentLabels[0];
    }
    RebuildFilteredList();

    ChildSlot
    [
        SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
        .Padding(8.f)
        [
            SNew(SVerticalBox)

            // Step 1: Choose source
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 0.f, 0.f, 2.f)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("ChooseSource", "1. Choose source"))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 0.f, 0.f, 4.f)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .AutoWidth()
                .Padding(0.f, 0.f, 4.f, 0.f)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("SourceAll", "All actors in level"))
                    .ToolTipText(LOCTEXT("SourceAllTooltip", "Show all actors in the level"))
                    .OnClicked_Lambda([this]()
                    {
                        OnSourceToggleChanged(false);
                        return FReply::Handled();
                    })
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                [
                    SNew(SButton)
                    .Text(LOCTEXT("SourceSelected", "Only selected actors"))
                    .ToolTipText(LOCTEXT("SourceSelectedTooltip", "Show only actors selected in the viewport"))
                    .OnClicked_Lambda([this]()
                    {
                        OnSourceToggleChanged(true);
                        return FReply::Handled();
                    })
                ]
            ]

            // Step 2: Pick an actor
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 4.f, 0.f, 2.f)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("PickActor", "2. Pick an actor"))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 0.f, 0.f, 4.f)
            [
                SAssignNew(ActorComboButton, SComboButton)
                .OnGetMenuContent(this, &SPropertyPickerPopup::CreateActorComboMenu)
                .ButtonContent()
                [
                    SNew(STextBlock)
                    .Text_Lambda([this]()
                    {
                        if (SelectedActorLabel.IsEmpty())
                            return LOCTEXT("WhichActor", "Which actor?");
                        return FText::FromString(SelectedActorLabel);
                    })
                ]
            ]

            // Step 3: Pick a property
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 4.f, 0.f, 2.f)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("PickProperty", "3. Pick a property"))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 9))
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 0.f, 0.f, 2.f)
            [
                SNew(STextBlock)
                .Text(LOCTEXT("PickerHelper", "Select an actor, then choose the property to bind."))
                .Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
                .ColorAndOpacity(FSlateColor(FLinearColor(0.6f, 0.6f, 0.6f, 1.f)))
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.f, 0.f, 0.f, 4.f)
            [
                SAssignNew(FilterTextBox, SEditableTextBox)
                .HintText(LOCTEXT("FilterHint", "Filter by property name..."))
                .OnTextChanged(this, &SPropertyPickerPopup::OnFilterTextChanged)
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .MaxHeight(80.f)
            .Padding(0.f, 0.f, 0.f, 4.f)
            [
                SAssignNew(CategoryChipsContainer, SBox)
                [
                    CreateCategoryFilterChips()
                ]
            ]

            + SVerticalBox::Slot()
            .FillHeight(1.f)
            .MinHeight(120.f)
            .MaxHeight(220.f)
            .Padding(0.f, 0.f, 0.f, 6.f)
            [
                SAssignNew(ListView, SListView<TSharedPtr<FLiveOSCPropertyPickerListItem>>)
                .ListItemsSource(&FilteredItems)
                .OnGenerateRow(this, &SPropertyPickerPopup::OnGenerateRow)
                .SelectionMode(ESelectionMode::Multi)
            ]

            + SVerticalBox::Slot()
            .AutoHeight()
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .AutoWidth()
                .Padding(0.f, 0.f, 4.f, 0.f)
                [
                    SNew(SButton)
                    .Text(LOCTEXT("AddSelected", "Add Selected"))
                    .ToolTipText(LOCTEXT("AddSelectedTooltip", "Add the selected properties as bindings."))
                    .OnClicked(this, &SPropertyPickerPopup::OnAddSelectedClicked)
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                [
                    SNew(SButton)
                    .Text(LOCTEXT("AddAll", "Add All"))
                    .ToolTipText(LOCTEXT("AddAllTooltip", "Add all visible properties as bindings."))
                    .OnClicked(this, &SPropertyPickerPopup::OnAddAllClicked)
                ]
            ]
        ]
    ];
}

void SPropertyPickerPopup::OnFilterTextChanged(const FText& InText)
{
    FilterText = InText.ToString();
    RebuildFilteredList();
    if (ListView.IsValid())
    {
        ListView->RequestListRefresh();
    }
}

void SPropertyPickerPopup::OnCategoryFilterChanged(const FString& Category)
{
    SelectedCategory = Category;
    RebuildFilteredList();
    if (ListView.IsValid())
    {
        ListView->RequestListRefresh();
    }
}

void SPropertyPickerPopup::OnSourceToggleChanged(bool bSelectedOnly)
{
    bUseSelectedActorsOnly = bSelectedOnly;
    TArray<FString> CurrentLabels = GetCurrentActorLabels();
    ActorLabelsForList.Empty();
    for (const FString& L : CurrentLabels)
    {
        ActorLabelsForList.Add(MakeShared<FString>(L));
    }
    SelectedActorLabel.Empty();
    if (CurrentLabels.Num() == 1)
    {
        SelectedActorLabel = CurrentLabels[0];
    }
    else if (CurrentLabels.Num() > 0 && bSelectedOnly)
    {
        SelectedActorLabel = CurrentLabels[0];
    }
    if (ActorComboButton.IsValid())
    {
        ActorComboButton->SetIsOpen(false);
    }
    RebuildFilteredList();
    if (ListView.IsValid())
    {
        ListView->RequestListRefresh();
    }
}

void SPropertyPickerPopup::OnActorSelectionChanged(const FString& ActorLabel)
{
    SelectedActorLabel = ActorLabel;
    if (ActorComboButton.IsValid())
    {
        ActorComboButton->SetIsOpen(false);
    }
    RefreshCategoryChips();
    RebuildFilteredList();
    if (ListView.IsValid())
    {
        ListView->RequestListRefresh();
    }
}

TArray<FString> SPropertyPickerPopup::GetCurrentActorLabels() const
{
    return bUseSelectedActorsOnly ? ActorLabelsSelected : ActorLabelsAll;
}

TSharedRef<SWidget> SPropertyPickerPopup::CreateActorComboMenu()
{
    TWeakPtr<SPropertyPickerPopup> SelfWeak = SharedThis(this);
    TSharedRef<SListView<TSharedPtr<FString>>> ActorList = SNew(SListView<TSharedPtr<FString>>)
        .ListItemsSource(&ActorLabelsForList)
        .OnGenerateRow(this, &SPropertyPickerPopup::OnGenerateActorRow)
        .SelectionMode(ESelectionMode::Single)
        .OnSelectionChanged_Lambda([SelfWeak](TSharedPtr<FString> Item, ESelectInfo::Type)
        {
            TSharedPtr<SPropertyPickerPopup> P = SelfWeak.Pin();
            if (P.IsValid() && Item.IsValid())
            {
                P->OnActorSelectionChanged(*Item);
            }
        });

    return SNew(SBox)
        .WidthOverride(320.f)
        .HeightOverride(200.f)
        [
            SNew(SScrollBox)
            + SScrollBox::Slot()
            [
                ActorList
            ]
        ];
}

static bool PropertyCategoryMatches(const FString& PropertyCategory, const FString& SelectedCategory)
{
    if (SelectedCategory == TEXT("All")) return true;
    if (PropertyCategory == SelectedCategory) return true;
    TArray<FString> Parts;
    PropertyCategory.ParseIntoArray(Parts, TEXT("|"));
    for (const FString& Part : Parts)
    {
        if (Part.TrimStartAndEnd() == SelectedCategory) return true;
    }
    return false;
}

TArray<FString> SPropertyPickerPopup::GetUniqueCategories() const
{
    TSet<FString> Unique;
    for (const TSharedPtr<FLiveOSCPropertyCandidate>& C : AllCandidates)
    {
        if (!C.IsValid() || C->PropertyCategory.IsEmpty()) continue;
        if (!SelectedActorLabel.IsEmpty() && C->ActorLabel != SelectedActorLabel) continue;
        // Use top-level category only (e.g. "Transform" not "Transform|Location")
        FString TopLevel = C->PropertyCategory;
        int32 PipeIdx;
        if (TopLevel.FindChar('|', PipeIdx))
            TopLevel = TopLevel.Left(PipeIdx).TrimStartAndEnd();
        else
            TopLevel = TopLevel.TrimStartAndEnd();
        if (!TopLevel.IsEmpty()) Unique.Add(TopLevel);
    }
    TArray<FString> Result;
    for (const FString& S : Unique) Result.Add(S);
    Result.Sort();
    return Result;
}

void SPropertyPickerPopup::OnShowMoreCategories()
{
    bShowAllCategories = true;
    RefreshCategoryChips();
}

void SPropertyPickerPopup::RefreshCategoryChips()
{
    if (CategoryChipsContainer.IsValid())
        CategoryChipsContainer->SetContent(CreateCategoryFilterChips());
}

TSharedRef<SWidget> SPropertyPickerPopup::CreateCategoryFilterChips()
{
    TWeakPtr<SPropertyPickerPopup> SelfWeak = SharedThis(this);
    TSharedRef<SWrapBox> WrapBox = SNew(SWrapBox).UseAllottedSize(true);

    auto AddChip = [&WrapBox, SelfWeak](const FString& Category)
    {
        FString CatCopy = Category;
        WrapBox->AddSlot()
            .Padding(0.f, 0.f, 4.f, 4.f)
            [
                SNew(SButton)
                .Text(FText::FromString(Category))
                .OnClicked_Lambda([SelfWeak, CatCopy]()
                {
                    if (TSharedPtr<SPropertyPickerPopup> P = SelfWeak.Pin())
                        P->OnCategoryFilterChanged(CatCopy);
                    return FReply::Handled();
                })
                .ContentPadding(FMargin(6.f, 2.f))
            ];
    };

    AddChip(TEXT("All"));
    TArray<FString> Categories = GetUniqueCategories();
    const int32 ShowCount = bShowAllCategories ? Categories.Num() : FMath::Min(Categories.Num(), MaxVisibleCategoryChips);
    for (int32 i = 0; i < ShowCount; ++i)
        AddChip(Categories[i]);
    if (!bShowAllCategories && Categories.Num() > MaxVisibleCategoryChips)
    {
        WrapBox->AddSlot()
            .Padding(0.f, 0.f, 4.f, 4.f)
            [
                SNew(SButton)
                .Text(LOCTEXT("MoreCategories", "More..."))
                .ToolTipText(LOCTEXT("MoreCategoriesTooltip", "Show all category filters"))
                .OnClicked_Lambda([SelfWeak]()
                {
                    if (TSharedPtr<SPropertyPickerPopup> P = SelfWeak.Pin())
                        P->OnShowMoreCategories();
                    return FReply::Handled();
                })
                .ContentPadding(FMargin(6.f, 2.f))
            ];
    }

    return SNew(SScrollBox)
        .Orientation(Orient_Vertical)
        + SScrollBox::Slot()[WrapBox];
}

TArray<TSharedPtr<FLiveOSCPropertyCandidate>> SPropertyPickerPopup::GetSelectableCandidatesFromList() const
{
    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> Result;
    for (const TSharedPtr<FLiveOSCPropertyPickerListItem>& Item : FilteredItems)
    {
        if (Item.IsValid() && !Item->bIsHeader && Item->Candidate.IsValid())
        {
            Result.Add(Item->Candidate);
        }
    }
    return Result;
}

FReply SPropertyPickerPopup::OnAddSelectedClicked()
{
    if (!ListView.IsValid()) return FReply::Handled();

    TArray<TSharedPtr<FLiveOSCPropertyPickerListItem>> Selected;
    ListView->GetSelectedItems(Selected);
    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> Candidates;
    for (const TSharedPtr<FLiveOSCPropertyPickerListItem>& Item : Selected)
    {
        if (Item.IsValid() && !Item->bIsHeader && Item->Candidate.IsValid())
        {
            Candidates.Add(Item->Candidate);
        }
    }
    if (Candidates.Num() > 0 && OnPropertiesAddedDelegate.IsBound())
    {
        OnPropertiesAddedDelegate.Execute(Candidates, bForIncoming);
        OnRequestCloseDelegate.ExecuteIfBound();
    }
    return FReply::Handled();
}

FReply SPropertyPickerPopup::OnAddAllClicked()
{
    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> Candidates = GetSelectableCandidatesFromList();
    if (Candidates.Num() > 0 && OnPropertiesAddedDelegate.IsBound())
    {
        OnPropertiesAddedDelegate.Execute(Candidates, bForIncoming);
        OnRequestCloseDelegate.ExecuteIfBound();
    }
    return FReply::Handled();
}

void SPropertyPickerPopup::RebuildFilteredList()
{
    TArray<TSharedPtr<FLiveOSCPropertyCandidate>> Sorted;
    const FString LowerFilter = FilterText.ToLower();
    const bool bFilterByCategory = (SelectedCategory != TEXT("All"));

    for (const TSharedPtr<FLiveOSCPropertyCandidate>& C : AllCandidates)
    {
        if (!C.IsValid()) continue;
        // Actor-first: filter by selected actor
        if (!SelectedActorLabel.IsEmpty() && C->ActorLabel != SelectedActorLabel) continue;
        if (bFilterByCategory && !PropertyCategoryMatches(C->PropertyCategory, SelectedCategory)) continue;
        if (!LowerFilter.IsEmpty())
        {
            const bool bMatchActor = C->ActorLabel.ToLower().Contains(LowerFilter);
            const bool bMatchProperty = C->PropertyPath.ToLower().Contains(LowerFilter);
            const bool bMatchLabel = C->Label.ToLower().Contains(LowerFilter);
            if (!bMatchActor && !bMatchProperty && !bMatchLabel) continue;
        }
        Sorted.Add(C);
    }

    if (!LowerFilter.IsEmpty() && Sorted.Num() > 0)
    {
        Sorted.Sort([&LowerFilter](const TSharedPtr<FLiveOSCPropertyCandidate>& A, const TSharedPtr<FLiveOSCPropertyCandidate>& B) -> bool
        {
            auto Score = [&LowerFilter](const TSharedPtr<FLiveOSCPropertyCandidate>& C) -> int32
            {
                if (!C.IsValid()) return 0;
                const FString LowerActor = C->ActorLabel.ToLower();
                const FString LowerProp = C->PropertyPath.ToLower();
                const FString LowerLabel = C->Label.ToLower();
                int32 S = 0;
                if (LowerActor == LowerFilter) S += 1000;
                else if (LowerActor.StartsWith(LowerFilter)) S += 500;
                else if (LowerActor.Contains(LowerFilter)) S += 200;
                if (LowerProp == LowerFilter) S += 400;
                else if (LowerProp.StartsWith(LowerFilter)) S += 300;
                else if (LowerProp.Contains(LowerFilter)) S += 100;
                if (LowerLabel.StartsWith(LowerFilter)) S += 150;
                return S;
            };
            return Score(A) > Score(B);
        });
    }

    FilteredItems.Empty();
    const bool bSingleActor = !SelectedActorLabel.IsEmpty();
    FString LastActor;
    for (const TSharedPtr<FLiveOSCPropertyCandidate>& C : Sorted)
    {
        if (!C.IsValid()) continue;
        if (!bSingleActor && C->ActorLabel != LastActor)
        {
            LastActor = C->ActorLabel;
            auto Header = MakeShared<FLiveOSCPropertyPickerListItem>();
            Header->bIsHeader = true;
            Header->HeaderText = LastActor;
            FilteredItems.Add(Header);
        }
        auto PropItem = MakeShared<FLiveOSCPropertyPickerListItem>();
        PropItem->bIsHeader = false;
        PropItem->Candidate = C;
        FilteredItems.Add(PropItem);
    }
}

TSharedRef<ITableRow> SPropertyPickerPopup::OnGenerateActorRow(TSharedPtr<FString> Item, const TSharedRef<STableViewBase>& OwnerTable)
{
    if (!Item.IsValid()) return SNew(STableRow<TSharedPtr<FString>>, OwnerTable);
    return SNew(STableRow<TSharedPtr<FString>>, OwnerTable)
    [
        SNew(STextBlock)
        .Text(FText::FromString(*Item))
    ];
}

TSharedRef<ITableRow> SPropertyPickerPopup::OnGenerateRow(TSharedPtr<FLiveOSCPropertyPickerListItem> Item, const TSharedRef<STableViewBase>& OwnerTable)
{
    if (!Item.IsValid()) return SNew(STableRow<TSharedPtr<FLiveOSCPropertyPickerListItem>>, OwnerTable);

    if (Item->bIsHeader)
    {
        return SNew(STableRow<TSharedPtr<FLiveOSCPropertyPickerListItem>>, OwnerTable)
        [
            SNew(SBox)
            .Padding(FMargin(0.f, 4.f))
            [
                SNew(STextBlock)
                .Text(FText::FromString(Item->HeaderText))
                .Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
            ]
        ];
    }

    const TSharedPtr<FLiveOSCPropertyCandidate>& C = Item->Candidate;
    if (!C.IsValid()) return SNew(STableRow<TSharedPtr<FLiveOSCPropertyPickerListItem>>, OwnerTable);

    return SNew(STableRow<TSharedPtr<FLiveOSCPropertyPickerListItem>>, OwnerTable)
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot()
        .AutoWidth()
        .VAlign(VAlign_Center)
        .Padding(12.f, 0.f, 6.f, 0.f)
        [
            SNew(STextBlock)
            .Text(FText::FromString(C->PropertyPath))
            .Font(FCoreStyle::GetDefaultFontStyle("Regular", 9))
        ]
    ];
}

#undef LOCTEXT_NAMESPACE
