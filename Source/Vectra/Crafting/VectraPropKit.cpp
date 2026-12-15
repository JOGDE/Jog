// Vectra - builds detailed placeholder props (workbench, furnace) out of engine cubes and cylinders

#include "Crafting/VectraPropKit.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

FVectraPropKit::FVectraPropKit(AActor* InOwner, USceneComponent* InParent, TArray<UInstancedStaticMeshComponent*>& InOut)
	: Owner(InOwner), Parent(InParent), Out(InOut)
{
}

FLinearColor FVectraPropKit::GetColor(EVectraPropColor Color)
{
	switch (Color)
	{
	case EVectraPropColor::Wood:       return FLinearColor(0.14f, 0.085f, 0.045f);
	case EVectraPropColor::WoodDark:   return FLinearColor(0.075f, 0.048f, 0.028f);
	case EVectraPropColor::WoodGrey:   return FLinearColor(0.16f, 0.14f, 0.115f);
	case EVectraPropColor::Rust:       return FLinearColor(0.15f, 0.058f, 0.022f);
	case EVectraPropColor::RustDark:   return FLinearColor(0.075f, 0.034f, 0.014f);
	case EVectraPropColor::Steel:      return FLinearColor(0.17f, 0.18f, 0.19f);
	case EVectraPropColor::Galvanized: return FLinearColor(0.24f, 0.25f, 0.25f);
	case EVectraPropColor::Brick:      return FLinearColor(0.21f, 0.058f, 0.03f);
	case EVectraPropColor::BrickDark:  return FLinearColor(0.12f, 0.035f, 0.02f);
	case EVectraPropColor::Mortar:     return FLinearColor(0.21f, 0.20f, 0.18f);
	case EVectraPropColor::Concrete:   return FLinearColor(0.27f, 0.26f, 0.24f);
	case EVectraPropColor::Paper:      return FLinearColor(0.60f, 0.60f, 0.56f);
	case EVectraPropColor::Black:      return FLinearColor(0.03f, 0.03f, 0.03f);
	case EVectraPropColor::Red:        return FLinearColor(0.30f, 0.02f, 0.015f);
	case EVectraPropColor::Yellow:     return FLinearColor(0.50f, 0.32f, 0.02f);
	case EVectraPropColor::Copper:     return FLinearColor(0.30f, 0.11f, 0.04f);
	case EVectraPropColor::Ember:      return FLinearColor(1.00f, 0.32f, 0.04f);
	case EVectraPropColor::Ash:        return FLinearColor(0.05f, 0.05f, 0.05f);
	case EVectraPropColor::ChainLink:  return FLinearColor(0.05f, 0.05f, 0.055f);
	case EVectraPropColor::LampGlass:  return FLinearColor(0.95f, 0.95f, 0.85f);
	default:                           return FLinearColor::Gray;
	}
}

UInstancedStaticMeshComponent* FVectraPropKit::Get(bool bCylinder, EVectraPropColor Color)
{
	const int32 Key = (bCylinder ? 1000 : 0) + static_cast<int32>(Color);
	if (UInstancedStaticMeshComponent** Found = ByKey.Find(Key))
	{
		return *Found;
	}

	static UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	static UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(Owner, NAME_None, RF_Transient);
	ISM->SetupAttachment(Parent);
	ISM->SetStaticMesh(bCylinder ? Cylinder : Cube);
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->SetCanEverAffectNavigation(false);
	ISM->SetCachedMaxDrawDistance(15000.f);
	ISM->RegisterComponent();

	if (Mat)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, Owner);
		MID->SetVectorParameterValue(TEXT("Color"), GetColor(Color));
		ISM->SetMaterial(0, MID);
	}

	ByKey.Add(Key, ISM);
	Out.Add(ISM);
	return ISM;
}

void FVectraPropKit::Box(EVectraPropColor Color, const FVector& Centre, const FVector& Size, const FRotator& Rot)
{
	Get(false, Color)->AddInstance(FTransform(Rot, Centre, Size / 100.f));
}

void FVectraPropKit::Cyl(EVectraPropColor Color, const FVector& Centre, const FVector& Size, const FRotator& Rot)
{
	Get(true, Color)->AddInstance(FTransform(Rot, Centre, Size / 100.f));
}

void FVectraPropKit::Corrugated(EVectraPropColor Color, const FVector& Centre, float Width, float Length, const FRotator& Rot, float RidgeSpacing)
{
	// thin plate (local X = width, Y = length, Z = thickness) plus round ridges along Y
	const FQuat Q = Rot.Quaternion();
	Box(Color, Centre, FVector(Width, Length, 0.6f), Rot);

	const int32 Ridges = FMath::Max(1, FMath::FloorToInt(Width / RidgeSpacing));
	for (int32 i = 0; i < Ridges; ++i)
	{
		const float X = -Width * 0.5f + RidgeSpacing * (i + 0.5f);
		const FVector Local(X, 0.f, 0.6f);
		// cylinder along Y: tip local Z onto Y
		const FRotator RidgeRot = (Q * FRotator(0.f, 0.f, 90.f).Quaternion()).Rotator();
		Cyl(Color, Centre + Q.RotateVector(Local), FVector(2.2f, 2.2f, Length), RidgeRot);
	}
}

UBoxComponent* FVectraPropKit::AddCollider(AActor* Owner, USceneComponent* Parent, const FVector& Centre, const FVector& Size, const FRotator& Rot)
{
	UBoxComponent* Box = NewObject<UBoxComponent>(Owner, NAME_None, RF_Transient);
	Box->SetupAttachment(Parent);
	Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Box->SetCanEverAffectNavigation(false);
	Box->SetHiddenInGame(true);
	Box->SetRelativeLocationAndRotation(Centre, Rot);
	Box->SetBoxExtent(Size * 0.5f, false);
	Box->RegisterComponent();
	return Box;
}
