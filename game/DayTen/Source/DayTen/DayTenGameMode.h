#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DayTenGameMode.generated.h"

/**
 * Minimal bootstrap GameMode for the DayTen content/cook smoke loop.
 * No HUD, no UI, no subsystem overrides: FND subsystems own all gameplay state.
 */
UCLASS()
class DAYTEN_API ADayTenGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADayTenGameMode();
};
