#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayTenSupplyTypes.h"
#include "../FND/Contracts/FNDContractsTypes.h"
#include "DayTenSupplyItem.generated.h"

class UStaticMeshComponent;

/**
 * Minimal D45 survival supply pickup. Uses only engine BasicShapes (no custom
 * material or HEX) and restores CORE-Survival satiation/thirst on E within
 * TouchRadius. Tagged "DayTenSupplyItem" for idempotent spawning.
 */
UCLASS()
class DAYTEN_API ADayTenSupplyItem : public AActor
{
	GENERATED_BODY()

public:
	ADayTenSupplyItem();

	// FEntityId and ESupplyKind are plain C++ types (not USTRUCT/UENUM), so
	// these are intentionally not UPROPERTY — see DayTenLootItem.h.
	FEntityId EntityId;
	ESupplyKind SupplyKind = ESupplyKind::Food;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayTen|Supply")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayTen|Supply")
	float TouchRadius = DayTenSupplyLogic::Constants::DefaultTouchRadiusCm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayTen|Supply")
	bool bConsumed = false;

	const TCHAR* GetPromptLine() const { return DayTenSupplyLogic::PromptForKind(SupplyKind); }
	const TCHAR* GetKindName() const { return DayTenSupplyLogic::KindName(SupplyKind); }
	double RestoreAmount() const { return DayTenSupplyLogic::RestoreAmountFor(SupplyKind); }

	void MarkConsumed();

private:
	UPROPERTY(VisibleAnywhere, Category = "DayTen|Supply")
	TObjectPtr<UStaticMeshComponent> SupplyMesh;
};
