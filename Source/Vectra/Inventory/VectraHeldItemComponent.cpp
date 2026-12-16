// Vectra - puts whatever non-gun item is on the selected hotbar slot into the character's hands

#include "Inventory/VectraHeldItemComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "ShooterCharacter.h"
#include "ShooterWeapon.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"

UVectraHeldItemComponent::UVectraHeldItemComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(true);
}

void UVectraHeldItemComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// everyone sees what you hold (the hotbar slot itself is owner-only)
	DOREPLIFETIME(UVectraHeldItemComponent, HeldItemId);
}

AShooterCharacter* UVectraHeldItemComponent::GetCharacter() const
{
	return Cast<AShooterCharacter>(GetOwner());
}

void UVectraHeldItemComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AShooterCharacter* Character = GetCharacter())
	{
		if (USkeletalMeshComponent* Arms = Character->GetFirstPersonMesh())
		{
			DefaultFirstPersonAnim = Arms->GetAnimClass();
		}
		if (USkeletalMeshComponent* Body = Character->GetMesh())
		{
			DefaultThirdPersonAnim = Body->GetAnimClass();
		}
	}

	OnRep_HeldItem();
}

void UVectraHeldItemComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearVisuals();
	Super::EndPlay(EndPlayReason);
}

void UVectraHeldItemComponent::SetHeldItem(FName ItemId)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}

	// guns draw themselves
	if (VectraItems::IsWeapon(ItemId))
	{
		ItemId = NAME_None;
	}

	if (ItemId != HeldItemId)
	{
		HeldItemId = ItemId;
		OnRep_HeldItem();
	}
}

void UVectraHeldItemComponent::OnRep_HeldItem()
{
	Grip = VectraHeldItems::GetGrip(HeldItemId);
	RebuildVisuals();
	UpdateAnimClasses();
}

// ---------------------------------------------------------------- models

void UVectraHeldItemComponent::ClearVisuals()
{
	for (UPrimitiveComponent* Part : Parts)
	{
		if (IsValid(Part))
		{
			Part->DestroyComponent();
		}
	}
	Parts.Reset();

	for (TObjectPtr<USceneComponent>* Comp : { &FirstPersonLeftHand, &ThirdPersonLeftHand, &FirstPersonRoot, &ThirdPersonRoot })
	{
		if (IsValid(Comp->Get()))
		{
			(*Comp)->DestroyComponent();
		}
		*Comp = nullptr;
	}

	ShownItemId = NAME_None;
}

void UVectraHeldItemComponent::RebuildVisuals()
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const bool bLocal = Character->IsLocallyControlled();
	if (ShownItemId == HeldItemId && bShownLocal == bLocal && (HeldItemId.IsNone() || ThirdPersonRoot))
	{
		return;
	}

	ClearVisuals();
	bShownLocal = bLocal;
	ShownItemId = HeldItemId;

	if (Grip.Style == EVectraGripStyle::None || Grip.Style == EVectraGripStyle::Gun)
	{
		return;
	}

	// first-person copy on the arms: only the player holding it has arms
	if (bLocal && Character->GetFirstPersonMesh())
	{
		FirstPersonRoot = BuildModel(Character->GetFirstPersonMesh(), true, Parts, FirstPersonLeftHand);
		DrawProgress = 0.f;
		PutAwayProgress = 0.f;
		bPuttingAway = false;
	}

	// third-person copy on the body: everyone else sees it, and it still casts the owner's shadow
	if (Character->GetMesh())
	{
		ThirdPersonRoot = BuildModel(Character->GetMesh(), false, Parts, ThirdPersonLeftHand);
	}
}

