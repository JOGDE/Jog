// Vectra - how every non-gun item sits in the character's hands (grip data + placeholder models)
//
// Grip space is the HandGrip_R socket's frame, the same one guns snap to: the origin is inside the closed
// fist, X points forward out of the fist, Y right, Z up. A tool handle therefore runs along Z through the
// fist, the way a pistol grip does. Placeholders are engine shapes until Astra's meshes go in the
// HeldItemComponent's Art Overrides.

#include "Inventory/VectraHeldItemTypes.h"
#include "Inventory/VectraItemTypes.h"
#include "Gathering/VectraGatherTypes.h"

namespace VectraHeldItems
{
	static const FLinearColor Wood(0.30f, 0.19f, 0.09f);
	static const FLinearColor DarkWood(0.20f, 0.12f, 0.06f);
	static const FLinearColor Steel(0.55f, 0.58f, 0.62f);
	static const FLinearColor DarkSteel(0.20f, 0.21f, 0.23f);
	static const FLinearColor Cloth(0.80f, 0.78f, 0.70f);
	static const FLinearColor Red(0.70f, 0.10f, 0.08f);

	static bool IsIn(FName Id, std::initializer_list<const TCHAR*> List)
	{
		for (const TCHAR* Name : List)
		{
			if (Id == FName(Name))
			{
				return true;
			}
		}
		return false;
	}

	static EVectraGripStyle GetStyle(FName Id)
	{
		if (Id.IsNone())
		{
			return EVectraGripStyle::None;
		}
		if (VectraItems::IsWeapon(Id))
		{
			return EVectraGripStyle::Gun;
		}
		if (VectraGather::GetToolStats(Id) || IsIn(Id, { TEXT("hammer"), TEXT("building_plan") }))
		{
			return EVectraGripStyle::OneHandTool;
		}
		if (IsIn(Id, { TEXT("slag_grenade"), TEXT("shock_grenade"), TEXT("thermite_cluster"), TEXT("slag_flask"), TEXT("drop_signal") }))
		{
			return EVectraGripStyle::Throwable;
		}
		if (IsIn(Id, { TEXT("breach_charge"), TEXT("shaped_charge"), TEXT("blast_pack") }))
		{
			return EVectraGripStyle::Charge;
		}
		if (Id == FName(TEXT("apex_launcher")))
		{
			return EVectraGripStyle::Launcher;
		}
		if (IsIn(Id, { TEXT("bandage"), TEXT("medical_syringe"), TEXT("phoenix_injector"), TEXT("trauma_kit"), TEXT("suture_kit"),
			TEXT("grapple_fuel"), TEXT("adrenaline_pen"), TEXT("scrap_battery"), TEXT("shield_cell_bundle"), TEXT("overcharge_core"),
			TEXT("can_of_beans"), TEXT("granola_bar"), TEXT("field_ration"), TEXT("water_bottle"), TEXT("berries"), TEXT("cactus_flesh") }))
		{
			return EVectraGripStyle::Consumable;
		}
		if (IsIn(Id, { TEXT("workbench1"), TEXT("workbench2"), TEXT("workbench3"), TEXT("furnace"), TEXT("small_box"), TEXT("large_box"),
			TEXT("sleeping_bag"), TEXT("slab_wall"), TEXT("siege_gate"), TEXT("spike_mat"), TEXT("jaw_snare"), TEXT("shock_cap_mine"),
			TEXT("trip_trigger"), TEXT("sentinel_sentry"), TEXT("resonance_alarm"), TEXT("phantom_cache") }))
		{
			return EVectraGripStyle::Deployable;
		}
		// every other item (resources, parts, ammo, attachments, armor, locks, keys...) is held as a small thing
		return EVectraGripStyle::SmallItem;
	}

	bool IsTwoHandedStyle(EVectraGripStyle Style)
	{
		// meds and food: both hands near the chest (Jonah's reference video, 2026-12-16)
		return Style == EVectraGripStyle::Deployable || Style == EVectraGripStyle::Launcher || Style == EVectraGripStyle::Consumable;
	}

	FVectraHeldGrip GetGrip(FName ItemId)
	{
		FVectraHeldGrip Grip;
		Grip.Style = GetStyle(ItemId);
		Grip.bTwoHanded = IsTwoHandedStyle(Grip.Style);

		switch (Grip.Style)
		{
		case EVectraGripStyle::OneHandTool:
			// handle through the fist, head up and angled forward and down, held at the chest (reference video)
			Grip.Rotation = FRotator(-30.f, 0.f, 0.f);
			break;
		case EVectraGripStyle::Consumable:
			// in the right palm, the left hand cupped on the other side of it
			Grip.Offset = FVector(2.f, 0.f, 1.f);
			Grip.LeftHandOffset = FVector(0.f, -7.f, 0.f);
			Grip.LeftHandRotation = FRotator(0.f, 0.f, 180.f);
			break;
		case EVectraGripStyle::Throwable:
		case EVectraGripStyle::SmallItem:
			// sits in the palm, a touch forward of the fist centre so the fingers close around it
			Grip.Offset = FVector(2.f, 0.f, 1.f);
			break;
		case EVectraGripStyle::Charge:
			Grip.Offset = FVector(4.f, 0.f, 2.f);
			break;
		case EVectraGripStyle::Deployable:
			// a kit carried in front, right hand under the right edge, left hand on the far side
			Grip.Offset = FVector(14.f, -8.f, 4.f);
			Grip.LeftHandOffset = FVector(10.f, -18.f, 0.f);
			Grip.LeftHandRotation = FRotator(0.f, 0.f, 180.f);
			break;
		case EVectraGripStyle::Launcher:
			// a tube along the forearm, left hand on the front grip
			Grip.LeftHandOffset = FVector(34.f, 0.f, -2.f);
			break;
		default:
			break;
		}
		return Grip;
	}

