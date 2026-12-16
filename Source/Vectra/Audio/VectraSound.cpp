// Vectra - 3D sound library and multiplayer sound events (see VectraSound.h)

#include "Audio/VectraSound.h"
#include "Audio/VectraSoundSettings.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundConcurrency.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "HAL/IConsoleManager.h"
#include "ShooterPlayerController.h"

DEFINE_LOG_CATEGORY_STATIC(LogVectraSound, Log, All);

// =====================================================================================
//  Kinds: how far each carries and how it behaves
// =====================================================================================

namespace
{
	struct FKindInfo
	{
		float Range;        // cm, where it fades out completely
		float Inner;        // cm, full volume inside this
		float FarFrom;      // cm, past this the distant layer takes over (0 = no distant layer)
		float LPFFrom;      // cm, air absorption starts (fraction of Range if < 1)
		float LPFAtMax;     // Hz at Range
		float OcclusionLPF; // Hz behind a wall
		float OcclusionVol; // volume behind a wall
		int32 MaxVoices;
		bool bSpatial;
		bool bOcclude;
		bool bDelay;        // speed of sound
	};

	const FKindInfo& KindInfo(EVectraSoundKind Kind)
	{
		static const FKindInfo Table[] = {
			/* Gunshot    */ { 150000.f,  300.f,  6000.f, 5000.f, 1200.f,  900.f, 0.55f, 40, true,  true,  true  },
			/* Explosion  */ { 200000.f,  800.f, 10000.f, 8000.f,  900.f,  700.f, 0.65f, 12, true,  true,  true  },
			/* GunMech    */ {   2500.f,  100.f,     0.f, 0.5f,   5000.f, 1200.f, 0.35f, 12, true,  true,  false },
			/* Impact     */ {   4000.f,  100.f,     0.f, 0.4f,   4000.f, 1200.f, 0.40f, 16, true,  true,  false },
			/* Footstep   */ {   3500.f,  100.f,     0.f, 0.4f,   3500.f, 1000.f, 0.40f, 24, true,  true,  false },
			/* Body       */ {   2500.f,  100.f,     0.f, 0.5f,   5000.f, 1200.f, 0.40f, 12, true,  true,  false },
			/* Building   */ {   6000.f,  200.f,     0.f, 0.4f,   4000.f, 1000.f, 0.45f, 16, true,  true,  false },
			/* Mechanical */ {   2000.f,  100.f,     0.f, 0.5f,   5000.f, 1200.f, 0.40f, 12, true,  true,  false },
			/* Machine    */ {   4000.f,  200.f,     0.f, 0.4f,   4000.f, 1000.f, 0.45f, 16, true,  true,  false },
			/* Gather     */ {   4500.f,  150.f,     0.f, 0.4f,   4000.f, 1000.f, 0.45f, 12, true,  true,  false },
			/* Ability    */ {   6000.f,  200.f,     0.f, 0.4f,   4000.f, 1000.f, 0.45f, 12, true,  true,  false },
			/* Vehicle    */ { 300000.f, 3000.f,     0.f, 20000.f, 1500.f, 2000.f, 0.70f,  6, true,  false, false },
			/* UI         */ {      0.f,    0.f,     0.f, 0.f,       0.f,     0.f, 1.00f,  8, false, false, false },
		};
		const int32 Index = FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(UE_ARRAY_COUNT(Table)) - 1);
		return Table[Index];
	}

	struct FRule
	{
		const TCHAR* Prefix;    // cue name starts with this
		const TCHAR* Contains;  // and contains this (nullptr = anything)
		EVectraSoundKind Kind;
		float Range;            // 0 = the kind's default
	};

	// first match wins: specific rules before general ones
	const FRule Rules[] = {
		{ TEXT("Gun_"),        TEXT("_Fire"),   EVectraSoundKind::Gunshot,    0.f },
		{ TEXT("Gun_"),        TEXT("_Dry"),    EVectraSoundKind::GunMech,    1500.f },
		{ TEXT("Gun_"),        nullptr,         EVectraSoundKind::GunMech,    0.f },
		{ TEXT("Sentry_Fire"), nullptr,         EVectraSoundKind::Gunshot,    0.f },
		{ TEXT("Sentry_"),     nullptr,         EVectraSoundKind::Machine,    3000.f },
		{ TEXT("Explo_"),      nullptr,         EVectraSoundKind::Explosion,  0.f },
		{ TEXT("Impact_"),     nullptr,         EVectraSoundKind::Impact,     0.f },
		{ TEXT("Whiz_"),       nullptr,         EVectraSoundKind::Impact,     1500.f },
		{ TEXT("Foot_"),       nullptr,         EVectraSoundKind::Footstep,   0.f },
		{ TEXT("Move_Land"),   nullptr,         EVectraSoundKind::Footstep,   4500.f },
		{ TEXT("Move_"),       nullptr,         EVectraSoundKind::Footstep,   0.f },
		{ TEXT("Body_"),       nullptr,         EVectraSoundKind::Body,       0.f },
		{ TEXT("Shield_"),     nullptr,         EVectraSoundKind::Body,       0.f },
		{ TEXT("Heal_"),       nullptr,         EVectraSoundKind::Body,       2000.f },
		{ TEXT("Build_"),      TEXT("Collapse"), EVectraSoundKind::Building,  15000.f },
		{ TEXT("Build_Hit"),   nullptr,         EVectraSoundKind::Building,   8000.f },
		{ TEXT("Build_"),      nullptr,         EVectraSoundKind::Building,   0.f },
		{ TEXT("Door_"),       nullptr,         EVectraSoundKind::Building,   3500.f },
		{ TEXT("Alarm_"),      nullptr,         EVectraSoundKind::Machine,    15000.f },
		{ TEXT("Charge_"),     nullptr,         EVectraSoundKind::Machine,    3000.f },
		{ TEXT("Throw_"),      nullptr,         EVectraSoundKind::Mechanical, 2500.f },
		{ TEXT("Rocket_"),     nullptr,         EVectraSoundKind::Ability,    12000.f },
		{ TEXT("Furnace_"),    nullptr,         EVectraSoundKind::Machine,    0.f },
		{ TEXT("Shredder_"),   nullptr,         EVectraSoundKind::Machine,    0.f },
		{ TEXT("Trap_"),       nullptr,         EVectraSoundKind::Machine,    3000.f },
		{ TEXT("Airdrop_"),    nullptr,         EVectraSoundKind::Machine,    6000.f },
		{ TEXT("Vault_"),      nullptr,         EVectraSoundKind::Building,   5000.f },
		{ TEXT("Gather_"),     nullptr,         EVectraSoundKind::Gather,     0.f },
		{ TEXT("Melee_"),      nullptr,         EVectraSoundKind::Gather,     2500.f },
		{ TEXT("Ability_"),    nullptr,         EVectraSoundKind::Ability,    0.f },
		{ TEXT("Drone_"),      nullptr,         EVectraSoundKind::Ability,    4000.f },
		{ TEXT("Dropship_"),   nullptr,         EVectraSoundKind::Vehicle,    0.f },
		{ TEXT("Airship_"),    nullptr,         EVectraSoundKind::Vehicle,    0.f },
		{ TEXT("Event_"),      nullptr,         EVectraSoundKind::UI,         0.f },
		{ TEXT("UI_"),         nullptr,         EVectraSoundKind::UI,         0.f },
		{ TEXT("Hit_"),        nullptr,         EVectraSoundKind::UI,         0.f },
	};

	const FVectraSoundCueOverride* FindOverride(FName Cue)
	{
		const UVectraSoundSettings* Settings = GetDefault<UVectraSoundSettings>();
		for (const FVectraSoundCueOverride& O : Settings->Cues)
		{
			if (O.Cue == Cue)
			{
				return &O;
			}
		}
		return nullptr;
	}

	const FRule* FindRule(FName Cue)
	{
		const FString Name = Cue.ToString();
		for (const FRule& R : Rules)
		{
			if (Name.StartsWith(R.Prefix) && (!R.Contains || Name.Contains(R.Contains)))
			{
				return &R;
			}
		}
		return nullptr;
	}

	uint8 Quantize(float Value, float Scale)
	{
		return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(Value * Scale), 0, 255));
	}

	bool IsDedicated(const UWorld* World)
	{
		return !World || World->GetNetMode() == NM_DedicatedServer || IsRunningDedicatedServer();
	}
}

