// Vectra - the building plan and hammer: placement preview, placing pieces, upgrading

#include "Building/VectraBuildComponent.h"
#include "Combat/VectraAbilityComponent.h"
#include "Building/VectraBuildingPiece.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Inventory/VectraInventoryComponent.h"
#include "Inventory/VectraItemTypes.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Camera/CameraComponent.h"
#include "ShooterCharacter.h"
#include "Crafting/VectraCraftingTypes.h"
#include "Crafting/VectraDeployable.h"
#include "GameFramework/PlayerController.h"

const FName UVectraBuildComponent::BuildingPlanItem(TEXT("building_plan"));
const FName UVectraBuildComponent::HammerItem(TEXT("hammer"));

// =====================================================================================
//  Preview ghost
// =====================================================================================

AVectraBuildPreview::AVectraBuildPreview()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Shape = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Shape"));
	Shape->SetupAttachment(RootComponent);
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (CubeMesh.Succeeded())
	{
		Shape->SetStaticMesh(CubeMesh.Object);
	}
	if (ShapeMat.Succeeded())
	{
		Shape->SetMaterial(0, ShapeMat.Object);
	}
}

void AVectraBuildPreview::ShowPiece(EVectraPieceType Type, const FTransform& Transform, bool bValid, float SkirtDepth)
{
	const bool bNewType = Type != ShownType;
	if (bNewType || FMath::Abs(SkirtDepth - ShownSkirt) > 10.f)
	{
		AVectraBuildingPiece::BuildShape(Shape, Type, false, SkirtDepth);
		ShownType = Type;
		ShownSkirt = SkirtDepth;
	}

	// glide between snap spots instead of teleporting (a new piece, a big jump or coming back into view snaps straight there)
	const bool bJump = !bHasDrawn || bNewType || IsHidden() || FVector::DistSquared(DrawnTransform.GetLocation(), Transform.GetLocation()) > FMath::Square(600.f);
	if (bJump)
	{
		DrawnTransform = Transform;
	}
	else
	{
		const float Delta = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
		const float Alpha = 1.f - FMath::Exp(-22.f * Delta);   // about 90% of the way in 0.1 s, whatever the frame rate
		DrawnTransform.SetLocation(FMath::Lerp(DrawnTransform.GetLocation(), Transform.GetLocation(), Alpha));
		DrawnTransform.SetRotation(FQuat::Slerp(DrawnTransform.GetRotation(), Transform.GetRotation(), Alpha));
		DrawnTransform.SetScale3D(Transform.GetScale3D());
	}
	bHasDrawn = true;

	if (!Material)
	{
		if (UMaterialInterface* Base = Shape->GetMaterial(0))
		{
			Material = UMaterialInstanceDynamic::Create(Base, this);
			Shape->SetMaterial(0, Material);
		}
	}

	if (Material)
	{
		// valid = blue, blocked = red (see-through ghost + outline: Astra, #38)
		Material->SetVectorParameterValue(TEXT("Color"), bValid ? FLinearColor(0.15f, 0.55f, 1.0f) : FLinearColor(0.9f, 0.15f, 0.12f));
	}

	SetActorTransform(DrawnTransform);
	SetActorHiddenInGame(false);
}

void AVectraBuildPreview::ShowBox(const FVector& Centre, const FVector& HalfExtent, const FTransform& Transform, bool bValid)
{
	Shape->ClearInstances();
	Shape->AddInstance(FTransform(FRotator::ZeroRotator, Centre, HalfExtent * 2.f / 100.f));
	ShownType = EVectraPieceType::Count;   // the next ShowPiece rebuilds its shape
	bHasDrawn = false;

	if (!Material)
	{
		if (UMaterialInterface* Base = Shape->GetMaterial(0))
		{
			Material = UMaterialInstanceDynamic::Create(Base, this);
			Shape->SetMaterial(0, Material);
		}
	}
	if (Material)
	{
		Material->SetVectorParameterValue(TEXT("Color"), bValid ? FLinearColor(0.15f, 0.55f, 1.0f) : FLinearColor(0.9f, 0.15f, 0.12f));
	}

	SetActorTransform(Transform);
	SetActorHiddenInGame(false);
}

void AVectraBuildPreview::HidePreview()
{
	SetActorHiddenInGame(true);
}

// =====================================================================================
//  Build component
// =====================================================================================

UVectraBuildComponent::UVectraBuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

