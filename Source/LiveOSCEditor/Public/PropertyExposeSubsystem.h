// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EditorSubsystem.h"
#include "PropertyExposeSubsystem.generated.h"

/** Key for uniquely identifying an exposed property (owner + path). */
struct FPropertyExposeKey
{
	FString OwnerPath;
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
 * Editor subsystem that stores which properties are "exposed" in the Details Panel.
 * Used by the Property Exposure UI to show toggle icons. Completely isolated from Remote Control.
 */
UCLASS()
class LIVEOSCEDITOR_API UPropertyExposeSubsystem : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	/** Returns true if the given property on the owner is exposed. */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	bool IsPropertyExposed(UObject* Owner, const FString& PropertyPath) const;

	/** Adds the property to the exposed set. */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	void AddExposedProperty(UObject* Owner, const FString& PropertyPath);

	/** Removes the property from the exposed set. */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	void RemoveExposedProperty(UObject* Owner, const FString& PropertyPath);

	/** Removes by key (useful when owner may no longer be valid). */
	void RemoveExposedPropertyByKey(const FPropertyExposeKey& Key);

	/** Toggles the exposure state of the property. */
	UFUNCTION(BlueprintCallable, Category = "Property Exposure")
	void TogglePropertyExposure(UObject* Owner, const FString& PropertyPath);

	/** Returns all exposed (OwnerPath, PropertyPath) pairs for enumeration. */
	void GetAllExposedEntries(TArray<FPropertyExposeKey>& OutKeys) const;

private:
	FPropertyExposeKey MakeKey(UObject* Owner, const FString& PropertyPath) const;

	/** Session-only set of exposed (OwnerPath, PropertyPath) pairs. Not serialized. */
	TSet<FPropertyExposeKey> ExposedProperties;
};