// =====================================================================================
//  Public helpers
// =====================================================================================

EVectraSoundKind VectraSound::GetKind(FName Cue)
{
	if (const FVectraSoundCueOverride* O = FindOverride(Cue))
	{
		if (O->bOverrideKind)
		{
			return O->Kind;
		}
	}
	const FRule* Rule = FindRule(Cue);
	return Rule ? Rule->Kind : EVectraSoundKind::Mechanical;
}

float VectraSound::GetRange(FName Cue)
{
	float Range = 0.f;
	if (const FVectraSoundCueOverride* O = FindOverride(Cue))
	{
		Range = O->Range;
	}
	if (Range <= 0.f)
	{
		const FRule* Rule = FindRule(Cue);
		Range = Rule ? Rule->Range : 0.f;
	}
	if (Range <= 0.f)
	{
		Range = KindInfo(GetKind(Cue)).Range;
	}
	return Range * GetDefault<UVectraSoundSettings>()->RangeScale;
}

FName VectraSound::Make(const TCHAR* A, FName B, const TCHAR* C)
{
	return Make(A, *B.ToString(), C);
}

FName VectraSound::Make(const TCHAR* A, const TCHAR* B, const TCHAR* C)
{
	FString S = A;
	if (B && *B)
	{
		S += TEXT("_");
		S += B;
	}
	if (C && *C)
	{
		S += TEXT("_");
		S += C;
	}
	return FName(*S);
}

