#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../../FND/Clock/FNDClockSubsystem.h"
#include "../../FND/DataConfig/FNDDataConfigSubsystem.h"
#include "../AbilityNuclei/DTAbilityNucleiSubsystem.h"
#include "DTNpcSocialRaidLogic.h"
#include "DTNpcSocialLogic.h"
#include "DTNPCSocialSubsystem.generated.h"

/**
 * Logical module CORE-Social: sole producer of IF-5 (ADR-003).
 * The pure logic lives in DTNpcSocialLogic.h/.cpp; this subsystem owns the
 * preallocated agent pool, subscribes to FND-Clock slices / day boundaries,
 * applies decisions in a single phase, publishes IF-5 and pushes NPC
 * awakening/upgrade state to CORE-AbilityNuclei (ADR-002 decision 5).
 * R-2 raid alert mapping via DTNpcSocialRaidLogic is preserved verbatim.
 */
UCLASS()
class DAYTEN_API UDTNPCSocialSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { return TStatId(); }

	const FIF5NpcSocialState& GetSnapshot() const { return If5State; }
	const FNpcSocialWorldState& GetWorldState() const { return WorldState; }

	// ---- Pool / state hooks (used by gameplay systems and debug views) ----
	int32 AddNpc(FEntityId Id, ENpcTier Tier, bool bNarrativeGuard);
	FNPCAgent* FindNpc(FEntityId Id);
	void SetFocusNpc(FEntityId Id);
	void NotePlayerRelationEvent(FEntityId Id, float AffinityDelta, float TrustDelta,
		float HatredDelta, bool bNegativeProtected, FName MemoryType,
		float MemoryStrength, bool bMemoryNegative);
	bool RequestImmediateReeval(FEntityId Id);

	// ---- D38 single-ability awakening / upgrade push ----------------------
	bool PromoteNpcAbilityUpgrade(FEntityId Id);
	void PublishCurrentIf5();

private:
	void HandleTimeSlice(const FGameTimeSlice& Slice);
	void HandleDayBoundary(int32 NewDay);
	void HandleNucleiRaided(const FRaidRecord& Record, const FNucleiRaidSource& Source);
	void DrainAbilityPushes();
	void PublishIf5FromFocus(uint64 NowTick);
	const FDayTenTuning& Tuning() const;

	FDelegateHandle RaidHandle;
	FDelegateHandle TimeSliceHandle;
	FDelegateHandle DayBoundaryHandle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UDTAbilityNucleiSubsystem> Nuclei;
	TWeakObjectPtr<UFNDClockSubsystem> Clock;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;

	FIF5NpcSocialState If5State;
	FNpcSocialWorldState WorldState;
	FEntityId FocusNpcId;
	bool bHasFocus = false;
	bool bAwakeningDone = false;
};
