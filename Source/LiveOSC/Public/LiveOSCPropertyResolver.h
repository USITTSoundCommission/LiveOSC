// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

namespace LiveOSCPropertyResolver
{
	LIVEOSC_API bool GetFloat(UObject* Root, const FString& Path, float& OutValue);
	LIVEOSC_API bool SetFloat(UObject* Root, const FString& Path, float Value);
}
