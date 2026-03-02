// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCManagerActor.h"
#include "LiveOSCActorUtils.h"
#include "LiveOSCServerComponent.h"
#include "LiveOSCClientComponent.h"
#include "LiveOSCDispatcher.h"
#include "LiveOSCTransmitter.h"
#include "EngineUtils.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogLiveOSCManager, Log, All);

ALiveOSCManagerActor::ALiveOSCManagerActor()
{
	PrimaryActorTick.bCanEverTick = false;

	ServerComponent = CreateDefaultSubobject<ULiveOSCServerComponent>(TEXT("ServerComponent"));
	ClientComponent = CreateDefaultSubobject<ULiveOSCClientComponent>(TEXT("ClientComponent"));
	DispatcherComponent = CreateDefaultSubobject<ULiveOSCDispatcher>(TEXT("DispatcherComponent"));
	TransmitterComponent = CreateDefaultSubobject<ULiveOSCTransmitter>(TEXT("TransmitterComponent"));

	TransmitterComponent->SetClientComponent(ClientComponent);
}

void ALiveOSCManagerActor::BeginPlay()
{
	Super::BeginPlay();

	ServerComponent->OnMessageReceived.AddDynamic(this, &ALiveOSCManagerActor::OnOSCMessageReceived);
	TransmitterComponent->SetClientComponent(ClientComponent);
	RebuildAddressCache();

	if (ServerConfig.bAutoStartOnBeginPlay)
	{
		StartServer();
	}
	if (ClientConfig.bAutoConnectOnBeginPlay)
	{
		ConnectClient();
	}
}

void ALiveOSCManagerActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopServer();
	DisconnectClient();
	Super::EndPlay(EndPlayReason);
}

void ALiveOSCManagerActor::StartServer()
{
	ServerComponent->StartListening(ServerConfig.ListenIP, ServerConfig.ListenPort);
}

void ALiveOSCManagerActor::StopServer()
{
	ServerComponent->StopListening();
}

bool ALiveOSCManagerActor::IsServerActive() const
{
	return ServerComponent->IsListening();
}

void ALiveOSCManagerActor::ConnectClient()
{
	ClientComponent->Connect(ClientConfig.TargetIP, ClientConfig.TargetPort);
}

void ALiveOSCManagerActor::DisconnectClient()
{
	ClientComponent->Disconnect();
}

bool ALiveOSCManagerActor::IsClientActive() const
{
	return ClientComponent->IsConnected();
}

void ALiveOSCManagerActor::ProcessOutgoingTransmit(float DeltaTime)
{
	if (TransmitterComponent)
	{
		TransmitterComponent->ProcessFrame(DeltaTime);
	}
}

void ALiveOSCManagerActor::RebuildAddressCache()
{
	if (!DispatcherComponent || !TransmitterComponent)
	{
		UE_LOG(LogLiveOSCManager, Warning, TEXT("RebuildAddressCache: missing Dispatcher or Transmitter component"));
		return;
	}
	for (FLiveOSCReceiveBinding& B : ReceiveBindings)
	{
		if (AActor* A = B.TargetActor.Get())
		{
			if (B.CachedActorLabel.IsEmpty())
			{
				B.CachedActorLabel = LiveOSC_GetActorLabel(A);
			}
		}
	}
	DispatcherComponent->RebuildAddressIndex(ReceiveBindings);
	TransmitterComponent->RebuildAddressCache(TransmitBindings);

	UE_LOG(LogLiveOSCManager, Log, TEXT("RebuildAddressCache: %d receive, %d transmit bindings"), ReceiveBindings.Num(), TransmitBindings.Num());
}

void ALiveOSCManagerActor::OnOSCMessageReceived(const FString& Address, float Value)
{
	DispatcherComponent->Dispatch(Address, Value, ReceiveBindings);
}

void ALiveOSCManagerActor::AppendLog(const FLiveOSCLogEntry& Entry)
{
	MessageLog.Add(Entry);
	if (MessageLog.Num() > MaxLogEntries)
	{
#if ENGINE_MINOR_VERSION >= 5
		MessageLog.RemoveAt(0, MessageLog.Num() - MaxLogEntries, EAllowShrinking::No);
#else
		MessageLog.RemoveAt(0, MessageLog.Num() - MaxLogEntries, false);
#endif
	}
}

