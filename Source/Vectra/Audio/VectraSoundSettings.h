// Vectra - sound settings (Project Settings -> Game -> Vectra Sound), so sounds can be swapped without code

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "VectraSoundSettings.generated.h"

class USoundBase;
class USoundAttenuation;

/** What kind of sound a cue is: picks how far it carries, how it fades, and how many can play at once */
UENUM(BlueprintType)
enum class EVectraSoundKind : uint8
{
	Gunshot,     // 3D, carries very far (distant layer past ~60 m), speed-of-sound delay
	Explosion,   // 3D, carries across the map
	GunMech,     // reloads, dry fire, pumps, equips: close only
	Impact,      // bullet hits, near-miss whizzes
	Footstep,    // footsteps, jumps, landings, slides (35 m: you can hear people coming)
	Body,        // hurt, death, heals, shields
	Building,    // placing, upgrading, doors, structure hits
	Mechanical,  // locks, boxes, loot, crafting, items
	Machine,     // furnaces, shredders, sentries, traps, alarms (loops)
	Gather,      // trees, ore, plants
	Ability,     // character abilities
	Vehicle,     // dropship and cargo airship (heard from the whole area)
	UI,          // 2D: menus, hit markers, announcements
};

/** One sound event. Sounds are found automatically by name (see Docs/AUDIO.md); use this to swap or tune one */
USTRUCT(BlueprintType)
struct FVectraSoundCueOverride
{
	GENERATED_BODY()

	/** Cue name, e.g. Gun_apex_47_Fire or Foot_Grass_Run (the asset name without SW_ and the _01 number) */
	UPROPERTY(EditAnywhere, Category="Sound")
	FName Cue;

	/** Replaces the auto-found sounds (one is picked at random each time). Empty = keep the auto-found ones */
	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TSoftObjectPtr<USoundBase>> Sounds;

	/** Distant layer (gunshots, explosions): played instead of Sounds when the listener is far away */
	UPROPERTY(EditAnywhere, Category="Sound")
	TArray<TSoftObjectPtr<USoundBase>> FarSounds;

	UPROPERTY(EditAnywhere, Category="Sound")
	bool bOverrideKind = false;

	UPROPERTY(EditAnywhere, Category="Sound", meta=(EditCondition="bOverrideKind"))
	EVectraSoundKind Kind = EVectraSoundKind::Mechanical;

	/** Volume multiplier */
	UPROPERTY(EditAnywhere, Category="Sound", meta=(ClampMin=0, ClampMax=4))
	float Volume = 1.f;

	/** Random pitch change each play (0.05 = +-5%). -1 = the kind's default */
	UPROPERTY(EditAnywhere, Category="Sound", meta=(ClampMin=-1, ClampMax=0.5))
	float PitchJitter = -1.f;

	/** How far it can be heard, in cm. 0 = the kind's default */
	UPROPERTY(EditAnywhere, Category="Sound", meta=(ClampMin=0, Units="cm"))
	float Range = 0.f;
};

UCLASS(config=Game, defaultconfig, meta=(DisplayName="Vectra Sound"))
class VECTRA_API UVectraSoundSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	UVectraSoundSettings();

	/** Content folder searched for sounds named SW_<Cue>_01, SW_<Cue>_02, ... (and SW_<Cue>_Far_01 for distant layers) */
	UPROPERTY(config, EditAnywhere, Category="Library")
	FString SoundFolder = TEXT("/Game/Vectra/Audio");

	/** Per-cue swaps and tuning */
	UPROPERTY(config, EditAnywhere, Category="Library")
	TArray<FVectraSoundCueOverride> Cues;

	/** Use your own attenuation asset for a kind instead of the one built in code */
	UPROPERTY(config, EditAnywhere, Category="3D")
	TMap<EVectraSoundKind, TSoftObjectPtr<USoundAttenuation>> AttenuationOverrides;

	/** HRTF (binaural) spatialization. Needs a spatialization plugin picked in Project Settings -> Platforms -> Windows -> Audio
	 *  (e.g. Steam Audio); without one Unreal falls back to normal panning, which still gives left/right/front/back */
	UPROPERTY(config, EditAnywhere, Category="3D")
	bool bUseHRTF = true;

	/** Walls between you and a sound muffle it (low-pass + quieter). Traces on the Visibility channel */
	UPROPERTY(config, EditAnywhere, Category="3D")
	bool bOcclusion = true;

	/** Far gunshots and explosions arrive late, like real sound (343 m/s): you see the flash before you hear it */
	UPROPERTY(config, EditAnywhere, Category="3D")
	bool bSpeedOfSoundDelay = true;

	/** cm per second */
	UPROPERTY(config, EditAnywhere, Category="3D", meta=(Units="cm"))
	float SpeedOfSound = 34300.f;

	/** Multiplies every kind's range */
	UPROPERTY(config, EditAnywhere, Category="3D", meta=(ClampMin=0.1, ClampMax=4))
	float RangeScale = 1.f;

	/** Your own footsteps are played this loud (so they don't hide other players') */
	UPROPERTY(config, EditAnywhere, Category="Footsteps", meta=(ClampMin=0, ClampMax=2))
	float OwnFootstepVolume = 0.55f;

	/** Physical Material asset name -> footstep surface (Grass, Dirt, Rock, Gravel, Sand, Snow, Wood, Metal, Concrete, Water).
	 *  A physical material whose name contains one of those words (PM_Grass, PM_WetRock) is matched without an entry here.
	 *  Ground without a physical material uses the biome (jungle grass, desert sand, snow, volcanic gravel); buildings use their grade */
	UPROPERTY(config, EditAnywhere, Category="Footsteps")
	TMap<FName, FName> SurfaceTypeToFootstep;

	/** Master volume per kind (1 = as made). Handy to balance a whole group at once */
	UPROPERTY(config, EditAnywhere, Category="Mix")
	TMap<EVectraSoundKind, float> KindVolume;
};
