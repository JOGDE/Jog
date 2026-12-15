// Vectra - gun attachments: sights, muzzles, magazines and grips

#pragma once

#include "CoreMinimal.h"

class AShooterCharacter;
struct FVectraGunStats;

/**
 *  Attachments (Jonah approved Claude's picks, 2026-12-15; names and numbers are a first pass).
 *  A gun has four slots: sight, muzzle, magazine, grip. What's fitted is stored on the gun's item
 *  stack (FVectraItemStack::Mods, one byte per slot holding the attachment's Code), so attachments
 *  stay on the gun when it's moved, dropped, looted, saved or put in a sentry.
 *
 *  Codes are saved: never change or reuse one, only add new ones.
 *  Which guns take what: each gun belongs to a family (pistol, SMG, shotgun, rifle, marksman,
 *  energy, launcher) and each attachment lists the families it fits.
 */
namespace VectraAttachments
{
	enum ESlot : int32
	{
		Sight = 0,
		Muzzle = 1,
		Mag = 2,
		Grip = 3,
		NumSlots = 4,
	};

	enum EFamily : int32
	{
		Pistol   = 1 << 0,
		SMG      = 1 << 1,
		Shotgun  = 1 << 2,
		Rifle    = 1 << 3,
		Marksman = 1 << 4,
		Energy   = 1 << 5,
		Launcher = 1 << 6,
	};
}

struct FVectraAttachmentDef
{
	FName Item;
	uint8 Code = 0;            // saved on the gun, never change
	int32 Slot = 0;            // VectraAttachments::ESlot
	int32 Families = 0;        // VectraAttachments::EFamily bits it fits
	FString Effect;            // short text for the UI

	float Zoom = 1.f;          // sights: field of view divided by this while aiming (right mouse)
	float RecoilMul = 1.f;
	float DamageMul = 1.f;
	float RefireMul = 1.f;     // < 1 = shoots faster
	float MagMul = 1.f;
	float ReloadMul = 1.f;     // < 1 = reloads faster
	float NoiseMul = 1.f;      // how far the shot is heard (AI hearing, and later the compass)
};

namespace VectraAttachments
{
	VECTRA_API const TArray<FVectraAttachmentDef>& GetAll();

	/** nullptr if the item isn't an attachment */
	VECTRA_API const FVectraAttachmentDef* Find(FName Item);
	VECTRA_API const FVectraAttachmentDef* FindByCode(uint8 Code);

	/** EFamily of a gun (0 = not a gun, takes nothing) */
	VECTRA_API int32 GetGunFamily(FName Gun);

	/** True if this attachment can go on this gun */
	VECTRA_API bool Fits(FName Gun, FName Attachment);

	/** The attachment item in a slot of a packed Mods value (None = empty) */
	VECTRA_API FName GetFitted(int32 Mods, int32 Slot);

	/** Mods with one slot changed (Code 0 = empty) */
	VECTRA_API int32 WithSlot(int32 Mods, int32 Slot, uint8 Code);

	/** Every attachment item fitted, for giving them back (shredding, a gun that changed type) */
	VECTRA_API void GetFittedItems(int32 Mods, TArray<FName>& Out);

	/** Changes gun stats for what's fitted; also hands back the sight zoom and the noise multiplier */
	VECTRA_API void ApplyToStats(int32 Mods, FVectraGunStats& Stats, float& OutZoom, float& OutNoise);

	VECTRA_API const TCHAR* GetSlotName(int32 Slot);

	/** Server: fit the attachment in inventory slot InvIndex onto the gun in the selected hotbar slot */
	VECTRA_API void ServerAttach(AShooterCharacter* Character, int32 InvIndex);

	/** Server: take the attachment in ModSlot off the held gun, back into the inventory */
	VECTRA_API void ServerDetach(AShooterCharacter* Character, int32 ModSlot);
}