TArray<FLiveOSCLogEntry> ALiveOSCManagerActor::GetRecentLog(int32 Count) const
{
	Count = FMath::Clamp(Count, 0, MessageLog.Num());
	const int32 StartIdx = MessageLog.Num() - Count;
	return TArray<FLiveOSCLogEntry>(MessageLog.GetData() + StartIdx, Count);
}

TArray<FLiveOSCLogEntry> ALiveOSCManagerActor::GetOutgoingPreviewData() const
{
	TArray<FLiveOSCLogEntry> Result;
	if (!TransmitterComponent) return Result;

	TArray<TPair<FString, TArray<float>>> AddressToValues, RawValues;
	TransmitterComponent->GetPreviewData(TransmitBindings, TransmitBundleConfigs, AddressToValues, &RawValues);

	for (int32 Idx = 0; Idx < AddressToValues.Num(); ++Idx)
	{
		const TPair<FString, TArray<float>>& Pair = AddressToValues[Idx];
		FLiveOSCLogEntry Entry;
		Entry.Timestamp = FDateTime::Now().ToString(TEXT("%H:%M:%S"));
		Entry.Direction = TEXT("PREVIEW");
		Entry.Address = Pair.Key;
		if (Pair.Value.Num() == 1)
		{
			Entry.ValueStr = FString::SanitizeFloat(Pair.Value[0]);
		}
		else
		{
			FString ValuesStr;
			for (int32 i = 0; i < Pair.Value.Num(); ++i)
			{
				if (i > 0) ValuesStr += TEXT(", ");
				ValuesStr += FString::SanitizeFloat(Pair.Value[i]);
			}
			Entry.ValueStr = FString::Printf(TEXT("[%s]"), *ValuesStr);
		}
		if (Idx < RawValues.Num() && RawValues[Idx].Key == Pair.Key)
		{
			if (RawValues[Idx].Value.Num() == 1)
			{
				Entry.RawValueStr = FString::SanitizeFloat(RawValues[Idx].Value[0]);
			}
			else if (RawValues[Idx].Value.Num() > 1)
			{
				FString RawStr;
				for (int32 i = 0; i < RawValues[Idx].Value.Num(); ++i)
				{
					if (i > 0) RawStr += TEXT(", ");
					RawStr += FString::SanitizeFloat(RawValues[Idx].Value[i]);
				}
				Entry.RawValueStr = FString::Printf(TEXT("[%s]"), *RawStr);
			}
		}
		Result.Add(Entry);
	}
	return Result;
}

void ALiveOSCManagerActor::SendTestMessage(const FString& Address, float Value)
{
	if (!ClientComponent->IsConnected())
	{
		UE_LOG(LogLiveOSCManager, Warning,
			TEXT("SendTestMessage: Client is not connected. Attempting reconnect to %s:%d..."),
			*ClientConfig.TargetIP, ClientConfig.TargetPort);
		ConnectClient();
	}

	if (ClientComponent->IsConnected())
	{
		ClientComponent->SendFloat(Address, Value);
		UE_LOG(LogLiveOSCManager, Log,
			TEXT("SendTestMessage: Sent '%s' = %.4f to %s:%d"),
			*Address, Value, *ClientConfig.TargetIP, ClientConfig.TargetPort);
	}
	else
	{
		UE_LOG(LogLiveOSCManager, Error,
			TEXT("SendTestMessage: Still not connected after reconnect attempt. "
			     "Check TargetIP/Port and that the OSC plugin is enabled in the project."));
	}
}

ALiveOSCManagerActor* ALiveOSCManagerActor::GetOrSpawnManager(UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		UE_LOG(LogLiveOSCManager, Warning, TEXT("GetOrSpawnManager: null WorldContextObject"));
		return nullptr;
	}

	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World) return nullptr;

	for (TActorIterator<ALiveOSCManagerActor> It(World); It; ++It)
	{
		return *It;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ALiveOSCManagerActor* Manager = World->SpawnActor<ALiveOSCManagerActor>(
		ALiveOSCManagerActor::StaticClass(),
		FTransform::Identity,
		Params);

	if (Manager)
	{
#if WITH_EDITOR
		Manager->SetActorLabel(TEXT("LiveOSCManager"));
#endif
		UE_LOG(LogLiveOSCManager, Log, TEXT("Spawned new LiveOSCManager in world '%s'"), *World->GetName());
	}

	return Manager;
}
