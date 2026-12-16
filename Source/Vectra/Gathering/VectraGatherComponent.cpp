// Vectra - swinging rocks, hatchets and pickaxes

#include "Gathering/VectraGatherComponent.h"
#include "Audio/VectraSound.h"
#include "Audio/VectraFootstepComponent.h"
#include "Gathering/VectraGatherTypes.h"
#include "Gathering/VectraResourceNode.h"
#include "Building/VectraBuildingPiece.h"
#include "Inventory/VectraLootContainer.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/Character.h"
#include "ShooterCharacter.h"

UVectraGatherComponent::UVectraGatherComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

AShooterCharacter* UVectraGatherComponent::GetCharacter() const
{
	return Cast<AShooterCharacter>(GetOwner());
}

const FVectraToolStats* UVectraGatherComponent::GetHeldTool() const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->GetInventory())
	{
		return nullptr;
	}

	const int32 Slot = Character->GetSelectedHotbarSlot();
	return Slot >= 0 ? VectraGather::GetToolStats(Character->GetInventory()->GetSlot(Slot).ItemId) : nullptr;
}

bool UVectraGatherComponent::HandlePrimaryPressed()
{
	if (!GetHeldTool())
	{
		return false;
	}

	bHolding = true;
	return true;
}

void UVectraGatherComponent::HandlePrimaryReleased()
{
	bHolding = false;
}

void UVectraGatherComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->IsLocallyControlled() || !Character->IsPlayerControlled())
	{
		return;
	}

	const FVectraToolStats* Tool = GetHeldTool();
	if (!Tool || Character->IsDead() || Character->IsInventoryOpen())
	{
		bHolding = false;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (bHolding && Tool && Now >= NextLocalSwing)
	{
		NextLocalSwing = Now + Tool->SwingInterval;
		SwingDuration = FMath::Min(0.35f, Tool->SwingInterval * 0.8f);
		SwingAlpha = 0.f;
		ServerSwing();
	}

	UpdateViewModel(Tool, DeltaTime);
}

void UVectraGatherComponent::ServerSwing_Implementation()
{
	AShooterCharacter* Character = GetCharacter();
	const FVectraToolStats* Tool = GetHeldTool();
	UWorld* World = GetWorld();
	if (!Character || !Tool || !World || Character->IsDead())
	{
		return;
	}

	// the server keeps its own swing clock
	const double Now = World->GetTimeSeconds();
	if (Now < LastServerSwing + Tool->SwingInterval * 0.8)
	{
		return;
	}
	LastServerSwing = Now;
	VectraSound::Broadcast(Character, TEXT("Melee_Swing"), Character->GetPawnViewLocation());

	const FVector Start = Character->GetPawnViewLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * Tool->Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraToolSwing), false, Character);
	FHitResult Hit;
	if (!World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(8.f), Params))
	{
		return;
	}

	AActor* Target = Hit.GetActor();
	if (AVectraResourceNode* Node = Cast<AVectraResourceNode>(Target))
	{
		Node->Gather(Character, *Tool, Hit.ImpactPoint);
	}
	else if (Cast<ACharacter>(Target) || Cast<AVectraBuildingPiece>(Target) ||
		(Cast<AVectraLootContainer>(Target) && Cast<AVectraLootContainer>(Target)->ContainerType == EVectraContainerType::Barrel))
	{
		UGameplayStatics::ApplyDamage(Target, Tool->Damage, Character->GetController(), Character, nullptr);
		if (!Cast<ACharacter>(Target))
		{
			VectraSound::Broadcast(Character, VectraSound::Make(TEXT("Impact"), UVectraFootstepComponent::GetSurfaceAt(Character, Hit)), Hit.ImpactPoint);
		}
	}
	else
	{
		// rock, ground, walls you can't damage: just the thud of the tool
		VectraSound::Broadcast(Character, VectraSound::Make(TEXT("Impact"), UVectraFootstepComponent::GetSurfaceAt(Character, Hit)), Hit.ImpactPoint, nullptr, 0.7f);
	}
}

// ---------------------------------------------------------------- first-person tool

