#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DayTenGameMode.generated.h"

class UDTMainHudWidget;

/**
 * Minimal bootstrap GameMode for the playable slice: interactive pawn plus
 * S1 HUD mounted on the viewport. Gameplay state stays in FND/CORE subsystems.
 */
UCLASS()
class DAYTEN_API ADayTenGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADayTenGameMode();

	virtual void BeginPlay() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDTMainHudWidget> ActiveHud;
};
