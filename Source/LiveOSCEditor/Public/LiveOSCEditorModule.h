// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"
#include "Framework/Docking/TabManager.h"
#include "Delegates/Delegate.h"

/** Broadcast whenever bindings are added or removed so the editor panel can refresh. */
DECLARE_MULTICAST_DELEGATE(FOnLiveOSCBindingsChanged);

/**
 * FLiveOSCEditorModule
 *
 * Editor-only module for LiveOSC.  Responsibilities:
 *
 *  1. Registers the "LiveOSC" nomad tab that hosts SLiveOSCPanel.
 *  2. Registers a Details panel row extension that shows an eye-toggle icon
 *     next to float properties, allowing one-click exposure to LiveOSC.
 *  3. Registers a Details panel right-click context menu section
 *     ("Expose to LiveOSC" / "Unexpose from LiveOSC") that adds/removes
 *     bindings on the active ALiveOSCManagerActor.
 *  4. Hosts FLiveOSCEditorTransmitTickable, which drives outgoing transmit
 *     in the editor without PIE (registered in LiveOSCEditorModule.cpp).
 */
class FLiveOSCEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/** Returns the module singleton. Loads the module if not yet loaded. */
	static FLiveOSCEditorModule& Get()
	{
		return FModuleManager::LoadModuleChecked<FLiveOSCEditorModule>("LiveOSCEditor");
	}

	/** Returns true if the LiveOSCEditor module is currently loaded. */
	static bool IsAvailable()
	{
		return FModuleManager::Get().IsModuleLoaded("LiveOSCEditor");
	}

	/** Called when the LiveOSC panel tab is opened. Used by property row extension to show the expose icon. */
	void OnPanelOpened();

	/** Called when the LiveOSC panel tab is closed. */
	void OnPanelClosed();

	/** Returns true if the LiveOSC panel tab is currently open. */
	bool IsPanelOpen() const { return bPanelOpen; }

	/** Broadcast when bindings are added/removed (e.g. from context menu). Panel subscribes to refresh. */
	FOnLiveOSCBindingsChanged& OnBindingsChanged() { return BindingsChangedDelegate; }

	/** Enable or disable the property exposure toggle icons in the Details panel. */
	void ToggleExposureUI(bool bEnable);

	/** Returns true if property exposure UI (toggle icons) is currently enabled. */
	bool IsExposureUIEnabled() const { return bIsUIExtensionEnabled; }

	/** Returns true when the property exposure icon and context menu should be visible (panel open and UI enabled). */
	bool CanShowPropertyExposureIcon() const;

	/** Name of the registered nomad tab. */
	static const FName LiveOSCTabName;

private:
	/** Register the LiveOSC nomad tab with the global tab manager. */
	void RegisterNomadTab();
	/** Spawn callback for the LiveOSC tab. Creates and returns an SLiveOSCPanel. */
	TSharedRef<SDockTab> OnSpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs);
	/** Register the per-row extension button (eye icon) in the Details panel. */
	void RegisterPropertyRowExtension();
	/** Unregister the per-row extension button. */
	void UnregisterPropertyRowExtension();
	/** Generate the eye-toggle extension button for a Details panel row. */
	void HandlePropertyExposureRowExtension(const struct FOnGenerateGlobalRowExtensionArgs& InArgs, TArray<struct FPropertyRowExtensionButton>& OutExtensions);
	/** Register the right-click context menu section in the Details panel. */
	void RegisterPropertyRowContextMenu();
	/** Unregister the right-click context menu section. */
	void UnregisterPropertyRowContextMenu();
	/** Populate the "LiveOSC" section of the Details panel context menu. */
	void FillLiveOSCRowContextSection(class UToolMenu* InToolMenu) const;

	/** Handle for the FCoreDelegates::OnPostEngineInit binding used to defer tab registration. */
	FDelegateHandle PostEngineInitHandle;
	/** Whether the LiveOSC tab is currently open. */
	bool bPanelOpen = false;
	/** Whether the property exposure icon/context menu is currently enabled. */
	bool bIsUIExtensionEnabled = true;
	/** The delegate broadcast when bindings change. */
	FOnLiveOSCBindingsChanged BindingsChangedDelegate;
};
