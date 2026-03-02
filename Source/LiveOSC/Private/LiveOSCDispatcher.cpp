// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCDispatcher.h"
#include "LiveOSCActorUtils.h"
#include "LiveOSCManagerActor.h"
#include "LiveOSCPropertyResolver.h"
#include "EngineUtils.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Math/UnrealMathUtility.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogLiveOSCDispatcher, Log, All);

ULiveOSCDispatcher::ULiveOSCDispatcher()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void ULiveOSCDispatcher::RebuildAddressIndex(const TArray<FLiveOSCReceiveBinding>& Bindings)
{
	AddressIndex.Empty(Bindings.Num());
	ResolvedMPCs.Empty(Bindings.Num());

	for (int32 i = 0; i < Bindings.Num(); ++i)
	{
		const FLiveOSCReceiveBinding& B = Bindings[i];
		if (!B.bEnabled) continue;

		const FString Addr = B.GetResolvedAddress();
		if (!Addr.IsEmpty())
		{
			AddressIndex.Add(Addr, i);
		}

		if (B.MPCAsset.IsValid() || !B.MPCAsset.IsNull())
		{
			UMaterialParameterCollection* MPC = B.MPCAsset.LoadSynchronous();
			if (MPC)
			{
				ResolvedMPCs.Add(i, MPC);
			}
		}
	}
}

void ULiveOSCDispatcher::Dispatch(const FString& Address, float RawValue, TArray<FLiveOSCReceiveBinding>& Bindings)
{
	const int32* IndexPtr = AddressIndex.Find(Address);
	if (!IndexPtr) return;

	const int32 Index = *IndexPtr;
	if (!Bindings.IsValidIndex(Index)) return;

	const FLiveOSCReceiveBinding& Binding = Bindings[Index];
	if (!Binding.bEnabled) return;

	const float MappedValue = Binding.RangeMap.Apply(RawValue);
	ApplyToActor(Binding, MappedValue);

	if (ALiveOSCManagerActor* Manager = Cast<ALiveOSCManagerActor>(GetOwner()))
	{
		FLiveOSCLogEntry Entry;
		Entry.Timestamp = FDateTime::Now().ToString(TEXT("%H:%M:%S"));
		Entry.Direction = TEXT("RX");
		Entry.Address = Address;
		Entry.ValueStr = FString::Printf(TEXT("%.4f (raw: %.4f)"), MappedValue, RawValue);
		Manager->AppendLog(Entry);
	}
}

void ULiveOSCDispatcher::ApplyToActor(const FLiveOSCReceiveBinding& Binding, float MappedValue)
{
	int32 BindingIndex = INDEX_NONE;
	if (ALiveOSCManagerActor* Manager = Cast<ALiveOSCManagerActor>(GetOwner()))
	{
		const FString Addr = Binding.GetResolvedAddress();
		if (const int32* Idx = AddressIndex.Find(Addr))
		{
			BindingIndex = *Idx;
		}
	}

	const ELiveOSCTargetProperty Prop = Binding.TargetProperty;

	if (Prop == ELiveOSCTargetProperty::MPCScalar ||
		Prop == ELiveOSCTargetProperty::MPCVectorR ||
		Prop == ELiveOSCTargetProperty::MPCVectorG ||
		Prop == ELiveOSCTargetProperty::MPCVectorB ||
		Prop == ELiveOSCTargetProperty::MPCVectorA)
	{
		ApplyMPC(Binding, BindingIndex, MappedValue);
		return;
	}

	UWorld* World = GetWorld();
	AActor* Actor = nullptr;

	AActor* SoftActor = Binding.TargetActor.Get();
	if (IsValid(SoftActor) && World && SoftActor->GetWorld() == World)
	{
		Actor = SoftActor;
	}
	if (!Actor && !Binding.CachedActorLabel.IsEmpty() && World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (LiveOSC_GetActorLabel(*It) == Binding.CachedActorLabel)
			{
				Actor = *It;
				break;
			}
		}
	}
	if (!IsValid(Actor))
	{
		UE_LOG(LogLiveOSCDispatcher, Warning, TEXT("Dispatch: TargetActor is not valid for binding '%s'"), *Binding.Label);
		return;
	}

	if (Prop >= ELiveOSCTargetProperty::LightIntensity && Prop <= ELiveOSCTargetProperty::LightTemperature)
		ApplyLight(Actor, Prop, MappedValue);
	else if (Prop >= ELiveOSCTargetProperty::TransformLocationX && Prop <= ELiveOSCTargetProperty::TransformScaleZ)
		ApplyTransform(Actor, Prop, MappedValue);
	else if (Prop == ELiveOSCTargetProperty::AudioVolume || Prop == ELiveOSCTargetProperty::AudioPitch)
		ApplyAudio(Actor, Prop, MappedValue);
	else if (Prop >= ELiveOSCTargetProperty::PPBloomIntensity && Prop <= ELiveOSCTargetProperty::PPMotionBlurAmount)
		ApplyPostProcess(Actor, Prop, MappedValue);
	else if (Prop == ELiveOSCTargetProperty::GenericProperty && !Binding.PropertyPath.IsEmpty())
	{
		LiveOSCPropertyResolver::SetFloat(Actor, Binding.PropertyPath, MappedValue);
	}
}