void VectraSound::Play(const UObject* WorldContext, FName Cue, const FVector& Location, float Volume, float Pitch, float RangeScale)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (IsDedicated(World) || Cue.IsNone())
	{
		return;
	}
	if (UVectraSoundLibrary* Library = UVectraSoundLibrary::Get(World))
	{
		Library->PlayAt(World, Cue, Location, Volume, Pitch, RangeScale, true);
	}
}

void VectraSound::Play2D(const UObject* WorldContext, FName Cue, float Volume, float Pitch)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (IsDedicated(World) || Cue.IsNone())
	{
		return;
	}
	if (UVectraSoundLibrary* Library = UVectraSoundLibrary::Get(World))
	{
		Library->Play2D(World, Cue, Volume, Pitch);
	}
}

UAudioComponent* VectraSound::PlayAttached(FName Cue, USceneComponent* AttachTo, float Volume, float Pitch, bool bLoop)
{
	UWorld* World = AttachTo ? AttachTo->GetWorld() : nullptr;
	if (IsDedicated(World) || Cue.IsNone())
	{
		return nullptr;
	}
	UVectraSoundLibrary* Library = UVectraSoundLibrary::Get(World);
	return Library ? Library->PlayAttached(Cue, AttachTo, Volume, Pitch, bLoop) : nullptr;
}

void VectraSound::SetLoop(TObjectPtr<UAudioComponent>& Handle, bool bOn, FName Cue, USceneComponent* AttachTo, float Volume, float Pitch)
{
	if (bOn)
	{
		if (Handle && Handle->IsPlaying())
		{
			Handle->SetVolumeMultiplier(Volume);
			Handle->SetPitchMultiplier(Pitch);
			return;
		}
		Handle = PlayAttached(Cue, AttachTo, Volume, Pitch, true);
		if (Handle)
		{
			Handle->FadeIn(0.25f, Volume);
		}
	}
	else if (Handle)
	{
		Handle->FadeOut(0.35f, 0.f);
		Handle = nullptr;
	}
}

void VectraSound::Broadcast(const UObject* WorldContext, FName Cue, const FVector& Location, const AActor* SkipPawn, float Volume, float Pitch, float RangeScale)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	if (!World || Cue.IsNone())
	{
		return;
	}

	// a client can't send to anyone: just play it here (for code that runs on both sides)
	if (World->GetNetMode() == NM_Client)
	{
		Play(World, Cue, Location, Volume, Pitch, RangeScale);
		return;
	}

	const float Range = GetRange(Cue) * RangeScale;
	const bool bEveryone = Range <= 0.f || GetKind(Cue) == EVectraSoundKind::UI;
	const float RangeSq = FMath::Square(Range * 1.05f);
	const uint8 VolQ = Quantize(Volume, 50.f);
	const uint8 PitchQ = Quantize(Pitch, 100.f);
	const uint8 RangeQ = Quantize(RangeScale, 50.f);

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || (SkipPawn && PC->GetPawn() == SkipPawn))
		{
			continue;
		}

		if (!bEveryone)
		{
			// where this player hears from: what they're looking through (their body, a drone, a spectate target)
			const AActor* Ear = PC->GetViewTarget();
			if (!Ear)
			{
				Ear = PC->GetPawn();
			}
			if (Ear && FVector::DistSquared(Ear->GetActorLocation(), Location) > RangeSq)
			{
				continue;
			}
		}

		if (PC->IsLocalController())
		{
			Play(World, Cue, Location, Volume, Pitch, RangeScale);
		}
		else if (AShooterPlayerController* ShooterPC = Cast<AShooterPlayerController>(PC))
		{
			ShooterPC->ClientHearSound(Cue, Location, VolQ, PitchQ, RangeQ);
		}
	}
}

void VectraSound::SendTo(APlayerController* Player, FName Cue, const FVector& Location, float Volume, float Pitch)
{
	if (!Player || Cue.IsNone())
	{
		return;
	}
	if (Player->IsLocalController())
	{
		if (GetKind(Cue) == EVectraSoundKind::UI)
		{
			Play2D(Player, Cue, Volume, Pitch);
		}
		else
		{
			Play(Player, Cue, Location, Volume, Pitch);
		}
	}
	else if (AShooterPlayerController* ShooterPC = Cast<AShooterPlayerController>(Player))
	{
		ShooterPC->ClientHearSound(Cue, Location, Quantize(Volume, 50.f), Quantize(Pitch, 100.f), 50);
	}
}

void VectraSound::SendToPawn(const APawn* Pawn, FName Cue, const FVector& Location, float Volume, float Pitch)
{
	if (Pawn)
	{
		SendTo(Cast<APlayerController>(Pawn->GetController()), Cue, Location, Volume, Pitch);
	}
}

