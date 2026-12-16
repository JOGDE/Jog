// Vectra - full-screen map (M)

#include "UI/SVectraMapPanel.h"
#include "ShooterCharacter.h"
#include "World/VectraWorldState.h"
#include "World/VectraPOIMarker.h"
#include "Building/VectraBuildingSubsystem.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Rendering/DrawElements.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace VectraMap
{
	static const FSlateBrush* WhiteBrush()
	{
		return FCoreStyle::Get().GetBrush("WhiteBrush");
	}

	static FColor BiomeColor(TCHAR Biome)
	{
		switch (Biome)
		{
		case 'j': return FColor(46, 104, 44);     // jungle
		case 'd': return FColor(196, 168, 106);   // desert
		case 's': return FColor(204, 212, 218);   // snow
		case 'v': return FColor(92, 46, 34);      // volcano
		default:  return FColor(24, 54, 86);      // water
		}
	}

	static const FLinearColor PingColor(1.f, 0.85f, 0.2f, 1.f);
	static const FLinearColor BaseColor(0.3f, 0.85f, 1.f, 1.f);
	static const FLinearColor TeamColor(0.4f, 1.f, 0.45f, 1.f);
	static const FLinearColor SelfColor(1.f, 1.f, 1.f, 1.f);
	static constexpr int32 GridCells = 8;
	static constexpr float PingClickRadius = 14.f;
}

void SVectraMapPanel::Construct(const FArguments& InArgs)
{
	Character = InArgs._Character;
}

FVector2D SVectraMapPanel::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(800.0, 800.0);
}

float SVectraMapPanel::BearingOf(float WorldYaw)
{
	// north is the top of the map = world -Y = yaw -90
	return FMath::Fmod(FMath::Fmod(WorldYaw + 90.f, 360.f) + 360.f, 360.f);
}

FBox2f SVectraMapPanel::GetMapRect(const FGeometry& Geometry) const
{
	const float W = float(Geometry.GetLocalSize().X);
	const float H = float(Geometry.GetLocalSize().Y);
	const float Side = FMath::Min(W, H) * 0.86f;
	const FVector2f TopLeft((W - Side) * 0.5f, (H - Side) * 0.5f);
	return FBox2f(TopLeft, TopLeft + FVector2f(Side, Side));
}

FVector2f SVectraMapPanel::WorldToMap(const FBox2f& Rect, const FVector& World) const
{
	const float U = float((World.X - WorldMin.X) / WorldExtent);
	const float V = float((World.Y - WorldMin.Y) / WorldExtent);
	const FVector2f Size = Rect.GetSize();
	return Rect.Min + FVector2f(U * Size.X, V * Size.Y);
}

FVector SVectraMapPanel::MapToWorld(const FBox2f& Rect, const FVector2f& Local) const
{
	const FVector2f Size = Rect.GetSize();
	const double U = double((Local.X - Rect.Min.X) / Size.X);
	const double V = double((Local.Y - Rect.Min.Y) / Size.Y);
	return FVector(WorldMin.X + U * WorldExtent, WorldMin.Y + V * WorldExtent, 0.0);
}

