// Vectra - the playable characters and their kits

#include "Combat/VectraHeroTypes.h"

const VectraHeroes::FHeroInfo& VectraHeroes::Get(uint8 Hero)
{
	static const FHeroInfo Infos[Count] = {
		{ TEXT("None"),    TEXT(""),         TEXT(""),             0.f,  TEXT(""),              0.f,  TEXT(""), FLinearColor::Gray },
		{ TEXT("Vex"),     TEXT("Movement"), TEXT("Grapple"),     12.f,  TEXT("Jump Pad"),     90.f,  TEXT("Mantles 40% faster"),                         FLinearColor(0.95f, 0.55f, 0.15f) },
		{ TEXT("Warden"),  TEXT("Recon"),    TEXT("Heat Scan"),   25.f,  TEXT("Recon Drone"), 150.f,  TEXT("Senses moving enemies within 35 m"),          FLinearColor(0.30f, 0.75f, 0.95f) },
		{ TEXT("Bulwark"), TEXT("Combat"),   TEXT("Smoke Canister"), 20.f, TEXT("Shield Wall"), 120.f, TEXT("Takes 25% less explosive damage"),           FLinearColor(0.85f, 0.25f, 0.20f) },
		{ TEXT("Patch"),   TEXT("Support"),  TEXT("Heal Drone"),  30.f,  TEXT("Respawn Beacon"), 180.f, TEXT("Revives twice as fast, heals 25% more"),    FLinearColor(0.35f, 0.90f, 0.45f) },
		{ TEXT("Forge"),   TEXT("Engineer"), TEXT("Quick Barricade"), 18.f, TEXT("Ferro Wall"), 120.f, TEXT("Building and upgrading cost 25% less"),     FLinearColor(0.85f, 0.75f, 0.30f) },
	};
	return Infos[Hero < Count ? Hero : 0];
}
