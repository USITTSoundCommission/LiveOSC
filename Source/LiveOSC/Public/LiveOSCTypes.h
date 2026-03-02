// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialParameterCollection.h"
#include "LiveOSCTypes.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
//  Enum: which actor property an OSC binding drives
// ─────────────────────────────────────────────────────────────────────────────

/** Identifies the actor or component property that a binding reads from or writes to. */
UENUM(BlueprintType)
enum class ELiveOSCTargetProperty : uint8
{
	LightIntensity          UMETA(DisplayName = "Light Intensity"),
	LightColorR             UMETA(DisplayName = "Light Color R"),
	LightColorG             UMETA(DisplayName = "Light Color G"),
	LightColorB             UMETA(DisplayName = "Light Color B"),
	LightTemperature        UMETA(DisplayName = "Light Temperature"),

	TransformLocationX      UMETA(DisplayName = "Location X"),
	TransformLocationY      UMETA(DisplayName = "Location Y"),
	TransformLocationZ      UMETA(DisplayName = "Location Z"),
	TransformRotationPitch  UMETA(DisplayName = "Rotation Pitch"),
	TransformRotationYaw    UMETA(DisplayName = "Rotation Yaw"),
	TransformRotationRoll   UMETA(DisplayName = "Rotation Roll"),
	TransformScaleX         UMETA(DisplayName = "Scale X"),
	TransformScaleY         UMETA(DisplayName = "Scale Y"),
	TransformScaleZ         UMETA(DisplayName = "Scale Z"),

	AudioVolume             UMETA(DisplayName = "Audio Volume"),
	AudioPitch              UMETA(DisplayName = "Audio Pitch"),

	MPCScalar               UMETA(DisplayName = "MPC Scalar Parameter"),
	MPCVectorR              UMETA(DisplayName = "MPC Vector R"),
	MPCVectorG              UMETA(DisplayName = "MPC Vector G"),
	MPCVectorB              UMETA(DisplayName = "MPC Vector B"),
	MPCVectorA              UMETA(DisplayName = "MPC Vector A"),

	PPBloomIntensity        UMETA(DisplayName = "PP Bloom Intensity"),
	PPExposureCompensation  UMETA(DisplayName = "PP Exposure Compensation"),
	PPVignetteIntensity     UMETA(DisplayName = "PP Vignette Intensity"),
	PPMotionBlurAmount      UMETA(DisplayName = "PP Motion Blur Amount"),

	/** Resolve any float-compatible property via dot-separated path (e.g. "RootComponent.RelativeLocation.X"). */
	GenericProperty         UMETA(DisplayName = "Generic Property"),
};


/** Controls how a bundle group sends its messages. */
UENUM(BlueprintType)
enum class ELiveOSCBundleMode : uint8
{
	/** Each binding in the group is sent as a separate OSC message inside one OSC bundle packet. */
	MultiMessage   UMETA(DisplayName = "Multi-Message Bundle"),
	/** All binding values are packed as multiple float arguments on a single OSC address. */
	MultiArg       UMETA(DisplayName = "Multi-Arg (Single Address)"),
};


// ─────────────────────────────────────────────────────────────────────────────
//  Struct: optional float remapping (InMin..InMax → OutMin..OutMax)
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Optional linear remapping applied to a float value before it is written to
 * an actor property (RX) or sent over OSC (TX).
 *
 * When bEnabled is false, Apply() returns the raw value unchanged.
 * When bEnabled is true, the value is linearly mapped from [InMin, InMax] to
 * [OutMin, OutMax].  If bClampOutput is also true, the result is clamped to
 * the output range.
 */
USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCRangeMap
{
	GENERATED_BODY()

	/** When false, Apply() is a no-op and returns the raw value unchanged. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range")
	bool bEnabled = false;

	/** Lower bound of the expected input range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float InMin = 0.f;

	/** Upper bound of the expected input range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float InMax = 1.f;

	/** Lower bound of the desired output range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float OutMin = 0.f;

	/** Upper bound of the desired output range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float OutMax = 1.f;

	/** When true and bEnabled=true, clamp result to [OutMin, OutMax]. Ignored when mapping is disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range")
	bool bClampOutput = false;

	/** Apply the range mapping to RawValue. Returns RawValue unchanged when bEnabled is false. */
	float Apply(float RawValue) const;
};


// ─────────────────────────────────────────────────────────────────────────────
//  Struct: one receive binding
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Describes a single OSC → Actor property mapping.
 *
 * When an incoming OSC message matches GetResolvedAddress(), the float value
 * is passed through RangeMap and then written to the specified property on
 * TargetActor.
 */
USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCReceiveBinding
{
	GENERATED_BODY()

	/** Human-readable display name shown in the editor panel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString Label;

	/**
	 * Override OSC address for this binding.
	 * When empty the address is auto-generated as /ActorLabel/PropertyName.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CustomOSCAddress;

	/** The actor whose property this binding drives. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<AActor> TargetActor;

	/**
	 * Cached label of TargetActor used for actor resolution when the soft
	 * pointer cannot be resolved in the current world (e.g. after PIE restart).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CachedActorLabel;

	/** Which property on TargetActor is driven by this binding. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	ELiveOSCTargetProperty TargetProperty = ELiveOSCTargetProperty::LightIntensity;

	/** Material Parameter Collection asset. Required when TargetProperty is an MPC type. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<UMaterialParameterCollection> MPCAsset;

	/** Parameter name within MPCAsset. Required when TargetProperty is an MPC type. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FName MPCParameterName;

	/**
	 * Dot-separated property path used when TargetProperty is GenericProperty.
	 * Example: "RootComponent.RelativeLocation.X"
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString PropertyPath;

	/** Optional linear remapping applied to the incoming float before writing to the actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FLiveOSCRangeMap RangeMap;

	/** When false, incoming messages matching this binding's address are ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	bool bEnabled = true;

	/** Returns CustomOSCAddress if set, otherwise auto-generates /ActorLabel/PropertyName. */
	FString GetResolvedAddress() const;
};


