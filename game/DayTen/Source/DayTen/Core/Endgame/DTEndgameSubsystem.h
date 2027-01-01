#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTEndgameLogic.h"
#include "DTEndgameSubsystem.generated.h"

class UFNDContractsSubsystem;
class UFNDClockSubsystem;
class UFNDDataConfigSubsystem;

/** Fired once when the double victory condition latches (D7: run ends). */
DECLARE_MULTICAST_DELEGATE(FOnVictory);
/** Fired once when the player dies (R-3: run failed / restart, no revival). */
DECLARE_MULTICAST_DELEGATE(FOnRunFailed);

/**
 * Logical module CORE-Endgame: produces no IF; read-only consumer of IF-3.
 * Victory latches and blocks further free play (D7); death is a run failure
 * (R-3). The ResolveLethal fatal funnel and deathContext belong to
 * CORE-Survival (docs/architecture/01-meta-persistence-and-survival-extension.md);
 * UDTSurvivalSubsystem::ResolveLethal is the single entry point that captures
 * FDeathContext and then calls NotifyPlayerDeath() here (R-3).
 */
UCLASS()
class DAYTEN_API UDTEndgameSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Explicit dependency binding for pure unit tests without a World. */
	void BindForTest(UFNDClockSubsystem* InClock, UFNDContractsSubsystem* InContracts);

	bool IsVictoryLatched() const { return bVictory; }
	bool IsRunFailed() const { return bRunFailed; }
	bool IsRunEnded() const { return bVictory || bRunFailed; }

	/** R-3 death entry point; idempotent and ignored after a latched victory. */
	void NotifyPlayerDeath();

	FOnVictory OnVictory;
	FOnRunFailed OnRunFailed;

private:
	void HandleIF3Changed(const FIF3CityState& City);
	void Evaluate(const FIF3CityState& City);
	void RequestEndRun();
	const FDayTenTuning& Tuning() const;

	FDelegateHandle IF3Handle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UFNDClockSubsystem> Clock;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;

	bool bVictory = false;
	bool bRunFailed = false;
};
