// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

#include "LiveOSCPropertyResolver.h"
#include "UObject/UnrealType.h"
#include "UObject/Class.h"
#include "GameFramework/Actor.h"
#include "Components/ActorComponent.h"
#include "Components/SceneComponent.h"
#include "Math/UnrealMathUtility.h"

namespace LiveOSCPropertyResolver
{

static UObject* FindComponentByName(AActor* Actor, const FString& CompName)
{
	if (!IsValid(Actor)) return nullptr;
	TArray<UActorComponent*> Comps;
	Actor->GetComponents(Comps);
	for (UActorComponent* Comp : Comps)
	{
		if (IsValid(Comp) && Comp->GetName() == CompName)
		{
			return Comp;
		}
	}
	return nullptr;
}

static void SplitPath(const FString& Path, TArray<FString>& OutSegments)
{
	OutSegments.Empty();
	Path.ParseIntoArray(OutSegments, TEXT("."), true);
	for (FString& S : OutSegments)
	{
		S = S.TrimStartAndEnd();
	}
}

static FProperty* FindPropertyInStruct(UStruct* Struct, const FString& Name)
{
	for (TFieldIterator<FProperty> It(Struct, EFieldIteratorFlags::IncludeSuper); It; ++It)
	{
		if (It->GetName() == Name)
		{
			return *It;
		}
	}
	return nullptr;
}

static bool IsNumericProperty(FProperty* Prop)
{
	return CastField<FFloatProperty>(Prop) || CastField<FDoubleProperty>(Prop) ||
		CastField<FIntProperty>(Prop) || CastField<FInt8Property>(Prop) ||
		CastField<FInt16Property>(Prop) || CastField<FInt64Property>(Prop) ||
		CastField<FByteProperty>(Prop) || CastField<FBoolProperty>(Prop);
}

static float ReadNumericAsFloat(FProperty* Prop, const void* Container)
{
	if (FFloatProperty* F = CastField<FFloatProperty>(Prop))
	{
		const float* Ptr = F->ContainerPtrToValuePtr<float>(Container);
		return Ptr ? *Ptr : 0.f;
	}
	if (FDoubleProperty* D = CastField<FDoubleProperty>(Prop))
	{
		const double* Ptr = D->ContainerPtrToValuePtr<double>(Container);
		return Ptr ? static_cast<float>(*Ptr) : 0.f;
	}
	if (FIntProperty* I = CastField<FIntProperty>(Prop))
	{
		const int32* Ptr = I->ContainerPtrToValuePtr<int32>(Container);
		return Ptr ? static_cast<float>(*Ptr) : 0.f;
	}
	if (FInt8Property* I8 = CastField<FInt8Property>(Prop))
	{
		const int8* Ptr = I8->ContainerPtrToValuePtr<int8>(Container);
		return Ptr ? static_cast<float>(*Ptr) : 0.f;
	}
	if (FInt16Property* I16 = CastField<FInt16Property>(Prop))
	{
		const int16* Ptr = I16->ContainerPtrToValuePtr<int16>(Container);
		return Ptr ? static_cast<float>(*Ptr) : 0.f;
	}
	if (FInt64Property* I64 = CastField<FInt64Property>(Prop))
	{
		const int64* Ptr = I64->ContainerPtrToValuePtr<int64>(Container);
		return Ptr ? static_cast<float>(*Ptr) : 0.f;
	}
	if (FByteProperty* B = CastField<FByteProperty>(Prop))
	{
		const uint8* Ptr = B->ContainerPtrToValuePtr<uint8>(Container);
		return Ptr ? static_cast<float>(*Ptr) : 0.f;
	}
	if (FBoolProperty* Bool = CastField<FBoolProperty>(Prop))
	{
		return Bool->GetPropertyValue_InContainer(Container) ? 1.f : 0.f;
	}
	return 0.f;
}

static bool WriteFloatToNumeric(FProperty* Prop, void* Container, float Value)
{
	if (FFloatProperty* F = CastField<FFloatProperty>(Prop))
	{
		float* Ptr = F->ContainerPtrToValuePtr<float>(Container);
		if (Ptr) { *Ptr = Value; return true; }
	}
	else if (FDoubleProperty* D = CastField<FDoubleProperty>(Prop))
	{
		double* Ptr = D->ContainerPtrToValuePtr<double>(Container);
		if (Ptr) { *Ptr = static_cast<double>(Value); return true; }
	}
	else if (FIntProperty* I = CastField<FIntProperty>(Prop))
	{
		int32* Ptr = I->ContainerPtrToValuePtr<int32>(Container);
		if (Ptr) { *Ptr = FMath::RoundToInt(Value); return true; }
	}
	else if (FInt8Property* I8 = CastField<FInt8Property>(Prop))
	{
		int8* Ptr = I8->ContainerPtrToValuePtr<int8>(Container);
		if (Ptr) { *Ptr = static_cast<int8>(FMath::Clamp(FMath::RoundToInt(Value), -128, 127)); return true; }
	}
	else if (FInt16Property* I16 = CastField<FInt16Property>(Prop))
	{
		int16* Ptr = I16->ContainerPtrToValuePtr<int16>(Container);
		if (Ptr) { *Ptr = static_cast<int16>(FMath::Clamp(FMath::RoundToInt(Value), -32768, 32767)); return true; }
	}
	else if (FInt64Property* I64 = CastField<FInt64Property>(Prop))
	{
		int64* Ptr = I64->ContainerPtrToValuePtr<int64>(Container);
		if (Ptr) { *Ptr = static_cast<int64>(FMath::RoundToInt(Value)); return true; }
	}
	else if (FByteProperty* B = CastField<FByteProperty>(Prop))
	{
		uint8* Ptr = B->ContainerPtrToValuePtr<uint8>(Container);
		if (Ptr) { *Ptr = static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value), 0, 255)); return true; }
	}
	else if (FBoolProperty* Bool = CastField<FBoolProperty>(Prop))
	{
		Bool->SetPropertyValue_InContainer(Container, Value >= 0.5f);
		return true;
	}
	return false;
}

