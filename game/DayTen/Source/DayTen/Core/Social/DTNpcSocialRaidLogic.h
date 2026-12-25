#pragma once

#include "CoreMinimal.h"
#include "../../FND/Contracts/FNDContractsTypes.h"
#include "../AbilityNuclei/DTNucleiLedger.h"

/**
 * Pure R-2 closure mapping (ADR-002 decision 5).
 * FNucleiRaidSource and FAttackAlert are deliberately field-for-field aligned:
 * NpcId -> AttackerId, SceneType -> SceneType, AzimuthDeg -> AzimuthDeg,
 * Timestamp -> Timestamp. Kept out of the UObject so it can be asserted
 * without a World, and so no new IF is introduced for the raid source.
 */
namespace DTNpcSocialRaidLogic
{
	/** Map one raid source into the four IF-5 attack.alert fields. */
	FAttackAlert MapRaidSourceToAlert(const FNucleiRaidSource& Source);

	/**
	 * Apply the mapping to an IF-5 snapshot, writing ONLY AttackAlert.
	 * Idempotent: applying the same source twice yields the same four values.
	 * All other IF-5 role state (relation, behaviour, needs, memory, intent)
	 * is left untouched; this is not the full social simulation.
	 */
	void ApplyRaidSourceToIf5(FIF5NpcSocialState& InOutState, const FNucleiRaidSource& Source);
}
