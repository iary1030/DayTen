#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "FND/Contracts/FNDContractsTypes.h"
#include "DayTenPawn.generated.h"

class UCameraComponent;
class UCapsuleComponent;
class ADayTenLootItem;
class ADayTenSupplyItem;
class ADayTenEnemy;
class UDTSpaceSubsystem;
class UDTSurvivalSubsystem;

/**
 * Interactive pawn for the playable slice: WASD/arrow movement, mouse look and
 * day-zero dual-space interaction (E touch-store / Q withdraw / F mind extract).
 * Pawn owns only transient hint text; all IF-4 state stays in CORE-Space.
 */
UCLASS()
class DAYTEN_API ADayTenPawn : public APawn
{
	GENERATED_BODY()

public:
	ADayTenPawn();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Read-only single-line interaction hint for the S1 HUD presenter. */
	const FString& GetInteractionHint() const { return InteractionHint; }

private:
	void PollInteraction(APlayerController* PC);
	void PollCombatAndCity(APlayerController* PC);
	void ToggleTimeDilation();
	ADayTenLootItem* FindNearestTouchable() const;
	ADayTenSupplyItem* FindNearestTouchableSupply() const;
	ADayTenLootItem* FindStoredForbiddenItem() const;
	ADayTenLootItem* FindSpringStoredItem() const;
	ADayTenEnemy* FindNearestAliveEnemy() const;
	AActor* FindNearestSite(FName& OutSiteName) const;
	UDTSpaceSubsystem* GetSpaceSubsystem() const;

	UPROPERTY(VisibleAnywhere, Category = "DayTen|Camera")
	TObjectPtr<UCapsuleComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "DayTen|Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, Category = "DayTen|Movement")
	float MoveSpeedCmPerSec = 420.0f;

	UPROPERTY(EditAnywhere, Category = "DayTen|Combat")
	float AttackRadius = 260.0f;

	UPROPERTY(EditAnywhere, Category = "DayTen|Combat")
	float AttackDamage = 35.0f;

	UPROPERTY(EditAnywhere, Category = "DayTen|City")
	float SiteInteractRadius = 500.0f;

	/** Player body id in CORE-Space claim registry; never admitted to forbidden space. */
	FEntityId PlayerEntityId = FEntityId(1);

	FString InteractionHint = TEXT("WASD MOVE | E STORE/TOUCH | Q WITHDRAW | F MIND | LMB/SPACE ATTACK | R REBUILD | T TIME 1x");
	bool bWasEPressed = false;
	bool bWasQPressed = false;
	bool bWasFPressed = false;
	bool bWasRPressed = false;
	bool bWasTPressed = false;
	bool bWasAttackPressed = false;
	bool bFastTime = false;
};
