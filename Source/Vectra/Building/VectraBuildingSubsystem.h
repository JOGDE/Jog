// Vectra - keeps track of every building piece; placement rules, stability and building privilege

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Building/VectraBuildingTypes.h"
#include "VectraBuildingSubsystem.generated.h"

class AVectraBuildingPiece;
class APawn;
class APlayerState;

/**
 *  Runs on every machine. Clients use it to snap and colour the placement preview;
 *  the server uses the same rules to accept or refuse a placement, and to collapse
 *  pieces that lose their support.
 */
UCLASS()
class VECTRA_API UVectraBuildingSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:

	void RegisterPiece(AVectraBuildingPiece* Piece);
	void UnregisterPiece(AVectraBuildingPiece* Piece);

	/** Server: a new building id for a fresh foundation */
	int32 AllocateBuildingId();

	// ---------- lookups ----------

	AVectraBuildingPiece* FindSurface(int32 BuildingId, const FIntVector& Cell) const;
	AVectraBuildingPiece* FindWall(int32 BuildingId, const FIntVector& Edge) const;
	AVectraBuildingPiece* FindDoor(int32 BuildingId, const FIntVector& Edge) const;
	AVectraBuildingPiece* FindStairs(int32 BuildingId, const FIntVector& Cell) const;
	AVectraBuildingPiece* FindCupboard(int32 BuildingId) const;

	/** Closest piece to a point within a radius */
	AVectraBuildingPiece* FindNearestPiece(const FVector& Location, float Radius) const;

	// ---------- placement ----------

	/**
	 *  Works out where a piece would snap when aiming from ViewLocation along ViewDir.
	 *  Picks the nearest free slot to the aim; Previous (the last snap, if any) is kept unless
	 *  the aim is clearly closer to another slot, so the ghost doesn't flicker between two.
	 *  Near your own building you can aim into open air past an edge and it still snaps.
	 *  Returns false (with a reason) when there's nothing sensible to snap to.
	 */
	bool ComputeSnap(EVectraPieceType Type, uint8 Rotation, const FVector& ViewLocation, const FVector& ViewDir, float PlayerYaw, const AActor* IgnoreActor, FVectraBuildPlacement& OutPlacement, FText& OutError, const FVectraBuildPlacement* Previous = nullptr) const;

	/**
	 *  Checks every rule for a placement: free slot, support, terrain, privilege, monuments, reach, players in the way.
	 *  For a new building it also sets Origin.Z to the foundation height. Same answer on client and server.
	 */
	bool ValidatePlacement(FVectraBuildPlacement& InOutPlacement, const FString& PlayerId, const FVector& ViewLocation, FText& OutError) const;

	/** World transform of a piece for a placement */
	static FTransform PieceTransform(const FVectraBuildPlacement& Placement);

	// ---------- privilege ----------

	/** True if a tool cupboard nearby belongs to someone else (you, or a teammate, aren't on it) */
	bool IsBuildingBlocked(const FVector& Location, const FString& PlayerId) const;

	/** No-build zone around every outpost / POI: its radius plus this margin */
	static constexpr float POIBuildMargin = 2000.f;

	/** True inside an outpost's no-build zone. OutPOIName = which one */
	static bool IsInPOIBuildZone(const UWorld* World, const FVector& Location, FString* OutPOIName = nullptr);

	/** True if a tool cupboard nearby has you (or a teammate) on it */
	bool HasBuildingPrivilege(const FVector& Location, const FString& PlayerId) const;

	/** Authorized on this cupboard, directly or through a teammate (Jonah: team members get TC access) */
	bool IsAuthorizedOnCupboard(const AVectraBuildingPiece* Cupboard, const FString& PlayerId) const;

	// ---------- upkeep and decay ----------

	/** Seconds between upkeep payments / decay steps (server) */
	static constexpr float UpkeepInterval = 600.f;

	/** What a building costs per day, summed per item */
	void GetUpkeepPerDay(int32 BuildingId, TMap<FName, float>& OutCost) const;

	/** "Upkeep: 120 Wood, 45 Stone per day\nProtected for 14h" (works on clients for the TC window) */
	FString DescribeUpkeep(int32 BuildingId) const;

	// ---------- stability ----------

	/** Server: collapse unsupported pieces of a building shortly */
	void RequestStabilityCheck(int32 BuildingId);

	/** A stable id for a player (used for cupboard authorization) */
	static FString GetPlayerId(const APawn* Pawn);
	static FString GetPlayerIdFromState(const APlayerState* PlayerState);

protected:

	void RunStabilityChecks();

	/** Server: every UpkeepInterval, cupboards pay upkeep; buildings that can't pay decay */
	void RunUpkeep();

	FTimerHandle UpkeepTimer;

	/** Fractions of an item owed by each building, carried to the next payment */
	TMap<int32, TMap<FName, float>> UpkeepDebt;

	const TArray<TWeakObjectPtr<AVectraBuildingPiece>>* GetBuilding(int32 BuildingId) const;

	TMap<int32, TArray<TWeakObjectPtr<AVectraBuildingPiece>>> Buildings;

	TSet<int32> PendingStability;
	FTimerHandle StabilityTimer;

	int32 NextBuildingId = 1;
};
