// Copyright (c) LiveOSC Contributors. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Materials/MaterialParameterCollection.h"
#include "LiveOSCTypes.generated.h"

// ─────────────────────────────────────────────────────────────────────────────
//  Enum: which actor property an OSC binding drives
// ─────────────────────────────────────────────────────────────────────────────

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

	GenericProperty         UMETA(DisplayName = "Generic Property"),
};


UENUM(BlueprintType)
enum class ELiveOSCBundleMode : uint8
{
	MultiMessage   UMETA(DisplayName = "Multi-Message Bundle"),
	MultiArg       UMETA(DisplayName = "Multi-Arg (Single Address)"),
};


// ─────────────────────────────────────────────────────────────────────────────
//  Struct: optional float remapping (InMin..InMax → OutMin..OutMax)
// ─────────────────────────────────────────────────────────────────────────────

USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCRangeMap
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float InMin = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float InMax = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float OutMin = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range",
		meta = (EditCondition = "bEnabled"))
	float OutMax = 1.f;

	/** When true and bEnabled=true, clamp result to [OutMin, OutMax]. Ignored when mapping is disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Range")
	bool bClampOutput = false;

	float Apply(float RawValue) const;
};


// ─────────────────────────────────────────────────────────────────────────────
//  Struct: one receive binding
// ─────────────────────────────────────────────────────────────────────────────

USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCReceiveBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CustomOSCAddress;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<AActor> TargetActor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CachedActorLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	ELiveOSCTargetProperty TargetProperty = ELiveOSCTargetProperty::LightIntensity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<UMaterialParameterCollection> MPCAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FName MPCParameterName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString PropertyPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FLiveOSCRangeMap RangeMap;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	bool bEnabled = true;

	FString GetResolvedAddress() const;
};


// ─────────────────────────────────────────────────────────────────────────────
//  Struct: one transmit binding
// ─────────────────────────────────────────────────────────────────────────────

USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCTransmitBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CustomOSCAddress;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<AActor> TargetActor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CachedActorLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	ELiveOSCTargetProperty TargetProperty = ELiveOSCTargetProperty::LightIntensity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	TSoftObjectPtr<UMaterialParameterCollection> MPCAsset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FName MPCParameterName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString PropertyPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	bool bTransmitOnlyOnChange = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC",
		meta = (ClampMin = "0.0"))
	float TransmitIntervalSeconds = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FName BundleGroup;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FLiveOSCRangeMap OutRangeMap;

	float TimeSinceLastSend = 0.f;
	float LastTransmittedValue = -1e30f;

	FString GetResolvedAddress() const;
};


USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCTransmitBundleConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	ELiveOSCBundleMode Mode = ELiveOSCBundleMode::MultiMessage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC")
	FString CustomAddress;
};


USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCLogEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString Timestamp;

	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString Direction;

	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString Address;

	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString ValueStr;

	UPROPERTY(BlueprintReadOnly, Category = "LiveOSC")
	FString RawValueStr;
};


USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCServerConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server")
	FString ListenIP = TEXT("0.0.0.0");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server",
		meta = (ClampMin = "1024", ClampMax = "65535"))
	int32 ListenPort = 8000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Server")
	bool bAutoStartOnBeginPlay = true;
};


USTRUCT(BlueprintType)
struct LIVEOSC_API FLiveOSCClientConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client")
	FString TargetIP = TEXT("127.0.0.1");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client",
		meta = (ClampMin = "1024", ClampMax = "65535"))
	int32 TargetPort = 9000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LiveOSC|Client")
	bool bAutoConnectOnBeginPlay = true;
};
