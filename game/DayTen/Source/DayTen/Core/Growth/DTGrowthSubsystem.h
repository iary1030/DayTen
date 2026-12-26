#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DTGrowthTypes.h"
#include "DTGrowthSubsystem.generated.h"

class UFNDClockSubsystem;
class UDTAbilityNucleiSubsystem;
class UFNDDataConfigSubsystem;
class UDTSpaceSubsystem;

/**
 * Logical module CORE-Growth: level-0 start, 10x2^(n-1) devour curve,
 * decay^delta contribution, R-1 player-claim immunity and L(N) drop events.
 * Pushes enemy.level[] into IF-6 via UDTAbilityNucleiSubsystem only; never
 * writes IF-6 fields or nucleus stock directly (ADR-002 decision 5).
 * Awakening state machine p(t) is Story 4.1b; no tags are pushed here.
 */
UCLASS()
class DAYTEN_API UDTGrowthSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	int32 AddEnemy(FEntityId Id, EGrowthEntityKind Kind, int32 InitialLevel = 0);
	FDevourAgent* FindEnemy(FEntityId Id);
	EDevourResult TryDevour(FEntityId AttackerId, FEntityId TargetId, FDevourOutcome& Out);

	/** Override the read-only entityClaim source; defaults to CORE-Space claims. */
	void RegisterClaims(const FEntityClaimRegistry* Registry);
	void PublishPendingLevelPushes();
	void PublishPendingAwakenedPushes();

	const FDevourState& GetState() const { return State; }
	const FDayTenTuning& Tuning() const;

private:
	void HandleTimeSlice(const FGameTimeSlice& Slice);
	const FEntityClaimRegistry* ActiveClaims() const;

	FDelegateHandle TimeSliceHandle;
	TWeakObjectPtr<UFNDClockSubsystem> Clock;
	TWeakObjectPtr<UDTAbilityNucleiSubsystem> Nuclei;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;
	TWeakObjectPtr<UDTSpaceSubsystem> Space;
	const FEntityClaimRegistry* ClaimsOverride = nullptr;

	FDevourState State;
};