void VectraSound::ReceiveFromServer(const UObject* WorldContext, FName Cue, const FVector& Location, uint8 VolumeQ, uint8 PitchQ, uint8 RangeQ)
{
	const float Volume = VolumeQ / 50.f;
	const float Pitch = PitchQ > 0 ? PitchQ / 100.f : 1.f;
	const float Range = RangeQ > 0 ? RangeQ / 50.f : 1.f;

	if (GetKind(Cue) == EVectraSoundKind::UI)
	{
		Play2D(WorldContext, Cue, Volume, Pitch);
	}
	else
	{
		Play(WorldContext, Cue, Location, Volume, Pitch, Range);
	}
}

FSlateSound VectraSound::Slate(FName Cue)
{
	FSlateSound Sound;
	if (UVectraSoundLibrary* Library = UVectraSoundLibrary::GetAny())
	{
		if (USoundBase* Base = Library->GetFirstSound(Cue))
		{
			Sound.SetResourceObject(Base);
		}
	}
	return Sound;
}

// =====================================================================================
//  Library
// =====================================================================================

static TWeakObjectPtr<UVectraSoundLibrary> GAnyLibrary;

UVectraSoundLibrary* UVectraSoundLibrary::GetAny()
{
	return GAnyLibrary.Get();
}

USoundBase* UVectraSoundLibrary::GetFirstSound(FName Cue)
{
	FName Resolved;
	if (!Resolve(Cue, Resolved))
	{
		return nullptr;
	}
	FCue& Found = Cues.FindChecked(Resolved);
	int32 Dummy = -1;
	return Pick(Found.Near.Num() > 0 ? Found.Near : Found.Far, Dummy);
}

bool UVectraSoundLibrary::ShouldCreateSubsystem(UObject* Outer) const
{
	// a dedicated server never makes a sound
	return !IsRunningDedicatedServer();
}

UVectraSoundLibrary* UVectraSoundLibrary::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVectraSoundLibrary>() : nullptr;
}

void UVectraSoundLibrary::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GAnyLibrary = this;

	BuildAttenuations();

	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	if (Registry.IsLoadingAssets())
	{
		Registry.OnFilesLoaded().AddUObject(this, &UVectraSoundLibrary::Rescan);
	}
	Rescan();
}

void UVectraSoundLibrary::Deinitialize()
{
	if (FModuleManager::Get().IsModuleLoaded(TEXT("AssetRegistry")))
	{
		FModuleManager::GetModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get().OnFilesLoaded().RemoveAll(this);
	}
	if (LoadHandle.IsValid())
	{
		LoadHandle->CancelHandle();
		LoadHandle.Reset();
	}
	Loaded.Reset();
	Cues.Reset();
	if (GAnyLibrary.Get() == this)
	{
		GAnyLibrary.Reset();
	}
	Super::Deinitialize();
}

void UVectraSoundLibrary::BuildAttenuations()
{
	const UVectraSoundSettings* Settings = GetDefault<UVectraSoundSettings>();
	Attenuations.Reset();
	Concurrencies.Reset();

	for (int32 K = 0; K <= static_cast<int32>(EVectraSoundKind::UI); ++K)
	{
		const EVectraSoundKind Kind = static_cast<EVectraSoundKind>(K);
		const FKindInfo& Info = KindInfo(Kind);

		// concurrency: how many of this kind can play at once; the farthest are dropped first
		USoundConcurrency* Conc = NewObject<USoundConcurrency>(this);
		Conc->Concurrency.MaxCount = Info.MaxVoices;
		Conc->Concurrency.bLimitToOwner = false;
		Conc->Concurrency.ResolutionRule = EMaxConcurrentResolutionRule::StopFarthestThenOldest;
		Concurrencies.Add(Conc);

		USoundAttenuation* Att = nullptr;
		if (const TSoftObjectPtr<USoundAttenuation>* Custom = Settings->AttenuationOverrides.Find(Kind))
		{
			Att = Custom->LoadSynchronous();
		}

		if (!Att && Info.bSpatial)
		{
			Att = NewObject<USoundAttenuation>(this);
			FSoundAttenuationSettings& A = Att->Attenuation;

			const float Range = Info.Range * Settings->RangeScale;
			const float Inner = Info.Inner * Settings->RangeScale;

			// distance: "natural sound" falloff (like the inverse square law) out to the kind's range
			A.bAttenuate = true;
			A.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
			A.dBAttenuationAtMax = -60.f;
			A.AttenuationShape = EAttenuationShape::Sphere;
			A.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
			A.FalloffDistance = FMath::Max(100.f, Range - Inner);

			// direction: HRTF if a spatialization plugin is set, panning otherwise
			A.bSpatialize = true;
			A.SpatializationAlgorithm = Settings->bUseHRTF ? SPATIALIZATION_HRTF : SPATIALIZATION_Default;

			// air absorption: far sounds lose their highs (a far gunshot is a dull thump, a close one a crack)
			A.bAttenuateWithLPF = true;
			A.LPFRadiusMin = Info.LPFFrom < 1.f ? Range * Info.LPFFrom : Info.LPFFrom * Settings->RangeScale;
			A.LPFRadiusMax = Range;
			A.LPFFrequencyAtMin = 20000.f;
			A.LPFFrequencyAtMax = Info.LPFAtMax;

			// occlusion: walls between you and the sound muffle it
			A.bEnableOcclusion = Settings->bOcclusion && Info.bOcclude;
			A.OcclusionTraceChannel = ECC_Visibility;
			A.OcclusionLowPassFilterFrequency = Info.OcclusionLPF;
			A.OcclusionVolumeAttenuation = Info.OcclusionVol;
			A.OcclusionInterpolationTime = 0.12f;
			A.bUseComplexCollisionForOcclusion = false;

			// focus: what's in front of you is a touch clearer, so turning toward a sound helps you place it
			A.bEnableListenerFocus = true;
			A.FocusAzimuth = 30.f;
			A.NonFocusAzimuth = 70.f;
			A.FocusVolumeAttenuation = 1.f;
			A.NonFocusVolumeAttenuation = 0.85f;
			A.FocusPriorityScale = 1.2f;
			A.NonFocusPriorityScale = 1.f;

			// room sound (reverb) by distance
			A.bEnableReverbSend = true;
		}
		Attenuations.Add(Att);
	}
}

