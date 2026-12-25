#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "../../FND/Contracts/FNDContractsSubsystem.h"
#include "../AbilityNuclei/DTAbilityNucleiSubsystem.h"
#include "DTNpcSocialRaidLogic.h"
#include "DTNPCSocialSubsystem.generated.h"

/**
 * Logical module CORE-Social: sole producer of IF-5.
 * This batch closes R-2 only: it subscribes to OnNucleiRaided and mirrors the
 * raid source into IF-5 attack.alert. The rest of the social simulation
 * (pooled agents, sparse relations, stagger buckets, betrayal causality) is
 * deliberately not implemented here and keeps its default values.
 */
UCLASS()
class DAYTEN_API UDTNPCSocialSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const FIF5NpcSocialState& GetSnapshot() const { return If5State; }

private:
	void HandleNucleiRaided(const FRaidRecord& Record, const FNucleiRaidSource& Source);

	FDelegateHandle RaidHandle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UDTAbilityNucleiSubsystem> Nuclei;
	FIF5NpcSocialState If5State;
};
