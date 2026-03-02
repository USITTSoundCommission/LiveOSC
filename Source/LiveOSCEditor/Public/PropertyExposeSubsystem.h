// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "PropertyExposeSubsystem.generated.h"

/**
 * Unique key identifying a single exposed property entry.
 * Composed of the owner object's path-name and the dot-separated property path.
 */
struct FPropertyExposeKey
{
	/** PathName of the owning UObject (from UObject::GetPathName()). */
	FString OwnerPath;
	/** Dot-separated property path relative to the owner (e.g. "LightComponent0.Intensity"). */
	FString PropertyPath;

	bool operator==(const FPropertyExposeKey& Other) const
	{
		return OwnerPath == Other.OwnerPath && PropertyPath == Other.PropertyPath;
	}

	friend uint32 GetTypeHash(const FPropertyExposeKey& Key)
	{
		return HashCombine(GetTypeHash(Key.OwnerPath), GetTypeHash(Key.PropertyPath));
	}
};

/**
 * UPropertyExposeSubsystem
 *
 * Editor subsystem that tracks which actor properties are currently "exposed"
 * to LiveOSC via the Details panel.  The exposure state is session-only —
 * it is not serialized or persisted between editor sessions.
 *
 * Used by the property row extension in FLiveOSCEditorModule to decide
 * whether to show the eye-filled or eye-outline icon next to a property row.
 * Completely independent of Unreal's Remote Control system.
 */
UCLASS()
class LIVEOSCEDITOR_API UPropertyExposeSubsystem : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	/** Returns true if the given property on Owner is currently exposed. */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	bool IsPropertyExposed(UObject* Owner, const FString& PropertyPath) const;

	/** Add the property to the exposed set. No-op if already exposed. */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	void AddExposedProperty(UObject* Owner, const FString& PropertyPath);

	/** Remove the property from the exposed set. No-op if not exposed. */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	void RemoveExposedProperty(UObject* Owner, const FString& PropertyPath);

	/** Remove by key directly. Useful when the owner object may no longer be valid. */
	void RemoveExposedPropertyByKey(const FPropertyExposeKey& Key);

	/** Toggle the exposure state of the property (add if absent, remove if present). */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	void TogglePropertyExposure(UObject* Owner, const FString& PropertyPath);

	/** Enumerate all currently exposed (OwnerPath, PropertyPath) pairs into OutKeys. */
	void GetAllExposedEntries(TArray<FPropertyExposeKey>& OutKeys) const;

private:
	/** Build a FPropertyExposeKey from a live UObject pointer and path string. */
	FPropertyExposeKey MakeKey(UObject* Owner, const FString& PropertyPath) const;

	/** Session-only set of exposed (OwnerPath, PropertyPath) pairs. Not serialized. */
	TSet<FPropertyExposeKey> ExposedProperties;
};
