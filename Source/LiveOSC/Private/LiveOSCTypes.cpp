// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCTypes.h"
#include "LiveOSCActorUtils.h"
#include "Math/UnrealMathUtility.h"

float FLiveOSCRangeMap::Apply(float RawValue) const
{
	if (!bEnabled)
	{
		// Passthrough: no mapping, no clamping when mapping is disabled
		return RawValue;
	}

	float Result;
	if (FMath::IsNearlyEqual(InMin, InMax))
	{
		// Degenerate input range: return output midpoint to avoid divide-by-zero
		Result = 0.5f * (OutMin + OutMax);
	}
	else
	{
		// Use unclamped mapping so values outside [InMin,InMax] extrapolate proportionally.
		// Output clamping is controlled separately by bClampOutput.
		Result = FMath::GetMappedRangeValueUnclamped(
			FVector2D(InMin, InMax),
			FVector2D(OutMin, OutMax),
			RawValue);
	}

	if (bClampOutput)
	{
		Result = FMath::Clamp(Result, FMath::Min(OutMin, OutMax), FMath::Max(OutMin, OutMax));
	}
	return Result;
}


namespace LiveOSCInternal
{
	static FString SanitiseForOSC(const FString& Raw)
	{
		FString Result = Raw.ToLower().Replace(TEXT(" "), TEXT("_"));
		FString Cleaned;
		Cleaned.Reserve(Result.Len());
		for (TCHAR Ch : Result)
		{
			if (FChar::IsAlpha(Ch) || FChar::IsDigit(Ch) || Ch == TEXT('_'))
			{
				Cleaned.AppendChar(Ch);
			}
		}
		return Cleaned;
	}

	static FString ShortenActorName(const FString& ActorLabel)
	{
		FString Sanitized = SanitiseForOSC(ActorLabel);
		// Limit length for readability; keep last part if truncated (e.g. "point_light_1" stays)
		if (Sanitized.Len() > 24)
		{
			Sanitized = Sanitized.Left(24);
		}
		return Sanitized.IsEmpty() ? TEXT("actor") : Sanitized;
	}

