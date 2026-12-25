#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTHordeSubsystem.generated.h"

/**
 * Skeleton only - no gameplay logic.
 * Logical module CORE-Horde: sole producer of IF-1 (horde direction and phase).
 * IF-1 must stay independent from IF-5 attack.alert; never merge them.
 */
UCLASS()
class DAYTEN_API UDTHordeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
};
