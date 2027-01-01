#pragma once

#include "CoreMinimal.h"
#include "DayTenLootTypes.h"

/** D45 survival supply kinds; separate from the frozen five ELootKind values. */
enum class ESupplyKind : uint8
{
	Food,
	Water
};

/**
 * Pure rules for survival supply pickups. Architecture section 3.2 specifies
 * r_eat / r_drink in [0.25, 0.50] per consumption; these are local presentation
 * and pickup amounts, not FNDDataConfigTypes.h gameplay knobs.
 */
namespace DayTenSupplyLogic
{
	namespace Constants
	{
		constexpr double FoodRestoreAmount = 0.35;
		constexpr double WaterRestoreAmount = 0.40;
		constexpr float DefaultTouchRadiusCm = 180.0f;
	}

	inline double RestoreAmountFor(ESupplyKind Kind)
	{
		return Kind == ESupplyKind::Water
			? Constants::WaterRestoreAmount : Constants::FoodRestoreAmount;
	}

	inline const TCHAR* PromptForKind(ESupplyKind Kind)
	{
		return Kind == ESupplyKind::Water ? TEXT("[E] CONSUME WATER") : TEXT("[E] CONSUME FOOD");
	}

	inline const TCHAR* KindName(ESupplyKind Kind)
	{
		return Kind == ESupplyKind::Water ? TEXT("WATER") : TEXT("FOOD");
	}

	inline bool IsWithinTouchRadius(const FVector& PlayerLocation,
		const FVector& ItemLocation, float Radius)
	{
		return DayTenLootLogic::IsWithinTouchRadius(PlayerLocation, ItemLocation, Radius);
	}
}
