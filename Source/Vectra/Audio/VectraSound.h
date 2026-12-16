// Vectra - every sound in the game goes through here: true 3D, data-driven, multiplayer
//
// How it works
//   - Cues are names like Gun_apex_47_Fire, Foot_Grass_Run, Explo_Breach. The library finds the sounds for a
//     cue by asset name in /Game/Vectra/Audio: SW_<Cue>_01, SW_<Cue>_02 ... (one picked at random each play)
//     and SW_<Cue>_Far_01 ... for the distant layer of gunshots and explosions. Drop in a new asset with the
//     same name to swap a sound, or point a cue at any sound in Project Settings -> Game -> Vectra Sound.
//   - Every world sound is 3D: distance falloff per kind, air absorption (far sounds lose their highs),
//     HRTF spatialization, occlusion (walls muffle), listener focus, reverb send, and voice limits.
//   - Gunshots and explosions switch to a distant layer far away and arrive late (speed of sound).
//   - Server events use Broadcast(): it sends the cue only to players close enough to hear it, through
//     the player controller, so a gunshot 1 km away is heard even when the shooter isn't replicated to you.
//   - Client-only sounds (footsteps, UI, your own gun) use Play()/Play2D() directly.
//   - A dedicated server never loads or plays audio.
//
// Full list of cues and how to replace the placeholders: Docs/AUDIO.md

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/StreamableManager.h"
#include "Sound/SlateSound.h"
#include "Audio/VectraSoundSettings.h"
#include "VectraSound.generated.h"

class USoundBase;
class USoundAttenuation;
class USoundConcurrency;
class UAudioComponent;
class USceneComponent;
class AActor;
class APawn;
class APlayerController;

namespace VectraSound
{
	/** Plays a cue at a location on this machine only (no-op on a dedicated server) */
	VECTRA_API void Play(const UObject* WorldContext, FName Cue, const FVector& Location, float Volume = 1.f, float Pitch = 1.f, float RangeScale = 1.f);

	/** Plays a non-3D cue on this machine (UI, your own hit markers, announcements) */
	VECTRA_API void Play2D(const UObject* WorldContext, FName Cue, float Volume = 1.f, float Pitch = 1.f);

	/** Starts a sound that follows a component (loops: furnaces, engines, beams). Returns nullptr on a dedicated server */
	VECTRA_API UAudioComponent* PlayAttached(FName Cue, USceneComponent* AttachTo, float Volume = 1.f, float Pitch = 1.f, bool bLoop = false);

	/** Keeps a looping cue on or off: call it from OnRep/Tick on clients. Handle is your UPROPERTY audio component */
	VECTRA_API void SetLoop(TObjectPtr<UAudioComponent>& Handle, bool bOn, FName Cue, USceneComponent* AttachTo, float Volume = 1.f, float Pitch = 1.f);

	/**
	 *  Server: every player close enough hears this cue at Location (the listen-server host too).
	 *  SkipPawn: that player's controller is skipped (they already played it themselves, e.g. their own gunshot).
	 *  On a client this just plays it locally.
	 */
	VECTRA_API void Broadcast(const UObject* WorldContext, FName Cue, const FVector& Location, const AActor* SkipPawn = nullptr, float Volume = 1.f, float Pitch = 1.f, float RangeScale = 1.f);

	/** Server: only this player hears it (hit markers, "you got hit", notices). UI cues play 2D */
	VECTRA_API void SendTo(APlayerController* Player, FName Cue, const FVector& Location = FVector::ZeroVector, float Volume = 1.f, float Pitch = 1.f);

	/** Server: the player controlling Pawn hears it (nothing if it isn't a player) */
	VECTRA_API void SendToPawn(const APawn* Pawn, FName Cue, const FVector& Location = FVector::ZeroVector, float Volume = 1.f, float Pitch = 1.f);

	/** How far a cue can be heard (cm), already scaled by the settings */
	VECTRA_API float GetRange(FName Cue);

	/** The kind a cue belongs to (from its name prefix, or an override in settings) */
	VECTRA_API EVectraSoundKind GetKind(FName Cue);

	/** Builds a cue name from parts: Make(TEXT("Gun"), GunItem, TEXT("Fire")) -> Gun_apex_47_Fire */
	VECTRA_API FName Make(const TCHAR* A, FName B, const TCHAR* C = nullptr);
	VECTRA_API FName Make(const TCHAR* A, const TCHAR* B, const TCHAR* C = nullptr);

	/** A cue as a Slate button sound (menus and HUD buttons): .PressedSoundOverride(VectraSound::Slate(TEXT("UI_Click"))) */
	VECTRA_API FSlateSound Slate(FName Cue);

	/** Called by the player controller when the server sends a cue */
	VECTRA_API void ReceiveFromServer(const UObject* WorldContext, FName Cue, const FVector& Location, uint8 VolumeQ, uint8 PitchQ, uint8 RangeQ);
}

/** Holds the loaded sounds, the attenuation and concurrency for each kind, and plays cues */
UCLASS()
class VECTRA_API UVectraSoundLibrary : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UVectraSoundLibrary* Get(const UObject* WorldContext);

	void PlayAt(UWorld* World, FName Cue, const FVector& Location, float Volume, float Pitch, float RangeScale, bool bAllowDelay);
	void Play2D(UWorld* World, FName Cue, float Volume, float Pitch);
	UAudioComponent* PlayAttached(FName Cue, USceneComponent* AttachTo, float Volume, float Pitch, bool bLoop);

	bool HasCue(FName Cue) const { return Cues.Contains(Cue); }

	/** Every cue that has sounds, for Vectra.SoundList */
	void GetCueNames(TArray<FName>& Out) const { Cues.GetKeys(Out); }

	USoundAttenuation* GetAttenuation(EVectraSoundKind Kind) const;
	USoundConcurrency* GetConcurrency(EVectraSoundKind Kind) const;

	/** First sound of a cue, loaded (for Slate buttons) */
	USoundBase* GetFirstSound(FName Cue);

	/** The library of the running game (any of them in PIE: they hold the same sounds) */
	static UVectraSoundLibrary* GetAny();

	/** Re-scan the sound folder (after importing new sounds in the editor): Vectra.SoundReload */
	void Rescan();

protected:

	struct FCue
	{
		TArray<FSoftObjectPath> Near;
		TArray<FSoftObjectPath> Far;
		float Volume = 1.f;
		float PitchJitter = 0.04f;
		int32 LastPick = -1;
	};

	void BuildAttenuations();
	void PlayLayer(UWorld* World, FName Cue, const TArray<FSoftObjectPath>& Paths, int32& LastPick, EVectraSoundKind Kind, const FVector& Location, float Volume, float Pitch, float RangeScale);
	USoundBase* Pick(const TArray<FSoftObjectPath>& Paths, int32& LastPick);
	const FCue* Resolve(FName Cue, FName& OutResolved) const;
	bool GetListener(UWorld* World, FVector& Out) const;

	TMap<FName, FCue> Cues;

	/** Keeps every loaded sound alive */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> Loaded;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundAttenuation>> Attenuations;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundConcurrency>> Concurrencies;

	FStreamableManager Streamable;
	TSharedPtr<FStreamableHandle> LoadHandle;

	/** Cues already warned about (missing sounds), so the log isn't spammed */
	mutable TSet<FName> Warned;
};
