#pragma once

#include "CoreMinimal.h"
#include "../FND/Contracts/FNDContractsTypes.h"

/**
 * Read-only presentation DTO for the six D45 survival values shown on S1.
 * This is NOT a new IF. It is local view data supplied by CORE-Survival / CORE-City
 * through a presenter; widgets never write it and never derive their own state.
 */
struct FDTReadOnlySurvivalView
{
	float HP = 0.0f;
	float MaxHP = 100.0f;
	float BodyTemperatureC = 0.0f;
	float Satiation = 0.0f;
	float Thirst = 0.0f;
	float StructureIntegrity = 0.0f;
	float BuildingMaterials = 0.0f;
};

/**
 * Static, grayscale-safe channels: text + number + ASCII shape. No HEX and no
 * functional hue is introduced here; art supplies the final glyph set later.
 */
namespace DTUiChannels
{
	// Display-scale ceilings only; not gameplay tunables.
	constexpr float SurvivalDisplayMax = 100.0f;
	constexpr float TemperatureDisplayMax = 40.0f;
	/** D46 presentation only: show LOAD WARNING when this many FORBID slots remain. */
	constexpr int32 ForbidLoadWarningMarginSlots = 1;

	/** Shape channel: filled/empty bar plus the numeric value in the caller text. */
	FString Bar(float Value, float Max, int32 Width = 10);

	/** Text channel: a stable ASCII label per disaster type. */
	FString DisasterName(EDisasterType Type);

	/** Shape channel: a distinct ASCII token per disaster type. */
	FString DisasterShape(EDisasterType Type);

	/** Shape channel: a check/cross token, never colour alone. */
	FString YesNoShape(bool bValue);
}
