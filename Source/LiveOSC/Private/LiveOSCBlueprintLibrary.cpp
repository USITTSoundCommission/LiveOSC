// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#include "LiveOSCBlueprintLibrary.h"
#include "LiveOSCManagerActor.h"

ALiveOSCManagerActor* ULiveOSCBlueprintLibrary::GetLiveOSCManager(UObject* WorldContextObject)
{
	return ALiveOSCManagerActor::GetOrSpawnManager(WorldContextObject);
}