USoundAttenuation* UVectraSoundLibrary::GetAttenuation(EVectraSoundKind Kind) const
{
	const int32 Index = static_cast<int32>(Kind);
	return Attenuations.IsValidIndex(Index) ? Attenuations[Index].Get() : nullptr;
}

USoundConcurrency* UVectraSoundLibrary::GetConcurrency(EVectraSoundKind Kind) const
{
	const int32 Index = static_cast<int32>(Kind);
	return Concurrencies.IsValidIndex(Index) ? Concurrencies[Index].Get() : nullptr;
}

void UVectraSoundLibrary::Rescan()
{
	const UVectraSoundSettings* Settings = GetDefault<UVectraSoundSettings>();
	Cues.Reset();

	// 1) find every sound in the folder by name: SW_<Cue>_01, SW_<Cue>_Far_01
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	FARFilter Filter;
	Filter.PackagePaths.Add(FName(*Settings->SoundFolder));
	Filter.bRecursivePaths = true;
	Filter.ClassPaths.Add(USoundBase::StaticClass()->GetClassPathName());
	Filter.bRecursiveClasses = true;

	// uncooked (editor, PIE, -game standalone) the registry may not have scanned the folder yet: a standalone
	// -game run never does a full scan, and a fresh editor is still gathering in the background. GetAssets
	// would then come back empty, so scan just the sound folder now. Cooked builds ship a complete registry
	if (!FPlatformProperties::RequiresCookedData())
	{
		Registry.ScanPathsSynchronous({ Settings->SoundFolder }, false);
	}

	TArray<FAssetData> Assets;
	Registry.GetAssets(Filter, Assets);

	for (const FAssetData& Asset : Assets)
	{
		FString Name = Asset.AssetName.ToString();
		for (const TCHAR* Prefix : { TEXT("SW_"), TEXT("SC_"), TEXT("MS_"), TEXT("A_") })
		{
			if (Name.StartsWith(Prefix))
			{
				Name.RightChopInline(FCString::Strlen(Prefix));
				break;
			}
		}

		// trailing variation number
		int32 Underscore = INDEX_NONE;
		if (Name.FindLastChar(TEXT('_'), Underscore) && Underscore < Name.Len() - 1 && Name.Mid(Underscore + 1).IsNumeric())
		{
			Name.LeftInline(Underscore);
		}

		bool bFar = false;
		if (Name.EndsWith(TEXT("_Far")))
		{
			Name.LeftChopInline(4);
			bFar = true;
		}

		FCue& Cue = Cues.FindOrAdd(FName(*Name));
		(bFar ? Cue.Far : Cue.Near).Add(FSoftObjectPath(Asset.PackageName.ToString() + TEXT(".") + Asset.AssetName.ToString()));
	}

	// 2) settings: swaps and tuning
	for (const FVectraSoundCueOverride& O : Settings->Cues)
	{
		if (O.Cue.IsNone())
		{
			continue;
		}
		FCue& Cue = Cues.FindOrAdd(O.Cue);
		if (O.Sounds.Num() > 0)
		{
			Cue.Near.Reset();
			for (const TSoftObjectPtr<USoundBase>& S : O.Sounds)
			{
				Cue.Near.Add(S.ToSoftObjectPath());
			}
		}
		if (O.FarSounds.Num() > 0)
		{
			Cue.Far.Reset();
			for (const TSoftObjectPtr<USoundBase>& S : O.FarSounds)
			{
				Cue.Far.Add(S.ToSoftObjectPath());
			}
		}
		Cue.Volume = O.Volume;
		if (O.PitchJitter >= 0.f)
		{
			Cue.PitchJitter = O.PitchJitter;
		}
	}

	// footsteps and UI sounds shouldn't wobble in pitch as much as gunshots and impacts
	for (TPair<FName, FCue>& Pair : Cues)
	{
		if (FindOverride(Pair.Key))
		{
			continue;
		}
		const EVectraSoundKind Kind = VectraSound::GetKind(Pair.Key);
		Pair.Value.PitchJitter = Kind == EVectraSoundKind::UI ? 0.f : (Kind == EVectraSoundKind::Vehicle || Kind == EVectraSoundKind::Machine ? 0.01f : 0.05f);
	}

	// 3) load them all in the background so the first gunshot doesn't hitch
	TArray<FSoftObjectPath> Paths;
	for (const TPair<FName, FCue>& Pair : Cues)
	{
		Paths.Append(Pair.Value.Near);
		Paths.Append(Pair.Value.Far);
	}

	UE_LOG(LogVectraSound, Log, TEXT("Sound library: %d cues, %d sounds in %s"), Cues.Num(), Paths.Num(), *Settings->SoundFolder);

	if (LoadHandle.IsValid())
	{
		LoadHandle->CancelHandle();
	}
	if (Paths.Num() > 0)
	{
		TWeakObjectPtr<UVectraSoundLibrary> WeakThis(this);
		LoadHandle = Streamable.RequestAsyncLoad(Paths, FStreamableDelegate::CreateLambda([WeakThis, Paths]()
		{
			if (UVectraSoundLibrary* This = WeakThis.Get())
			{
				This->Loaded.Reset();
				for (const FSoftObjectPath& P : Paths)
				{
					if (USoundBase* S = Cast<USoundBase>(P.ResolveObject()))
					{
						This->Loaded.Add(S);
					}
				}
			}
		}));
	}
}

