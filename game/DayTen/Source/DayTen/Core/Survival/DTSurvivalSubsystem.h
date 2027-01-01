#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTSurvivalLogic.h"
#include "DTSurvivalSubsystem.generated.h"

class UFNDClockSubsystem;
class UFNDContractsSubsystem;
class UFNDDataConfigSubsystem;
class UDTEndgameSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnSurvivalStateChanged, const FDTSurvivalState&);

/**
 * Logical module CORE-Survival (L1): sole authority for the player's HP, body
 * temperature index, satiation and thirst. Read-only consumer of IF-2/IF-3/IF-4
 * and the clock; produces no IF. All lethal causes funnel through ResolveLethal,
 * which captures FDeathContext and calls UDTEndgameSubsystem::NotifyPlayerDeath.
 */
UCLASS()
class DAYTEN_API UDTSurvivalSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FDTSurvivalState& GetState() const { return State; }
	const FDeathContext& GetDeathContext() const { return State.Death; }
	bool IsDead() const { return State.bDead; }
	const FDTSurvivalTuning& SurvivalTuning() const { return Survival; }
	const FDayTenTuning& Tuning() const;

	/** Unified fatal funnel (idempotent); captures FDeathContext then routes R-3. */
	bool ResolveLethal(FName CauseTag, FEntityId SourceId, double RelevantValue = 0.0,
		int32 InEnemyLevelHint = -1);

	/** Combat damage; a non-positive HP result funnels through ResolveLethal. */
	bool ApplyDamage(double Amount, FName CauseTag, FEntityId SourceId);

	/** D45 supply hooks (world pickups / spring produce); clamped to [0,1]. */
	bool RestoreSatiation(double Amount);
	bool RestoreThirst(double Amount);

	/**
	 * Explicit dependency binding for pure unit tests without a World.
	 * Subscribes to clock/IF delegates and resets to initial survival state.
	 */
	void BindForTest(UFNDClockSubsystem* InClock, UFNDContractsSubsystem* InContracts,
		UDTEndgameSubsystem* InEndgame);

	FOnSurvivalStateChanged OnStateChanged;

private:
	void HandleTimeSlice(const FGameTimeSlice& Slice);
	void HandleIF2Changed(const FIF2DisasterState& Snapshot);
	void HandleIF3Changed(const FIF3CityState& Snapshot);
	void HandleIF4Changed(const FIF4SpaceState& Snapshot);
	void ResetToInitial();
	void UnbindDelegates();

	FDelegateHandle TimeSliceHandle;
	FDelegateHandle IF2Handle;
	FDelegateHandle IF3Handle;
	FDelegateHandle IF4Handle;
	TWeakObjectPtr<UFNDClockSubsystem> Clock;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;
	TWeakObjectPtr<UDTEndgameSubsystem> Endgame;

	FDTSurvivalTuning Survival;
	FDTSurvivalState State;
	FGameTimeSlice LastSlice;
	FIF2DisasterState LastIF2;
	FIF3CityState LastIF3;
	FIF4SpaceState LastIF4;
};
