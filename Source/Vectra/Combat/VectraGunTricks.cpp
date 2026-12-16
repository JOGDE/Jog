// Vectra - each gun's special trick

#include "Combat/VectraGunTricks.h"
#include "ShooterCharacter.h"
#include "Engine/World.h"
#include "Engine/OverlapResult.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Audio/VectraSound.h"

namespace VectraGunTricks
{
	// trick damage calls ApplyDamage again; this stops a chain from setting off more chains
	static bool bInTrick = false;

	float GetRecoilMultiplier(FName Gun, const APawn* Shooter)
	{
		const ACharacter* Character = Cast<ACharacter>(Shooter);
		const UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
		if (!Move)
		{
			return 1.f;
		}

		if (Gun == TEXT("valkyrie_m") && Character->GetVelocity().Size2D() > 150.f)
		{
			return 0.75f;
		}
		if (Gun == TEXT("apex_47") && Move->IsFalling())
		{
			return 0.6f;
		}
		return 1.f;
	}

	float GetRefireMultiplier(FName Gun, int32 ShotsInSpray)
	{
		if (Gun == TEXT("overclock_lmg"))
		{
			return FMath::Lerp(2.f, 1.f, FMath::Clamp(ShotsInSpray / 10.f, 0.f, 1.f));
		}
		return 1.f;
	}

	void OnFired(FName Gun, AShooterCharacter* Shooter)
	{
		if (Gun != TEXT("kinetic_0") || !Shooter || !Shooter->GetCharacterMovement())
		{
			return;
		}
		if (!Shooter->HasAuthority() && !Shooter->IsLocallyControlled())
		{
			return;
		}

		const FRotator Aim = Shooter->GetBaseAimRotation();
		const bool bInAir = Shooter->GetCharacterMovement()->IsFalling();
		const bool bShootingDown = FRotator::NormalizeAxis(Aim.Pitch) < -50.f;
		if (bInAir || bShootingDown)
		{
			Shooter->LaunchCharacter(-Aim.Vector() * 750.f, false, bShootingDown);
			if (Shooter->IsLocallyControlled())
			{
				VectraSound::Play(Shooter, TEXT("Gun_kinetic_0_Blowback"), Shooter->GetActorLocation());
			}
		}
	}

	// ---------- on-hit tricks (server) ----------

