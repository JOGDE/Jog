// Vectra - swinging rocks, hatchets and pickaxes

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VectraGatherComponent.generated.h"

class AShooterCharacter;
class USceneComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
struct FVectraToolStats;

/**
 *  Lives on the player character. Hold left mouse with a gathering tool in hand to keep swinging.
 *  The client plays the swing right away; the server does its own trace and hands out the resources.
 *  Also draws a simple first-person tool model for the local player.
 */
UCLASS(ClassGroup=(Vectra))
class VECTRA_API UVectraGatherComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraGatherComponent();

	/** The tool in the selected hotbar slot, or nullptr */
	const FVectraToolStats* GetHeldTool() const;

	/** Left mouse down. Returns true if a tool used the click */
	bool HandlePrimaryPressed();
	void HandlePrimaryReleased();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	UFUNCTION(Server, Reliable)
	void ServerSwing();

	void EnsureViewModel();
	void UpdateViewModel(const FVectraToolStats* Tool, float DeltaTime);

	AShooterCharacter* GetCharacter() const;

	bool bHolding = false;
	double NextLocalSwing = 0.0;
	double LastServerSwing = -100.0;

	/** 0..1 while a swing plays */
	float SwingAlpha = -1.f;
	float SwingDuration = 0.35f;

	int32 ShownShape = -1;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> ToolPivot;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ToolHandle;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> ToolHead;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HandleMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HeadMaterial;
};
