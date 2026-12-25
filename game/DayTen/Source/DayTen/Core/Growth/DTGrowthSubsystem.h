#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTGrowthSubsystem.generated.h"

/**
 * Skeleton only - no gameplay logic.
 * Logical module CORE-Growth: enemy levels, awakening and devour growth (ADR-001/005).
 * Pushes enemy.level / enemy.awakened into IF-6; never writes IF-6 fields directly.
 */
UCLASS()
class DAYTEN_API UDTGrowthSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
};
