// Vectra - the building plan and hammer: placement preview, placing pieces, upgrading

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/Actor.h"
#include "Building/VectraBuildingTypes.h"
#include "VectraBuildComponent.generated.h"

class AShooterCharacter;
class AVectraBuildingPiece;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
struct FVectraDeployableInfo;

/** Local-only ghost that shows where a piece will go (green = ok, red = blocked) */
UCLASS(NotPlaceable, Transient)
class VECTRA_API AVectraBuildPreview : public AActor
{
	GENERATED_BODY()

public:

	AVectraBuildPreview();

	/** Glides to Transform (snaps straight there when it's far away or a new piece). SkirtDepth = extra support under a foundation */
	void ShowPiece(EVectraPieceType Type, const FTransform& Transform, bool bValid, float SkirtDepth = 0.f);

	/** Plain box ghost, used for deployables (workbench, furnace) */
	void ShowBox(const FVector& Centre, const FVector& HalfExtent, const FTransform& Transform, bool bValid);
	void HidePreview();

protected:

	UPROPERTY(VisibleAnywhere)
	UInstancedStaticMeshComponent* Shape;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* Material;

	EVectraPieceType ShownType = EVectraPieceType::Count;
	float ShownSkirt = 0.f;

	/** Where the ghost is drawn right now (it slides towards the snap spot) */
	FTransform DrawnTransform;
	bool bHasDrawn = false;
};

/**
 *  Lives on the player character.
 *  Building plan in hand: aim to see the snapped preview, left click to place,
 *  R to rotate. Hold right click to open the piece wheel, move the mouse towards a piece
 *  and let go (or left click) to pick it.
 *  Hammer in hand: aim at a piece, left click to upgrade it one grade, or hold right click
 *  for the grade wheel and pick any higher grade straight away.
 */
UCLASS(ClassGroup=(Vectra))
class VECTRA_API UVectraBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraBuildComponent();

	static const FName BuildingPlanItem;
	static const FName HammerItem;

	/** The building plan cycles through these */
	static const TArray<EVectraPieceType>& GetPieceOrder();

	bool IsHoldingBuildingPlan() const;
	bool IsHoldingHammer() const;

	/** Left click. Returns true if a build tool used the click */
	bool HandlePrimary();

	/** Right click pressed: building plan = piece wheel, hammer aimed at a piece = grade wheel */
	void HandleCycle();

	/** Right click released: picks the piece under the wheel's pointer and closes it. Returns true if the wheel was open */
	bool HandleCycleReleased();

	// ---------- piece wheel (local only, drawn by SVectraGameHUD) ----------

	bool IsWheelOpen() const { return bWheelOpen; }

	/** True when the open wheel is the hammer's grade wheel */
	bool IsHammerWheel() const { return bWheelOpen && bHammerWheel; }

	/** Opens the piece wheel. Mouse look is paused while it's open; the mouse moves the wheel's pointer instead */
	void OpenWheel();

	/** Opens the hammer's grade wheel for the piece you're aiming at */
	void OpenHammerWheel();

	/** Closes the wheel. bApply = use the option under the pointer (pick the piece / upgrade to the grade) */
	void CloseWheel(bool bApply);

	/** Option under the pointer, or INDEX_NONE while the pointer is still in the middle */
	int32 GetWheelHover() const;

	// what the HUD draws for each option of the open wheel
	int32 GetWheelCount() const;
	FString GetWheelLabel(int32 Index) const;
	FString GetWheelCost(int32 Index, bool& bOutAffordable) const;
	bool IsWheelOptionCurrent(int32 Index) const;
	bool IsWheelOptionEnabled(int32 Index) const;
	FLinearColor GetWheelGroupColor(int32 Index) const;

	/** Pointer offset from the wheel's centre, length 0..1 (x right, y up) */
	FVector2D GetWheelPointer() const { return WheelPointer; }

	/** Index into GetPieceOrder() of the piece the plan places */
	int32 GetPieceIndex() const { return PieceIndex; }

	/** Picks a piece by its index in GetPieceOrder() */
	void SelectPiece(int32 Index);

	/** "3 Wood (have 120)" for a piece, with Forge's discount */
	FString GetPieceCostText(EVectraPieceType Type, bool& bOutAffordable) const;

	/** R */
	bool HandleRotate();

	/** Text for the HUD above the hotbar */
	FText GetPromptText() const { return PromptText; }

	/** Whether the prompt is a problem (shown in red) */
	bool IsPromptError() const { return bPromptError; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(Server, Reliable)
	void ServerPlace(FVectraBuildPlacement Placement);

	/** ToGrade = Count means the next grade up (left click); otherwise straight to that grade (grade wheel) */
	UFUNCTION(Server, Reliable)
	void ServerUpgrade(AVectraBuildingPiece* Piece, EVectraBuildGrade ToGrade);

	UFUNCTION(Server, Reliable)
	void ServerPlaceDeployable(FName Item, FVector Location, float Yaw);

	/** The deployable in the selected hotbar slot, or nullptr */
	const FVectraDeployableInfo* GetHeldDeployable() const;

	void UpdateDeployPreview(const FVectraDeployableInfo& Info);

	/** Shared client/server check for placing a deployable */
	bool ValidateDeployable(const FVectraDeployableInfo& Info, const FVector& Location, float Yaw, const FVector& Normal, FText& OutError) const;

	bool bDeployValid = false;
	FVector DeployLocation = FVector::ZeroVector;
	float DeployYaw = 0.f;

	void UpdatePlanPreview();
	void UpdateHammerPrompt();
	void HidePreview();

	AShooterCharacter* GetCharacter() const;
	AVectraBuildingPiece* TraceForPiece(float Distance) const;
	AActor* TraceForDeployable(float Distance) const;

	UFUNCTION(Server, Reliable)
	void ServerPickUpDeployable(AActor* Target);

	int32 PieceIndex = 0;
	uint8 Rotation = 0;

	bool bWheelOpen = false;
	bool bHammerWheel = false;
	FVector2D WheelPointer = FVector2D::ZeroVector;

	/** The piece the grade wheel upgrades */
	TWeakObjectPtr<AVectraBuildingPiece> WheelTarget;

	/** The last snap, so the ghost sticks to it unless the aim clearly moves on */
	bool bHasLastSnap = false;
	FVectraBuildPlacement LastSnap;

	/** Reads the mouse into WheelPointer, closes the wheel if the plan was put away */
	void TickWheel();

	bool bHasPlacement = false;
	bool bPlacementValid = false;
	FVectraBuildPlacement CurrentPlacement;

	FText PromptText;
	bool bPromptError = false;

	UPROPERTY(Transient)
	TObjectPtr<AVectraBuildPreview> Preview;
};