void ULiveOSCDispatcher::ApplyLight(AActor* Actor, ELiveOSCTargetProperty Prop, float Value)
{
	ULightComponent* Light = Actor->FindComponentByClass<ULightComponent>();
	if (Light)
	{
		switch (Prop)
		{
		case ELiveOSCTargetProperty::LightIntensity:
			Light->SetIntensity(Value);
			break;
		case ELiveOSCTargetProperty::LightColorR:
		case ELiveOSCTargetProperty::LightColorG:
		case ELiveOSCTargetProperty::LightColorB:
		{
			FLinearColor Current = Light->GetLightColor();
			if (Prop == ELiveOSCTargetProperty::LightColorR) Current.R = Value;
			else if (Prop == ELiveOSCTargetProperty::LightColorG) Current.G = Value;
			else Current.B = Value;
			Light->SetLightColor(Current);
			break;
		}
		case ELiveOSCTargetProperty::LightTemperature:
			Light->SetTemperature(FMath::Lerp(1000.f, 12000.f, FMath::Clamp(Value, 0.f, 1.f)));
			Light->bUseTemperature = true;
			break;
		default:
			break;
		}
		return;
	}

	USkyLightComponent* Sky = Actor->FindComponentByClass<USkyLightComponent>();
	if (Sky)
	{
		switch (Prop)
		{
		case ELiveOSCTargetProperty::LightIntensity:
			Sky->SetIntensity(Value);
			break;
		case ELiveOSCTargetProperty::LightColorR:
		case ELiveOSCTargetProperty::LightColorG:
		case ELiveOSCTargetProperty::LightColorB:
		{
			FLinearColor Current(Sky->LightColor);
			if (Prop == ELiveOSCTargetProperty::LightColorR) Current.R = Value;
			else if (Prop == ELiveOSCTargetProperty::LightColorG) Current.G = Value;
			else Current.B = Value;
			Sky->SetLightColor(Current);
			break;
		}
		case ELiveOSCTargetProperty::LightTemperature:
			break;
		default:
			break;
		}
		return;
	}

	UE_LOG(LogLiveOSCDispatcher, Warning, TEXT("ApplyLight: No LightComponent or SkyLightComponent on actor '%s'"), *LiveOSC_GetActorLabel(Actor));
}

void ULiveOSCDispatcher::ApplyTransform(AActor* Actor, ELiveOSCTargetProperty Prop, float Value)
{
	switch (Prop)
	{
	case ELiveOSCTargetProperty::TransformLocationX:
	case ELiveOSCTargetProperty::TransformLocationY:
	case ELiveOSCTargetProperty::TransformLocationZ:
	{
		FVector Loc = Actor->GetActorLocation();
		if (Prop == ELiveOSCTargetProperty::TransformLocationX) Loc.X = Value;
		else if (Prop == ELiveOSCTargetProperty::TransformLocationY) Loc.Y = Value;
		else Loc.Z = Value;
		Actor->SetActorLocation(Loc);
		break;
	}
	case ELiveOSCTargetProperty::TransformRotationPitch:
	case ELiveOSCTargetProperty::TransformRotationYaw:
	case ELiveOSCTargetProperty::TransformRotationRoll:
	{
		FRotator Rot = Actor->GetActorRotation();
		if (Prop == ELiveOSCTargetProperty::TransformRotationPitch) Rot.Pitch = Value;
		else if (Prop == ELiveOSCTargetProperty::TransformRotationYaw) Rot.Yaw = Value;
		else Rot.Roll = Value;
		Actor->SetActorRotation(Rot);
		break;
	}
	case ELiveOSCTargetProperty::TransformScaleX:
	case ELiveOSCTargetProperty::TransformScaleY:
	case ELiveOSCTargetProperty::TransformScaleZ:
	{
		FVector Scale = Actor->GetActorScale3D();
		if (Prop == ELiveOSCTargetProperty::TransformScaleX) Scale.X = Value;
		else if (Prop == ELiveOSCTargetProperty::TransformScaleY) Scale.Y = Value;
		else Scale.Z = Value;
		Actor->SetActorScale3D(Scale);
		break;
	}
	default:
		break;
	}
}

