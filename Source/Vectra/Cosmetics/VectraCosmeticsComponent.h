// Vectra - puts the player's equipped skin on their character, on every machine

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Cosmetics/VectraSkinTypes.h"
#include "VectraCosmeticsComponent.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FVectraSkinAppliedDelegate, uint8, Hero, FName, SkinId);

/**
 *  Lives on the player character. The client tells the server which skin each character wears
 *  (from its local profile, AShooterPlayerController::ServerSetEquippedSkins); the server puts that
 *  list here and it replicates to everyone, so others see your skin. Whenever the list or the
 *  picked character changes, the matching skin is applied: mesh, materials, or the placeholder tint.
 *
 *  STUB: the server can't check ownership yet (it's in the player's local save). With an online
 *  backend the server would ask the backend before accepting the list.
 *
 *  Art hook (Astra): OnSkinApplied fires after every change, on every machine, for anything the
 *  data row can't express (attachments, VFX, sounds).
 */
UCLASS(ClassGroup=(Vectra), meta=(BlueprintSpawnableComponent))
class VECTRA_API UVectraCosmeticsComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraCosmeticsComponent();

	/** Server: the skins this player wears (unknown ids and wrong characters are dropped) */
	void SetEquippedSkins(const TArray<FVectraEquippedSkin>& Skins);

	/** The skin the character wears right now (None before a character is picked) */
	UFUNCTION(BlueprintPure, Category="Vectra|Skins")
	FName GetCurrentSkin() const { return AppliedSkin; }

	UPROPERTY(BlueprintAssignable, Category="Vectra|Skins")
	FVectraSkinAppliedDelegate OnSkinApplied;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void OnRep_EquippedSkins();

	/** Every machine with a screen: put the right skin on for the current character */
	void ApplySkin();

	/** Pushes Tint into every material slot of a mesh */
	void ApplyTint(USkeletalMeshComponent* Mesh, const FLinearColor& Tint) const;

	UPROPERTY(ReplicatedUsing=OnRep_EquippedSkins)
	TArray<FVectraEquippedSkin> EquippedSkins;

	/** What the character looked like before any skin, to go back to */
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> OriginalMesh;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMesh> OriginalFirstPersonMesh;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> OriginalMaterials;

	bool bCapturedOriginal = false;
	uint8 AppliedHero = 255;
	FName AppliedSkin;
};