const UVectraSoundLibrary::FCue* UVectraSoundLibrary::Resolve(FName Cue, FName& OutResolved) const
{
	OutResolved = Cue;
	if (const FCue* Found = Cues.Find(Cue))
	{
		if (Found->Near.Num() > 0 || Found->Far.Num() > 0)
		{
			return Found;
		}
	}

	// fall back: Gun_<anything>_Fire -> Gun_Default_Fire, Foot_<surface>_Run -> Foot_Default_Run -> Foot_Dirt_Run
	const FString Name = Cue.ToString();
	int32 First = INDEX_NONE;
	int32 Last = INDEX_NONE;
	if (Name.FindChar(TEXT('_'), First))
	{
		Name.FindLastChar(TEXT('_'), Last);
		const FString Prefix = Name.Left(First);
		const FString Suffix = Last > First ? Name.Mid(Last) : FString();
		const FString Candidates[] = { Prefix + TEXT("_Default") + Suffix, Prefix + TEXT("_Dirt") + Suffix, Prefix + TEXT("_Default") };
		for (const FString& Candidate : Candidates)
		{
			const FName Fallback(*Candidate);
			if (const FCue* Found = Cues.Find(Fallback))
			{
				if (Found->Near.Num() > 0 || Found->Far.Num() > 0)
				{
					OutResolved = Fallback;
					return Found;
				}
			}
		}
	}

	if (!Warned.Contains(Cue))
	{
		Warned.Add(Cue);
		UE_LOG(LogVectraSound, Verbose, TEXT("No sound for cue %s (add SW_%s_01 under the sound folder)"), *Name, *Name);
	}
	return nullptr;
}

USoundBase* UVectraSoundLibrary::Pick(const TArray<FSoftObjectPath>& Paths, int32& LastPick)
{
	if (Paths.Num() == 0)
	{
		return nullptr;
	}

	// random, but never the same one twice in a row
	int32 Index = FMath::RandRange(0, Paths.Num() - 1);
	if (Paths.Num() > 1 && Index == LastPick)
	{
		Index = (Index + 1) % Paths.Num();
	}
	LastPick = Index;

	UObject* Obj = Paths[Index].ResolveObject();
	if (!Obj)
	{
		// not streamed in yet: load it now (only happens in the first second or two)
		Obj = Paths[Index].TryLoad();
		if (USoundBase* S = Cast<USoundBase>(Obj))
		{
			Loaded.AddUnique(S);
		}
	}
	return Cast<USoundBase>(Obj);
}

bool UVectraSoundLibrary::GetListener(UWorld* World, FVector& Out) const
{
	if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(World, 0))
	{
		Out = Camera->GetCameraLocation();
		return true;
	}
	return false;
}