USceneComponent* UVectraHeldItemComponent::BuildModel(USkeletalMeshComponent* Mesh, bool bFirstPerson, TArray<TObjectPtr<UPrimitiveComponent>>& OutParts,
	TObjectPtr<USceneComponent>& OutLeftHand)
{
	AShooterCharacter* Character = GetCharacter();

	// the grip socket guns use; fall back to the hand bone on a skeleton without it
	FName Socket = Grip.Socket;
	if (!Mesh->DoesSocketExist(Socket))
	{
		Socket = Mesh->DoesSocketExist(TEXT("hand_r")) ? FName(TEXT("hand_r")) : NAME_None;
	}

	USceneComponent* Root = NewObject<USceneComponent>(Character, NAME_None, RF_Transient);
	Root->SetupAttachment(Mesh, Socket);
	Root->SetRelativeLocationAndRotation(Grip.Offset, Grip.Rotation);
	Root->RegisterComponent();

	auto Setup = [&](UStaticMeshComponent* Part)
	{
		Part->SetupAttachment(Root);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetGenerateOverlapEvents(false);
		if (bFirstPerson)
		{
			Part->SetOnlyOwnerSee(true);
			Part->SetCastShadow(false);
			Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
		}
		else
		{
			Part->SetOwnerNoSee(true);
			Part->SetCastShadow(true);
			Part->SetCastHiddenShadow(true);
			Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
		}
		Part->RegisterComponent();
		OutParts.Add(Part);
	};

	// Astra's mesh for this item, if there is one
	const FVectraHeldItemArt* Art = ArtOverrides.Find(HeldItemId);
	UStaticMesh* ArtMesh = (Art && !Art->Mesh.IsNull()) ? Art->Mesh.LoadSynchronous() : nullptr;
	if (ArtMesh)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Character, NAME_None, RF_Transient);
		Part->SetStaticMesh(ArtMesh);
		Part->SetRelativeTransform(FTransform(Art->Rotation, Art->Offset, Art->Scale));
		Setup(Part);
	}
	else
	{
		static UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		static UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		static UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		static UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

		TArray<FVectraHeldPart> Shapes;
		VectraHeldItems::GetPlaceholderParts(HeldItemId, Shapes);
		for (const FVectraHeldPart& Shape : Shapes)
		{
			UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(Character, NAME_None, RF_Transient);
			Part->SetStaticMesh(Shape.Shape == EVectraHeldShape::Box ? Cube : (Shape.Shape == EVectraHeldShape::Cylinder ? Cylinder : Sphere));
			// engine basic shapes are 100 cm across
			Part->SetRelativeTransform(FTransform(Shape.Rotation, Shape.Centre, Shape.Size / 100.f));
			if (Mat)
			{
				UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, Character);
				MID->SetVectorParameterValue(TEXT("Color"), Shape.Color);
				Part->SetMaterial(0, MID);
			}
			Setup(Part);
		}
	}

	// left-hand IK target for two-handed items, read by UVectraAnimInstance
	if (Grip.bTwoHanded)
	{
		OutLeftHand = NewObject<USceneComponent>(Character, NAME_None, RF_Transient);
		OutLeftHand->SetupAttachment(Root);
		OutLeftHand->SetRelativeLocationAndRotation(Grip.LeftHandOffset, Grip.LeftHandRotation);
		OutLeftHand->RegisterComponent();
	}

	return Root;
}

bool UVectraHeldItemComponent::GetLeftHandTarget(bool bFirstPerson, FTransform& OutWorld) const
{
	const USceneComponent* Target = bFirstPerson ? FirstPersonLeftHand.Get() : ThirdPersonLeftHand.Get();
	if (!Grip.bTwoHanded || !IsValid(Target))
	{
		return false;
	}
	OutWorld = Target->GetComponentTransform();
	return true;
}

// ---------------------------------------------------------------- anims

