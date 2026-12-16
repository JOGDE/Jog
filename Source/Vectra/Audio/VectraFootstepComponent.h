// Vectra - footsteps, jumps, landings, slides and mantles for every character, by surface, in 3D

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VectraFootstepComponent.generated.h"

class UAudioComponent;

/**
 *  Runs on every machine that has ears (never on a dedicated server) for every character near the listener,
 *  using only the replicated movement it already has, so footsteps cost no network traffic.
 *  It only reads the movement component (Astra's Movement/ code is untouched).
 *
 *  Cues: Foot_<Surface>_<Walk|Run|Sprint>, Move_Land_<Surface>, Move_Jump, Move_Slide_Start, Move_Slide_Loop,
 *        Move_Mantle, Move_Swim. Surfaces: Grass Dirt Rock Gravel Sand Snow Wood Metal Concrete Water.
 *  Crouching is quiet and short-range, sprinting is loud: you can hear people coming and tell where they are.
 */
UCLASS(ClassGroup=(Vectra), meta=(BlueprintSpawnableComponent))
class VECTRA_API UVectraFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UVectraFootstepComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Surface name under a point (used by footsteps and bullet impacts) */
	static FName GetSurfaceAt(const UObject* WorldContext, const FHitResult& Hit);

protected:

	/** Characters farther than this from the listener are skipped (cheap with 300 players) */
	UPROPERTY(EditAnywhere, Category="Footsteps", meta=(Units="cm"))
	float MaxListenDistance = 5000.f;

	void PlayStep(FName Gait, float Volume, float RangeScale);
	FName TraceSurface(FVector& OutFoot) const;

	float StrideDistance = 0.f;
	float SwimTimer = 0.f;
	float LastAirVelocityZ = 0.f;
	bool bWasOnGround = true;
	bool bWasSliding = false;
	bool bWasMantling = false;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> SlideLoop;
};
