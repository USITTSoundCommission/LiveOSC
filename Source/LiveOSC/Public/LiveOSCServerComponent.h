// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OSCServer.h"
#include "OSCMessage.h"
#include "LiveOSCServerComponent.generated.h"

/** Fired when a valid single-float OSC message is received. Address is the OSC path; Value is the first float argument. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLiveOSCMessageReceived, const FString&, Address, float, Value);

/**
 * ULiveOSCServerComponent
 *
 * Wraps the Unreal Engine OSC plugin's UOSCServer to receive incoming UDP
 * packets and expose them as a Blueprint-assignable delegate.
 *
 * Only the first float argument of each message is forwarded; multi-argument
 * or non-float messages are silently ignored.
 *
 * Owned by ALiveOSCManagerActor.  Do not tick — event-driven via OSC callbacks.
 */
UCLASS(BlueprintType, ClassGroup = "LiveOSC",
	meta = (BlueprintSpawnableComponent, DisplayName = "LiveOSC Server Component"))
class LIVEOSC_API ULiveOSCServerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	ULiveOSCServerComponent();

	/** Broadcast when a single-float OSC message arrives. Bind here to process incoming data. */
	UPROPERTY(BlueprintAssignable, Category = "LiveOSC|Server")
	FOnLiveOSCMessageReceived OnMessageReceived;

	/** Open a UDP socket and begin listening on the given IP and port. Closes any previously open socket first. */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StartListening(const FString& IP, int32 Port);

	/** Close the UDP socket and stop receiving messages. */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StopListening();

	/** Returns true if the server socket is currently open and listening. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	bool IsListening() const;

	/** Returns the UDP port currently being listened on (0 if not listening). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	int32 GetListenPort() const { return CurrentPort; }

	/** Returns the IP address currently being listened on. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	FString GetListenIP() const { return CurrentIP; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Underlying UE OSC server object. */
	UPROPERTY()
	TObjectPtr<UOSCServer> OSCServer;

	/** IP address the server is bound to. */
	FString CurrentIP;
	/** Port the server is listening on. */
	int32 CurrentPort = 0;

	/** Callback from UOSCServer; extracts the first float and fires OnMessageReceived. */
	void HandleOSCMessage(const FOSCMessage& Message, const FString& IPAddress, uint16 Port);
};