	static void Burn(AShooterCharacter* Victim, AController* By)
	{
		// one burn per victim: a new hit restarts it instead of stacking
		static TMap<TWeakObjectPtr<AShooterCharacter>, FTimerHandle> Burning;
		UWorld* World = Victim->GetWorld();
		FTimerHandle& Handle = Burning.FindOrAdd(Victim);
		World->GetTimerManager().ClearTimer(Handle);

		TWeakObjectPtr<AShooterCharacter> WeakVictim = Victim;
		TWeakObjectPtr<AController> WeakBy = By;
		TSharedRef<int32> TicksLeft = MakeShared<int32>(3);
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakVictim, WeakBy, TicksLeft]()
		{
			AShooterCharacter* Target = WeakVictim.Get();
			if (!Target || Target->IsDead() || --(*TicksLeft) < 0)
			{
				if (Target)
				{
					Target->GetWorldTimerManager().ClearTimer(Burning.FindOrAdd(Target));
				}
				return;
			}
			TGuardValue<bool> Guard(bInTrick, true);
			UGameplayStatics::ApplyDamage(Target, 3.f * Target->GetMaxHealth() / 100.f, WeakBy.Get(), nullptr, nullptr);
		}), 1.f, true);

		for (auto It = Burning.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}

	static void Arc(AShooterCharacter* Victim, float Damage, AController* By, AActor* Causer, int32 Jumps)
	{
		UWorld* World = Victim->GetWorld();
		const APawn* ShooterPawn = By ? By->GetPawn() : nullptr;
		TSet<AShooterCharacter*> Hit;
		Hit.Add(Victim);
		AShooterCharacter* From = Victim;

		for (int32 Jump = 0; Jump < Jumps; ++Jump)
		{
			AShooterCharacter* Best = nullptr;
			float BestDist = FMath::Square(400.f);
			for (TActorIterator<AShooterCharacter> It(World); It; ++It)
			{
				AShooterCharacter* Other = *It;
				if (Hit.Contains(Other) || Other == ShooterPawn || Other->IsDead())
				{
					continue;
				}
				const float Dist = FVector::DistSquared(Other->GetActorLocation(), From->GetActorLocation());
				if (Dist < BestDist)
				{
					BestDist = Dist;
					Best = Other;
				}
			}
			if (!Best)
			{
				return;
			}

			Hit.Add(Best);
			TGuardValue<bool> Guard(bInTrick, true);
			UGameplayStatics::ApplyDamage(Best, Damage * 0.4f, By, Causer, nullptr);
			VectraSound::Broadcast(World, TEXT("Impact_Arc_Chain"), Best->GetActorLocation());
			DrawDebugLine(World, From->GetActorLocation(), Best->GetActorLocation(), FColor(120, 200, 255), false, 0.25f, 0, 2.f);   // placeholder arc (Astra)
			From = Best;
		}
	}

	static void Pierce(AShooterCharacter* Victim, float Damage, AController* By, AActor* Causer, const FVector& Direction, float Share, int32 Count)
	{
		UWorld* World = Victim->GetWorld();
		const FVector Dir = Direction.GetSafeNormal();
		if (Dir.IsNearlyZero())
		{
			return;
		}

		FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraPierce), false, Victim);
		if (By && By->GetPawn())
		{
			Params.AddIgnoredActor(By->GetPawn());
		}
		FVector Start = Victim->GetActorLocation();
		for (int32 n = 0; n < Count; ++n)
		{
			TArray<FHitResult> Hits;
			World->SweepMultiByChannel(Hits, Start, Start + Dir * 1500.f, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.f), Params);
			AShooterCharacter* Next = nullptr;
			for (const FHitResult& H : Hits)
			{
				Next = Cast<AShooterCharacter>(H.GetActor());
				if (Next && !Next->IsDead())
				{
					break;
				}
				Next = nullptr;
			}
			if (!Next)
			{
				return;
			}
			TGuardValue<bool> Guard(bInTrick, true);
			UGameplayStatics::ApplyDamage(Next, Damage * Share, By, Causer, nullptr);
			VectraSound::Broadcast(World, TEXT("Impact_Rail_Pierce"), Next->GetActorLocation());
			Params.AddIgnoredActor(Next);
			Start = Next->GetActorLocation();
		}
	}

	void OnPlayerHit(AShooterCharacter* Victim, FName Gun, float Damage, AController* By, AActor* Causer, const FVector& ShotDirection)
	{
		if (bInTrick || !Victim || Gun.IsNone() || Damage <= 0.f || !Victim->HasAuthority())
		{
			return;
		}

		if (Gun == TEXT("cinder_7"))
		{
			Burn(Victim, By);
			VectraSound::Broadcast(Victim, TEXT("Impact_Cinder_Ignite"), Victim->GetActorLocation());
		}
		else if (Gun == TEXT("jolt_x"))
		{
			Victim->ClientHudDisrupted(2.f);
			VectraSound::Broadcast(Victim, TEXT("Impact_Jolt_Zap"), Victim->GetActorLocation());
		}
		else if (Gun == TEXT("arc_welder"))
		{
			Arc(Victim, Damage, By, Causer, 1);
		}
		else if (Gun == TEXT("hyper_arc_welder"))
		{
			Arc(Victim, Damage, By, Causer, 2);
		}
		else if (Gun == TEXT("rail_spike"))
		{
			Pierce(Victim, Damage, By, Causer, ShotDirection, 0.6f, 1);
		}
		else if (Gun == TEXT("proto_rail_spike"))
		{
			Pierce(Victim, Damage, By, Causer, ShotDirection, 0.8f, 2);
		}
		else if (Gun == TEXT("harpoon_x"))
		{
			const APawn* Shooter = By ? By->GetPawn() : nullptr;
			if (Shooter && !Victim->IsDowned())
			{
				const FVector Pull = (Shooter->GetActorLocation() - Victim->GetActorLocation()).GetSafeNormal2D() * 900.f + FVector(0.f, 0.f, 250.f);
				Victim->LaunchCharacter(Pull, true, true);
				VectraSound::Broadcast(Victim, TEXT("Impact_Harpoon_Yank"), Victim->GetActorLocation());
			}
		}
	}
}
