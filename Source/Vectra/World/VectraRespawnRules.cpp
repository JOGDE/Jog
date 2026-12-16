// Vectra - respawn timers for loot containers and farmables, and where things may (re)appear

#include "World/VectraRespawnRules.h"
#include "Inventory/VectraLootContainer.h"
#include "Building/VectraBuildingPiece.h"
#include "Crafting/VectraDeployable.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "EngineUtils.h"

float UVectraRespawnSettings::GetContainerSeconds(EVectraContainerType Type, bool bAtOutpost) const
{
	float Minutes;
	switch (Type)
	{
	case EVectraContainerType::IndustrialCrate: Minutes = IndustrialCrateMinutes; break;
	case EVectraContainerType::MilitaryCrate:   Minutes = MilitaryCrateMinutes; break;
	case EVectraContainerType::EliteCrate:      Minutes = EliteCrateMinutes; break;
	default:                                    Minutes = bAtOutpost ? OutpostCrateMinutes : WildCrateMinutes; break;
	}
	return Jitter(FMath::Max(Minutes, 0.f) * 60.f);
}

float UVectraRespawnSettings::GetNodeSeconds() const
{
	const float Lo = FMath::Max(NodeRespawnMinMinutes, 0.f);
	const float Hi = FMath::Max(NodeRespawnMaxMinutes, Lo);
	return FMath::FRandRange(Lo, Hi) * 60.f;
}

float UVectraRespawnSettings::Jitter(float Seconds) const
{
	const float J = FMath::Clamp(TimerJitter, 0.f, 0.9f);
	return FMath::Max(Seconds * FMath::FRandRange(1.f - J, 1.f + J), 1.f);
}

bool VectraRespawn::IsSpotAllowed(const UWorld* World, const FVector& Point, const AActor* Ignore)
{
	if (!World)
	{
		return false;
	}

	const UVectraRespawnSettings& S = UVectraRespawnSettings::Get();
	const float Clear = FMath::Max(S.PlayerClearanceMeters, 0.f) * 100.f;
	const float View = FMath::Max(S.PlayerViewMeters * 100.f, Clear);
	const FVector Target = Point + FVector(0.f, 0.f, 60.f);

	// players: too close, or close enough to watch it pop in
	for (TActorIterator<APawn> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const APawn* Pawn = *It;
		const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
		if (!Controller || !Controller->IsPlayerController())
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(Pawn->GetActorLocation(), Point);
		if (DistSq < FMath::Square(Clear))
		{
			return false;
		}
		if (DistSq > FMath::Square(View))
		{
			continue;
		}

		FVector Eye;
		FRotator EyeRot;
		Controller->GetPlayerViewPoint(Eye, EyeRot);
		const FVector ToSpot = (Target - Eye).GetSafeNormal();
		if (FVector::DotProduct(EyeRot.Vector(), ToSpot) < 0.5f)   // outside a ~120 degree cone
		{
			continue;
		}

		FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraRespawnSight), false, Pawn);
		if (Ignore)
		{
			Params.AddIgnoredActor(Ignore);
		}
		if (!World->LineTraceTestByChannel(Eye, Target, ECC_Visibility, Params))
		{
			return false;   // clear line of sight
		}
	}

	// no crates or ore inside or right against anyone's base
	const float BaseClear = FMath::Max(S.BaseClearanceMeters, 0.f) * 100.f;
	if (BaseClear > 0.f)
	{
		TArray<FOverlapResult> Overlaps;
		FCollisionObjectQueryParams Objects;
		Objects.AddObjectTypesToQuery(ECC_WorldStatic);
		Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
		World->OverlapMultiByObjectType(Overlaps, Point, FQuat::Identity, Objects, FCollisionShape::MakeSphere(BaseClear),
			FCollisionQueryParams(SCENE_QUERY_STAT(VectraRespawnBase), false));
		for (const FOverlapResult& O : Overlaps)
		{
			const AActor* A = O.GetActor();
			if (Cast<AVectraBuildingPiece>(A) || Cast<IVectraDeployable>(A))
			{
				return false;
			}
		}
	}

	return true;
}

float VectraRespawn::NearestPlayerMeters(const UWorld* World, const FVector& Point)
{
	float Best = TNumericLimits<float>::Max();
	if (!World)
	{
		return Best;
	}
	for (TActorIterator<APawn> It(const_cast<UWorld*>(World)); It; ++It)
	{
		const AController* Controller = It->GetController();
		if (Controller && Controller->IsPlayerController())
		{
			Best = FMath::Min(Best, FVector::Dist(It->GetActorLocation(), Point) / 100.f);
		}
	}
	return Best;
}
