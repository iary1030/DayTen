#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DayTenGameMode.generated.h"

class UDTMainHudWidget;
class UDTSurvivalSubsystem;
struct FDTSurvivalState;

/**
 * Bootstrap GameMode for the playable slice: interactive pawn, day-zero loot
 * and enemy placement, plus S1 HUD mounted on the viewport. Acts as the
 * read-only presenter feeding CORE-Survival state to the HUD. Gameplay state
 * stays in FND/CORE subsystems; no IF is written here.
 */
UCLASS()
class DAYTEN_API ADayTenGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADayTenGameMode();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void HandleSurvivalStateChanged(const FDTSurvivalState& State);
	void PushSurvivalView(const FDTSurvivalState& State);

	UPROPERTY(Transient)
	TObjectPtr<UDTMainHudWidget> ActiveHud;

	TWeakObjectPtr<UDTSurvivalSubsystem> Survival;
	FDelegateHandle SurvivalHandle;
};
