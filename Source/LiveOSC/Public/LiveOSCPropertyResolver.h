// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"

/**
 * LiveOSCPropertyResolver
 *
 * Utility functions for reading and writing float-compatible UObject
 * properties via a dot-separated path string.
 *
 * Path format: "ComponentName.Property.SubProperty"
 *   - The first token is matched against the root object's owned components
 *     by name.  The special token "RootComponent" resolves to AActor's root.
 *   - Remaining tokens walk FProperty chains on structs or sub-objects.
 *
 * Supported property types: FFloatProperty, FDoubleProperty,
 * FIntProperty, FInt64Property, FByteProperty, FBoolProperty.
 * Other types return false / are silently skipped.
 */
namespace LiveOSCPropertyResolver
{
	/**
	 * Read a float value from Root at the given dot-separated Path.
	 * Returns true and sets OutValue on success.
	 * Returns false if any path segment cannot be resolved.
	 */
	LIVEOSC_API bool GetFloat(UObject* Root, const FString& Path, float& OutValue);

	/**
	 * Write Value to Root at the given dot-separated Path.
	 * Returns true on success, false if any path segment cannot be resolved.
	 */
	LIVEOSC_API bool SetFloat(UObject* Root, const FString& Path, float Value);
}
