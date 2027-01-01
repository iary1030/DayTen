#pragma once

#include "CoreMinimal.h"

/** Day-zero stockpile kinds (01 GDD dual-space routing, no new IF). */
enum class ELootKind : uint8
{
	PreciousMetal,
	Antique,
	Jade,
	NonMutantPlant,
	NonMutantAnimal
};

enum class ELootSpaceTarget : uint8
{
	None,
	Forbidden,
	Spring
};

/**
 * Pure gameplay rules for day-zero touch interaction. Kept free of UObject and
 * World so the touch-radius gate and space routing can be unit-tested directly.
 */
namespace DayTenLootLogic
{
	inline bool IsWithinTouchRadius(const FVector& PlayerLocation, const FVector& ItemLocation, float Radius)
	{
		if (Radius <= 0.0f)
		{
			return false;
		}
		const double DistSq = static_cast<double>(FVector::DistSquared(PlayerLocation, ItemLocation));
		return DistSq <= static_cast<double>(Radius) * static_cast<double>(Radius);
	}

	inline ELootSpaceTarget SpaceTargetForKind(ELootKind Kind)
	{
		switch (Kind)
		{
		case ELootKind::PreciousMetal:
		case ELootKind::Antique:
		case ELootKind::Jade:
			return ELootSpaceTarget::Forbidden;
		case ELootKind::NonMutantPlant:
		case ELootKind::NonMutantAnimal:
			return ELootSpaceTarget::Spring;
		default:
			return ELootSpaceTarget::None;
		}
	}

	inline bool IsForbiddenKind(ELootKind Kind)
	{
		return SpaceTargetForKind(Kind) == ELootSpaceTarget::Forbidden;
	}

	inline bool IsSpringKind(ELootKind Kind)
	{
		return SpaceTargetForKind(Kind) == ELootSpaceTarget::Spring;
	}

	inline const TCHAR* PromptVerbForKind(ELootKind Kind)
	{
		return IsForbiddenKind(Kind) ? TEXT("[E] STORE") : TEXT("[E] TOUCH-COLLECT");
	}

	inline const TCHAR* KindName(ELootKind Kind)
	{
		switch (Kind)
		{
		case ELootKind::PreciousMetal: return TEXT("METAL");
		case ELootKind::Antique:       return TEXT("ANTIQUE");
		case ELootKind::Jade:          return TEXT("JADE");
		case ELootKind::NonMutantPlant:   return TEXT("PLANT");
		case ELootKind::NonMutantAnimal:  return TEXT("ANIMAL");
		default:                          return TEXT("UNKNOWN");
		}
	}
}
