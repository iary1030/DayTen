#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTCitySubsystem.generated.h"

/**
 * Skeleton only - no gameplay logic.
 * Logical module CORE-City: sole producer of IF-3 (S0-S3 state transitions).
 * Coordinates must come from the fictional DA_YunhuMapLayout (ADR-004).
 */
UCLASS()
class DAYTEN_API UDTCitySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
};
