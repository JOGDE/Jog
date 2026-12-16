// Vectra - Rust-style building: shared types, grid constants, costs

#pragma once

#include "CoreMinimal.h"
#include "VectraBuildingTypes.generated.h"

/** Everything you can place with the building plan */
UENUM(BlueprintType)
enum class EVectraPieceType : uint8
{
	Foundation,
	Wall,
	Doorway,
	Window,
	Floor,
	Stairs,
	Door,
	ToolCupboard,
	HalfWall,
	LowWall,
	WallFrame,
	FloorFrame,
	Roof,
	// raid update: these go into an opening the way a Door goes into a Doorway (keep new types at the end: saves store the number)
	DoubleDoor,     // Twin-Hinged Bastion Doors, in a Wall Frame
	GarageDoor,     // Roll-Rig Shutter, in a Wall Frame
	WindowBars,     // Grate-Guard Window Bars, in a Window Wall
	Count UMETA(Hidden),
};

/** Upgrade tiers, hit a piece with the hammer to go up one */
UENUM(BlueprintType)
enum class EVectraBuildGrade : uint8
{
	Twig,
	Wood,
	Stone,
	Metal,
	Armored,
	Count UMETA(Hidden),
};

/**
 *  Where a piece goes on its building's grid. Every building has its own grid, set by its first foundation.
 *
 *  Cells (foundation, floor, stairs, tool cupboard): Key = (x, y, level), centre at (x*300, y*300, level*300).
 *  Edges (wall, doorway, window, door): Key = (ex, ey, level) in half-cells. One of ex/ey is odd:
 *      ex odd = the wall sits on the line x = ex*150 and runs along Y. Bottom of the wall at level*300.
 */
USTRUCT(BlueprintType)
struct FVectraBuildPlacement
{
	GENERATED_BODY()

	UPROPERTY()
	EVectraPieceType Type = EVectraPieceType::Foundation;

	/** 0 = start a new building */
	UPROPERTY()
	int32 BuildingId = 0;

	/** World position of the building's grid origin (top of its first foundation) */
	UPROPERTY()
	FVector Origin = FVector::ZeroVector;

	/** Grid rotation */
	UPROPERTY()
	float Yaw = 0.f;

	UPROPERTY()
	FIntVector Key = FIntVector::ZeroValue;

	/** Quarter turns (stairs, doors, flipping walls) */
	UPROPERTY()
	uint8 Rotation = 0;
};

namespace VectraBuild
{
	static constexpr float CellSize = 300.f;      // 3 m squares
	static constexpr float LevelHeight = 300.f;   // 3 m floors
	static constexpr float WallThickness = 20.f;
	static constexpr float FoundationDepth = 400.f;
	static constexpr float MaxSkirtDepth = 600.f;       // extra support a foundation can grow under its low side on a slope
	static constexpr float MaxFoundationSlope = 500.f;  // highest minus lowest ground under a new foundation
	static constexpr float PrivilegeRadius = 2500.f;   // tool cupboard reach (25 m)
	static constexpr float MaxBuildDistance = 800.f;   // how far away you can place

	/** Pieces that take up a wall slot on a cell edge */
	inline bool IsWallSlot(EVectraPieceType Type)
	{
		return Type == EVectraPieceType::Wall || Type == EVectraPieceType::Doorway || Type == EVectraPieceType::Window ||
			Type == EVectraPieceType::HalfWall || Type == EVectraPieceType::LowWall || Type == EVectraPieceType::WallFrame;
	}

	/** Doors that open and close and take a lock */
	inline bool IsDoorType(EVectraPieceType Type)
	{
		return Type == EVectraPieceType::Door || Type == EVectraPieceType::DoubleDoor || Type == EVectraPieceType::GarageDoor;
	}

	/** Pieces that fill an opening in a wall slot (doors, window bars) */
	inline bool IsInsert(EVectraPieceType Type)
	{
		return IsDoorType(Type) || Type == EVectraPieceType::WindowBars;
	}

	/** The wall piece an insert goes into: Doorway for a door, Wall Frame for double/garage doors, Window for bars */
	inline EVectraPieceType GetInsertFrame(EVectraPieceType Type)
	{
		switch (Type)
		{
		case EVectraPieceType::Door:       return EVectraPieceType::Doorway;
		case EVectraPieceType::DoubleDoor:
		case EVectraPieceType::GarageDoor: return EVectraPieceType::WallFrame;
		case EVectraPieceType::WindowBars: return EVectraPieceType::Window;
		default:                           return EVectraPieceType::Count;
		}
	}