void UVectraSoundLibrary::PlayLayer(UWorld* World, FName Cue, const TArray<FSoftObjectPath>& Paths, int32& LastPick, EVectraSoundKind Kind, const FVector& Location, float Volume, float Pitch, float RangeScale)
{
	if (Volume <= 0.01f)
	{
		return;
	}
	USoundBase* Sound = Pick(Paths, LastPick);
	if (!Sound)
	{
		return;
	}

	USoundAttenuation* Att = GetAttenuation(Kind);
	USoundConcurrency* Conc = GetConcurrency(Kind);

	// a per-cue range (rule or setting) or a per-play scale (suppressor, crouching) rescales the kind's falloff
	const float KindRange = KindInfo(Kind).Range * GetDefault<UVectraSoundSettings>()->RangeScale;
	const float WantRange = VectraSound::GetRange(Cue) * RangeScale;
	const float Scale = KindRange > 0.f ? WantRange / KindRange : 1.f;

	if (!Att || FMath::IsNearlyEqual(Scale, 1.f, 0.02f))
	{
		UGameplayStatics::PlaySoundAtLocation(World, Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Att, Conc);
		return;
	}

	if (UAudioComponent* AC = UGameplayStatics::SpawnSoundAtLocation(World, Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Att, Conc, true))
	{
		FSoundAttenuationSettings Scaled = Att->Attenuation;
		Scaled.AttenuationShapeExtents *= Scale;
		Scaled.FalloffDistance *= Scale;
		Scaled.LPFRadiusMin *= Scale;
		Scaled.LPFRadiusMax *= Scale;
		AC->AdjustAttenuation(Scaled);
	}
}

void UVectraSoundLibrary::PlayAt(UWorld* World, FName Cue, const FVector& Location, float Volume, float Pitch, float RangeScale, bool bAllowDelay)
{
	FName Resolved;
	const FCue* Found = Resolve(Cue, Resolved);
	if (!Found || !World)
	{
		return;
	}

	const UVectraSoundSettings* Settings = GetDefault<UVectraSoundSettings>();
	const EVectraSoundKind Kind = VectraSound::GetKind(Cue);
	const FKindInfo& Info = KindInfo(Kind);

	if (!Info.bSpatial)
	{
		Play2D(World, Cue, Volume, Pitch);
		return;
	}

	float KindVol = 1.f;
	if (const float* V = Settings->KindVolume.Find(Kind))
	{
		KindVol = *V;
	}
	const float Vol = Volume * Found->Volume * KindVol;
	const float Pit = Pitch * (1.f + FMath::FRandRange(-Found->PitchJitter, Found->PitchJitter));

	FVector Ear;
	const bool bHasEar = GetListener(World, Ear);
	const float Dist = bHasEar ? FVector::Dist(Ear, Location) : 0.f;

	// out of earshot: don't spend a voice on it
	const float Range = VectraSound::GetRange(Cue) * RangeScale;
	if (bHasEar && Range > 0.f && Dist > Range * 1.05f)
	{
		return;
	}

	// speed of sound: far gunshots and blasts arrive late
	if (bAllowDelay && Info.bDelay && Settings->bSpeedOfSoundDelay && Dist > 3000.f && Settings->SpeedOfSound > 1.f)
	{
		const float Delay = Dist / Settings->SpeedOfSound;
		FTimerHandle Handle;
		TWeakObjectPtr<UWorld> WeakWorld(World);
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this, WeakWorld, Cue, Location, Volume, Pitch, RangeScale]()
		{
			if (UWorld* W = WeakWorld.Get())
			{
				PlayAt(W, Cue, Location, Volume, Pitch, RangeScale, false);
			}
		}), Delay, false);
		return;
	}

	FCue& Mutable = Cues.FindChecked(Resolved);

	// near / far layers with a crossfade around FarFrom (scaled by the per-play range, so a suppressed shot goes "far" sooner)
	const float FarFrom = Info.FarFrom * Settings->RangeScale * FMath::Min(1.f, RangeScale);
	if (Mutable.Far.Num() > 0 && FarFrom > 0.f)
	{
		const float NearWeight = FMath::Clamp(1.f - (Dist - FarFrom * 0.7f) / (FarFrom * 0.6f), 0.f, 1.f);
		const float FarWeight = Mutable.Near.Num() > 0 ? 1.f - NearWeight : 1.f;
		if (Mutable.Near.Num() > 0)
		{
			PlayLayer(World, Cue, Mutable.Near, Mutable.LastPick, Kind, Location, Vol * NearWeight, Pit, RangeScale);
		}
		int32 FarPick = -1;
		PlayLayer(World, Cue, Mutable.Far, FarPick, Kind, Location, Vol * FarWeight, Pit, RangeScale);
		return;
	}

	PlayLayer(World, Cue, Mutable.Near, Mutable.LastPick, Kind, Location, Vol, Pit, RangeScale);
}

