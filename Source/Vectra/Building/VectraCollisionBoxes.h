// Vectra - gives every cube instance of an instanced mesh a real box collider
// (runtime-added ISM instances weren't blocking players, traces or bullets)

#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace VectraCollision
{
	/** Rebuilds Boxes so there is one box per instance of ISM (the engine cube: 100 cm, centred pivot) */
	inline void SyncBoxes(AActor* Owner, UInstancedStaticMeshComponent* ISM, TArray<TObjectPtr<UBoxComponent>>& Boxes, FName Profile)
	{
		if (!Owner || !ISM)
		{
			return;
		}

		const int32 Count = ISM->GetInstanceCount();

		while (Boxes.Num() > Count)
		{
			if (UBoxComponent* Extra = Boxes.Pop())
			{
				Extra->DestroyComponent();
			}
		}

		while (Boxes.Num() < Count)
		{
			UBoxComponent* Box = NewObject<UBoxComponent>(Owner, NAME_None, RF_Transient);
			Box->SetupAttachment(ISM);
			Box->SetCollisionProfileName(Profile);
			Box->SetCanEverAffectNavigation(false);
			Box->SetHiddenInGame(true);
			Box->SetLineThickness(0.f);
			Box->RegisterComponent();
			Boxes.Add(Box);
		}

		for (int32 i = 0; i < Count; ++i)
		{
			FTransform Instance;
			ISM->GetInstanceTransform(i, Instance, false);

			const FVector Scale = Instance.GetScale3D();
			Boxes[i]->SetRelativeLocationAndRotation(Instance.GetLocation(), Instance.GetRotation());
			Boxes[i]->SetBoxExtent(Scale.GetAbs() * 50.f, true);
		}
	}
}