void SVectraMapPanel::EnsureMapTexture() const
{
	const UWorld* World = Character.IsValid() ? Character->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	const FString MapName = UWorld::RemovePIEPrefix(World->GetMapName());
	if (MapName == LoadedMap)
	{
		return;
	}
	LoadedMap = MapName;
	bHasGrid = false;

	// same lookup as the resource subsystem: this map's own grid, else the shared one
	FString Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("WorldGen"), FString::Printf(TEXT("Vectra_BiomeGrid_%s.txt"), *MapName));
	if (!FPaths::FileExists(Path))
	{
		Path = FPaths::Combine(FPaths::ProjectDir(), TEXT("WorldGen"), TEXT("Vectra_BiomeGrid.txt"));
	}

	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *Path) || Lines.Num() < 2)
	{
		return;
	}

	TArray<FString> Header;
	Lines[0].ParseIntoArrayWS(Header);
	if (Header.Num() < 5 || Header[0] != TEXT("VECTRA_BIOME_GRID"))
	{
		return;
	}

	const int32 Size = FCString::Atoi(*Header[1]);
	if (Size <= 0 || Size > 2048 || Lines.Num() < Size + 1)
	{
		return;
	}
	WorldMin = FVector2D(FCString::Atod(*Header[2]), FCString::Atod(*Header[3]));
	WorldExtent = FMath::Max(1.0, FCString::Atod(*Header[4]));

	UTexture2D* Texture = UTexture2D::CreateTransient(Size, Size, PF_B8G8R8A8);
	if (!Texture || !Texture->GetPlatformData() || Texture->GetPlatformData()->Mips.Num() == 0)
	{
		return;
	}
	Texture->SRGB = true;
	Texture->Filter = TF_Bilinear;

	// row = world Y (top row = north), column = world X
	FColor* Pixels = static_cast<FColor*>(Texture->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Row = 0; Row < Size; ++Row)
	{
		const FString& Line = Lines[Row + 1];
		for (int32 Col = 0; Col < Size; ++Col)
		{
			Pixels[Row * Size + Col] = VectraMap::BiomeColor(Col < Line.Len() ? Line[Col] : TCHAR('w'));
		}
	}
	Texture->GetPlatformData()->Mips[0].BulkData.Unlock();
	Texture->UpdateResource();

	MapTexture.Reset(Texture);
	MapBrush = FSlateBrush();
	MapBrush.SetResourceObject(Texture);
	MapBrush.ImageSize = FVector2D(Size, Size);
	bHasGrid = true;
}

