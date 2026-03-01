// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OSCClient.h"
#include "LiveOSCClientComponent.generated.h"

struct FOSCBundle;

UCLASS(BlueprintType, ClassGroup = "LiveOSC",
	meta = (BlueprintSpawnableComponent, DisplayName = "LiveOSC Client Component"))
class LIVEOSC_API ULiveOSCClientComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveOSCClientComponent();

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void Connect(const FString& IP, int32 Port);

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void Disconnect();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Client")
	bool IsConnected() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Client")
	FString GetTargetIP() const { return CurrentIP; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Client")
	int32 GetTargetPort() const { return CurrentPort; }

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void SendFloat(const FString& Address, float Value);

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void SendLinearColor(const FString& Address, FLinearColor Color);

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void SendString(const FString& Address, const FString& Value);

	void SendBundle(FOSCBundle& Bundle);
	void SendMultiArg(const FString& Address, const TArray<float>& Values);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TObjectPtr<UOSCClient> OSCClient;

	FString CurrentIP;
	int32 CurrentPort = 0;
};
