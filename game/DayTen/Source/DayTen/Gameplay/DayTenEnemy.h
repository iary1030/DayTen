#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "../FND/Contracts/FNDContractsTypes.h"
#include "DayTenEnemy.generated.h"

class UStaticMeshComponent;

/**
 * Minimal playable-slice enemy placeholder. Engine BasicShapes/Sphere only
 * (no custom material/HEX). EntityId links to CORE-Growth's enemy registry;
 * Level drives the frozen L(N) nucleus drop rule (level 0 drops nothing).
 */
UCLASS()
class DAYTEN_API ADayTenEnemy : public AActor
{
	GENERATED_BODY()

public:
	ADayTenEnemy();

	// Plain C++ contract types: FEntityId is intentionally not a USTRUCT.
	FEntityId EntityId;
	int32 Level = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayTen|Enemy")
	float HP = 30.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayTen|Enemy")
	float MaxHP = 30.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayTen|Enemy")
	bool bAlive = true;

	/** Returns true when this hit kills the enemy. */
	bool ApplyHit(float Damage);

private:
	UPROPERTY(VisibleAnywhere, Category = "DayTen|Enemy")
	TObjectPtr<UStaticMeshComponent> EnemyMesh;
};
