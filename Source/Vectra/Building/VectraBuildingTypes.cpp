// Vectra - Rust-style building: shared types, grid constants, costs

#include "Building/VectraBuildingTypes.h"

namespace VectraBuild
{
	FText GetPieceName(EVectraPieceType Type)
	{
		switch (Type)
		{
		case EVectraPieceType::Foundation:   return FText::FromString(TEXT("Foundation"));
		case EVectraPieceType::Wall:         return FText::FromString(TEXT("Wall"));
		case EVectraPieceType::Doorway:      return FText::FromString(TEXT("Doorway"));
		case EVectraPieceType::Window:       return FText::FromString(TEXT("Window Wall"));
		case EVectraPieceType::Floor:        return FText::FromString(TEXT("Floor"));
		case EVectraPieceType::Stairs:       return FText::FromString(TEXT("Stairs"));
		case EVectraPieceType::Door:         return FText::FromString(TEXT("Wooden Door"));
		case EVectraPieceType::ToolCupboard: return FText::FromString(TEXT("Tool Cupboard"));
		case EVectraPieceType::HalfWall:     return FText::FromString(TEXT("Half Wall"));
		case EVectraPieceType::LowWall:      return FText::FromString(TEXT("Low Wall"));
		case EVectraPieceType::WallFrame:    return FText::FromString(TEXT("Wall Frame"));
		case EVectraPieceType::FloorFrame:   return FText::FromString(TEXT("Floor Frame"));
		case EVectraPieceType::Roof:         return FText::FromString(TEXT("Sloped Roof"));
		default:                             return FText::FromString(TEXT("Piece"));
		}
	}

	FText GetGradeName(EVectraBuildGrade Grade)
	{
		switch (Grade)
		{
		case EVectraBuildGrade::Twig:    return FText::FromString(TEXT("Twig"));
		case EVectraBuildGrade::Wood:    return FText::FromString(TEXT("Wood"));
		case EVectraBuildGrade::Stone:   return FText::FromString(TEXT("Stone"));
		case EVectraBuildGrade::Metal:   return FText::FromString(TEXT("Sheet Metal"));
		case EVectraBuildGrade::Armored: return FText::FromString(TEXT("Armored"));
		default:                         return FText::GetEmpty();
		}
	}

	float GetMaxHealth(EVectraBuildGrade Grade)
	{
		switch (Grade)
		{
		case EVectraBuildGrade::Twig:    return 10.f;
		case EVectraBuildGrade::Wood:    return 250.f;
		case EVectraBuildGrade::Stone:   return 500.f;
		case EVectraBuildGrade::Metal:   return 1000.f;
		case EVectraBuildGrade::Armored: return 2000.f;
		default:                         return 10.f;
		}
	}

	static float CostScale(EVectraPieceType Type)
	{
		switch (Type)
		{
		case EVectraPieceType::Floor:      return 0.5f;
		case EVectraPieceType::Doorway:    return 0.7f;
		case EVectraPieceType::Window:     return 0.7f;
		case EVectraPieceType::HalfWall:   return 0.5f;
		case EVectraPieceType::LowWall:    return 0.3f;
		case EVectraPieceType::WallFrame:  return 0.5f;
		case EVectraPieceType::FloorFrame: return 0.4f;
		case EVectraPieceType::Roof:       return 0.5f;
		default:                           return 1.f;
		}
	}

	bool GetUpkeepPerDay(EVectraPieceType Type, EVectraBuildGrade Grade, FName& OutItem, float& OutPerDay)
	{
		if (Type == EVectraPieceType::ToolCupboard)
		{
			return false;
		}

		int32 Amount = 0;
		if (Type == EVectraPieceType::Door)
		{
			GetPlaceCost(Type, OutItem, Amount);
		}
		else if (Grade == EVectraBuildGrade::Twig)
		{
			return false;
		}
		else
		{
			GetUpgradeCost(Type, Grade, OutItem, Amount);
		}

		OutPerDay = Amount * 0.1f;
		return !OutItem.IsNone() && OutPerDay > 0.f;
	}

	float GetDecayHours(EVectraBuildGrade Grade)
	{
		switch (Grade)
		{
		case EVectraBuildGrade::Twig:    return 1.f;
		case EVectraBuildGrade::Wood:    return 3.f;
		case EVectraBuildGrade::Stone:   return 5.f;
		case EVectraBuildGrade::Metal:   return 8.f;
		case EVectraBuildGrade::Armored: return 12.f;
		default:                         return 3.f;
		}
	}

