// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LiveOSCTypes.h"
#include "LiveOSCTransmitter.generated.h"

class ULiveOSCClientComponent;

/**
 * ULiveOSCTransmitter
 *
 * Reads actor properties for each enabled FLiveOSCTransmitBinding and sends
 * them as OSC messages via ULiveOSCClientComponent.
 *
 * Transmission is driven either by TickComponent (during PIE/game) or by
 * FLiveOSCEditorTransmitTickable (in the editor without PIE) — never both at
 * the same time.  Each binding has an independent interval timer; sending
 * only occurs when TransmitIntervalSeconds has elapsed.  In change-only mode,
 * the value is additionally compared to LastTransmittedValue.
 *
 * Bindings sharing the same non-empty BundleGroup are batched into one OSC
 * bundle or multi-arg message per tick.
 *
 * Owned by ALiveOSCManagerActor.
 */
UCLASS(ClassGroup = "LiveOSC",
	meta = (BlueprintSpawnableComponent, DisplayName = "LiveOSC Transmitter Component"))
class LIVEOSC_API ULiveOSCTransmitter : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveOSCTransmitter();

	/**
	 * UActorComponent tick — active during PIE/game only.
	 * Delegates to ProcessFrame(DeltaTime).
	 */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Evaluate and transmit all enabled bindings for the given time step.
	 * Called by TickComponent in PIE and by FLiveOSCEditorTransmitTickable in
	 * the editor.
	 */
	void ProcessFrame(float DeltaTime);

	/** Set the client component used to send OSC packets. Must be called before ProcessFrame. */
	void SetClientComponent(ULiveOSCClientComponent* InClient);

	/**
	 * Rebuild per-binding address caches (resolved OSC address strings).
	 * Call after adding, removing, or modifying bindings.
	 */
	void RebuildAddressCache(TArray<FLiveOSCTransmitBinding>& Bindings);

	/**
	 * Populate OutAddressToValues with the current mapped value for each
	 * enabled binding, and optionally OutRawValues with the pre-map values.
	 * Used by the editor panel's OSC Address Index.
	 */
	void GetPreviewData(const TArray<FLiveOSCTransmitBinding>& Bindings,
		const TMap<FName, FLiveOSCTransmitBundleConfig>& BundleConfigs,
		TArray<TPair<FString, TArray<float>>>& OutAddressToValues,
		TArray<TPair<FString, TArray<float>>>* OutRawValues = nullptr) const;

	/** Cache of resolved MPC assets keyed by binding index, to avoid repeated soft-pointer resolves. */
	TMap<int32, TWeakObjectPtr<UMaterialParameterCollection>> ResolvedMPCs;
	/** Last transmitted values per bundle group, used for bundle change-detection. */
	TMap<FName, TArray<float>> LastBundleValues;

private:
	/** The client component used to send OSC packets. */
	UPROPERTY()
	TObjectPtr<ULiveOSCClientComponent> ClientComponent;

	/** Throttle timer for the "client not connected" log warning. */
	float NotConnectedLogTimer = 0.f;
	/** Set of binding indices for which a missing-actor warning has already been logged. */
	mutable TSet<int32> WarnedMissingActors;

	/**
	 * Read the current float value for Binding at BindingIndex.
	 * Returns NaN if the target actor cannot be resolved, allowing the caller
	 * to skip transmission for that binding.
	 */
	float ReadPropertyValue(const FLiveOSCTransmitBinding& Binding, int32 BindingIndex) const;
	/** Read a ULightComponent property from Actor. */
	float ReadLight(AActor* Actor, ELiveOSCTargetProperty Prop) const;
	/** Read a transform component (location/rotation/scale) from Actor. */
	float ReadTransform(AActor* Actor, ELiveOSCTargetProperty Prop) const;
	/** Read UAudioComponent volume or pitch from Actor. */
	float ReadAudio(AActor* Actor, ELiveOSCTargetProperty Prop) const;
	/** Read an MPC scalar or vector channel for the given binding. */
	float ReadMPC(const FLiveOSCTransmitBinding& Binding, int32 Index) const;
	/** Read an APostProcessVolume setting from Actor. */
	float ReadPostProcess(AActor* Actor, ELiveOSCTargetProperty Prop) const;
};