static bool ResolveAndGetFloat(void* Container, UStruct* Struct, const TArray<FString>& Segments, int32 StartIdx, float& OutValue)
{
	if (StartIdx >= Segments.Num() || !Container || !Struct) return false;

	const FString& Seg = Segments[StartIdx];
	FProperty* Prop = FindPropertyInStruct(Struct, Seg);
	if (!Prop) return false;

	if (StartIdx == Segments.Num() - 1)
	{
		if (!IsNumericProperty(Prop)) return false;
		OutValue = ReadNumericAsFloat(Prop, Container);
		return true;
	}

	if (FStructProperty* SP = CastField<FStructProperty>(Prop))
	{
		void* StructAddr = SP->ContainerPtrToValuePtr<void>(Container);
		return ResolveAndGetFloat(StructAddr, SP->Struct, Segments, StartIdx + 1, OutValue);
	}
	if (FObjectProperty* OP = CastField<FObjectProperty>(Prop))
	{
		UObject* Obj = OP->GetObjectPropertyValue(OP->ContainerPtrToValuePtr<void>(Container));
		if (!IsValid(Obj)) return false;
		return ResolveAndGetFloat(Obj, Obj->GetClass(), Segments, StartIdx + 1, OutValue);
	}
	return false;
}

static bool ResolveAndSetFloat(void* Container, UStruct* Struct, const TArray<FString>& Segments, int32 StartIdx, float Value)
{
	if (StartIdx >= Segments.Num() || !Container || !Struct) return false;

	const FString& Seg = Segments[StartIdx];
	FProperty* Prop = FindPropertyInStruct(Struct, Seg);
	if (!Prop) return false;

	if (StartIdx == Segments.Num() - 1)
	{
		if (!IsNumericProperty(Prop)) return false;
		return WriteFloatToNumeric(Prop, Container, Value);
	}

	if (FStructProperty* SP = CastField<FStructProperty>(Prop))
	{
		void* StructAddr = SP->ContainerPtrToValuePtr<void>(Container);
		return ResolveAndSetFloat(StructAddr, SP->Struct, Segments, StartIdx + 1, Value);
	}
	if (FObjectProperty* OP = CastField<FObjectProperty>(Prop))
	{
		UObject* Obj = OP->GetObjectPropertyValue(OP->ContainerPtrToValuePtr<void>(Container));
		if (!IsValid(Obj)) return false;
		return ResolveAndSetFloat(Obj, Obj->GetClass(), Segments, StartIdx + 1, Value);
	}
	return false;
}

bool GetFloat(UObject* Root, const FString& Path, float& OutValue)
{
	if (!IsValid(Root) || Path.IsEmpty()) return false;

	TArray<FString> Segments;
	SplitPath(Path, Segments);
	if (Segments.Num() == 0) return false;

	UObject* ResolveRoot = Root;
	TArray<FString> ResolveSegments = Segments;

	AActor* Actor = Cast<AActor>(Root);
	if (Actor && Segments.Num() > 1)
	{
		UObject* Comp = nullptr;
		if (Segments[0] == TEXT("RootComponent"))
		{
			USceneComponent* RootComp = Actor->GetRootComponent();
			if (RootComp) Comp = RootComp;
		}
		else
		{
			Comp = FindComponentByName(Actor, Segments[0]);
		}
		if (Comp)
		{
			ResolveRoot = Comp;
			ResolveSegments.RemoveAt(0);
			if (ResolveSegments.Num() == 0) return false;
		}
	}

	return ResolveAndGetFloat(ResolveRoot, ResolveRoot->GetClass(), ResolveSegments, 0, OutValue);
}

bool SetFloat(UObject* Root, const FString& Path, float Value)
{
	if (!IsValid(Root) || Path.IsEmpty()) return false;

	TArray<FString> Segments;
	SplitPath(Path, Segments);
	if (Segments.Num() == 0) return false;

	UObject* ResolveRoot = Root;
	TArray<FString> ResolveSegments = Segments;

	AActor* Actor = Cast<AActor>(Root);
	if (Actor && Segments.Num() > 1)
	{
		UObject* Comp = nullptr;
		if (Segments[0] == TEXT("RootComponent"))
		{
			USceneComponent* RootComp = Actor->GetRootComponent();
			if (RootComp) Comp = RootComp;
		}
		else
		{
			Comp = FindComponentByName(Actor, Segments[0]);
		}
		if (Comp)
		{
			ResolveRoot = Comp;
			ResolveSegments.RemoveAt(0);
			if (ResolveSegments.Num() == 0) return false;
		}
	}

	return ResolveAndSetFloat(ResolveRoot, ResolveRoot->GetClass(), ResolveSegments, 0, Value);
}

}
