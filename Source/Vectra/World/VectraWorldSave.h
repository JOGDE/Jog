// Vectra - everything the server keeps between restarts until the weekly wipe

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Inventory/VectraItemTypes.h"
#include "Building/VectraBuildingTypes.h"
#include "Building/VectraLock.h"
#include "World/VectraWorldState.h"
#include "VectraWorldSave.generated.h"

USTRUCT()
struct FVectraSavedPiece
{
	GENERATED_BODY()

	UPROPERTY()
	FVectraBuildPlacement Placement;

	UPROPERTY()
	uint8 Grade = 0;

	UPROPERTY()
	float Health = 0.f;

	UPROPERTY()
	FString PlacedBy;

	UPROPERTY()
	bool bDoorOpen = false;

	UPROPERTY()
	TArray<FString> Authorized;

	UPROPERTY()
	FVectraLockState Lock;

	/** Tool cupboard upkeep storage */
	UPROPERTY()
	TArray<FVectraItemStack> Items;
};

USTRUCT()
struct FVectraSavedDeployable
{
	GENERATED_BODY()

	UPROPERTY()
	FName Item;

	UPROPERTY()
	int32 Variant = 0;

	UPROPERTY()
	FTransform Transform;

	UPROPERTY()
	float Health = 0.f;

	UPROPERTY()
	TArray<FString> Extra;

	UPROPERTY()
	TArray<FVectraItemStack> Items;

	UPROPERTY()
	FVectraLockState Lock;
};

USTRUCT()
struct FVectraSavedPlayer
{
	GENERATED_BODY()

	UPROPERTY()
	FString Id;

	/** Shown over their sleeping body */
	UPROPERTY()
	FString Name;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	float Yaw = 0.f;

	UPROPERTY()
	float Health = 0.f;

	UPROPERTY()
	float Calories = 0.f;

	UPROPERTY()
	float Water = 0.f;

	UPROPERTY()
	TArray<FVectraItemStack> Items;

	UPROPERTY()
	TArray<FVectraItemStack> Wear;
};

UCLASS()
class VECTRA_API UVectraWorldSave : public USaveGame
{
	GENERATED_BODY()

public:

	static constexpr int32 CurrentVersion = 1;

	UPROPERTY()
	int32 Version = CurrentVersion;

	UPROPERTY()
	int32 WipeNumber = 1;

	/** UTC unix time of the next wipe */
	UPROPERTY()
	int64 WipeEndUnix = 0;

	/** UTC unix time this wipe started (0 in saves from before it was recorded) */
	UPROPERTY()
	int64 WipeStartUnix = 0;

	UPROPERTY()
	TArray<FVectraSavedPiece> Pieces;

	UPROPERTY()
	TArray<FVectraSavedDeployable> Deployables;

	/** Players who logged off alive (or were alive when the server stopped) */
	UPROPERTY()
	TArray<FVectraSavedPlayer> Players;

	UPROPERTY()
	TArray<FVectraTeam> Teams;

	UPROPERTY()
	TArray<FVectraSoloHero> SoloHeroes;

	/** Team / solo map marks (bases, pings) */
	UPROPERTY()
	TArray<FVectraMapPing> MapPings;
};
