#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTEndgameSubsystem.generated.h"

/**
 * Skeleton only - no gameplay logic.
 * Logical module CORE-Endgame: produces no IF; read-only consumer of IF-3/1/4/5/6 and clock.t.
 * Death funnel ResolveLethal and deathContext belong to CORE-Survival (meta appendix).
 */
UCLASS()
class DAYTEN_API UDTEndgameSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
};