	/** Pieces placed on cell edges (walls, doors, window bars) */
	inline bool IsEdgePiece(EVectraPieceType Type)
	{
		return IsWallSlot(Type) || IsInsert(Type);
	}

	/** Pieces that take up a cell's floor slot */
	inline bool IsSurfaceSlot(EVectraPieceType Type)
	{
		return Type == EVectraPieceType::Foundation || Type == EVectraPieceType::Floor ||
			Type == EVectraPieceType::FloorFrame || Type == EVectraPieceType::Roof;
	}

	/** Surfaces you can put walls, stairs and cupboards on (not roofs) */
	inline bool IsSurface(EVectraPieceType Type)
	{
		return Type == EVectraPieceType::Foundation || Type == EVectraPieceType::Floor || Type == EVectraPieceType::FloorFrame;
	}

	/** Full-height walls that can hold up the floor above them */
	inline bool SupportsAbove(EVectraPieceType Type)
	{
		return Type == EVectraPieceType::Wall || Type == EVectraPieceType::Doorway || Type == EVectraPieceType::Window || Type == EVectraPieceType::WallFrame;
	}

	/** Pieces placed in a cell above level 0 that need walls under them */
	inline bool IsUpperSurface(EVectraPieceType Type)
	{
		return Type == EVectraPieceType::Floor || Type == EVectraPieceType::FloorFrame || Type == EVectraPieceType::Roof;
	}

	VECTRA_API FText GetPieceName(EVectraPieceType Type);
	VECTRA_API FText GetGradeName(EVectraBuildGrade Grade);

	/** Health of a piece at a grade */
	VECTRA_API float GetMaxHealth(EVectraBuildGrade Grade);

	/** Item and amount to place a piece (twig) */
	VECTRA_API void GetPlaceCost(EVectraPieceType Type, FName& OutItem, int32& OutAmount);

	/** Item and amount to upgrade a piece to the given grade */
	VECTRA_API void GetUpgradeCost(EVectraPieceType Type, EVectraBuildGrade ToGrade, FName& OutItem, int32& OutAmount);

	/**
	 *  Upkeep a piece costs per day from the tool cupboard: 10% of what it took to build it to its grade.
	 *  Returns false for pieces that cost nothing (twig, the cupboard itself).
	 */
	VECTRA_API bool GetUpkeepPerDay(EVectraPieceType Type, EVectraBuildGrade Grade, FName& OutItem, float& OutPerDay);

	/** Hours a piece at full health lasts once upkeep stops (Rust: twig 1h ... armored 12h) */
	VECTRA_API float GetDecayHours(EVectraBuildGrade Grade);

	/** Tool cupboards can't be upgraded. Doors and window bars can (wood -> sheet metal -> armored) */
	VECTRA_API bool CanUpgrade(EVectraPieceType Type);

	/** Grade a new piece starts at: twig for walls, wood for a door, sheet metal for double/garage doors and bars */
	VECTRA_API EVectraBuildGrade GetStartGrade(EVectraPieceType Type);

	/** Next upgrade (doors skip stone). Count = none left */
	VECTRA_API EVectraBuildGrade GetNextGrade(EVectraPieceType Type, EVectraBuildGrade Grade);

	/** What the hammer prompt calls an upgrade ("Stone", or "Ironclad Bulwark Door" for an armored door) */
	VECTRA_API FString GetUpgradeLabel(EVectraPieceType Type, EVectraBuildGrade Grade);

	/** Damage look: 0 Intact, 1 Fractured (under 75%), 2 Critical (under 35%) */
	VECTRA_API uint8 GetDamageState(float Health, float MaxHealth);
	VECTRA_API const TCHAR* GetDamageStateName(uint8 State);

	/** Grey-box colour per grade */
	VECTRA_API FLinearColor GetGradeColor(EVectraBuildGrade Grade);

	/** The building's grid as a transform */
	inline FTransform GridFrame(const FVector& Origin, float Yaw)
	{
		return FTransform(FRotator(0.f, Yaw, 0.f), Origin);
	}

	/** Local position (relative to the grid) of a piece's pivot */
	VECTRA_API FVector LocalPivot(EVectraPieceType Type, const FIntVector& Key);

	/** Local yaw of a piece (edges run along their edge, then quarter turns) */
	VECTRA_API float LocalYaw(EVectraPieceType Type, const FIntVector& Key, uint8 Rotation);

	/** The two cells on either side of an edge */
	VECTRA_API void EdgeCells(const FIntVector& EdgeKey, FIntVector& OutA, FIntVector& OutB);

	/** The four edges of a cell at a level */
	VECTRA_API void CellEdges(const FIntVector& CellKey, int32 Level, FIntVector OutEdges[4]);
}
