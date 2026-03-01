// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "LiveOSCTypes.h"
#include "LiveOSCTransmitter.generated.h"

class ULiveOSCClientComponent;

UCLASS(ClassGroup = "LiveOSC",
	meta = (BlueprintSpawnableComponent, DisplayName = "LiveOSC Transmitter Component"))
class LIVEOSC_API ULiveOSCTransmitter : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveOSCTransmitter();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void ProcessFrame(float DeltaTime);
	void SetClientComponent(ULiveOSCClientComponent* InClient);
	void RebuildAddressCache(TArray<FLiveOSCTransmitBinding>& Bindings);

	void GetPreviewData(const TArray<FLiveOSCTransmitBinding>& Bindings,
		const TMap<FName, FLiveOSCTransmitBundleConfig>& BundleConfigs,
		TArray<TPair<FString, TArray<float>>>& OutAddressToValues,
		TArray<TPair<FString, TArray<float>>>* OutRawValues = nullptr) const;

	TMap<int32, TWeakObjectPtr<UMaterialParameterCollection>> ResolvedMPCs;
	TMap<FName, TArray<float>> LastBundleValues;

private:
	UPROPERTY()
	TObjectPtr<ULiveOSCClientComponent> ClientComponent;

	float NotConnectedLogTimer = 0.f;
	mutable TSet<int32> WarnedMissingActors;

	float ReadPropertyValue(const FLiveOSCTransmitBinding& Binding, int32 BindingIndex) const;
	float ReadLight(AActor* Actor, ELiveOSCTargetProperty Prop) const;
	float ReadTransform(AActor* Actor, ELiveOSCTargetProperty Prop) const;
	float ReadAudio(AActor* Actor, ELiveOSCTargetProperty Prop) const;
	float ReadMPC(const FLiveOSCTransmitBinding& Binding, int32 Index) const;
	float ReadPostProcess(AActor* Actor, ELiveOSCTargetProperty Prop) const;
};
