// Copyright (c) 2025 USITT Sound Commission. Licensed under the MIT License.

#include "LiveOSCBlueprintLibrary.h"
#include "LiveOSCManagerActor.h"

ALiveOSCManagerActor* ULiveOSCBlueprintLibrary::GetLiveOSCManager(UObject* WorldContextObject)
{
	return ALiveOSCManagerActor::GetOrSpawnManager(WorldContextObject);
}