void UVectraHeldItemComponent::ResolveAnimClasses(bool bTwoHanded, TSubclassOf<UAnimInstance>& OutFP, TSubclassOf<UAnimInstance>& OutTP) const
{
	OutFP = bTwoHanded ? TwoHandFirstPersonAnim : OneHandFirstPersonAnim;
	OutTP = bTwoHanded ? TwoHandThirdPersonAnim : OneHandThirdPersonAnim;

	// third person: the gun poses hold everything up at the face with both hands (Jonah's test, 2026-12-16).
	// Until Astra's real holding anims are set above, the body keeps its normal anims, so the arms swing
	// when you run and the item rides in the right fist with the left arm free. Only the launcher
	// (a gun-like tube) borrows the rifle body pose
	if (!OutTP && Grip.Style != EVectraGripStyle::Launcher)
	{
		OutTP = DefaultThirdPersonAnim;
	}

	if (OutFP && OutTP)
	{
		return;
	}

	// borrow the template pistol / rifle arms: hand raised in front, fingers closed on the grip socket
	const FSoftClassPath& Path = bTwoHanded ? TwoHandWeaponForAnims : OneHandWeaponForAnims;
	if (UClass* WeaponClass = Path.TryLoadClass<AShooterWeapon>())
	{
		if (const AShooterWeapon* Weapon = WeaponClass->GetDefaultObject<AShooterWeapon>())
		{
			if (!OutFP)
			{
				OutFP = Weapon->GetFirstPersonAnimInstanceClass();
			}
			if (!OutTP)
			{
				OutTP = Weapon->GetThirdPersonAnimInstanceClass();
			}
		}
	}
}

void UVectraHeldItemComponent::UpdateAnimClasses()
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	// a gun's Blueprint picks the anims while it's out
	if (Character->GetCurrentWeapon())
	{
		bOverridingAnims = false;
		return;
	}

	USkeletalMeshComponent* Arms = Character->GetFirstPersonMesh();
	USkeletalMeshComponent* Body = Character->GetMesh();
	const bool bLocal = Character->IsLocallyControlled();
	const bool bHolding = Grip.Style != EVectraGripStyle::None && Grip.Style != EVectraGripStyle::Gun && !Character->IsDowned() && !Character->IsDead();

	TSubclassOf<UAnimInstance> WantFP;
	TSubclassOf<UAnimInstance> WantTP;
	if (bHolding)
	{
		ResolveAnimClasses(Grip.bTwoHanded, WantFP, WantTP);
		bOverridingAnims = true;
	}
	else if (bOverridingAnims)
	{
		// hands empty again: back to what the character started with
		WantFP = DefaultFirstPersonAnim;
		WantTP = DefaultThirdPersonAnim;
		bOverridingAnims = false;
	}
	else
	{
		return;
	}

	if (bLocal && Arms && WantFP && Arms->GetAnimClass() != WantFP)
	{
		Arms->SetAnimInstanceClass(WantFP);
	}
	if (Body && WantTP && Body->GetAnimClass() != WantTP)
	{
		Body->SetAnimInstanceClass(WantTP);
	}
}

// ---------------------------------------------------------------- use motion

void UVectraHeldItemComponent::PlayUseMotion(float Duration)
{
	if (Grip.Style == EVectraGripStyle::None || Grip.Style == EVectraGripStyle::Gun)
	{
		return;
	}

	AShooterCharacter* Character = GetCharacter();
	bool bMontage = false;
	if (Character)
	{
		auto Play = [&](USkeletalMeshComponent* Mesh, const TMap<EVectraGripStyle, TObjectPtr<UAnimMontage>>& Map)
		{
			const TObjectPtr<UAnimMontage>* Found = Map.Find(Grip.Style);
			UAnimInstance* Anim = Mesh ? Mesh->GetAnimInstance() : nullptr;
			if (Found && *Found && Anim)
			{
				Anim->Montage_Play(*Found, (*Found)->GetPlayLength() / FMath::Max(Duration, 0.05f));
				bMontage = true;
			}
		};
		if (Character->IsLocallyControlled())
		{
			Play(Character->GetFirstPersonMesh(), FirstPersonUseMontages);
		}
		Play(Character->GetMesh(), ThirdPersonUseMontages);
	}

	// the montage moves the hand (and the item with it); otherwise move the item at the wrist
	UseDuration = FMath::Max(Duration, 0.05f);
	UseProgress = bMontage ? -1.f : 0.f;
}

