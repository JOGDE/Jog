// Vectra - builds detailed placeholder props (workbench, furnace) out of engine cubes and cylinders

#pragma once

#include "CoreMinimal.h"

class AActor;
class USceneComponent;
class UInstancedStaticMeshComponent;
class UBoxComponent;

/** Colours used by the props */
enum class EVectraPropColor : uint8
{
	Wood, WoodDark, WoodGrey, Rust, RustDark, Steel, Galvanized, Brick, BrickDark, Mortar,
	Concrete, Paper, Black, Red, Yellow, Copper, Ember, Ash, ChainLink, LampGlass, Count
};

/**
 *  Collects boxes and cylinders into one instanced mesh per (shape, colour), so a prop made of
 *  a few hundred parts is still only a handful of draw calls.
 *  Shapes are local to Parent: centre position, full size in cm, optional rotation.
 *  Cylinders stand along local Z (Size.Z = length, Size.X/Y = diameter).
 */
struct VECTRA_API FVectraPropKit
{
	FVectraPropKit(AActor* InOwner, USceneComponent* InParent, TArray<UInstancedStaticMeshComponent*>& InOut);

	void Box(EVectraPropColor Color, const FVector& Centre, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator);
	void Cyl(EVectraPropColor Color, const FVector& Centre, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator);

	/** A corrugated sheet: a flat plate with ridges running along local Y. Size: X = thickness axis is Z */
	void Corrugated(EVectraPropColor Color, const FVector& Centre, float Width, float Length, const FRotator& Rot, float RidgeSpacing = 9.f);

	/** A simple blocking collider (not drawn) */
	static UBoxComponent* AddCollider(AActor* Owner, USceneComponent* Parent, const FVector& Centre, const FVector& Size, const FRotator& Rot = FRotator::ZeroRotator);

	static FLinearColor GetColor(EVectraPropColor Color);

private:

	UInstancedStaticMeshComponent* Get(bool bCylinder, EVectraPropColor Color);

	AActor* Owner;
	USceneComponent* Parent;
	TArray<UInstancedStaticMeshComponent*>& Out;
	TMap<int32, UInstancedStaticMeshComponent*> ByKey;
};
