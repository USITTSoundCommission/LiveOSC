// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LiveOSCTypes.h"
#include "LiveOSCManagerActor.generated.h"

class ULiveOSCServerComponent;
class ULiveOSCClientComponent;
class ULiveOSCDispatcher;
class ULiveOSCTransmitter;

UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "LiveOSC Manager"))
class LIVEOSC_API ALiveOSCManagerActor : public AActor
{
	GENERATED_BODY()

public:
	ALiveOSCManagerActor();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server", meta = (ShowOnlyInnerProperties))
	FLiveOSCServerConfig ServerConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client", meta = (ShowOnlyInnerProperties))
	FLiveOSCClientConfig ClientConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Receive", meta = (TitleProperty = "Label"))
	TArray<FLiveOSCReceiveBinding> ReceiveBindings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Transmit", meta = (TitleProperty = "Label"))
	TArray<FLiveOSCTransmitBinding> TransmitBindings;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Transmit")
	TMap<FName, FLiveOSCTransmitBundleConfig> TransmitBundleConfigs;

	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC|Log")
	TArray<FLiveOSCLogEntry> MessageLog;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCServerComponent> ServerComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCClientComponent> ClientComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCDispatcher> DispatcherComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCTransmitter> TransmitterComponent;

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StartServer();

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StopServer();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	bool IsServerActive() const;

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void ConnectClient();

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void DisconnectClient();

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Client")
	bool IsClientActive() const;

	UFUNCTION(BlueprintCallable, Category = "LiveOSC")
	void RebuildAddressCache();

	void ProcessOutgoingTransmit(float DeltaTime);

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Log")
	TArray<FLiveOSCLogEntry> GetRecentLog(int32 Count = 5) const;

	void AppendLog(const FLiveOSCLogEntry& Entry);

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Preview")
	TArray<FLiveOSCLogEntry> GetOutgoingPreviewData() const;

	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Debug")
	void SendTestMessage(const FString& Address = TEXT("/test"), float Value = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "LiveOSC", meta = (WorldContext = "WorldContextObject"))
	static ALiveOSCManagerActor* GetOrSpawnManager(UObject* WorldContextObject);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	static constexpr int32 MaxLogEntries = 200;

	UFUNCTION()
	void OnOSCMessageReceived(const FString& Address, float Value);
};
