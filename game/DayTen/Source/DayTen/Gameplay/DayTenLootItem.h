#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayTenLootTypes.h"
#include "../FND/Contracts/FNDContractsTypes.h"
#include "DayTenLootItem.generated.h"

class UStaticMeshComponent;

/**
 * Minimal day-zero stockpile item. Uses engine BasicShapes only (no custom
 * material/HEX) and carries an FEntityId for the CORE-Space claim registry.
 * No gameplay state is written directly to IF-4; CORE-Space remains the sole
 * producer. Tagged "DayTenLootItem" for idempotent spawning.
 */
UCLASS()
class DAYTEN_API ADayTenLootItem : public AActor
{
	GENERATED_BODY()

public:
	ADayTenLootItem();

	// Plain C++ contract types (FEntityId/ELootKind are intentionally not
	// USTRUCT/UENUM), so these are not UPROPERTY — see DayTenPawn.h.
	FEntityId EntityId;
	ELootKind LootKind = ELootKind::PreciousMetal;

	/** Readable ASCII label used only by the HUD prompt; no localisation asset. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayTen|Loot")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DayTen|Loot")
	float TouchRadius = 180.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayTen|Loot")
	bool bStored = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayTen|Loot")
	bool bForbiddenStored = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayTen|Loot")
	bool bSpringStored = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DayTen|Loot")
	bool bMindExtracted = false;

	bool IsForbiddenSpaceKind() const { return DayTenLootLogic::IsForbiddenKind(LootKind); }
	bool IsSpringSpaceKind() const { return DayTenLootLogic::IsSpringKind(LootKind); }
	const TCHAR* GetKindName() const { return DayTenLootLogic::KindName(LootKind); }
	const TCHAR* GetPromptVerb() const { return DayTenLootLogic::PromptVerbForKind(LootKind); }

	void SetStoredInForbidden();
	void SetStoredInSpring();
	void RestoreToWorld();
	void MarkMindExtracted();

private:
	UPROPERTY(VisibleAnywhere, Category = "DayTen|Loot")
	TObjectPtr<UStaticMeshComponent> ItemMesh;
};
