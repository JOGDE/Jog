// Vectra - how every non-gun item sits in the character's hands (grip data + placeholder models)

#pragma once

#include "CoreMinimal.h"
#include "VectraHeldItemTypes.generated.h"

class UStaticMesh;

/**
 *  How an item is held. Anim Blueprints can switch pose on this (see UVectraAnimInstance::GripStyle).
 *  Until real animations exist, one-handed styles borrow the pistol arms pose and two-handed ones the rifle pose.
 */
UENUM(BlueprintType)
enum class EVectraGripStyle : uint8
{
	None,           // nothing in hand
	Gun,            // a gun: the weapon Blueprint handles its own meshes and anims
	OneHandTool,    // rock, hatchet, pickaxe, hammer, building plan
	Throwable,      // grenades, Slag-Flask, drop signal
	Charge,         // breach / shaped charge, Blast-Pack
	Consumable,     // meds, food, water, shield cells
	SmallItem,      // locks, keys, resources, parts, ammo, attachments, armor
	Deployable,     // boxes, benches, bags, traps, walls, sentries: carried as a kit in both hands
	Launcher        // Apex-Breacher Launcher: on the shoulder, two hands
};

/** Placeholder model part shapes (engine basic shapes) */
enum class EVectraHeldShape : uint8 { Box, Cylinder, Sphere };

/** One piece of a placeholder held model, in grip space (cm). Grip space: X forward out of the fist, Y right, Z up */
struct FVectraHeldPart
{
	EVectraHeldShape Shape = EVectraHeldShape::Box;
	FLinearColor Color = FLinearColor::Gray;
	FVector Centre = FVector::ZeroVector;
	FVector Size = FVector(5.f);      // full size in cm (cylinders stand along Z)
	FRotator Rotation = FRotator::ZeroRotator;
};

/** Where and how an item sits in the right hand */
struct FVectraHeldGrip
{
	EVectraGripStyle Style = EVectraGripStyle::None;

	/** Socket on both the first-person arms and the third-person body. Guns use the same one */
	FName Socket = FName("HandGrip_R");

	/** Offset of the whole item from the socket (grip space) */
	FVector Offset = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;

	/** Both hands on the item: rifle arms pose, and a left-hand IK target */
	bool bTwoHanded = false;

	/** Where the left hand should go, in the item's own space (only used when bTwoHanded) */
	FVector LeftHandOffset = FVector::ZeroVector;
	FRotator LeftHandRotation = FRotator::ZeroRotator;
};

/** Art for one item, set by Astra on the character Blueprint (HeldItemComponent > Art Overrides) */
USTRUCT(BlueprintType)
struct FVectraHeldItemArt
{
	GENERATED_BODY()

	/** The real model. When set it replaces the placeholder shapes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Held Item")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Extra offset for this mesh on top of the item's grip (grip space) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Held Item")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Held Item")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Held Item")
	FVector Scale = FVector(1.f);
};

namespace VectraHeldItems
{
	/** Grip for any item id. Guns return Style = Gun; None returns Style = None; unknown items are held as a small item */
	VECTRA_API FVectraHeldGrip GetGrip(FName ItemId);

	/** Placeholder shapes for an item (empty for guns and None) */
	VECTRA_API void GetPlaceholderParts(FName ItemId, TArray<FVectraHeldPart>& OutParts);

	/** Two-handed styles use the rifle arms pose, the rest the pistol one */
	VECTRA_API bool IsTwoHandedStyle(EVectraGripStyle Style);
}