const TArray<EVectraPieceType>& UVectraBuildComponent::GetPieceOrder()
{
	static const TArray<EVectraPieceType> Order = {
		EVectraPieceType::Foundation,
		EVectraPieceType::Wall,
		EVectraPieceType::Doorway,
		EVectraPieceType::Window,
		EVectraPieceType::HalfWall,
		EVectraPieceType::LowWall,
		EVectraPieceType::WallFrame,
		EVectraPieceType::Floor,
		EVectraPieceType::FloorFrame,
		EVectraPieceType::Roof,
		EVectraPieceType::Stairs,
		EVectraPieceType::Door,
		EVectraPieceType::DoubleDoor,
		EVectraPieceType::GarageDoor,
		EVectraPieceType::WindowBars,
		EVectraPieceType::ToolCupboard,
	};
	return Order;
}

AShooterCharacter* UVectraBuildComponent::GetCharacter() const
{
	return Cast<AShooterCharacter>(GetOwner());
}

static FName HeldItem(const AShooterCharacter* Character)
{
	if (!Character || !Character->GetInventory())
	{
		return NAME_None;
	}

	const int32 Slot = Character->GetSelectedHotbarSlot();
	return Slot >= 0 ? Character->GetInventory()->GetSlot(Slot).ItemId : NAME_None;
}

bool UVectraBuildComponent::IsHoldingBuildingPlan() const
{
	return HeldItem(GetCharacter()) == BuildingPlanItem;
}

bool UVectraBuildComponent::IsHoldingHammer() const
{
	return HeldItem(GetCharacter()) == HammerItem;
}

void UVectraBuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseWheel(false);

	if (Preview)
	{
		Preview->Destroy();
		Preview = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

void UVectraBuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->IsLocallyControlled() || !Character->IsPlayerControlled())
	{
		return;
	}

	TickWheel();

	if (Character->IsDead() || Character->IsInventoryOpen())
	{
		HidePreview();
		PromptText = FText::GetEmpty();
		return;
	}

	if (IsHoldingBuildingPlan())
	{
		UpdatePlanPreview();
	}
	else if (const FVectraDeployableInfo* Deployable = GetHeldDeployable())
	{
		UpdateDeployPreview(*Deployable);
	}
	else
	{
		HidePreview();

		if (IsHoldingHammer())
		{
			UpdateHammerPrompt();
		}
		else
		{
			PromptText = FText::GetEmpty();
		}
	}
}

void UVectraBuildComponent::HidePreview()
{
	if (Preview)
	{
		Preview->HidePreview();
	}

	bHasPlacement = false;
	bPlacementValid = false;
}

/** Forge's passive: building and upgrading cost less */
static int32 ScaleCost(const AShooterCharacter* Character, int32 Amount)
{
	return FMath::Max(1, FMath::CeilToInt(Amount * UVectraAbilityComponent::GetBuildCostMultiplier(Character)));
}

static FString CostText(FName Item, int32 Amount, const UVectraInventoryComponent* Inventory, bool& bOutAffordable)
{
	const int32 Have = Inventory ? Inventory->CountItem(Item) : 0;
	bOutAffordable = Have >= Amount;
	return FString::Printf(TEXT("%d %s (have %d)"), Amount, *VectraItems::GetDisplayName(Item).ToString(), Have);
}

