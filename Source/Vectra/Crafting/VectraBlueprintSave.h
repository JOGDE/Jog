// Vectra - a player's learned blueprints, kept between sessions until the monthly wipe

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "VectraBlueprintSave.generated.h"

UCLASS()
class VECTRA_API UVectraBlueprintSave : public USaveGame
{
	GENERATED_BODY()

public:

	/** Year * 100 + month (UTC) the blueprints were learned in. A different month = wiped */
	UPROPERTY()
	int32 Month = 0;

	/** Output item ids of the learned recipes */
	UPROPERTY()
	TArray<FName> Blueprints;

	static int32 GetCurrentMonth()
	{
		const FDateTime Now = FDateTime::UtcNow();
		return Now.GetYear() * 100 + Now.GetMonth();
	}
};
