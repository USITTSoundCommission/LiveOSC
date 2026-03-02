// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LiveOSCTypes.h"
#include "LiveOSCDispatcher.generated.h"

/**
 * ULiveOSCDispatcher
 *
 * Routes incoming OSC messages to their matching FLiveOSCReceiveBinding and
 * applies the mapped value to the target actor's property.
 *
 * An internal address index (rebuilt via RebuildAddressIndex) maps each OSC
 * address string to the index of its binding in the ReceiveBindings array,
 * giving O(1) dispatch per message.
 *
 * Property application is dispatched to typed helpers:
 *  - ApplyLight        — ULightComponent intensity, color channels, temperature
 *  - ApplyTransform    — Actor world location, rotation, scale components
 *  - ApplyAudio        — UAudioComponent volume and pitch
 *  - ApplyMPC          — UMaterialParameterCollection scalar and vector channels
 *  - ApplyPostProcess  — APostProcessVolume bloom, exposure, vignette, motion blur
 *  - ApplyToActor      — GenericProperty via LiveOSCPropertyResolver
 *
 * Owned by ALiveOSCManagerActor.  Does not tick.
 */
UCLASS(ClassGroup = "LiveOSC",
	meta = (BlueprintSpawnableComponent, DisplayName = "LiveOSC Dispatcher Component"))
class LIVEOSC_API ULiveOSCDispatcher : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveOSCDispatcher();

	/**
	 * Rebuild the address → binding-index lookup table from the supplied
	 * bindings array.  Must be called whenever bindings are added, removed,
	 * or have their address changed.
	 */
	void RebuildAddressIndex(const TArray<FLiveOSCReceiveBinding>& Bindings);

	/**
	 * Look up Address in the index, apply RangeMap to RawValue, and write
	 * the result to the target actor property.  No-op if Address is not found
	 * or the matching binding is disabled.
	 */
	void Dispatch(const FString& Address, float RawValue, TArray<FLiveOSCReceiveBinding>& Bindings);

	/** Cache of resolved MPC assets keyed by binding index, to avoid repeated soft-pointer resolves. */
	TMap<int32, TWeakObjectPtr<UMaterialParameterCollection>> ResolvedMPCs;

private:
	/** Maps resolved OSC address strings to indices in the ReceiveBindings array. */
	TMap<FString, int32> AddressIndex;

	/** Dispatch a mapped value to the correct typed helper based on Binding.TargetProperty. */
	void ApplyToActor(const FLiveOSCReceiveBinding& Binding, float MappedValue);
	/** Write Value to the appropriate ULightComponent property on Actor. */
	void ApplyLight(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
	/** Write Value to the appropriate transform component (location/rotation/scale) on Actor. */
	void ApplyTransform(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
	/** Write Value to UAudioComponent volume or pitch on Actor. */
	void ApplyAudio(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
	/** Write Value to a scalar or vector channel of the binding's MPC asset. */
	void ApplyMPC(const FLiveOSCReceiveBinding& Binding, int32 BindingIndex, float Value);
	/** Write Value to the appropriate APostProcessVolume setting on Actor. */
	void ApplyPostProcess(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
};
