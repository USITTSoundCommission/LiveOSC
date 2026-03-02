// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCBlueprintLibrary.h"
#include "LiveOSCManagerActor.h"

ALiveOSCManagerActor* ULiveOSCBlueprintLibrary::GetLiveOSCManager(UObject* WorldContextObject)
{
	return ALiveOSCManagerActor::GetOrSpawnManager(WorldContextObject);
}
