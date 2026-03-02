// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "LiveOSCTypes.h"
#include "Engine/EngineTypes.h"
#include "Materials/MaterialParameterCollection.h"

class AActor;

/**
 * FLiveOSCPropertyCandidate
 *
 * Represents a single (Actor, Property) pair discovered during property
 * scanning.  Populated by SLiveOSCPanel::DiscoverExposedProperties() and
 * displayed in SPropertyPickerPopup for the user to select and add as
 * Receive or Transmit bindings.
 */
struct LIVEOSCEDITOR_API FLiveOSCPropertyCandidate
{
	/** The actor that owns this property. */
	TWeakObjectPtr<AActor> TargetActor;
	/** Which typed property this candidate represents. */
	ELiveOSCTargetProperty TargetProperty = ELiveOSCTargetProperty::LightIntensity;
	/** Human-readable display label shown in the picker list. */
	FString Label;
	/** Actor's display label, used for actor-based filtering in the picker. */
	FString ActorLabel;
	/** Category string from UPROPERTY metadata (e.g. "Transform|Location"); used for chip filters. Falls back to struct type when empty. */
	FString PropertyCategory;
	/** MPC asset reference. Populated only when TargetProperty is an MPC type. */
	TSoftObjectPtr<UMaterialParameterCollection> MPCAsset;
	/** MPC parameter name. Populated only when TargetProperty is an MPC type. */
	FName MPCParameterName;
	/** For GenericProperty: full dot-separated property path (e.g. "LightComponent0.Intensity"). */
	FString PropertyPath;

	/** Convert this candidate to a receive binding ready to add to ReceiveBindings. */
	FLiveOSCReceiveBinding ToReceiveBinding() const;

	/** Convert this candidate to a transmit binding ready to add to TransmitBindings. */
	FLiveOSCTransmitBinding ToTransmitBinding() const;
};