void UVectraHeldItemComponent::MulticastUseMotion_Implementation(float Duration)
{
	AShooterCharacter* Character = GetCharacter();
	if (Character && !Character->IsLocallyControlled())
	{
		PlayUseMotion(Duration);
	}
}

void UVectraHeldItemComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AShooterCharacter* Character = GetCharacter();
	if (!Character || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// possession can arrive after the item: rebuild with the first-person copy once we know
	if (bShownLocal != Character->IsLocallyControlled())
	{
		RebuildVisuals();
	}

	UpdateAnimClasses();

	// put it away while downed, dead or flying the drone
	const bool bVisible = !Character->IsDowned() && !Character->IsDead() && !Character->IsPilotingDrone();
	for (USceneComponent* Root : { FirstPersonRoot.Get(), ThirdPersonRoot.Get() })
	{
		if (Root && Root->IsVisible() != bVisible)
		{
			Root->SetVisibility(bVisible, true);
		}
	}

	// code-driven use motion: a sin curve out and back
	UseAlpha = 0.f;
	if (UseProgress >= 0.f)
	{
		UseProgress += DeltaTime / UseDuration;
		if (UseProgress >= 1.f)
		{
			UseProgress = -1.f;
		}
		else
		{
			UseAlpha = FMath::Sin(UseProgress * PI);
		}
	}

	FRotator Rot = Grip.Rotation;
	FVector Loc = Grip.Offset;
	switch (Grip.Style)
	{
	case EVectraGripStyle::OneHandTool:
		// swing: down and across from right to left, reaching forward, then back to the chest (reference video)
		Rot.Pitch -= 70.f * UseAlpha;
		Rot.Roll -= 30.f * UseAlpha;
		Loc += FVector(8.f, -7.f, -4.f) * UseAlpha;
		break;
	case EVectraGripStyle::Throwable:
	case EVectraGripStyle::Charge:
		// wind up back and push forward
		Rot.Pitch += 25.f * FMath::Sin(UseAlpha * PI);
		Loc += FVector(10.f, 0.f, 4.f) * UseAlpha;
		break;
	case EVectraGripStyle::Consumable:
		// lift it toward the face
		Rot.Pitch += 30.f * UseAlpha;
		Loc += FVector(-4.f, -3.f, 8.f) * UseAlpha;
		break;
	default:
		Loc += FVector(4.f, 0.f, 0.f) * UseAlpha;
		break;
	}

	if (ThirdPersonRoot)
	{
		ThirdPersonRoot->SetRelativeLocationAndRotation(Loc, Rot);
	}

	// first person: comes up from below when it's taken out, drops away when you switch
	DrawProgress = FMath::Min(1.f, DrawProgress + DeltaTime / 0.22f);
	if (bPuttingAway)
	{
		PutAwayProgress = FMath::Min(1.f, PutAwayProgress + DeltaTime / 0.1f);
		if (GetWorld()->GetTimeSeconds() - PutAwayStarted > 0.6)
		{
			bPuttingAway = false;
		}
	}
	else
	{
		PutAwayProgress = FMath::Max(0.f, PutAwayProgress - DeltaTime / 0.1f);
	}
	if (FirstPersonRoot)
	{
		const float Low = GetLoweredAlpha();
		FirstPersonRoot->SetRelativeLocationAndRotation(Loc + FVector(0.f, 0.f, -14.f) * Low, Rot + FRotator(-35.f, 0.f, 10.f) * Low);
	}
}

void UVectraHeldItemComponent::BeginPutAway()
{
	if (FirstPersonRoot && !bPuttingAway)
	{
		bPuttingAway = true;
		PutAwayStarted = GetWorld()->GetTimeSeconds();
	}
}

float UVectraHeldItemComponent::GetLoweredAlpha() const
{
	return FMath::Max(1.f - FMath::InterpEaseOut(0.f, 1.f, DrawProgress, 2.f), PutAwayProgress);
}
