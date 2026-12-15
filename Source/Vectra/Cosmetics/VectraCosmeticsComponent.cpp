// Vectra - puts the player's equipped skin on their character, on every machine

#include "Cosmetics/VectraCosmeticsComponent.h"
#include "Combat/VectraAbilityComponent.h"
#include "Combat/VectraHeroTypes.h"
#include "ShooterCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"

UVectraCosmeticsComponent::UVectraCosmeticsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UVectraCosmeticsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UVectraCosmeticsComponent, EquippedSkins);
}

void UVectraCosmeticsComponent::BeginPlay()
{
	Super::BeginPlay();

	// re-skin whenever the player switches character (fires on every machine)
	if (AShooterCharacter* Character = Cast<AShooterCharacter>(GetOwner()))
	{
		if (UVectraAbilityComponent* Abilities = Character->FindComponentByClass<UVectraAbilityComponent>())
		{
			Abilities->OnHeroChanged.AddUObject(this, &UVectraCosmeticsComponent::ApplySkin);
		}
	}
	ApplySkin();
}

void UVectraCosmeticsComponent::SetEquippedSkins(const TArray<FVectraEquippedSkin>& Skins)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	TArray<FVectraEquippedSkin> Clean;
	for (const FVectraEquippedSkin& Entry : Skins)
	{
		const FVectraSkinRow* Row = VectraSkins::Find(Entry.SkinId);
		if (Row && Row->Hero == Entry.Hero && VectraHeroes::IsValid(Entry.Hero)
			&& !Clean.ContainsByPredicate([&Entry](const FVectraEquippedSkin& E) { return E.Hero == Entry.Hero; }))
		{
			Clean.Add(Entry);
		}
	}

	EquippedSkins = MoveTemp(Clean);
	GetOwner()->ForceNetUpdate();
	ApplySkin();
}

void UVectraCosmeticsComponent::OnRep_EquippedSkins()
{
	ApplySkin();
}

void UVectraCosmeticsComponent::ApplySkin()
{
	AShooterCharacter* Character = Cast<AShooterCharacter>(GetOwner());
	if (!Character || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const UVectraAbilityComponent* Abilities = Character->FindComponentByClass<UVectraAbilityComponent>();
	const uint8 Hero = Abilities ? Abilities->GetHero() : VectraHeroes::None;

	FName SkinId = NAME_None;
	if (VectraHeroes::IsValid(Hero))
	{
		const FVectraEquippedSkin* Entry = EquippedSkins.FindByPredicate([Hero](const FVectraEquippedSkin& E) { return E.Hero == Hero; });
		SkinId = Entry ? Entry->SkinId : VectraSkins::GetDefaultSkin(Hero);
	}

	if (Hero == AppliedHero && SkinId == AppliedSkin)
	{
		return;
	}
	AppliedHero = Hero;
	AppliedSkin = SkinId;

	USkeletalMeshComponent* Body = Character->GetMesh();
	USkeletalMeshComponent* Arms = Character->GetFirstPersonMesh();

	if (!bCapturedOriginal)
	{
		bCapturedOriginal = true;
		OriginalMesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
		OriginalFirstPersonMesh = Arms ? Arms->GetSkeletalMeshAsset() : nullptr;
		if (Body)
		{
			for (UMaterialInterface* Material : Body->GetMaterials())
			{
				OriginalMaterials.Add(Material);
			}
		}
	}

	// back to the character's own look first, so skins don't stack
	if (Body)
	{
		if (Body->GetSkeletalMeshAsset() != OriginalMesh)
		{
			Body->SetSkeletalMeshAsset(OriginalMesh);
		}
		for (int32 i = 0; i < OriginalMaterials.Num(); ++i)
		{
			Body->SetMaterial(i, OriginalMaterials[i]);
		}
	}
	if (Arms && Arms->GetSkeletalMeshAsset() != OriginalFirstPersonMesh)
	{
		Arms->SetSkeletalMeshAsset(OriginalFirstPersonMesh);
	}

	if (const FVectraSkinRow* Row = VectraSkins::Find(SkinId))
	{
		// small assets; skins are few. Switch to async loading if they get heavy
		if (Body && !Row->Mesh.IsNull())
		{
			if (USkeletalMesh* Mesh = Row->Mesh.LoadSynchronous())
			{
				Body->SetSkeletalMeshAsset(Mesh);
			}
		}
		if (Arms && !Row->FirstPersonMesh.IsNull())
		{
			if (USkeletalMesh* Mesh = Row->FirstPersonMesh.LoadSynchronous())
			{
				Arms->SetSkeletalMeshAsset(Mesh);
			}
		}

		if (Body && Row->Materials.Num() > 0)
		{
			for (int32 i = 0; i < Row->Materials.Num(); ++i)
			{
				if (UMaterialInterface* Material = Row->Materials[i].LoadSynchronous())
				{
					Body->SetMaterial(i, Material);
				}
			}
		}
		else if (Row->Mesh.IsNull())
		{
			// placeholder skin: colour the body (the arms are seen up close, leave them)
			ApplyTint(Body, Row->Tint);
		}
	}

	OnSkinApplied.Broadcast(Hero, SkinId);
}

void UVectraCosmeticsComponent::ApplyTint(USkeletalMeshComponent* Mesh, const FLinearColor& Tint) const
{
	if (!Mesh)
	{
		return;
	}

	const TArray<FName>& Params = GetDefault<UVectraSkinSettings>()->TintParameters;
	for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = Mesh->CreateDynamicMaterialInstance(i))
		{
			for (const FName& Param : Params)
			{
				MID->SetVectorParameterValue(Param, Tint);
			}
		}
	}
}
