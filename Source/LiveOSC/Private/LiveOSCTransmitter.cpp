// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCTransmitter.h"
#include "LiveOSCActorUtils.h"
#include "LiveOSCClientComponent.h"
#include "LiveOSCManagerActor.h"
#include "LiveOSCPropertyResolver.h"
#include "OSCManager.h"
#include "OSCBundle.h"
#include "OSCMessage.h"
#include "EngineUtils.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogLiveOSCTransmitter, Log, All);

static constexpr float ChangeEpsilon = 1.e-6f;

ULiveOSCTransmitter::ULiveOSCTransmitter()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.f;
}

void ULiveOSCTransmitter::SetClientComponent(ULiveOSCClientComponent* InClient)
{
	ClientComponent = InClient;
}

void ULiveOSCTransmitter::RebuildAddressCache(TArray<FLiveOSCTransmitBinding>& Bindings)
{
	ResolvedMPCs.Empty();
	LastBundleValues.Empty();
	WarnedMissingActors.Empty();

	for (int32 i = 0; i < Bindings.Num(); ++i)
	{
		FLiveOSCTransmitBinding& B = Bindings[i];
		B.TimeSinceLastSend = B.TransmitIntervalSeconds;
		B.LastTransmittedValue = -1e30f;

		if (AActor* A = B.TargetActor.Get())
		{
			if (B.CachedActorLabel.IsEmpty())
			{
				B.CachedActorLabel = LiveOSC_GetActorLabel(A);
			}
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

void ULiveOSCTransmitter::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ProcessFrame(DeltaTime);
}

void ULiveOSCTransmitter::ProcessFrame(float DeltaTime)
{
	if (!ClientComponent || !ClientComponent->IsConnected())
	{
		NotConnectedLogTimer += DeltaTime;
		if (NotConnectedLogTimer >= 5.f)
		{
			NotConnectedLogTimer = 0.f;
			UE_LOG(LogLiveOSCTransmitter, Warning,
				TEXT("OSC client is NOT connected — no messages will be sent. "
				     "Check ClientConfig TargetIP/Port and bAutoConnectOnBeginPlay."));
		}
		return;
	}
	NotConnectedLogTimer = 0.f;

	ALiveOSCManagerActor* Manager = Cast<ALiveOSCManagerActor>(GetOwner());
	if (!Manager) return;

	TArray<FLiveOSCTransmitBinding>& Bindings = Manager->TransmitBindings;
	const TMap<FName, FLiveOSCTransmitBundleConfig>& BundleConfigs = Manager->TransmitBundleConfigs;

	TMap<FName, TArray<int32>> Groups;
	for (int32 i = 0; i < Bindings.Num(); ++i)
	{
		if (!Bindings[i].bEnabled) continue;
		const FName Group = Bindings[i].BundleGroup.IsNone() ? NAME_None : Bindings[i].BundleGroup;
		Groups.FindOrAdd(Group).Add(i);
	}

	for (int32 i : Groups.FindOrAdd(NAME_None))
	{
		FLiveOSCTransmitBinding& B = Bindings[i];
		const FString Address = B.GetResolvedAddress();
		if (Address.IsEmpty()) continue;

		// Advance the timer for both modes; bail early if the interval hasn't elapsed.
		// For change-only, TransmitIntervalSeconds acts as a rate limit cap so a rapidly
		// changing value can't flood the network at frame rate (e.g. physics, animation).
		B.TimeSinceLastSend += DeltaTime;
		const float Interval = FMath::Max(B.TransmitIntervalSeconds, 0.f);

		if (B.bTransmitOnlyOnChange)
		{
			// Rate-limited: sample at most once per interval
			if (Interval > 0.f && B.TimeSinceLastSend < Interval) continue;
			B.TimeSinceLastSend = 0.f;  // Reset every sample cycle (not just on send)
		}
		else
		{
			if (B.TimeSinceLastSend < Interval) continue;
			B.TimeSinceLastSend = 0.f;
		}

		const float RawValue = ReadPropertyValue(B, i);
		if (FMath::IsNaN(RawValue)) continue;  // Actor not found — skip
		const float Value = B.OutRangeMap.Apply(RawValue);

		if (B.bTransmitOnlyOnChange)
		{
			if (B.LastTransmittedValue > -1e29f && FMath::IsNearlyEqual(Value, B.LastTransmittedValue, ChangeEpsilon))
				continue;
		}

		B.LastTransmittedValue = Value;
		ClientComponent->SendFloat(Address, Value);
		FLiveOSCLogEntry Entry;
		Entry.Timestamp = FDateTime::Now().ToString(TEXT("%H:%M:%S"));
		Entry.Direction = TEXT("TX");
		Entry.Address = Address;
		Entry.ValueStr = FString::SanitizeFloat(Value);
		Manager->AppendLog(Entry);
	}

	for (const TPair<FName, TArray<int32>>& Pair : Groups)
	{
		if (Pair.Key.IsNone()) continue;

		const FLiveOSCTransmitBundleConfig* Config = BundleConfigs.Find(Pair.Key);
		if (!Config) continue;

		// Determine change-only flag without reading values first
		bool bBundleChangeOnly = false;
		for (int32 i : Pair.Value)
			bBundleChangeOnly = bBundleChangeOnly || Bindings[i].bTransmitOnlyOnChange;

		// Rate-limit: apply interval check before reading any property values.
		// For change-only, this caps the max send rate to avoid flooding.
		FLiveOSCTransmitBinding& FirstB = Bindings[Pair.Value[0]];
		FirstB.TimeSinceLastSend += DeltaTime;
		const float BundleInterval = FMath::Max(FirstB.TransmitIntervalSeconds, 0.f);
		if (bBundleChangeOnly)
		{
			if (BundleInterval > 0.f && FirstB.TimeSinceLastSend < BundleInterval) continue;
			FirstB.TimeSinceLastSend = 0.f;
		}
		else
		{
			if (FirstB.TimeSinceLastSend < BundleInterval) continue;
			FirstB.TimeSinceLastSend = 0.f;
		}

		// Read property values
		TArray<float> Values;
		TArray<FString> Addresses;
		bool bAnyMissing = false;
		for (int32 i : Pair.Value)
		{
			const FLiveOSCTransmitBinding& B = Bindings[i];
			const float Raw = ReadPropertyValue(B, i);
			if (FMath::IsNaN(Raw)) { bAnyMissing = true; break; }
			Values.Add(B.OutRangeMap.Apply(Raw));
			Addresses.Add(B.GetResolvedAddress());
		}
		if (bAnyMissing) continue;

		if (bBundleChangeOnly)
		{
			TArray<float>* LastVals = LastBundleValues.Find(Pair.Key);
			if (LastVals && LastVals->Num() == Values.Num())
			{
				bool bChanged = false;
				for (int32 j = 0; j < Values.Num(); ++j)
				{
					if (!FMath::IsNearlyEqual((*LastVals)[j], Values[j], ChangeEpsilon))
					{
						bChanged = true;
						break;
					}
				}
				if (!bChanged) continue;
			}
		}

		LastBundleValues.Add(Pair.Key, Values);

		if (Config->Mode == ELiveOSCBundleMode::MultiMessage)
		{
			FOSCBundle Bundle;
			UOSCManager::ClearBundle(Bundle);
			for (int32 j = 0; j < Values.Num(); ++j)
			{
				FOSCMessage Msg;
				Msg.SetAddress(UOSCManager::ConvertStringToOSCAddress(Addresses[j]));
				UOSCManager::AddFloat(Msg, Values[j]);
				UOSCManager::AddMessageToBundle(Msg, Bundle);
			}
			ClientComponent->SendBundle(Bundle);
			FString LogValues;
			for (int32 j = 0; j < Values.Num(); ++j)
			{
				if (j > 0) LogValues += TEXT(", ");
				LogValues += FString::Printf(TEXT("%s=%.3f"), *Addresses[j], Values[j]);
			}
			FLiveOSCLogEntry Entry;
			Entry.Timestamp = FDateTime::Now().ToString(TEXT("%H:%M:%S"));
			Entry.Direction = TEXT("TX");
			Entry.Address = FString::Printf(TEXT("[Bundle %s]"), *Pair.Key.ToString());
			Entry.ValueStr = LogValues;
			Manager->AppendLog(Entry);
		}
		else
		{
			FString Addr = Config->CustomAddress;
			if (Addr.IsEmpty() && Addresses.Num() > 0)
			{
				Addr = Addresses[0];
			}
			if (!Addr.IsEmpty())
			{
				ClientComponent->SendMultiArg(Addr, Values);
				FString LogValues;
				for (float V : Values) { if (!LogValues.IsEmpty()) LogValues += TEXT(", "); LogValues += FString::SanitizeFloat(V); }
				FLiveOSCLogEntry Entry;
				Entry.Timestamp = FDateTime::Now().ToString(TEXT("%H:%M:%S"));
				Entry.Direction = TEXT("TX");
				Entry.Address = Addr;
				Entry.ValueStr = FString::Printf(TEXT("[%s]"), *LogValues);
				Manager->AppendLog(Entry);
			}
		}
	}
}

float ULiveOSCTransmitter::ReadPropertyValue(const FLiveOSCTransmitBinding& Binding, int32 BindingIndex) const
{
	const ELiveOSCTargetProperty Prop = Binding.TargetProperty;

	if (Prop == ELiveOSCTargetProperty::MPCScalar ||
		Prop == ELiveOSCTargetProperty::MPCVectorR ||
		Prop == ELiveOSCTargetProperty::MPCVectorG ||
		Prop == ELiveOSCTargetProperty::MPCVectorB ||
		Prop == ELiveOSCTargetProperty::MPCVectorA)
	{
		return ReadMPC(Binding, BindingIndex);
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
		if (!WarnedMissingActors.Contains(BindingIndex))
		{
			WarnedMissingActors.Add(BindingIndex);
			UE_LOG(LogLiveOSCTransmitter, Warning,
				TEXT("ReadPropertyValue: Could not find actor for binding [%d] (cached label='%s'). "
				     "Skipping transmission. Ensure TargetActor is assigned and the actor exists in this world."),
				BindingIndex, *Binding.CachedActorLabel);
		}
		return NAN;
	}

	if (Prop >= ELiveOSCTargetProperty::LightIntensity && Prop <= ELiveOSCTargetProperty::LightTemperature)
		return ReadLight(Actor, Prop);
	if (Prop >= ELiveOSCTargetProperty::TransformLocationX && Prop <= ELiveOSCTargetProperty::TransformScaleZ)
		return ReadTransform(Actor, Prop);
	if (Prop == ELiveOSCTargetProperty::AudioVolume || Prop == ELiveOSCTargetProperty::AudioPitch)
		return ReadAudio(Actor, Prop);
	if (Prop >= ELiveOSCTargetProperty::PPBloomIntensity && Prop <= ELiveOSCTargetProperty::PPMotionBlurAmount)
		return ReadPostProcess(Actor, Prop);
	if (Prop == ELiveOSCTargetProperty::GenericProperty && !Binding.PropertyPath.IsEmpty())
	{
		float Value = 0.f;
		if (LiveOSCPropertyResolver::GetFloat(Actor, Binding.PropertyPath, Value))
			return Value;
		// Path not found — suppress transmission and warn once
		if (!WarnedMissingActors.Contains(BindingIndex))
		{
			WarnedMissingActors.Add(BindingIndex);
			UE_LOG(LogLiveOSCTransmitter, Warning,
				TEXT("ReadPropertyValue: GenericProperty path '%s' not found on actor '%s'. "
				     "Skipping. Check the property path in the binding."),
				*Binding.PropertyPath, *Binding.CachedActorLabel);
		}
		return NAN;
	}

	return 0.f;
}

float ULiveOSCTransmitter::ReadLight(AActor* Actor, ELiveOSCTargetProperty Prop) const
{
	ULightComponent* Light = Actor->FindComponentByClass<ULightComponent>();
	if (!Light)
	{
		USkyLightComponent* Sky = Actor->FindComponentByClass<USkyLightComponent>();
		if (!Sky) return 0.f;
		FLinearColor Col = FLinearColor(Sky->LightColor);
		switch (Prop)
		{
		case ELiveOSCTargetProperty::LightIntensity:   return Sky->Intensity;
		case ELiveOSCTargetProperty::LightColorR:      return Col.R;
		case ELiveOSCTargetProperty::LightColorG:      return Col.G;
		case ELiveOSCTargetProperty::LightColorB:      return Col.B;
		case ELiveOSCTargetProperty::LightTemperature: return 0.5f;
		default: return 0.f;
		}
	}

	switch (Prop)
	{
	case ELiveOSCTargetProperty::LightIntensity:   return Light->Intensity;
	case ELiveOSCTargetProperty::LightColorR:      return Light->GetLightColor().R;
	case ELiveOSCTargetProperty::LightColorG:      return Light->GetLightColor().G;
	case ELiveOSCTargetProperty::LightColorB:      return Light->GetLightColor().B;
	case ELiveOSCTargetProperty::LightTemperature:
		return FMath::GetMappedRangeValueClamped(FVector2D(1000.f, 12000.f), FVector2D(0.f, 1.f), Light->Temperature);
	default: return 0.f;
	}
}

float ULiveOSCTransmitter::ReadTransform(AActor* Actor, ELiveOSCTargetProperty Prop) const
{
	switch (Prop)
	{
	case ELiveOSCTargetProperty::TransformLocationX:     return Actor->GetActorLocation().X;
	case ELiveOSCTargetProperty::TransformLocationY:     return Actor->GetActorLocation().Y;
	case ELiveOSCTargetProperty::TransformLocationZ:     return Actor->GetActorLocation().Z;
	case ELiveOSCTargetProperty::TransformRotationPitch: return Actor->GetActorRotation().Pitch;
	case ELiveOSCTargetProperty::TransformRotationYaw:   return Actor->GetActorRotation().Yaw;
	case ELiveOSCTargetProperty::TransformRotationRoll:  return Actor->GetActorRotation().Roll;
	case ELiveOSCTargetProperty::TransformScaleX:        return Actor->GetActorScale3D().X;
	case ELiveOSCTargetProperty::TransformScaleY:        return Actor->GetActorScale3D().Y;
	case ELiveOSCTargetProperty::TransformScaleZ:        return Actor->GetActorScale3D().Z;
	default: return 0.f;
	}
}

float ULiveOSCTransmitter::ReadAudio(AActor* Actor, ELiveOSCTargetProperty Prop) const
{
	UAudioComponent* Audio = Actor->FindComponentByClass<UAudioComponent>();
	if (!Audio) return 0.f;
	if (Prop == ELiveOSCTargetProperty::AudioVolume) return Audio->VolumeMultiplier;
	if (Prop == ELiveOSCTargetProperty::AudioPitch) return Audio->PitchMultiplier;
	return 0.f;
}

float ULiveOSCTransmitter::ReadMPC(const FLiveOSCTransmitBinding& Binding, int32 Index) const
{
	const TWeakObjectPtr<UMaterialParameterCollection>* MPCPtr = ResolvedMPCs.Find(Index);
	UMaterialParameterCollection* MPC = MPCPtr ? MPCPtr->Get() : nullptr;
	if (!MPC) MPC = Binding.MPCAsset.LoadSynchronous();
	if (!MPC) return 0.f;

	const ELiveOSCTargetProperty Prop = Binding.TargetProperty;

	if (Prop == ELiveOSCTargetProperty::MPCScalar)
		return UKismetMaterialLibrary::GetScalarParameterValue(GetWorld(), MPC, Binding.MPCParameterName);

	FLinearColor Vec = UKismetMaterialLibrary::GetVectorParameterValue(GetWorld(), MPC, Binding.MPCParameterName);
	if (Prop == ELiveOSCTargetProperty::MPCVectorR) return Vec.R;
	if (Prop == ELiveOSCTargetProperty::MPCVectorG) return Vec.G;
	if (Prop == ELiveOSCTargetProperty::MPCVectorB) return Vec.B;
	if (Prop == ELiveOSCTargetProperty::MPCVectorA) return Vec.A;
	return 0.f;
}

float ULiveOSCTransmitter::ReadPostProcess(AActor* Actor, ELiveOSCTargetProperty Prop) const
{
	APostProcessVolume* PPV = Cast<APostProcessVolume>(Actor);
	if (!PPV) return 0.f;

	switch (Prop)
	{
	case ELiveOSCTargetProperty::PPBloomIntensity:       return PPV->Settings.BloomIntensity;
	case ELiveOSCTargetProperty::PPExposureCompensation: return PPV->Settings.AutoExposureBias;
	case ELiveOSCTargetProperty::PPVignetteIntensity:    return PPV->Settings.VignetteIntensity;
	case ELiveOSCTargetProperty::PPMotionBlurAmount:     return PPV->Settings.MotionBlurAmount;
	default: return 0.f;
	}
}

void ULiveOSCTransmitter::GetPreviewData(const TArray<FLiveOSCTransmitBinding>& Bindings,
	const TMap<FName, FLiveOSCTransmitBundleConfig>& BundleConfigs,
	TArray<TPair<FString, TArray<float>>>& OutAddressToValues,
	TArray<TPair<FString, TArray<float>>>* OutRawValues) const
{
	OutAddressToValues.Empty();
	if (OutRawValues) OutRawValues->Empty();

	TMap<FName, TArray<int32>> Groups;
	for (int32 i = 0; i < Bindings.Num(); ++i)
	{
		if (!Bindings[i].bEnabled) continue;
		const FName Group = Bindings[i].BundleGroup.IsNone() ? NAME_None : Bindings[i].BundleGroup;
		Groups.FindOrAdd(Group).Add(i);
	}

	for (int32 i : Groups.FindOrAdd(NAME_None))
	{
		const FLiveOSCTransmitBinding& B = Bindings[i];
		const FString Addr = B.GetResolvedAddress();
		if (Addr.IsEmpty()) continue;
		const float Raw = ReadPropertyValue(B, i);
		if (FMath::IsNaN(Raw)) continue;  // Actor not found
		const float V = B.OutRangeMap.Apply(Raw);
		TArray<float> Vals; Vals.Add(V);
		OutAddressToValues.Add(TPair<FString, TArray<float>>(Addr, Vals));
		if (OutRawValues)
		{
			TArray<float> RawVals; RawVals.Add(Raw);
			OutRawValues->Add(TPair<FString, TArray<float>>(Addr, RawVals));
		}
	}

	for (const TPair<FName, TArray<int32>>& Pair : Groups)
	{
		if (Pair.Key.IsNone()) continue;

		const FLiveOSCTransmitBundleConfig* Config = BundleConfigs.Find(Pair.Key);
		if (!Config) continue;

		TArray<float> Values, RawValues;
		FString DisplayAddr;
		bool bBundleMissing = false;
		if (Config->Mode == ELiveOSCBundleMode::MultiMessage)
		{
			DisplayAddr = FString::Printf(TEXT("[Bundle %s]"), *Pair.Key.ToString());
			for (int32 i : Pair.Value)
			{
				const float Raw = ReadPropertyValue(Bindings[i], i);
				if (FMath::IsNaN(Raw)) { bBundleMissing = true; break; }
				Values.Add(Bindings[i].OutRangeMap.Apply(Raw));
				if (OutRawValues) RawValues.Add(Raw);
			}
		}
		else
		{
			DisplayAddr = Config->CustomAddress.IsEmpty()
				? (Pair.Value.Num() > 0 ? Bindings[Pair.Value[0]].GetResolvedAddress() : FString())
				: Config->CustomAddress;
			if (DisplayAddr.IsEmpty()) DisplayAddr = FString::Printf(TEXT("[Bundle %s]"), *Pair.Key.ToString());
			for (int32 i : Pair.Value)
			{
				const float Raw = ReadPropertyValue(Bindings[i], i);
				if (FMath::IsNaN(Raw)) { bBundleMissing = true; break; }
				Values.Add(Bindings[i].OutRangeMap.Apply(Raw));
				if (OutRawValues) RawValues.Add(Raw);
			}
		}
		if (bBundleMissing) continue;
		if (!DisplayAddr.IsEmpty() && Values.Num() > 0)
		{
			OutAddressToValues.Add(TPair<FString, TArray<float>>(DisplayAddr, Values));
			if (OutRawValues && RawValues.Num() == Values.Num())
			{
				OutRawValues->Add(TPair<FString, TArray<float>>(DisplayAddr, RawValues));
			}
		}
	}
}
