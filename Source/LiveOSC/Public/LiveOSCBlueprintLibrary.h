// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "LiveOSCBlueprintLibrary.generated.h"

class ALiveOSCManagerActor;

UCLASS()
class LIVEOSC_API ULiveOSCBlueprintLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "LiveOSC",
		meta = (WorldContext = "WorldContextObject"))
	static ALiveOSCManagerActor* GetLiveOSCManager(UObject* WorldContextObject);
};