void UVectraGatherComponent::EnsureViewModel()
{
	if (ToolPivot)
	{
		return;
	}

	AShooterCharacter* Character = GetCharacter();
	UCameraComponent* Camera = Character ? Character->GetFirstPersonCameraComponent() : nullptr;
	if (!Camera)
	{
		return;
	}

	ToolPivot = NewObject<USceneComponent>(Character, TEXT("VectraToolPivot"), RF_Transient);
	ToolPivot->SetupAttachment(Camera);
	ToolPivot->SetRelativeLocation(FVector(55.f, 22.f, -24.f));
	ToolPivot->RegisterComponent();

	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	auto MakePart = [&](const TCHAR* Name, TObjectPtr<UStaticMeshComponent>& Out, TObjectPtr<UMaterialInstanceDynamic>& OutMat)
	{
		Out = NewObject<UStaticMeshComponent>(Character, Name, RF_Transient);
		Out->SetupAttachment(ToolPivot);
		Out->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Out->SetCastShadow(false);
		Out->SetOnlyOwnerSee(true);
		Out->RegisterComponent();
		if (Mat)
		{
			OutMat = UMaterialInstanceDynamic::Create(Mat, Character);
			Out->SetMaterial(0, OutMat);
		}
	};

	MakePart(TEXT("VectraToolHandle"), ToolHandle, HandleMaterial);
	MakePart(TEXT("VectraToolHead"), ToolHead, HeadMaterial);

	if (HandleMaterial)
	{
		HandleMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.30f, 0.19f, 0.09f));
	}
}

void UVectraGatherComponent::UpdateViewModel(const FVectraToolStats* Tool, float DeltaTime)
{
	if (!Tool)
	{
		if (ToolPivot)
		{
			ToolPivot->SetVisibility(false, true);
		}
		SwingAlpha = -1.f;
		return;
	}

	EnsureViewModel();
	if (!ToolPivot)
	{
		return;
	}

	ToolPivot->SetVisibility(true, true);

	if (Tool->Shape != ShownShape)
	{
		ShownShape = Tool->Shape;
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));

		if (ShownShape == 0)
		{
			// rock: just a lump in the hand
			ToolHandle->SetVisibility(false);
			ToolHead->SetStaticMesh(Sphere);
			ToolHead->SetRelativeLocation(FVector(0.f, 0.f, 4.f));
			ToolHead->SetRelativeScale3D(FVector(0.055f, 0.045f, 0.04f));
		}
		else
		{
			ToolHandle->SetVisibility(true);
			ToolHandle->SetStaticMesh(Cylinder);
			ToolHandle->SetRelativeLocation(FVector(0.f, 0.f, 18.f));
			ToolHandle->SetRelativeScale3D(FVector(0.045f, 0.045f, 0.48f));

			ToolHead->SetStaticMesh(Cube);
			if (ShownShape == 1)
			{
				// hatchet: a blade sticking forward
				ToolHead->SetRelativeLocation(FVector(7.f, 0.f, 38.f));
				ToolHead->SetRelativeScale3D(FVector(0.16f, 0.03f, 0.11f));
			}
			else
			{
				// pickaxe: a long head across the top
				ToolHead->SetRelativeLocation(FVector(0.f, 0.f, 41.f));
				ToolHead->SetRelativeScale3D(FVector(0.38f, 0.04f, 0.05f));
			}
		}
	}

	if (HeadMaterial)
	{
		HeadMaterial->SetVectorParameterValue(TEXT("Color"), Tool->HeadColor);
	}

	// swing: chop forward and come back
	float Chop = 0.f;
	if (SwingAlpha >= 0.f)
	{
		SwingAlpha += DeltaTime / SwingDuration;
		if (SwingAlpha >= 1.f)
		{
			SwingAlpha = -1.f;
		}
		else
		{
			Chop = FMath::Sin(SwingAlpha * PI);
		}
	}

	// resting pose leans the tool forward a little; the chop pitches it down hard
	ToolPivot->SetRelativeRotation(FRotator(-25.f - 75.f * Chop, -8.f, 10.f));
	ToolPivot->SetRelativeLocation(FVector(55.f + 10.f * Chop, 22.f - 8.f * Chop, -24.f + 6.f * Chop));
}