void UVectraBuildComponent::UpdatePlanPreview()
{
	AShooterCharacter* Character = GetCharacter();
	UVectraBuildingSubsystem* Subsystem = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>();
	if (!Character || !Subsystem)
	{
		return;
	}

	if (!Preview)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Preview = GetWorld()->SpawnActor<AVectraBuildPreview>(AVectraBuildPreview::StaticClass(), FTransform::Identity, Params);
	}

	const TArray<EVectraPieceType>& Order = GetPieceOrder();
	PieceIndex = FMath::Clamp(PieceIndex, 0, Order.Num() - 1);
	// while the wheel is open the ghost shows the piece under the pointer
	const int32 Hover = bHammerWheel ? INDEX_NONE : GetWheelHover();
	const EVectraPieceType Type = Order[Hover != INDEX_NONE ? Hover : PieceIndex];

	const FVector ViewLocation = Character->GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector ViewDir = Character->GetBaseAimRotation().Vector();

	FText Error;
	FVectraBuildPlacement Placement;
	bHasPlacement = Subsystem->ComputeSnap(Type, Rotation, ViewLocation, ViewDir, Character->GetActorRotation().Yaw, Character, Placement, Error,
		bHasLastSnap ? &LastSnap : nullptr);
	bHasLastSnap = bHasPlacement;
	if (bHasPlacement)
	{
		LastSnap = Placement;
	}

	bPlacementValid = false;
	if (bHasPlacement)
	{
		bPlacementValid = Subsystem->ValidatePlacement(Placement, UVectraBuildingSubsystem::GetPlayerId(Character), ViewLocation, Error);
		CurrentPlacement = Placement;
	}

	// cost
	FName CostItem;
	int32 CostAmount = 0;
	VectraBuild::GetPlaceCost(Type, CostItem, CostAmount);
	CostAmount = ScaleCost(Character, CostAmount);
	bool bAffordable = false;
	const FString Cost = CostText(CostItem, CostAmount, Character->GetInventory(), bAffordable);

	if (bPlacementValid && !bAffordable)
	{
		bPlacementValid = false;
		Error = FText::FromString(FString::Printf(TEXT("Not enough %s"), *VectraItems::GetDisplayName(CostItem).ToString()));
	}

	if (bHasPlacement && Preview)
	{
		const FTransform PieceXf = UVectraBuildingSubsystem::PieceTransform(Placement);
		const float Skirt = Type == EVectraPieceType::Foundation ? AVectraBuildingPiece::ComputeSkirtDepth(GetWorld(), PieceXf) : 0.f;
		Preview->ShowPiece(Type, PieceXf, bPlacementValid, Skirt);
	}
	else if (Preview)
	{
		Preview->HidePreview();
	}

	FString Line = FString::Printf(TEXT("%s  -  %s\nLMB place   R rotate   hold RMB pick piece"), *VectraBuild::GetPieceName(Type).ToString(), *Cost);
	if (!bPlacementValid && !Error.IsEmpty())
	{
		Line = Error.ToString() + TEXT("\n") + Line;
	}

	PromptText = FText::FromString(Line);
	bPromptError = !bPlacementValid;
}

AVectraBuildingPiece* UVectraBuildComponent::TraceForPiece(float Distance) const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character)
	{
		return nullptr;
	}

	const FVector Start = Character->GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * Distance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraHammer), false, Character);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return Cast<AVectraBuildingPiece>(Hit.GetActor());
	}

	return nullptr;
}

AActor* UVectraBuildComponent::TraceForDeployable(float Distance) const
{
	const AShooterCharacter* Character = GetCharacter();
	if (!Character)
	{
		return nullptr;
	}

	const FVector Start = Character->GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * Distance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraHammerDeployable), false, Character);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params) && Cast<IVectraDeployable>(Hit.GetActor()))
	{
		return Hit.GetActor();
	}

	return nullptr;
}

void UVectraBuildComponent::ServerPickUpDeployable_Implementation(AActor* Target)
{
	AShooterCharacter* Character = GetCharacter();
	IVectraDeployable* Deployable = Cast<IVectraDeployable>(Target);
	UVectraBuildingSubsystem* Subsystem = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>();
	if (!Character || !Deployable || !IsValid(Target) || Character->IsDead() || !IsHoldingHammer() || !Character->GetInventory())
	{
		return;
	}

	if (FVector::Dist(Target->GetActorLocation(), Character->GetPawnViewLocation()) > 600.f)
	{
		return;
	}

	FText Reason;
	if (Subsystem && Subsystem->IsBuildingBlocked(Target->GetActorLocation(), UVectraBuildingSubsystem::GetPlayerId(Character)))
	{
		Character->ClientNotice(TEXT("Building blocked: someone else's tool cupboard"));
		return;
	}
	if (!Deployable->CanPickUp(Reason))
	{
		Character->ClientNotice(Reason.ToString());
		return;
	}

	const FName Item = Deployable->GetDeployItem();
	if (Character->GetInventory()->AddItem(Item, 1) > 0)
	{
		Character->ClientNotice(TEXT("Inventory full"));
		return;
	}

	Character->ClientGatherFeedback(Item, 1);
	Target->Destroy();
}

