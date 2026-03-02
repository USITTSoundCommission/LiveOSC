// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

/** Helper to get actor label in both editor and non-editor builds.
 *  GetActorLabel() is editor-only; GetActorLabelView() works in Development runtime. */
inline FString LiveOSC_GetActorLabel(const AActor* Actor)
{
	if (!Actor) return FString();
#if WITH_EDITOR
	return Actor->GetActorLabel();
#else
	return FString(Actor->GetActorLabelView());
#endif
}