	void GetPlaceCost(EVectraPieceType Type, FName& OutItem, int32& OutAmount)
	{
		OutItem = TEXT("wood");

		switch (Type)
		{
		case EVectraPieceType::Door:         OutAmount = 300;  return;
		case EVectraPieceType::ToolCupboard: OutAmount = 1000; return;
		default:                             OutAmount = FMath::RoundToInt(50.f * CostScale(Type)); return;
		}
	}

	void GetUpgradeCost(EVectraPieceType Type, EVectraBuildGrade ToGrade, FName& OutItem, int32& OutAmount)
	{
		const float Scale = CostScale(Type);

		switch (ToGrade)
		{
		case EVectraBuildGrade::Wood:    OutItem = TEXT("wood");            OutAmount = FMath::RoundToInt(200.f * Scale); return;
		case EVectraBuildGrade::Stone:   OutItem = TEXT("stone");           OutAmount = FMath::RoundToInt(300.f * Scale); return;
		case EVectraBuildGrade::Metal:   OutItem = TEXT("metal_fragments"); OutAmount = FMath::RoundToInt(200.f * Scale); return;
		case EVectraBuildGrade::Armored: OutItem = TEXT("hq_metal");        OutAmount = FMath::RoundToInt(25.f * Scale);  return;
		default:                         OutItem = NAME_None;               OutAmount = 0; return;
		}
	}

	bool CanUpgrade(EVectraPieceType Type)
	{
		return Type != EVectraPieceType::Door && Type != EVectraPieceType::ToolCupboard;
	}

	FLinearColor GetGradeColor(EVectraBuildGrade Grade)
	{
		switch (Grade)
		{
		case EVectraBuildGrade::Twig:    return FLinearColor(0.78f, 0.66f, 0.42f);
		case EVectraBuildGrade::Wood:    return FLinearColor(0.42f, 0.27f, 0.13f);
		case EVectraBuildGrade::Stone:   return FLinearColor(0.50f, 0.50f, 0.50f);
		case EVectraBuildGrade::Metal:   return FLinearColor(0.30f, 0.33f, 0.37f);
		case EVectraBuildGrade::Armored: return FLinearColor(0.16f, 0.18f, 0.21f);
		default:                         return FLinearColor::Gray;
		}
	}

	FVector LocalPivot(EVectraPieceType Type, const FIntVector& Key)
	{
		if (IsEdgePiece(Type))
		{
			return FVector(Key.X * CellSize * 0.5f, Key.Y * CellSize * 0.5f, Key.Z * LevelHeight);
		}

		return FVector(Key.X * CellSize, Key.Y * CellSize, Key.Z * LevelHeight);
	}

	float LocalYaw(EVectraPieceType Type, const FIntVector& Key, uint8 Rotation)
	{
		float Yaw = Rotation * 90.f;

		// edge pieces are built along local X; walls on an "x = const" line run along Y
		if (IsEdgePiece(Type) && (FMath::Abs(Key.X) % 2) == 1)
		{
			Yaw += 90.f;
		}

		return Yaw;
	}

	void EdgeCells(const FIntVector& EdgeKey, FIntVector& OutA, FIntVector& OutB)
	{
		if ((FMath::Abs(EdgeKey.X) % 2) == 1)
		{
			// line x = const: cells left and right
			OutA = FIntVector((EdgeKey.X - 1) / 2, EdgeKey.Y / 2, EdgeKey.Z);
			OutB = FIntVector((EdgeKey.X + 1) / 2, EdgeKey.Y / 2, EdgeKey.Z);
		}
		else
		{
			OutA = FIntVector(EdgeKey.X / 2, (EdgeKey.Y - 1) / 2, EdgeKey.Z);
			OutB = FIntVector(EdgeKey.X / 2, (EdgeKey.Y + 1) / 2, EdgeKey.Z);
		}
	}

	void CellEdges(const FIntVector& CellKey, int32 Level, FIntVector OutEdges[4])
	{
		OutEdges[0] = FIntVector(CellKey.X * 2 + 1, CellKey.Y * 2, Level);
		OutEdges[1] = FIntVector(CellKey.X * 2 - 1, CellKey.Y * 2, Level);
		OutEdges[2] = FIntVector(CellKey.X * 2, CellKey.Y * 2 + 1, Level);
		OutEdges[3] = FIntVector(CellKey.X * 2, CellKey.Y * 2 - 1, Level);
	}
}