void UVectraBuildComponent::UpdateHammerPrompt()
{
	const AShooterCharacter* Character = GetCharacter();
	const AVectraBuildingPiece* Piece = TraceForPiece(400.f);

	if (!Piece)
	{
		if (const AActor* DeployActor = TraceForDeployable(400.f))
		{
			const IVectraDeployable* Deployable = Cast<IVectraDeployable>(DeployActor);
			PromptText = FText::FromString(FString::Printf(TEXT("%s  %d / %d HP\nLMB pick up"),
				*VectraItems::GetDisplayName(Deployable->GetDeployItem()).ToString(),
				FMath::CeilToInt(Deployable->GetDeployHealth()), FMath::RoundToInt(Deployable->GetDeployMaxHealth())));
			bPromptError = false;
			return;
		}

		PromptText = FText::FromString(TEXT("Hammer: aim at a building piece to upgrade it, or a deployable to pick it up"));
		bPromptError = false;
		return;
	}

	FString Line = FString::Printf(TEXT("%s (%s)  %d / %d HP  %s"),
		*VectraBuild::GetPieceName(Piece->PieceType).ToString(), *VectraBuild::GetUpgradeLabel(Piece->PieceType, Piece->Grade),
		FMath::CeilToInt(Piece->Health), FMath::RoundToInt(Piece->GetMaxHealth()),
		VectraBuild::GetDamageStateName(VectraBuild::GetDamageState(Piece->Health, Piece->GetMaxHealth())));

	bPromptError = false;

	if (!VectraBuild::CanUpgrade(Piece->PieceType))
	{
		Line += TEXT("\nCan't be upgraded");
	}
	else if (VectraBuild::GetNextGrade(Piece->PieceType, Piece->Grade) == EVectraBuildGrade::Count)
	{
		Line += TEXT("\nFully upgraded");
	}
	else
	{
		const EVectraBuildGrade Next = VectraBuild::GetNextGrade(Piece->PieceType, Piece->Grade);
		FName Item;
		int32 Amount = 0;
		VectraBuild::GetUpgradeCost(Piece->PieceType, Next, Item, Amount);
		Amount = ScaleCost(Character, Amount);
		bool bAffordable = false;
		const FString Cost = CostText(Item, Amount, Character ? Character->GetInventory() : nullptr, bAffordable);
		Line += FString::Printf(TEXT("\nLMB upgrade to %s  -  %s\nHold RMB: pick any grade"), *VectraBuild::GetUpgradeLabel(Piece->PieceType, Next), *Cost);
		bPromptError = !bAffordable;
	}

	PromptText = FText::FromString(Line);
}

bool UVectraBuildComponent::HandlePrimary()
{
	// left click while the wheel is open picks the piece instead of placing
	if (bWheelOpen)
	{
		CloseWheel(true);
		return true;
	}

	if (IsHoldingBuildingPlan())
	{
		if (bHasPlacement && bPlacementValid)
		{
			ServerPlace(CurrentPlacement);
		}
		return true;
	}

	if (const FVectraDeployableInfo* Deployable = GetHeldDeployable())
	{
		if (bDeployValid)
		{
			ServerPlaceDeployable(Deployable->Item, DeployLocation, DeployYaw);
		}
		return true;
	}

	if (IsHoldingHammer())
	{
		if (AVectraBuildingPiece* Piece = TraceForPiece(400.f))
		{
			ServerUpgrade(Piece, EVectraBuildGrade::Count);
		}
		else if (AActor* Deployable = TraceForDeployable(400.f))
		{
			ServerPickUpDeployable(Deployable);
		}
		return true;
	}

	return false;
}

void UVectraBuildComponent::HandleCycle()
{
	if (IsHoldingBuildingPlan())
	{
		OpenWheel();
	}
	else if (IsHoldingHammer())
	{
		OpenHammerWheel();
	}
}

bool UVectraBuildComponent::HandleCycleReleased()
{
	if (!bWheelOpen)
	{
		return false;
	}
	CloseWheel(true);
	return true;
}

// =====================================================================================
//  Piece wheel
// =====================================================================================

namespace VectraWheel
{
	/** Mouse units for the pointer to go from the centre to the rim */
	static constexpr float MouseUnitsToRim = 120.f;

	/**
	 *  Mouse Y comes through about 3.5x weaker than X here (Jonah's test: ~600 counts to the rim
	 *  sideways, ~2100 up/down), so Y is boosted to make the wheel feel the same in every direction.
	 */
	static constexpr float VerticalBoost = 3.5f;

	/** Pointer has to be this far out (0..1) before a piece is picked */
	static constexpr float DeadZone = 0.35f;

	/** The hammer's grade wheel, clockwise from the top */
	static const EVectraBuildGrade Grades[4] = { EVectraBuildGrade::Wood, EVectraBuildGrade::Stone, EVectraBuildGrade::Metal, EVectraBuildGrade::Armored };
}

