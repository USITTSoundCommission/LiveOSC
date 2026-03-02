// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "UI/LiveOSCPropertyPickerTypes.h"
#include "LiveOSCActorUtils.h"
#include "GameFramework/Actor.h"

FLiveOSCReceiveBinding FLiveOSCPropertyCandidate::ToReceiveBinding() const
{
    FLiveOSCReceiveBinding B;
    B.Label = Label;
    if (AActor* Actor = TargetActor.Get())
    {
        B.TargetActor = Actor;
        B.CachedActorLabel = LiveOSC_GetActorLabel(Actor);
    }
    else
    {
        B.CachedActorLabel = ActorLabel;
    }
    B.TargetProperty = TargetProperty;
    B.MPCAsset = MPCAsset;
    B.MPCParameterName = MPCParameterName;
    B.PropertyPath = PropertyPath;
    B.bEnabled = true;
    return B;
}

FLiveOSCTransmitBinding FLiveOSCPropertyCandidate::ToTransmitBinding() const
{
    FLiveOSCTransmitBinding B;
    B.Label = Label;
    if (AActor* Actor = TargetActor.Get())
    {
        B.TargetActor = Actor;
        B.CachedActorLabel = LiveOSC_GetActorLabel(Actor);
    }
    else
    {
        B.CachedActorLabel = ActorLabel;
    }
    B.TargetProperty = TargetProperty;
    B.MPCAsset = MPCAsset;
    B.MPCParameterName = MPCParameterName;
    B.PropertyPath = PropertyPath;
    B.bEnabled = true;
    B.TransmitIntervalSeconds = 0.1f;
    return B;
}