void UVectraSoundLibrary::Play2D(UWorld* World, FName Cue, float Volume, float Pitch)
{
	FName Resolved;
	const FCue* Found = Resolve(Cue, Resolved);
	if (!Found || !World)
	{
		return;
	}
	FCue& Mutable = Cues.FindChecked(Resolved);
	USoundBase* Sound = Pick(Mutable.Near.Num() > 0 ? Mutable.Near : Mutable.Far, Mutable.LastPick);
	if (!Sound)
	{
		return;
	}

	float KindVol = 1.f;
	if (const float* V = GetDefault<UVectraSoundSettings>()->KindVolume.Find(VectraSound::GetKind(Cue)))
	{
		KindVol = *V;
	}
	UGameplayStatics::PlaySound2D(World, Sound, Volume * Found->Volume * KindVol, Pitch, 0.f, GetConcurrency(EVectraSoundKind::UI), nullptr, true);
}

UAudioComponent* UVectraSoundLibrary::PlayAttached(FName Cue, USceneComponent* AttachTo, float Volume, float Pitch, bool bLoop)
{
	FName Resolved;
	const FCue* Found = Resolve(Cue, Resolved);
	if (!Found || !AttachTo)
	{
		return nullptr;
	}
	FCue& Mutable = Cues.FindChecked(Resolved);
	USoundBase* Sound = Pick(Mutable.Near.Num() > 0 ? Mutable.Near : Mutable.Far, Mutable.LastPick);
	if (!Sound)
	{
		return nullptr;
	}

	if (bLoop)
	{
		if (USoundWave* Wave = Cast<USoundWave>(Sound))
		{
			Wave->bLooping = true;
		}
	}

	const EVectraSoundKind Kind = VectraSound::GetKind(Cue);
	USoundAttenuation* Att = GetAttenuation(Kind);
	UAudioComponent* AC = UGameplayStatics::SpawnSoundAttached(Sound, AttachTo, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
		true, Volume * Found->Volume, Pitch, 0.f, Att, GetConcurrency(Kind), true);

	// per-cue range (e.g. the alarm siren carries further than other machines)
	const float KindRange = KindInfo(Kind).Range * GetDefault<UVectraSoundSettings>()->RangeScale;
	const float Scale = KindRange > 0.f ? VectraSound::GetRange(Cue) / KindRange : 1.f;
	if (AC && Att && !FMath::IsNearlyEqual(Scale, 1.f, 0.02f))
	{
		FSoundAttenuationSettings Scaled = Att->Attenuation;
		Scaled.AttenuationShapeExtents *= Scale;
		Scaled.FalloffDistance *= Scale;
		Scaled.LPFRadiusMin *= Scale;
		Scaled.LPFRadiusMax *= Scale;
		AC->AdjustAttenuation(Scaled);
	}
	return AC;
}

// =====================================================================================
//  Console helpers
// =====================================================================================

static FAutoConsoleCommandWithWorldAndArgs GVectraSoundTest(
	TEXT("Vectra.SoundTest"),
	TEXT("Vectra.SoundTest <Cue> [Distance m] [Angle deg]: play a cue around you (default 10 m in front). Angle 90 = to your right"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() < 1 || !World)
		{
			return;
		}
		APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(World, 0);
		if (!Camera)
		{
			return;
		}
		const float Dist = (Args.Num() > 1 ? FCString::Atof(*Args[1]) : 10.f) * 100.f;
		const float Angle = Args.Num() > 2 ? FCString::Atof(*Args[2]) : 0.f;
		const FRotator Yaw(0.f, Camera->GetCameraRotation().Yaw + Angle, 0.f);
		const FVector At = Camera->GetCameraLocation() + Yaw.Vector() * Dist;
		VectraSound::Play(World, FName(*Args[0]), At);
		UE_LOG(LogVectraSound, Display, TEXT("Played %s %.0f m away at %.0f deg (range %.0f m, kind %d)"), *Args[0], Dist / 100.f, Angle,
			VectraSound::GetRange(FName(*Args[0])) / 100.f, static_cast<int32>(VectraSound::GetKind(FName(*Args[0]))));
	}));

static FAutoConsoleCommandWithWorldAndArgs GVectraSoundList(
	TEXT("Vectra.SoundList"),
	TEXT("Vectra.SoundList [filter]: list the sound cues that have sounds"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UVectraSoundLibrary* Library = UVectraSoundLibrary::Get(World);
		if (!Library)
		{
			return;
		}
		TArray<FName> Names;
		Library->GetCueNames(Names);
		Names.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
		int32 Shown = 0;
		for (const FName& N : Names)
		{
			if (Args.Num() == 0 || N.ToString().Contains(Args[0]))
			{
				UE_LOG(LogVectraSound, Display, TEXT("  %s  (%.0f m)"), *N.ToString(), VectraSound::GetRange(N) / 100.f);
				++Shown;
			}
		}
		UE_LOG(LogVectraSound, Display, TEXT("%d cues"), Shown);
	}));

static FAutoConsoleCommandWithWorldAndArgs GVectraSoundReload(
	TEXT("Vectra.SoundReload"),
	TEXT("Vectra.SoundReload: re-scan the sound folder (after importing or renaming sounds)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (UVectraSoundLibrary* Library = UVectraSoundLibrary::Get(World))
		{
			Library->Rescan();
		}
	}));
