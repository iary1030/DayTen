#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "DTHordeLogic.h"
#include "DTHordeSubsystem.generated.h"

class UFNDContractsSubsystem;
class UFNDDataConfigSubsystem;

/**
 * Logical module CORE-Horde: sole producer of IF-1 (05 GDD section 5).
 * Driven by FND-Clock OnTimeSlice, uses the named horde.composition stream.
 * Completely independent of IF-5 attack.alert / CORE-Social.
 */
UCLASS()
class DAYTEN_API UDTHordeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FIF1HordeState& GetLastSnapshot() const { return LastPublished; }
	const FHordeState& GetState() const { return State; }

	/** Optional enemy level source for knob 3; 0 means no high-level pressure. */
	void SetMaxEnemyLevel(int32 InMaxEnemyLevel) { MaxEnemyLevel = InMaxEnemyLevel; }

private:
	void HandleTimeSlice(const FGameTimeSlice& Slice);
	void EvaluateAndPublish(const FGameTimeSlice& Slice);
	static bool SameSnapshot(const FIF1HordeState& A, const FIF1HordeState& B);
	const FDayTenTuning& Tuning() const;

	FDelegateHandle TimeSliceHandle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UFNDClockSubsystem> Clock;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;

	FHordeState State;
	FIF1HordeState LastPublished;
	int32 MaxEnemyLevel = 0;
};
