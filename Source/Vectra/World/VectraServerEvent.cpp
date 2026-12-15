// Vectra - base class for a server-wide event (cargo airship, more later)

#include "World/VectraServerEvent.h"
#include "World/VectraEventManager.h"
#include "GameFramework/GameStateBase.h"
#include "Engine/World.h"

AVectraServerEvent::AVectraServerEvent()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(false);
}

float AVectraServerEvent::GetServerTime() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.f;
	}
	const AGameStateBase* GameState = World->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
}

void AVectraServerEvent::Announce(const FString& Message) const
{
	if (AVectraEventManager* Manager = AVectraEventManager::Get(this))
	{
		Manager->Announce(Message);
	}
}
