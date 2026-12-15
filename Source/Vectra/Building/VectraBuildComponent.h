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

	void ShowPiece(EVectraPieceType Type, const FTransform& Transform, bool bValid);

	/** Plain box ghost, used for deployables (workbench, furnace) */
	void ShowBox(const FVector& Centre, const FVector& HalfExtent, const FTransform& Transform, bool bValid);
	void HidePreview();

protected:

	UPROPERTY(VisibleAnywhere)
	UInstancedStaticMeshComponent* Shape;

	UPROPERTY(Transient)
	UMaterialInstanceDynamic* Material;

	EVectraPieceType ShownType = EVectraPieceType::Count;
};

/**
 *  Lives on the player character.
 *  Building plan in hand: aim to see the snapped preview, left click to place,
 *  R to rotate, Q / right click to pick the next piece.
 *  Hammer in hand: aim at a piece, left click to upgrade it one grade.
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

	/** Q / right click */
	void HandleCycle();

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

	UFUNCTION(Server, Reliable)
	void ServerUpgrade(AVectraBuildingPiece* Piece);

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

	bool bHasPlacement = false;
	bool bPlacementValid = false;
	FVectraBuildPlacement CurrentPlacement;

	FText PromptText;
	bool bPromptError = false;

	UPROPERTY(Transient)
	TObjectPtr<AVectraBuildPreview> Preview;
};
