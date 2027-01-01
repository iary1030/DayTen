#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "DayTenPawn.generated.h"

class UCameraComponent;
class UCapsuleComponent;

/**
 * Minimal interactive pawn for the playable slice: free WASD/arrow movement on
 * the ground plane plus mouse look. No gameplay state, no IF writes, no HUD.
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

private:
	UPROPERTY(VisibleAnywhere, Category = "DayTen|Camera")
	TObjectPtr<UCapsuleComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "DayTen|Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, Category = "DayTen|Movement")
	float MoveSpeedCmPerSec = 420.0f;
};
