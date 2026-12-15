// Vectra - base class for a server-wide event (cargo airship, more later)

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VectraServerEvent.generated.h"

/**
 *  An event the whole server hears about. Replicated to everyone (always relevant),
 *  so the HUD can show its status line and a marker where it's happening.
 *  The event destroys itself when it's over.
 */
UCLASS(Abstract)
class VECTRA_API AVectraServerEvent : public AActor
{
	GENERATED_BODY()

public:

	AVectraServerEvent();

	/** Server: called once right after spawning. Pick a place, announce, start moving */
	virtual void StartEvent() {}

	/** "Cargo Airship: crates unlock in 7:42" (empty = nothing to show) */
	virtual FString GetStatusText() const { return FString(); }

	/** Where the HUD marker goes (only when HasMarker) */
	virtual bool HasMarker() const { return false; }
	virtual FVector GetMarkerLocation() const { return GetActorLocation(); }

	/** Server-synced clock for countdowns, same on every machine */
	float GetServerTime() const;

protected:

	/** Server: tells everyone through the event manager */
	void Announce(const FString& Message) const;
};