void ULiveOSCDispatcher::ApplyAudio(AActor* Actor, ELiveOSCTargetProperty Prop, float Value)
{
	UAudioComponent* Audio = Actor->FindComponentByClass<UAudioComponent>();
	if (!Audio)
	{
		UE_LOG(LogLiveOSCDispatcher, Warning, TEXT("ApplyAudio: No AudioComponent on actor '%s'"), *LiveOSC_GetActorLabel(Actor));
		return;
	}

	if (Prop == ELiveOSCTargetProperty::AudioVolume)
	{
		Audio->AdjustVolume(0.f, FMath::Clamp(Value, 0.f, 1.f));
	}
	else if (Prop == ELiveOSCTargetProperty::AudioPitch)
	{
		Audio->SetPitchMultiplier(FMath::Clamp(Value, 0.1f, 4.f));
	}
}

void ULiveOSCDispatcher::ApplyMPC(const FLiveOSCReceiveBinding& Binding, int32 BindingIndex, float Value)
{
	TWeakObjectPtr<UMaterialParameterCollection>* MPCPtr = ResolvedMPCs.Find(BindingIndex);
	UMaterialParameterCollection* MPC = MPCPtr ? MPCPtr->Get() : nullptr;

	if (!MPC)
	{
		MPC = Binding.MPCAsset.LoadSynchronous();
		if (!MPC)
		{
			UE_LOG(LogLiveOSCDispatcher, Warning, TEXT("ApplyMPC: Could not resolve MPC asset for binding '%s'"), *Binding.Label);
			return;
		}
		if (BindingIndex != INDEX_NONE)
		{
			ResolvedMPCs.Add(BindingIndex, MPC);
		}
	}

	const ELiveOSCTargetProperty Prop = Binding.TargetProperty;

	if (Prop == ELiveOSCTargetProperty::MPCScalar)
	{
		UKismetMaterialLibrary::SetScalarParameterValue(this, MPC, Binding.MPCParameterName, Value);
	}
	else
	{
		FLinearColor Current = UKismetMaterialLibrary::GetVectorParameterValue(this, MPC, Binding.MPCParameterName);
		if (Prop == ELiveOSCTargetProperty::MPCVectorR) Current.R = Value;
		else if (Prop == ELiveOSCTargetProperty::MPCVectorG) Current.G = Value;
		else if (Prop == ELiveOSCTargetProperty::MPCVectorB) Current.B = Value;
		else if (Prop == ELiveOSCTargetProperty::MPCVectorA) Current.A = Value;
		UKismetMaterialLibrary::SetVectorParameterValue(this, MPC, Binding.MPCParameterName, Current);
	}
}

void ULiveOSCDispatcher::ApplyPostProcess(AActor* Actor, ELiveOSCTargetProperty Prop, float Value)
{
	APostProcessVolume* PPV = Cast<APostProcessVolume>(Actor);
	if (!PPV)
	{
		UE_LOG(LogLiveOSCDispatcher, Warning, TEXT("ApplyPostProcess: Actor '%s' is not a PostProcessVolume"), *LiveOSC_GetActorLabel(Actor));
		return;
	}

	switch (Prop)
	{
	case ELiveOSCTargetProperty::PPBloomIntensity:
		PPV->Settings.bOverride_BloomIntensity = true;
		PPV->Settings.BloomIntensity = Value;
		break;
	case ELiveOSCTargetProperty::PPExposureCompensation:
		PPV->Settings.bOverride_AutoExposureBias = true;
		PPV->Settings.AutoExposureBias = Value;
		break;
	case ELiveOSCTargetProperty::PPVignetteIntensity:
		PPV->Settings.bOverride_VignetteIntensity = true;
		PPV->Settings.VignetteIntensity = FMath::Clamp(Value, 0.f, 1.f);
		break;
	case ELiveOSCTargetProperty::PPMotionBlurAmount:
		PPV->Settings.bOverride_MotionBlurAmount = true;
		PPV->Settings.MotionBlurAmount = FMath::Clamp(Value, 0.f, 1.f);
		break;
	default:
		break;
	}

#if WITH_EDITOR
	PPV->MarkPackageDirty();
#endif
}
