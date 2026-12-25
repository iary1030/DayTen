#include "DTNpcSocialRaidLogic.h"

FAttackAlert DTNpcSocialRaidLogic::MapRaidSourceToAlert(const FNucleiRaidSource& Source)
{
	FAttackAlert Alert;
	Alert.AttackerId = Source.NpcId;
	Alert.SceneType = Source.SceneType;
	Alert.AzimuthDeg = Source.AzimuthDeg;
	Alert.Timestamp = Source.Timestamp;
	return Alert;
}

void DTNpcSocialRaidLogic::ApplyRaidSourceToIf5(FIF5NpcSocialState& InOutState, const FNucleiRaidSource& Source)
{
	// Only the alert field is written. No relation / behaviour / need / memory
	// field is touched, and no IF-7 is created for the raid source.
	InOutState.AttackAlert = MapRaidSourceToAlert(Source);
}
