// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "LiveOSCTypes.h"
#include "Engine/EngineTypes.h"
#include "Materials/MaterialParameterCollection.h"

class AActor;

/**
 * A discovered (Actor, Property) pair for the property picker list.
 * Used when browsing exposed properties to add as bindings.
 */
struct LIVEOSCEDITOR_API FLiveOSCPropertyCandidate
{
    TWeakObjectPtr<AActor> TargetActor;
    ELiveOSCTargetProperty TargetProperty = ELiveOSCTargetProperty::LightIntensity;
    FString Label;
    /** Actor's display name for filtering by actor */
    FString ActorLabel;
    /** Category from UPROPERTY metadata (e.g. "Transform|Location"); used for filtering. Fallback from struct type when empty. */
    FString PropertyCategory;
    TSoftObjectPtr<UMaterialParameterCollection> MPCAsset;
    FName MPCParameterName;
    /** For GenericProperty: full property path (e.g. "LightComponent0.Intensity") */
    FString PropertyPath;

    /** Convert to a receive binding */
    FLiveOSCReceiveBinding ToReceiveBinding() const;

    /** Convert to a transmit binding */
    FLiveOSCTransmitBinding ToTransmitBinding() const;
};