	static void Add(TArray<FVectraHeldPart>& Out, EVectraHeldShape Shape, const FLinearColor& Color, const FVector& Centre, const FVector& Size,
		const FRotator& Rot = FRotator::ZeroRotator)
	{
		FVectraHeldPart& P = Out.AddDefaulted_GetRef();
		P.Shape = Shape;
		P.Color = Color;
		P.Centre = Centre;
		P.Size = Size;
		P.Rotation = Rot;
	}

	void GetPlaceholderParts(FName Id, TArray<FVectraHeldPart>& Out)
	{
		Out.Reset();
		const EVectraGripStyle Style = GetStyle(Id);
		if (Style == EVectraGripStyle::None || Style == EVectraGripStyle::Gun)
		{
			return;
		}

		const FLinearColor ItemColor = VectraItems::GetColor(Id);
		using S = EVectraHeldShape;

		// ---------- gathering tools ----------
		if (const FVectraToolStats* Tool = VectraGather::GetToolStats(Id))
		{
			if (Tool->Shape == 0)
			{
				// rock: a lumpy stone filling the fist
				Add(Out, S::Sphere, Tool->HeadColor, FVector(1.f, 0.f, 1.f), FVector(11.f, 9.f, 8.f), FRotator(10.f, 20.f, 0.f));
				Add(Out, S::Sphere, Tool->HeadColor * 0.85f, FVector(4.f, 1.5f, 3.f), FVector(6.f, 5.f, 5.f));
				return;
			}

			// handle through the fist: a bit sticks out below, most of it above
			Add(Out, S::Cylinder, Wood, FVector(0.f, 0.f, 14.f), FVector(3.2f, 3.2f, 42.f));
			if (Tool->Shape == 1)
			{
				// hatchet: blade forward at the top
				Add(Out, S::Box, Tool->HeadColor, FVector(6.f, 0.f, 31.f), FVector(13.f, 1.6f, 9.f));
				Add(Out, S::Box, Tool->HeadColor * 0.8f, FVector(-1.f, 0.f, 31.f), FVector(4.f, 3.6f, 6.f));
			}
			else
			{
				// pickaxe: long pointed head across the top
				Add(Out, S::Box, Tool->HeadColor, FVector(0.f, 0.f, 33.f), FVector(32.f, 3.f, 3.6f));
				Add(Out, S::Box, Tool->HeadColor * 0.8f, FVector(0.f, 0.f, 33.f), FVector(5.f, 4.2f, 5.f));
			}
			return;
		}

		if (Id == FName(TEXT("hammer")))
		{
			Add(Out, S::Cylinder, Wood, FVector(0.f, 0.f, 10.f), FVector(3.f, 3.f, 32.f));
			Add(Out, S::Box, DarkSteel, FVector(1.f, 0.f, 25.f), FVector(12.f, 4.f, 4.f));
			return;
		}

		if (Id == FName(TEXT("building_plan")))
		{
			// a rolled blueprint
			Add(Out, S::Cylinder, FLinearColor(0.20f, 0.35f, 0.70f), FVector(0.f, 0.f, 6.f), FVector(4.5f, 4.5f, 30.f));
			Add(Out, S::Cylinder, Cloth, FVector(0.f, 0.f, 6.f), FVector(4.8f, 4.8f, 2.f));
			return;
		}

		switch (Style)
		{
		case EVectraGripStyle::Throwable:
			if (Id == FName(TEXT("slag_flask")))
			{
				// a corked bottle of molten slag
				Add(Out, S::Sphere, ItemColor, FVector(0.f, 0.f, 0.f), FVector(9.f, 9.f, 10.f));
				Add(Out, S::Cylinder, ItemColor * 0.7f, FVector(0.f, 0.f, 8.f), FVector(3.f, 3.f, 6.f));
				Add(Out, S::Cylinder, Cloth, FVector(0.f, 0.f, 12.f), FVector(2.4f, 2.4f, 3.f));
			}
			else if (Id == FName(TEXT("drop_signal")))
			{
				// a flare stick with a red cap
				Add(Out, S::Cylinder, DarkSteel, FVector(0.f, 0.f, 3.f), FVector(4.f, 4.f, 18.f));
				Add(Out, S::Cylinder, Red, FVector(0.f, 0.f, 13.f), FVector(4.4f, 4.4f, 3.f));
			}
			else
			{
				// grenade: a ball with a lever and pin on top
				Add(Out, S::Sphere, ItemColor, FVector::ZeroVector, FVector(8.f, 8.f, 9.f));
				Add(Out, S::Cylinder, DarkSteel, FVector(0.f, 0.f, 5.5f), FVector(3.f, 3.f, 3.f));
				Add(Out, S::Box, DarkSteel, FVector(-2.5f, 0.f, 2.f), FVector(1.f, 2.f, 7.f), FRotator(-15.f, 0.f, 0.f));
			}
			return;

		case EVectraGripStyle::Charge:
			// a brick of explosive with a little detonator box
			Add(Out, S::Box, ItemColor, FVector::ZeroVector, FVector(14.f, 9.f, 6.f));
			Add(Out, S::Box, DarkSteel, FVector(2.f, 0.f, 4.f), FVector(5.f, 4.f, 2.5f));
			Add(Out, S::Box, Red, FVector(3.5f, 0.f, 5.6f), FVector(1.2f, 1.2f, 1.f));
			return;

		case EVectraGripStyle::Consumable:
			if (IsIn(Id, { TEXT("medical_syringe"), TEXT("phoenix_injector"), TEXT("grapple_fuel"), TEXT("adrenaline_pen") }))
			{
				// a syringe / injector pointing forward
				Add(Out, S::Cylinder, ItemColor, FVector(3.f, 0.f, 0.f), FVector(2.6f, 2.6f, 13.f), FRotator(-90.f, 0.f, 0.f));
				Add(Out, S::Cylinder, Steel, FVector(11.f, 0.f, 0.f), FVector(0.6f, 0.6f, 4.f), FRotator(-90.f, 0.f, 0.f));
				Add(Out, S::Cylinder, DarkSteel, FVector(-4.5f, 0.f, 0.f), FVector(3.4f, 3.4f, 1.f), FRotator(-90.f, 0.f, 0.f));
			}
			else if (IsIn(Id, { TEXT("water_bottle"), TEXT("can_of_beans") }))
			{
				Add(Out, S::Cylinder, ItemColor, FVector(0.f, 0.f, 2.f), FVector(6.5f, 6.5f, Id == FName(TEXT("water_bottle")) ? 18.f : 10.f));
			}
			else if (Id == FName(TEXT("bandage")))
			{
				Add(Out, S::Cylinder, Cloth, FVector(1.f, 0.f, 0.f), FVector(7.f, 7.f, 5.f), FRotator(0.f, 0.f, 90.f));
			}
			else
			{
				// kits, cells, batteries, rations
				Add(Out, S::Box, ItemColor, FVector(1.f, 0.f, 0.f), FVector(10.f, 6.f, 7.f));
				Add(Out, S::Box, ItemColor * 0.7f, FVector(1.f, 0.f, 3.8f), FVector(10.4f, 6.4f, 1.f));
			}
			return;

		case EVectraGripStyle::Deployable:
			// a folded kit / crate carried in front with both hands
			Add(Out, S::Box, ItemColor, FVector::ZeroVector, FVector(22.f, 28.f, 16.f));
			Add(Out, S::Box, DarkWood, FVector(0.f, 0.f, 8.3f), FVector(23.f, 29.f, 1.f));
			Add(Out, S::Box, DarkSteel, FVector(0.f, 0.f, 0.f), FVector(23.f, 2.f, 17.f));
			return;

		case EVectraGripStyle::Launcher:
			// tube along the arm, sight and front grip
			Add(Out, S::Cylinder, ItemColor, FVector(18.f, 0.f, 6.f), FVector(10.f, 10.f, 80.f), FRotator(-90.f, 0.f, 0.f));
			Add(Out, S::Box, DarkSteel, FVector(0.f, 0.f, -2.f), FVector(4.f, 3.f, 10.f));
			Add(Out, S::Box, DarkSteel, FVector(34.f, 0.f, -2.f), FVector(4.f, 3.f, 9.f));
			Add(Out, S::Box, DarkSteel, FVector(16.f, -6.f, 9.f), FVector(8.f, 2.f, 5.f));
			return;

		case EVectraGripStyle::SmallItem:
		default:
			if (IsIn(Id, { TEXT("key_lock"), TEXT("code_lock") }))
			{
				Add(Out, S::Box, ItemColor, FVector(1.f, 0.f, 0.f), FVector(7.f, 3.f, 9.f));
				Add(Out, S::Box, DarkSteel, FVector(1.f, 1.6f, 1.f), FVector(5.f, 0.4f, 5.f));
			}
			else if (Id == FName(TEXT("door_key")))
			{
				Add(Out, S::Box, Steel, FVector(3.f, 0.f, 0.f), FVector(8.f, 0.6f, 1.6f));
				Add(Out, S::Cylinder, Steel, FVector(-2.f, 0.f, 0.f), FVector(4.f, 4.f, 0.6f), FRotator(0.f, 0.f, 90.f));
			}
			else
			{
				// a bundle of whatever it is, in the item's colour
				Add(Out, S::Box, ItemColor, FVector(1.f, 0.f, 0.f), FVector(8.f, 7.f, 7.f), FRotator(0.f, 15.f, 0.f));
			}
			return;
		}
	}
}
