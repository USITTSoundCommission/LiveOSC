// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"
#include "Framework/Docking/TabManager.h"
#include "Delegates/Delegate.h"

DECLARE_MULTICAST_DELEGATE(FOnLiveOSCBindingsChanged);

class FLiveOSCEditorModule : public IModuleInterface
{
public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;

    static FLiveOSCEditorModule& Get()
    {
        return FModuleManager::LoadModuleChecked<FLiveOSCEditorModule>("LiveOSCEditor");
    }

    static bool IsAvailable()
    {
        return FModuleManager::Get().IsModuleLoaded("LiveOSCEditor");
    }

    /** Called when the LiveOSC panel tab is opened. Used by property row extension to show expose icon. */
    void OnPanelOpened();

    /** Called when the LiveOSC panel tab is closed. */
    void OnPanelClosed();

    /** Returns true if the LiveOSC panel tab is currently open. */
    bool IsPanelOpen() const { return bPanelOpen; }

    /** Broadcast when bindings are added/removed (e.g. from context menu). Panel subscribes to refresh. */
    FOnLiveOSCBindingsChanged& OnBindingsChanged() { return BindingsChangedDelegate; }

    /** Enable or disable the Property Exposure toggle icons in the Details Panel. */
    void ToggleExposureUI(bool bEnable);

    /** Returns true if Property Exposure UI (toggle icons) is enabled. */
    bool IsExposureUIEnabled() const { return bIsUIExtensionEnabled; }

    /** Returns true when the property exposure icon/context menu should be visible (panel open and UI enabled). */
    bool CanShowPropertyExposureIcon() const;

    static const FName LiveOSCTabName;

private:
    void RegisterNomadTab();
    TSharedRef<SDockTab> OnSpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs);
    void RegisterPropertyRowExtension();
    void UnregisterPropertyRowExtension();
    void HandlePropertyExposureRowExtension(const struct FOnGenerateGlobalRowExtensionArgs& InArgs, TArray<struct FPropertyRowExtensionButton>& OutExtensions);
    void RegisterPropertyRowContextMenu();
    void UnregisterPropertyRowContextMenu();
    void FillLiveOSCRowContextSection(class UToolMenu* InToolMenu) const;

    FDelegateHandle PostEngineInitHandle;
    bool bPanelOpen = false;
    bool bIsUIExtensionEnabled = true;
    FOnLiveOSCBindingsChanged BindingsChangedDelegate;
};