void UVectraBuildComponent::OpenHammerWheel()
{
	if (bWheelOpen)
	{
		return;
	}

	AVectraBuildingPiece* Piece = TraceForPiece(400.f);
	if (!Piece || !VectraBuild::CanUpgrade(Piece->PieceType) || VectraBuild::GetNextGrade(Piece->PieceType, Piece->Grade) == EVectraBuildGrade::Count)
	{
		return;
	}

	WheelTarget = Piece;
	bHammerWheel = true;
	OpenWheel();
	if (!bWheelOpen)
	{
		bHammerWheel = false;
		WheelTarget = nullptr;
	}
}

void UVectraBuildComponent::OpenWheel()
{
	if (bWheelOpen)
	{
		return;
	}
	if (IsHoldingBuildingPlan())
	{
		bHammerWheel = false;
	}

	AShooterCharacter* Character = GetCharacter();
	if (!Character || !Character->IsLocallyControlled() || Character->IsDead() || Character->IsAnyWindowOpen())
	{
		return;
	}

	bWheelOpen = true;
	WheelPointer = FVector2D::ZeroVector;

	if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
	{
		PC->SetIgnoreLookInput(true);
	}
}

void UVectraBuildComponent::CloseWheel(bool bApply)
{
	if (!bWheelOpen)
	{
		return;
	}

	if (bApply)
	{
		const int32 Hover = GetWheelHover();
		if (Hover != INDEX_NONE && IsWheelOptionEnabled(Hover))
		{
			if (bHammerWheel)
			{
				if (AVectraBuildingPiece* Piece = WheelTarget.Get())
				{
					ServerUpgrade(Piece, VectraWheel::Grades[Hover]);
				}
			}
			else
			{
				SelectPiece(Hover);
			}
		}
	}

	bWheelOpen = false;
	bHammerWheel = false;
	WheelTarget = nullptr;
	WheelPointer = FVector2D::ZeroVector;

	if (AShooterCharacter* Character = GetCharacter())
	{
		if (APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			PC->SetIgnoreLookInput(false);
		}
	}
}

int32 UVectraBuildComponent::GetWheelHover() const
{
	if (!bWheelOpen || WheelPointer.Size() < VectraWheel::DeadZone)
	{
		return INDEX_NONE;
	}

	// options go clockwise from the top: angle 0 = straight up
	const int32 Count = GetWheelCount();
	const float Step = 360.f / Count;
	float Angle = FMath::RadiansToDegrees(FMath::Atan2(float(WheelPointer.X), float(WheelPointer.Y)));
	Angle = FMath::Fmod(Angle + Step * 0.5f + 360.f, 360.f);
	return FMath::Clamp(FMath::FloorToInt(Angle / Step), 0, Count - 1);
}

void UVectraBuildComponent::SelectPiece(int32 Index)
{
	if (GetPieceOrder().IsValidIndex(Index))
	{
		PieceIndex = Index;
	}
}

FString UVectraBuildComponent::GetPieceCostText(EVectraPieceType Type, bool& bOutAffordable) const
{
	const AShooterCharacter* Character = GetCharacter();
	FName CostItem;
	int32 CostAmount = 0;
	VectraBuild::GetPlaceCost(Type, CostItem, CostAmount);
	CostAmount = ScaleCost(Character, CostAmount);
	return CostText(CostItem, CostAmount, Character ? Character->GetInventory() : nullptr, bOutAffordable);
}

int32 UVectraBuildComponent::GetWheelCount() const
{
	return bHammerWheel ? int32(UE_ARRAY_COUNT(VectraWheel::Grades)) : GetPieceOrder().Num();
}

FString UVectraBuildComponent::GetWheelLabel(int32 Index) const
{
	if (bHammerWheel)
	{
		const AVectraBuildingPiece* Piece = WheelTarget.Get();
		if (Index < 0 || Index >= GetWheelCount())
		{
			return FString();
		}
		return Piece ? VectraBuild::GetUpgradeLabel(Piece->PieceType, VectraWheel::Grades[Index]) : VectraBuild::GetGradeName(VectraWheel::Grades[Index]).ToString();
	}
	return GetPieceOrder().IsValidIndex(Index) ? VectraBuild::GetPieceName(GetPieceOrder()[Index]).ToString() : FString();
}

