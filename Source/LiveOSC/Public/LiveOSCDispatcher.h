// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LiveOSCTypes.h"
#include "LiveOSCDispatcher.generated.h"

UCLASS(ClassGroup = "LiveOSC",
	meta = (BlueprintSpawnableComponent, DisplayName = "LiveOSC Dispatcher Component"))
class LIVEOSC_API ULiveOSCDispatcher : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveOSCDispatcher();

	void RebuildAddressIndex(const TArray<FLiveOSCReceiveBinding>& Bindings);
	void Dispatch(const FString& Address, float RawValue, TArray<FLiveOSCReceiveBinding>& Bindings);

	TMap<int32, TWeakObjectPtr<UMaterialParameterCollection>> ResolvedMPCs;

private:
	TMap<FString, int32> AddressIndex;

	void ApplyToActor(const FLiveOSCReceiveBinding& Binding, float MappedValue);
	void ApplyLight(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
	void ApplyTransform(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
	void ApplyAudio(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
	void ApplyMPC(const FLiveOSCReceiveBinding& Binding, int32 BindingIndex, float Value);
	void ApplyPostProcess(AActor* Actor, ELiveOSCTargetProperty Prop, float Value);
};