	// Simplify property path for shorter addresses: "PointLightComponent0.Intensity" -> "intensity"
	// "RootComponent.RelativeLocation.X" -> "loc_x"
	static FString SimplifyPropertyPath(const FString& PropPath)
	{
		if (PropPath.IsEmpty()) return TEXT("prop");
		TArray<FString> Parts;
		PropPath.ParseIntoArray(Parts, TEXT("."));
		FString Simplified;
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			FString Part = SanitiseForOSC(Parts[i]);
			if (Part.Len() > 0)
			{
				if (!Simplified.IsEmpty()) Simplified += TEXT("_");
				// Shorten common long names
				if (Part == TEXT("relativelocation")) Part = TEXT("loc");
				else if (Part == TEXT("relativerotation")) Part = TEXT("rot");
				else if (Part == TEXT("relativescale")) Part = TEXT("scale");
				else if (Part.StartsWith(TEXT("pointlightcomponent"))) Part = TEXT("pl") + Part.RightChop(18);
				else if (Part.StartsWith(TEXT("spotlightcomponent"))) Part = TEXT("sl") + Part.RightChop(17);
				else if (Part.StartsWith(TEXT("rectlightcomponent"))) Part = TEXT("rl") + Part.RightChop(17);
				else if (Part == TEXT("rootcomponent")) Part = TEXT("root");
				Simplified += Part;
			}
		}
		return Simplified.IsEmpty() ? TEXT("prop") : Simplified;
	}

	static FString PropertyToOSCSuffix(ELiveOSCTargetProperty Prop, const FName& MPCParamName, const FString& PropPath = FString())
	{
		switch (Prop)
		{
		case ELiveOSCTargetProperty::LightIntensity:         return TEXT("/intensity");
		case ELiveOSCTargetProperty::LightColorR:            return TEXT("/color_r");
		case ELiveOSCTargetProperty::LightColorG:            return TEXT("/color_g");
		case ELiveOSCTargetProperty::LightColorB:            return TEXT("/color_b");
		case ELiveOSCTargetProperty::LightTemperature:       return TEXT("/temperature");
		case ELiveOSCTargetProperty::TransformLocationX:     return TEXT("/loc_x");
		case ELiveOSCTargetProperty::TransformLocationY:     return TEXT("/loc_y");
		case ELiveOSCTargetProperty::TransformLocationZ:     return TEXT("/loc_z");
		case ELiveOSCTargetProperty::TransformRotationPitch: return TEXT("/rot_pitch");
		case ELiveOSCTargetProperty::TransformRotationYaw:   return TEXT("/rot_yaw");
		case ELiveOSCTargetProperty::TransformRotationRoll:  return TEXT("/rot_roll");
		case ELiveOSCTargetProperty::TransformScaleX:        return TEXT("/scale_x");
		case ELiveOSCTargetProperty::TransformScaleY:        return TEXT("/scale_y");
		case ELiveOSCTargetProperty::TransformScaleZ:        return TEXT("/scale_z");
		case ELiveOSCTargetProperty::AudioVolume:            return TEXT("/volume");
		case ELiveOSCTargetProperty::AudioPitch:             return TEXT("/pitch");
		case ELiveOSCTargetProperty::MPCScalar:              return FString::Printf(TEXT("/mpc/%s"), *SanitiseForOSC(MPCParamName.ToString()));
		case ELiveOSCTargetProperty::MPCVectorR:             return FString::Printf(TEXT("/mpc/%s_r"), *SanitiseForOSC(MPCParamName.ToString()));
		case ELiveOSCTargetProperty::MPCVectorG:             return FString::Printf(TEXT("/mpc/%s_g"), *SanitiseForOSC(MPCParamName.ToString()));
		case ELiveOSCTargetProperty::MPCVectorB:             return FString::Printf(TEXT("/mpc/%s_b"), *SanitiseForOSC(MPCParamName.ToString()));
		case ELiveOSCTargetProperty::MPCVectorA:             return FString::Printf(TEXT("/mpc/%s_a"), *SanitiseForOSC(MPCParamName.ToString()));
		case ELiveOSCTargetProperty::PPBloomIntensity:       return TEXT("/bloom");
		case ELiveOSCTargetProperty::PPExposureCompensation: return TEXT("/exposure");
		case ELiveOSCTargetProperty::PPVignetteIntensity:    return TEXT("/vignette");
		case ELiveOSCTargetProperty::PPMotionBlurAmount:     return TEXT("/motionblur");
		case ELiveOSCTargetProperty::GenericProperty:
		{
			if (PropPath.IsEmpty()) return TEXT("/prop");
			return TEXT("/") + SimplifyPropertyPath(PropPath);
		}
		default: return TEXT("/unknown");
		}
	}

	static FString BuildAutoAddress(const FString& ActorLabel,
		ELiveOSCTargetProperty Prop,
		const FName& MPCParamName,
		const FString& PropPath)
	{
		return TEXT("/") + ShortenActorName(ActorLabel) + PropertyToOSCSuffix(Prop, MPCParamName, PropPath);
	}
}


FString FLiveOSCReceiveBinding::GetResolvedAddress() const
{
	if (!CustomOSCAddress.IsEmpty())
	{
		return CustomOSCAddress;
	}
	FString ActorLabel;
	if (AActor* Actor = TargetActor.Get())
	{
		ActorLabel = LiveOSC_GetActorLabel(Actor);
	}
	else if (!CachedActorLabel.IsEmpty())
	{
		ActorLabel = CachedActorLabel;
	}
	else
	{
		ActorLabel = TargetActor.GetAssetName();
	}
	return LiveOSCInternal::BuildAutoAddress(ActorLabel, TargetProperty, MPCParameterName, PropertyPath);
}


FString FLiveOSCTransmitBinding::GetResolvedAddress() const
{
	if (!CustomOSCAddress.IsEmpty())
	{
		return CustomOSCAddress;
	}
	FString ActorLabel;
	if (AActor* Actor = TargetActor.Get())
	{
		ActorLabel = LiveOSC_GetActorLabel(Actor);
	}
	else if (!CachedActorLabel.IsEmpty())
	{
		ActorLabel = CachedActorLabel;
	}
	else
	{
		ActorLabel = TargetActor.GetAssetName();
	}
	return LiveOSCInternal::BuildAutoAddress(ActorLabel, TargetProperty, MPCParameterName, PropertyPath);
}