int32 SVectraMapPanel::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace VectraMap;

	if (!Character.IsValid())
	{
		return LayerId;
	}
	EnsureMapTexture();

	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FSlateFontInfo LabelFont = FCoreStyle::GetDefaultFontStyle("Bold", 10);
	const FSlateFontInfo SmallFont = FCoreStyle::GetDefaultFontStyle("Regular", 9);
	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 16);

	auto DrawBox = [&](int32 InLayer, const FVector2f& Pos, const FVector2f& BoxSize, const FLinearColor& Tint, const FSlateBrush* Brush)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, InLayer,
			AllottedGeometry.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Pos)),
			Brush, ESlateDrawEffect::None, Tint);
	};
	auto DrawLabel = [&](int32 InLayer, const FString& Text, const FSlateFontInfo& TextFont, const FVector2f& CentreTop, const FLinearColor& Tint)
	{
		const FVector2D TextSize = Measure->Measure(Text, TextFont);
		FSlateDrawElement::MakeText(OutDrawElements, InLayer,
			AllottedGeometry.ToPaintGeometry(FVector2f(float(TextSize.X), float(TextSize.Y)), FSlateLayoutTransform(FVector2f(CentreTop.X - float(TextSize.X) * 0.5f, CentreTop.Y))),
			Text, TextFont, ESlateDrawEffect::None, Tint);
	};
	auto DrawLine = [&](int32 InLayer, const FVector2f& A, const FVector2f& B, const FLinearColor& Tint, float Thickness)
	{
		TArray<FVector2f> Points;
		Points.Add(A);
		Points.Add(B);
		FSlateDrawElement::MakeLines(OutDrawElements, InLayer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Tint, true, Thickness);
	};

	const float W = float(AllottedGeometry.GetLocalSize().X);
	const float H = float(AllottedGeometry.GetLocalSize().Y);
	const FBox2f Rect = GetMapRect(AllottedGeometry);
	const FVector2f RectSize = Rect.GetSize();

	// dim the game behind the map
	const int32 BackLayer = LayerId + 1;
	DrawBox(BackLayer, FVector2f(0.f, 0.f), FVector2f(W, H), FLinearColor(0.f, 0.f, 0.f, 0.78f), WhiteBrush());

	// the land
	const int32 LandLayer = LayerId + 2;
	if (bHasGrid)
	{
		DrawBox(LandLayer, Rect.Min, RectSize, FLinearColor::White, &MapBrush);
	}
	else
	{
		DrawBox(LandLayer, Rect.Min, RectSize, FLinearColor(0.09f, 0.21f, 0.33f, 1.f), WhiteBrush());
		DrawLabel(LandLayer + 1, TEXT("No biome grid for this map"), LabelFont, Rect.GetCenter(), FLinearColor::White);
	}

	// grid squares (A-H across, 1-8 down) for calling out spots
	const int32 GridLayer = LayerId + 3;
	const float Cell = RectSize.X / float(GridCells);
	for (int32 i = 0; i <= GridCells; ++i)
	{
		const float Offset = float(i) * Cell;
		DrawLine(GridLayer, FVector2f(Rect.Min.X + Offset, Rect.Min.Y), FVector2f(Rect.Min.X + Offset, Rect.Max.Y), FLinearColor(0.f, 0.f, 0.f, 0.35f), 1.f);
		DrawLine(GridLayer, FVector2f(Rect.Min.X, Rect.Min.Y + Offset), FVector2f(Rect.Max.X, Rect.Min.Y + Offset), FLinearColor(0.f, 0.f, 0.f, 0.35f), 1.f);
		if (i < GridCells)
		{
			DrawLabel(GridLayer, FString::Chr(TCHAR('A' + i)), SmallFont, FVector2f(Rect.Min.X + Offset + Cell * 0.5f, Rect.Min.Y - 16.f), FLinearColor(1.f, 1.f, 1.f, 0.8f));
			DrawLabel(GridLayer, FString::FromInt(i + 1), SmallFont, FVector2f(Rect.Min.X - 12.f, Rect.Min.Y + Offset + Cell * 0.5f - 7.f), FLinearColor(1.f, 1.f, 1.f, 0.8f));
		}
	}

	// north arrow
	DrawLabel(GridLayer, TEXT("N"), TitleFont, FVector2f(Rect.Max.X + 24.f, Rect.Min.Y - 4.f), FLinearColor(1.f, 0.35f, 0.25f, 1.f));
	DrawLine(GridLayer, FVector2f(Rect.Max.X + 24.f, Rect.Min.Y + 22.f), FVector2f(Rect.Max.X + 24.f, Rect.Min.Y + 52.f), FLinearColor(1.f, 0.35f, 0.25f, 1.f), 2.f);

	const UWorld* World = Character->GetWorld();
	const int32 IconLayer = LayerId + 4;

	// outposts, with their no-build zone as a red ring
	for (TActorIterator<AVectraPOIMarker> It(World); It; ++It)
	{
		const FVector2f P = WorldToMap(Rect, It->GetActorLocation());
		const float ZoneRadius = float((It->GetRadiusCm() + UVectraBuildingSubsystem::POIBuildMargin) / WorldExtent) * RectSize.X;
		TArray<FVector2f> Ring;
		for (int32 Seg = 0; Seg <= 32; ++Seg)
		{
			const float A = float(Seg) / 32.f * 2.f * PI;
			Ring.Add(P + FVector2f(FMath::Cos(A), FMath::Sin(A)) * ZoneRadius);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, GridLayer, AllottedGeometry.ToPaintGeometry(), Ring, ESlateDrawEffect::None, FLinearColor(1.f, 0.2f, 0.15f, 0.85f), true, 1.5f);
		DrawBox(IconLayer, P - FVector2f(4.f, 4.f), FVector2f(8.f, 8.f), FLinearColor(0.95f, 0.95f, 0.95f, 0.9f), WhiteBrush());
		DrawLabel(IconLayer, It->POIName, SmallFont, P + FVector2f(0.f, 6.f), FLinearColor(1.f, 1.f, 1.f, 0.9f));
	}

	// team pings and the base
	for (const FVectraMapPing& Ping : Character->GetTeamPings())
	{
		const FVector2f P = WorldToMap(Rect, Ping.Location);
		if (Ping.Kind == 1)
		{
			DrawBox(IconLayer, P - FVector2f(7.f, 7.f), FVector2f(14.f, 14.f), BaseColor, WhiteBrush());
			DrawLabel(IconLayer, TEXT("Base"), LabelFont, P + FVector2f(0.f, 9.f), BaseColor);
		}
		else
		{
			DrawBox(IconLayer, P - FVector2f(5.f, 5.f), FVector2f(10.f, 10.f), PingColor, WhiteBrush());
			DrawLabel(IconLayer, Ping.By, SmallFont, P + FVector2f(0.f, 7.f), PingColor);
		}
	}

	// teammates, any distance away (green = up, red = downed, grey = asleep)
	for (const FVectraTeammateSpot& Mate : Character->GetTeammateSpots())
	{
		const FVector2f P = WorldToMap(Rect, Mate.Location);
		const FLinearColor MateTint = Mate.State == 1 ? FLinearColor(1.f, 0.3f, 0.25f, 1.f) : (Mate.State == 2 ? FLinearColor(0.6f, 0.6f, 0.6f, 1.f) : TeamColor);
		DrawBox(IconLayer, P - FVector2f(6.f, 6.f), FVector2f(12.f, 12.f), FLinearColor(0.f, 0.f, 0.f, 0.8f), WhiteBrush());
		DrawBox(IconLayer + 1, P - FVector2f(4.f, 4.f), FVector2f(8.f, 8.f), MateTint, WhiteBrush());
		const FString Label = Mate.State == 1 ? Mate.Name + TEXT(" (down)") : (Mate.State == 2 ? Mate.Name + TEXT(" (asleep)") : Mate.Name);
		DrawLabel(IconLayer + 1, Label, LabelFont, P + FVector2f(0.f, 7.f), MateTint);
	}

	// you, with a line for where you're looking
	{
		const FVector2f P = WorldToMap(Rect, Character->GetActorLocation());
		const APlayerController* PC = Cast<APlayerController>(Character->GetController());
		const float Yaw = (PC && PC->PlayerCameraManager) ? PC->PlayerCameraManager->GetCameraRotation().Yaw : Character->GetActorRotation().Yaw;
		const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
		DrawLine(IconLayer, P, P + FVector2f(float(Dir.X), float(Dir.Y)) * 18.f, SelfColor, 2.f);
		DrawBox(IconLayer + 1, P - FVector2f(7.f, 7.f), FVector2f(14.f, 14.f), FLinearColor(0.f, 0.f, 0.f, 0.8f), WhiteBrush());
		DrawBox(IconLayer + 2, P - FVector2f(5.f, 5.f), FVector2f(10.f, 10.f), SelfColor, WhiteBrush());
		DrawLabel(IconLayer + 2, TEXT("You"), LabelFont, P + FVector2f(0.f, 8.f), SelfColor);
	}

	// help line
	DrawLabel(IconLayer, TEXT("Left click: ping    Right click: mark your base    Click a ping: remove it    Red rings: no-build zones    M: close"), LabelFont,
		FVector2f(W * 0.5f, Rect.Max.Y + 10.f), FLinearColor(1.f, 1.f, 1.f, 0.85f));

	return IconLayer + 2;
}

FReply SVectraMapPanel::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!Character.IsValid())
	{
		return FReply::Unhandled();
	}

	const FVector2D LocalD = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
	const FVector2f Local(float(LocalD.X), float(LocalD.Y));
	const FBox2f Rect = GetMapRect(MyGeometry);
	if (!Rect.IsInside(Local))
	{
		return FReply::Handled();
	}

	// clicking a ping removes it
	for (const FVectraMapPing& Ping : Character->GetTeamPings())
	{
		if (FVector2f::Distance(WorldToMap(Rect, Ping.Location), Local) <= VectraMap::PingClickRadius)
		{
			Character->ServerRemovePing(Ping.Id);
			return FReply::Handled();
		}
	}

	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		Character->ServerAddPing(MapToWorld(Rect, Local), 0);
	}
	else if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		Character->ServerAddPing(MapToWorld(Rect, Local), 1);
	}
	return FReply::Handled();
}