FString UVectraBuildComponent::GetWheelCost(int32 Index, bool& bOutAffordable) const
{
	bOutAffordable = false;
	if (Index < 0 || Index >= GetWheelCount())
	{
		return FString();
	}

	if (!bHammerWheel)
	{
		return GetPieceCostText(GetPieceOrder()[Index], bOutAffordable);
	}

	const AVectraBuildingPiece* Piece = WheelTarget.Get();
	if (!Piece)
	{
		return FString();
	}
	if (!IsWheelOptionEnabled(Index))
	{
		return Piece->Grade >= VectraWheel::Grades[Index] ? TEXT("Already this grade or better") : TEXT("Not for this piece");
	}

	const AShooterCharacter* Character = GetCharacter();
	FName Item;
	int32 Amount = 0;
	VectraBuild::GetUpgradeCost(Piece->PieceType, VectraWheel::Grades[Index], Item, Amount);
	Amount = ScaleCost(Character, Amount);
	return CostText(Item, Amount, Character ? Character->GetInventory() : nullptr, bOutAffordable);
}

bool UVectraBuildComponent::IsWheelOptionCurrent(int32 Index) const
{
	if (bHammerWheel)
	{
		const AVectraBuildingPiece* Piece = WheelTarget.Get();
		return Piece && Index >= 0 && Index < GetWheelCount() && Piece->Grade == VectraWheel::Grades[Index];
	}
	return Index == PieceIndex;
}

bool UVectraBuildComponent::IsWheelOptionEnabled(int32 Index) const
{
	if (Index < 0 || Index >= GetWheelCount())
	{
		return false;
	}
	if (!bHammerWheel)
	{
		return true;
	}

	const AVectraBuildingPiece* Piece = WheelTarget.Get();
	if (!Piece || !VectraBuild::CanUpgrade(Piece->PieceType) || VectraWheel::Grades[Index] <= Piece->Grade)
	{
		return false;
	}
	// doors and window bars only come in wood, sheet metal and armored
	if (VectraBuild::IsInsert(Piece->PieceType) && VectraWheel::Grades[Index] == EVectraBuildGrade::Stone)
	{
		return false;
	}
	return true;
}

FLinearColor UVectraBuildComponent::GetWheelGroupColor(int32 Index) const
{
	if (bHammerWheel)
	{
		return (Index >= 0 && Index < GetWheelCount()) ? VectraBuild::GetGradeColor(VectraWheel::Grades[Index]) : FLinearColor::Gray;
	}

	if (!GetPieceOrder().IsValidIndex(Index))
	{
		return FLinearColor::Gray;
	}

	// colour strip per kind of piece (placeholder until Astra styles it, #38)
	switch (GetPieceOrder()[Index])
	{
	case EVectraPieceType::Foundation:
	case EVectraPieceType::Floor:
	case EVectraPieceType::FloorFrame:
	case EVectraPieceType::Roof:
	case EVectraPieceType::Stairs:
		return FLinearColor(0.25f, 0.55f, 0.95f, 1.f);   // floors and levels
	case EVectraPieceType::Door:
	case EVectraPieceType::DoubleDoor:
	case EVectraPieceType::GarageDoor:
	case EVectraPieceType::WindowBars:
		return FLinearColor(0.95f, 0.55f, 0.15f, 1.f);   // doors and defences
	case EVectraPieceType::ToolCupboard:
		return FLinearColor(0.35f, 0.85f, 0.40f, 1.f);   // base claim
	default:
		return FLinearColor(0.75f, 0.75f, 0.75f, 1.f);   // walls
	}
}