// ─────────────────────────────────────────────────────────────────────────────
//  Struct: one transmit binding
// ─────────────────────────────────────────────────────────────────────────────

/**
 * Describes a single Actor property → OSC mapping.
 *
 * Each tick (or at TransmitIntervalSeconds), the property value is read from
 * TargetActor, passed through OutRangeMap, and sent to the OSC target address.
 * Bindings sharing the same non-empty BundleGroup are batched together.
 */
USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCTransmitBinding
{
	GENERATED_BODY()

	/** Human-readable display name shown in the editor panel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString Label;

	/**
	 * Override OSC address for this binding.
	 * When empty the address is auto-generated as /ActorLabel/PropertyName.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CustomOSCAddress;

	/** The actor whose property this binding reads. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<AActor> TargetActor;

	/**
	 * Cached label of TargetActor used for actor resolution when the soft
	 * pointer cannot be resolved in the current world.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CachedActorLabel;

	/** Which property on TargetActor this binding reads. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	ELiveOSCTargetProperty TargetProperty = ELiveOSCTargetProperty::LightIntensity;

	/** Material Parameter Collection asset. Required when TargetProperty is an MPC type. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<UMaterialParameterCollection> MPCAsset;

	/** Parameter name within MPCAsset. Required when TargetProperty is an MPC type. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FName MPCParameterName;

	/**
	 * Dot-separated property path used when TargetProperty is GenericProperty.
	 * Example: "RootComponent.RelativeLocation.X"
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString PropertyPath;

	/**
	 * When true, a message is only sent if the value has changed since the
	 * last transmission. TransmitIntervalSeconds still acts as a minimum
	 * re-sample rate even in this mode.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	bool bTransmitOnlyOnChange = false;

	/**
	 * Minimum time in seconds between transmissions.
	 * Set to 0 to transmit every frame. Applies in both continuous and
	 * change-only modes.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC",
		meta = (ClampMin = "0.0"))
	float TransmitIntervalSeconds = 0.1f;

	/**
	 * Optional name of a bundle group this binding belongs to.
	 * All enabled bindings with the same non-empty BundleGroup are
	 * sent together in one OSC bundle or multi-arg message each interval.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FName BundleGroup;

	/** When false, this binding is skipped during transmit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	bool bEnabled = true;

	/** Optional linear remapping applied to the property value before sending over OSC. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FLiveOSCRangeMap OutRangeMap;

	/** Accumulated time since the last successful send. Managed by ULiveOSCTransmitter. */
	float TimeSinceLastSend = 0.f;
	/** Last value successfully transmitted. Used for change detection. */
	float LastTransmittedValue = -1e30f;

	/** Returns CustomOSCAddress if set, otherwise auto-generates /ActorLabel/PropertyName. */
	FString GetResolvedAddress() const;
};


/**
 * Named configuration for a transmit bundle group.
 * Stored in ALiveOSCManagerActor::TransmitBundleConfigs keyed by bundle group name.
 */
USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCTransmitBundleConfig
{
	GENERATED_BODY()

	/** Human-readable label for this bundle group. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString Label;

	/** Whether bindings are sent as individual messages in one bundle or as a single multi-arg message. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	ELiveOSCBundleMode Mode = ELiveOSCBundleMode::MultiMessage;

	/**
	 * OSC address used for MultiArg mode.
	 * Ignored for MultiMessage bundles (each binding uses its own resolved address).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CustomAddress;
};


/** A single entry in the LiveOSC message log. */
USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCLogEntry
{
	GENERATED_BODY()

	/** Wall-clock time of the event formatted as HH:MM:SS. */
	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString Timestamp;

	/** "IN" for received messages, "OUT" for transmitted, "PREVIEW" for preview data. */
	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString Direction;

	/** OSC address of the message. */
	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString Address;

	/** Mapped (post-range-map) value as a display string. */
	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString ValueStr;

	/** Raw (pre-range-map) value as a display string. Empty when no mapping is active. */
	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString RawValueStr;
};


/** UDP receive configuration for the OSC server. */
USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCServerConfig
{
	GENERATED_BODY()

	/** IP address the OSC server binds to. Use "0.0.0.0" to listen on all interfaces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server")
	FString ListenIP = TEXT("0.0.0.0");

	/** UDP port the OSC server listens on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server",
		meta = (ClampMin = "1024", ClampMax = "65535"))
	int32 ListenPort = 8000;

	/** When true, the OSC server starts automatically on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server")
	bool bAutoStartOnBeginPlay = true;
};


/** UDP send configuration for the OSC client. */
USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCClientConfig
{
	GENERATED_BODY()

	/** IP address of the OSC target (e.g. lighting console or another application). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client")
	FString TargetIP = TEXT("127.0.0.1");

	/** UDP port of the OSC target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client",
		meta = (ClampMin = "1024", ClampMax = "65535"))
	int32 TargetPort = 9000;

	/** When true, the OSC client connects automatically on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client")
	bool bAutoConnectOnBeginPlay = true;
};
