// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "PropertyExposeSubsystem.h"

FPropertyExposeKey UPropertyExposeSubsystem::MakeKey(UObject* Owner, const FString& PropertyPath) const
{
	FPropertyExposeKey Key;
	Key.OwnerPath = Owner ? Owner->GetPathName() : FString();
	Key.PropertyPath = PropertyPath;
	return Key;
}

bool UPropertyExposeSubsystem::IsPropertyExposed(UObject* Owner, const FString& PropertyPath) const
{
	if (!Owner || PropertyPath.IsEmpty())
	{
		return false;
	}
	return ExposedProperties.Contains(MakeKey(Owner, PropertyPath));
}

void UPropertyExposeSubsystem::AddExposedProperty(UObject* Owner, const FString& PropertyPath)
{
	if (!Owner || PropertyPath.IsEmpty())
	{
		return;
	}
	ExposedProperties.Add(MakeKey(Owner, PropertyPath));
}

void UPropertyExposeSubsystem::RemoveExposedProperty(UObject* Owner, const FString& PropertyPath)
{
	if (!Owner || PropertyPath.IsEmpty())
	{
		return;
	}
	ExposedProperties.Remove(MakeKey(Owner, PropertyPath));
}

void UPropertyExposeSubsystem::RemoveExposedPropertyByKey(const FPropertyExposeKey& Key)
{
	ExposedProperties.Remove(Key);
}

void UPropertyExposeSubsystem::TogglePropertyExposure(UObject* Owner, const FString& PropertyPath)
{
	if (!Owner || PropertyPath.IsEmpty())
	{
		return;
	}
	FPropertyExposeKey Key = MakeKey(Owner, PropertyPath);
	if (ExposedProperties.Contains(Key))
	{
		ExposedProperties.Remove(Key);
	}
	else
	{
		ExposedProperties.Add(Key);
	}
}

void UPropertyExposeSubsystem::GetAllExposedEntries(TArray<FPropertyExposeKey>& OutKeys) const
{
	OutKeys.Reserve(OutKeys.Num() + ExposedProperties.Num());
	for (const FPropertyExposeKey& Key : ExposedProperties)
	{
		OutKeys.Add(Key);
	}
}
