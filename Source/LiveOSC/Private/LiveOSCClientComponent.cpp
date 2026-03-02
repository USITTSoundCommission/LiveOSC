// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCClientComponent.h"
#include "OSCManager.h"
#include "OSCMessage.h"
#include "OSCAddress.h"
#include "OSCBundle.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogLiveOSCClient, Log, All);

ULiveOSCClientComponent::ULiveOSCClientComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void ULiveOSCClientComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Disconnect();
	Super::EndPlay(EndPlayReason);
}

void ULiveOSCClientComponent::Connect(const FString& IP, int32 Port)
{
	Disconnect();

	OSCClient = UOSCManager::CreateOSCClient(IP, Port, GetName(), this);

	if (!OSCClient)
	{
		UE_LOG(LogLiveOSCClient, Error, TEXT("Failed to create OSC Client targeting %s:%d"), *IP, Port);
		return;
	}

	if (!OSCClient->IsActive())
	{
		UE_LOG(LogLiveOSCClient, Warning,
			TEXT("OSC Client created for %s:%d but IsActive() is false — socket may have failed to bind. "
			     "Verify the port is not already in use."),
			*IP, Port);
	}

	CurrentIP = IP;
	CurrentPort = Port;
	UE_LOG(LogLiveOSCClient, Log, TEXT("OSC Client connected to %s:%d"), *IP, Port);
}

void ULiveOSCClientComponent::Disconnect()
{
	if (OSCClient)
	{
		OSCClient = nullptr;
		CurrentIP.Empty();
		CurrentPort = 0;
		UE_LOG(LogLiveOSCClient, Log, TEXT("OSC Client disconnected"));
	}
}

bool ULiveOSCClientComponent::IsConnected() const
{
	return OSCClient != nullptr && OSCClient->IsActive();
}

void ULiveOSCClientComponent::SendFloat(const FString& Address, float Value)
{
	if (!OSCClient || !OSCClient->IsActive())
	{
		return;
	}

	FOSCMessage Message;
	Message.SetAddress(UOSCManager::ConvertStringToOSCAddress(Address));
	UOSCManager::AddFloat(Message, Value);
	OSCClient->SendOSCMessage(Message);
}

void ULiveOSCClientComponent::SendInt(const FString& Address, int32 Value)
{
	if (!OSCClient || !OSCClient->IsActive()) { return; }

	FOSCMessage Message;
	Message.SetAddress(UOSCManager::ConvertStringToOSCAddress(Address));
	UOSCManager::AddInt32(Message, Value);
	OSCClient->SendOSCMessage(Message);
}

void ULiveOSCClientComponent::SendLinearColor(const FString& Address, FLinearColor Color)
{
	if (!OSCClient || !OSCClient->IsActive()) return;

	FOSCMessage Message;
	Message.SetAddress(UOSCManager::ConvertStringToOSCAddress(Address));
	UOSCManager::AddFloat(Message, Color.R);
	UOSCManager::AddFloat(Message, Color.G);
	UOSCManager::AddFloat(Message, Color.B);
	UOSCManager::AddFloat(Message, Color.A);
	OSCClient->SendOSCMessage(Message);
}

void ULiveOSCClientComponent::SendString(const FString& Address, const FString& Value)
{
	if (!OSCClient || !OSCClient->IsActive()) return;

	FOSCMessage Message;
	Message.SetAddress(UOSCManager::ConvertStringToOSCAddress(Address));
	UOSCManager::AddString(Message, Value);
	OSCClient->SendOSCMessage(Message);
}

void ULiveOSCClientComponent::SendBundle(FOSCBundle& Bundle)
{
	if (!OSCClient || !OSCClient->IsActive()) return;
	OSCClient->SendOSCBundle(Bundle);
}

void ULiveOSCClientComponent::SendMultiArg(const FString& Address, const TArray<float>& Values)
{
	if (!OSCClient || !OSCClient->IsActive() || Values.Num() == 0) return;

	FOSCMessage Message;
	Message.SetAddress(UOSCManager::ConvertStringToOSCAddress(Address));
	for (float V : Values)
	{
		UOSCManager::AddFloat(Message, V);
	}
	OSCClient->SendOSCMessage(Message);
}