void UVectraBuildComponent::TickWheel()
{
	if (!bWheelOpen)
	{
		return;
	}

	AShooterCharacter* Character = GetCharacter();
	const bool bStillHolding = bHammerWheel ? (IsHoldingHammer() && WheelTarget.IsValid()) : IsHoldingBuildingPlan();
	if (!Character || !bStillHolding || Character->IsDead() || Character->IsDowned() || Character->IsAnyWindowOpen())
	{
		CloseWheel(false);
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (!PC)
	{
		return;
	}

	float DeltaX = 0.f;
	float DeltaY = 0.f;
	PC->GetInputMouseDelta(DeltaX, DeltaY);
	WheelPointer += FVector2D(DeltaX, DeltaY * VectraWheel::VerticalBoost) / VectraWheel::MouseUnitsToRim;
	if (WheelPointer.Size() > 1.f)
	{
		WheelPointer = WheelPointer.GetSafeNormal();
	}
}

bool UVectraBuildComponent::HandleRotate()
{
	if (IsHoldingBuildingPlan() || GetHeldDeployable())
	{
		Rotation = (Rotation + 1) % 4;
		return true;
	}
	return false;
}

void UVectraBuildComponent::ServerPlace_Implementation(FVectraBuildPlacement Placement)
{
	AShooterCharacter* Character = GetCharacter();
	UVectraBuildingSubsystem* Subsystem = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>();
	if (!Character || !Subsystem || Character->IsDead() || !IsHoldingBuildingPlan() || !Character->GetInventory())
	{
		return;
	}

	if (static_cast<uint8>(Placement.Type) >= static_cast<uint8>(EVectraPieceType::Count))
	{
		return;
	}

	// the server checks everything again with its own view of the world
	FText Error;
	const FString PlayerId = UVectraBuildingSubsystem::GetPlayerId(Character);
	if (!Subsystem->ValidatePlacement(Placement, PlayerId, Character->GetPawnViewLocation(), Error))
	{
		return;
	}

	FName CostItem;
	int32 CostAmount = 0;
	VectraBuild::GetPlaceCost(Placement.Type, CostItem, CostAmount);
	CostAmount = ScaleCost(Character, CostAmount);
	if (Character->GetInventory()->CountItem(CostItem) < CostAmount)
	{
		return;
	}

	if (Placement.BuildingId == 0)
	{
		Placement.BuildingId = Subsystem->AllocateBuildingId();
	}

	const FTransform Transform = UVectraBuildingSubsystem::PieceTransform(Placement);
	AVectraBuildingPiece* Piece = GetWorld()->SpawnActorDeferred<AVectraBuildingPiece>(AVectraBuildingPiece::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Piece)
	{
		return;
	}

	Piece->InitFromPlacement(Placement, PlayerId);
	Piece->FinishSpawning(Transform);

	Character->GetInventory()->RemoveItem(CostItem, CostAmount);
}

void UVectraBuildComponent::ServerUpgrade_Implementation(AVectraBuildingPiece* Piece, EVectraBuildGrade ToGrade)
{
	AShooterCharacter* Character = GetCharacter();
	UVectraBuildingSubsystem* Subsystem = GetWorld()->GetSubsystem<UVectraBuildingSubsystem>();
	if (!Character || !Subsystem || !IsValid(Piece) || Character->IsDead() || !IsHoldingHammer() || !Character->GetInventory())
	{
		return;
	}

	EVectraBuildGrade Next = VectraBuild::GetNextGrade(Piece->PieceType, Piece->Grade);
	if (Next == EVectraBuildGrade::Count)
	{
		return;
	}

	// grade wheel: straight to a higher grade (only ones that piece can have)
	if (ToGrade != EVectraBuildGrade::Count)
	{
		if (ToGrade <= Piece->Grade || ToGrade > EVectraBuildGrade::Armored ||
			(VectraBuild::IsInsert(Piece->PieceType) && ToGrade == EVectraBuildGrade::Stone))
		{
			return;
		}
		Next = ToGrade;
	}

	if (FVector::Dist(Piece->GetActorLocation(), Character->GetPawnViewLocation()) > 600.f)
	{
		return;
	}

	if (Subsystem->IsBuildingBlocked(Piece->GetActorLocation(), UVectraBuildingSubsystem::GetPlayerId(Character)))
	{
		return;
	}

	FName Item;
	int32 Amount = 0;
	VectraBuild::GetUpgradeCost(Piece->PieceType, Next, Item, Amount);
	Amount = ScaleCost(Character, Amount);
	if (Character->GetInventory()->CountItem(Item) < Amount)
	{
		return;
	}

	Character->GetInventory()->RemoveItem(Item, Amount);
	Piece->UpgradeTo(Next);
}

// =====================================================================================
//  Deployables (workbench, furnace)
// =====================================================================================

const FVectraDeployableInfo* UVectraBuildComponent::GetHeldDeployable() const
{
	return VectraCrafting::GetDeployable(HeldItem(GetCharacter()));
}

bool UVectraBuildComponent::ValidateDeployable(const FVectraDeployableInfo& Info, const FVector& Location, float Yaw, const FVector& Normal, FText& OutError) const
{
	UWorld* World = GetWorld();
	const AShooterCharacter* Character = GetCharacter();
	if (!World || !Character)
	{
		return false;
	}

	if (Normal.Z < 0.7f)
	{
		OutError = FText::FromString(TEXT("Too steep"));
		return false;
	}

	if (FVector::Dist(Location, Character->GetPawnViewLocation()) > 450.f)
	{
		OutError = FText::FromString(TEXT("Too far away"));
		return false;
	}

	FString POIName;
	if (UVectraBuildingSubsystem::IsInPOIBuildZone(World, Location, &POIName))
	{
		OutError = FText::FromString(FString::Printf(TEXT("Can't place here: %s is a no-build zone"), *POIName));
		return false;
	}

	if (const UVectraBuildingSubsystem* Buildings = World->GetSubsystem<UVectraBuildingSubsystem>())
	{
		if (Buildings->IsBuildingBlocked(Location, UVectraBuildingSubsystem::GetPlayerId(Character)))
		{
			OutError = FText::FromString(TEXT("Building blocked: someone else's tool cupboard"));
			return false;
		}
	}

	// room for it: nothing (players, walls, other deployables, trees) inside its box
	const FQuat Rot = FRotator(0.f, Yaw, 0.f).Quaternion();
	const FVector Centre = Location + Rot.RotateVector(Info.CentreOffset) + FVector(0.f, 0.f, 4.f);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraDeployCheck), false);
	if (Preview)
	{
		Params.AddIgnoredActor(Preview.Get());
	}

	if (World->OverlapAnyTestByObjectType(Centre, Rot, Objects, FCollisionShape::MakeBox(Info.HalfExtent - FVector(4.f)), Params))
	{
		OutError = FText::FromString(TEXT("Not enough room"));
		return false;
	}

	return true;
}

