// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OSCServer.h"
#include "OSCMessage.h"
#include "LiveOSCServerComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLiveOSCMessageReceived, const FString&, Address, float, Value);

UCLASS(BlueprintType, ClassGroup = "LiveOSC",
	meta = (BlueprintSpawnableComponent, DisplayName = "LiveOSC Server Component"))
class LIVEOSC_API ULiveOSCServerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveOSCServerComponent();

	UPROPERTY(BlueprintAssignable, Category = "LiveOSC|Server")
	FOnLiveOSCMessageReceived OnMessageReceived;

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StartListening(const FString& IP, int32 Port);

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StopListening();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	bool IsListening() const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	int32 GetListenPort() const { return CurrentPort; }

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	FString GetListenIP() const { return CurrentIP; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY()
	TObjectPtr<UOSCServer> OSCServer;

	FString CurrentIP;
	int32 CurrentPort = 0;

	void HandleOSCMessage(const FOSCMessage& Message, const FString& IPAddress, uint16 Port);
};
