// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LiveOSCTypes.h"
#include "LiveOSCManagerActor.generated.h"

class ULiveOSCServerComponent;
class ULiveOSCClientComponent;
class ULiveOSCDispatcher;
class ULiveOSCTransmitter;

/**
 * ALiveOSCManagerActor
 *
 * Central coordinator for all LiveOSC functionality.  Place one in the level
 * (or let the editor panel spawn one automatically) and configure bindings
 * through the LiveOSC editor panel or the Details panel.
 *
 * Owns:
 *  - ULiveOSCServerComponent  — receives incoming OSC UDP packets
 *  - ULiveOSCClientComponent  — sends outgoing OSC UDP packets
 *  - ULiveOSCDispatcher       — routes incoming messages to Receive bindings
 *  - ULiveOSCTransmitter      — reads actor properties and sends Transmit bindings
 *
 * During PIE, BeginPlay wires up delegates and optionally auto-starts the
 * server and client.  In the editor (no PIE), transmit is driven by
 * FLiveOSCEditorTransmitTickable in the editor module.
 */
UCLASS(BlueprintType, Blueprintable, meta = (DisplayName = "LiveOSC Manager"))
class LIVEOSC_API ALiveOSCManagerActor : public AActor
{
	GENERATED_BODY()

public:
	ALiveOSCManagerActor();

	/** UDP receive configuration (listen IP, port, auto-start). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server", meta = (ShowOnlyInnerProperties))
	FLiveOSCServerConfig ServerConfig;

	/** UDP send configuration (target IP, port, auto-connect). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client", meta = (ShowOnlyInnerProperties))
	FLiveOSCClientConfig ClientConfig;

	/** All active OSC → Actor property mappings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Receive", meta = (TitleProperty = "Label"))
	TArray<FLiveOSCReceiveBinding> ReceiveBindings;

	/** All active Actor property → OSC mappings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Transmit", meta = (TitleProperty = "Label"))
	TArray<FLiveOSCTransmitBinding> TransmitBindings;

	/** Named bundle group configurations keyed by BundleGroup name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Transmit")
	TMap<FName, FLiveOSCTransmitBundleConfig> TransmitBundleConfigs;

	/** Ring buffer of recent OSC log entries (capped at MaxLogEntries). */
	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC|Log")
	TArray<FLiveOSCLogEntry> MessageLog;

	/** Receives incoming OSC UDP packets and fires OnMessageReceived. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCServerComponent> ServerComponent;

	/** Sends OSC UDP packets to the configured target. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCClientComponent> ClientComponent;

	/** Routes incoming OSC addresses to Receive bindings and applies values to actors. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCDispatcher> DispatcherComponent;

	/** Reads actor properties and transmits them as OSC messages on a per-binding interval. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LiveOSC|Components")
	TObjectPtr<ULiveOSCTransmitter> TransmitterComponent;

	/** Start listening for incoming OSC packets using ServerConfig. */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StartServer();

	/** Stop the OSC server and close the listen socket. */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Server")
	void StopServer();

	/** Returns true if the OSC server is currently listening. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Server")
	bool IsServerActive() const;

	/** Connect the OSC client to ClientConfig.TargetIP:TargetPort. */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void ConnectClient();

	/** Disconnect the OSC client and close the send socket. */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Client")
	void DisconnectClient();

	/** Returns true if the OSC client is connected and active. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "LiveOSC|Client")
	bool IsClientActive() const;

	/**
	 * Rebuild the internal address index for fast dispatch and the transmit
	 * address cache.  Call this after modifying ReceiveBindings or
	 * TransmitBindings at runtime.
	 */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC")
	void RebuildAddressCache();

	/**
	 * Drive one transmit frame.  Called by FLiveOSCEditorTransmitTickable in
	 * the editor and by TransmitterComponent::TickComponent during PIE/game.
	 */
	void ProcessOutgoingTransmit(float DeltaTime);

	/** Returns the most recent Count log entries (newest last). */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Log")
	TArray<FLiveOSCLogEntry> GetRecentLog(int32 Count = 5) const;

	/** Append an entry to the ring-buffer log, trimming to MaxLogEntries. */
	void AppendLog(const FLiveOSCLogEntry& Entry);

	/**
	 * Returns a snapshot of the current transmit values for all enabled
	 * bindings, formatted for display in the OSC Address Index panel.
	 * Each entry contains the resolved address, the mapped value, and the
	 * raw (pre-map) value.
	 */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Preview")
	TArray<FLiveOSCLogEntry> GetOutgoingPreviewData() const;

	/**
	 * Send a single float OSC message to Address immediately.
	 * Attempts to reconnect the client if not currently connected.
	 * Useful for testing connectivity from Blueprint or the console.
	 */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC|Debug")
	void SendTestMessage(const FString& Address = TEXT("/test"), float Value = 1.0f);

	/**
	 * Find the first ALiveOSCManagerActor in WorldContextObject's world.
	 * Spawns a new one if none exists.
	 */
	UFUNCTION(BlueprintCallable, Category = "LiveOSC", meta = (WorldContext = "WorldContextObject"))
	static ALiveOSCManagerActor* GetOrSpawnManager(UObject* WorldContextObject);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Maximum number of entries retained in MessageLog before oldest are dropped. */
	static constexpr int32 MaxLogEntries = 200;

	/** Bound to ServerComponent::OnMessageReceived; forwards to the Dispatcher. */
	UFUNCTION()
	void OnOSCMessageReceived(const FString& Address, float Value);
};