void UVectraBuildComponent::UpdateDeployPreview(const FVectraDeployableInfo& Info)
{
	AShooterCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	if (!Preview)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		Preview = GetWorld()->SpawnActor<AVectraBuildPreview>(AVectraBuildPreview::StaticClass(), FTransform::Identity, Params);
	}

	const FVector Start = Character->GetFirstPersonCameraComponent()->GetComponentLocation();
	const FVector End = Start + Character->GetBaseAimRotation().Vector() * 400.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraDeployAim), false, Character);
	Params.AddIgnoredActor(Preview.Get());

	const FString Name = VectraItems::GetDisplayName(Info.Item).ToString();
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		bDeployValid = false;
		Preview->HidePreview();
		PromptText = FText::FromString(FString::Printf(TEXT("%s\nAim at the ground or a floor"), *Name));
		bPromptError = true;
		return;
	}

	DeployLocation = Hit.ImpactPoint;
	DeployYaw = Character->GetActorRotation().Yaw + 180.f + Rotation * 90.f;   // front faces you

	FText Error;
	bDeployValid = ValidateDeployable(Info, DeployLocation, DeployYaw, Hit.ImpactNormal, Error);

	Preview->ShowBox(Info.CentreOffset, Info.HalfExtent, FTransform(FRotator(0.f, DeployYaw, 0.f), DeployLocation), bDeployValid);

	FString Line = FString::Printf(TEXT("%s  -  LMB place   R rotate"), *Name);
	if (!bDeployValid)
	{
		Line = Error.ToString() + TEXT("\n") + Line;
	}
	PromptText = FText::FromString(Line);
	bPromptError = !bDeployValid;
}

void UVectraBuildComponent::ServerPlaceDeployable_Implementation(FName Item, FVector Location, float Yaw)
{
	AShooterCharacter* Character = GetCharacter();
	const FVectraDeployableInfo* Info = GetHeldDeployable();
	if (!Character || Character->IsDead() || !Info || Info->Item != Item || !Character->GetInventory())
	{
		return;
	}

	// the server finds the surface itself
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(VectraDeployGround), false, Character);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0, 0, 40), Location - FVector(0, 0, 60), ECC_Visibility, Params))
	{
		return;
	}

	FText Error;
	if (!ValidateDeployable(*Info, Hit.ImpactPoint, Yaw, Hit.ImpactNormal, Error))
	{
		return;
	}

	const FTransform SpawnTransform(FRotator(0.f, Yaw, 0.f), Hit.ImpactPoint);
	AActor* Placed = GetWorld()->SpawnActorDeferred<AActor>(Info->Class, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Placed)
	{
		if (IVectraDeployable* Deployable = Cast<IVectraDeployable>(Placed))
		{
			Deployable->InitDeployed(Info->Variant, UVectraBuildingSubsystem::GetPlayerId(Character));
		}
		Placed->FinishSpawning(SpawnTransform);
		Character->GetInventory()->RemoveItem(Item, 1);
	}
}
