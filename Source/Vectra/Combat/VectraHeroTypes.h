// Vectra - the playable characters and their kits

#pragma once

#include "CoreMinimal.h"

namespace VectraHeroes
{
	enum : uint8
	{
		None = 0,
		Vex,        // movement
		Warden,     // recon
		Bulwark,    // combat
		Patch,      // support
		Forge,      // engineer
		Count
	};

	struct FHeroInfo
	{
		const TCHAR* Name;
		const TCHAR* Role;
		const TCHAR* Tactical;
		float TacticalCooldown;
		const TCHAR* Ultimate;
		float UltimateCooldown;
		const TCHAR* Passive;
		FLinearColor Color;
	};

	VECTRA_API const FHeroInfo& Get(uint8 Hero);

	inline bool IsValid(uint8 Hero) { return Hero > None && Hero < Count; }
}
