// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LiveOSCBlueprintLibrary.generated.h"

class ALiveOSCManagerActor;

/**
 * ULiveOSCBlueprintLibrary
 *
 * Static Blueprint helpers for accessing LiveOSC functionality without a
 * direct reference to ALiveOSCManagerActor.
 */
UCLASS()
class LIVEOSC_API ULiveOSCBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Find the first ALiveOSCManagerActor in the caller's world.
	 * Spawns a new one if none exists.
	 * Returns nullptr if the world cannot be determined.
	 */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC",
		meta = (WorldContext = "WorldContextObject"))
	static ALiveOSCManagerActor* GetLiveOSCManager(UObject* WorldContextObject);
};
