#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "DayTenGameMode.generated.h"

class UDTMainHudWidget;
class UDTEndingWidget;
class UDTAchievementsWidget;
class UDTSurvivalSubsystem;
class UDTEndgameSubsystem;
struct FDTSurvivalState;

/**
 * Bootstrap GameMode for the playable slice: interactive pawn, day-zero loot,
 * supplies and enemy placement, S1 HUD and S8 ending presentation. Acts as the
 * read-only presenter feeding CORE-Survival state to the HUD and routing end
 * events through META-Persistence. Gameplay state stays in FND/CORE subsystems;
 * no IF is written here.
 */
UCLASS()
class DAYTEN_API ADayTenGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ADayTenGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Diagnostic exec for verifying S8 ending presentation + meta write barrier. */
	UFUNCTION(Exec)
	void DayTenDebugLethal();

private:
	void HandleSurvivalStateChanged(const FDTSurvivalState& State);
	void PushSurvivalView(const FDTSurvivalState& State);
	void HandleRunFailed();
	void HandleVictory();
	void PollEndingRestart();
	void PollAchievementsPanel();
	void CloseAchievementsPanel();

	UPROPERTY(Transient)
	TObjectPtr<UDTMainHudWidget> ActiveHud;

	UPROPERTY(Transient)
	TObjectPtr<UDTEndingWidget> ActiveEnding;

	UPROPERTY(Transient)
	TObjectPtr<UDTAchievementsWidget> ActiveAchievements;

	TWeakObjectPtr<UDTSurvivalSubsystem> Survival;
	TWeakObjectPtr<UDTEndgameSubsystem> Endgame;
	FDelegateHandle SurvivalHandle;
	FDelegateHandle RunFailedHandle;
	FDelegateHandle VictoryHandle;
	bool bWasEnterPressed = false;
	bool bWasCPressed = false;
	bool bWasEscPressed = false;
};
