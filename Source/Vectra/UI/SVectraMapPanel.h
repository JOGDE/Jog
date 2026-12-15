// Vectra - full-screen map (M): north up, biomes, outposts, you, your team and your team's pings

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class AShooterCharacter;
class UTexture2D;

/**
 *  Drawn in code (plain look; Astra can restyle it). The background is built from the biome grid
 *  of the map being played (WorldGen/Vectra_BiomeGrid_<Map>.txt), so rotated wipe maps show right.
 *  Left click: ping. Right click: mark your base (one per team). Click a ping to remove it.
 */
class SVectraMapPanel : public SLeafWidget
{
public:

	SLATE_BEGIN_ARGS(SVectraMapPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AShooterCharacter>, Character)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

	/** Map compass bearing (0 = north = world -Y) for a world direction */
	static float BearingOf(float WorldYaw);

private:

	/** The map square inside the widget */
	FBox2f GetMapRect(const FGeometry& Geometry) const;
	FVector2f WorldToMap(const FBox2f& Rect, const FVector& World) const;
	FVector MapToWorld(const FBox2f& Rect, const FVector2f& Local) const;

	/** Loads the biome grid for the current map into a texture (once per map) */
	void EnsureMapTexture() const;

	TWeakObjectPtr<AShooterCharacter> Character;

	mutable TStrongObjectPtr<UTexture2D> MapTexture;
	mutable FSlateBrush MapBrush;
	mutable FString LoadedMap;
	mutable bool bHasGrid = false;
	mutable FVector2D WorldMin = FVector2D(-151200.0, -151200.0);
	mutable double WorldExtent = 302400.0;
};
