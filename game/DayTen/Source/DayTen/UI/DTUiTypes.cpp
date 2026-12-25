#include "DTUiTypes.h"

FString DTUiChannels::Bar(float Value, float Max, int32 Width)
{
	const int32 SafeWidth = FMath::Max(1, Width);
	const float SafeMax = Max > 0.0f ? Max : 1.0f;
	const float Ratio = FMath::Clamp(Value / SafeMax, 0.0f, 1.0f);
	const int32 Filled = FMath::RoundToInt(Ratio * SafeWidth);

	FString Result;
	Result.Reserve(SafeWidth + 2);
	Result += TEXT("[");
	for (int32 Index = 0; Index < SafeWidth; ++Index)
	{
		Result += Index < Filled ? TEXT("#") : TEXT("-");
	}
	Result += TEXT("]");
	return Result;
}

FString DTUiChannels::DisasterName(EDisasterType Type)
{
	switch (Type)
	{
	case EDisasterType::Stockpile:       return TEXT("STOCKPILE");
	case EDisasterType::Heat:            return TEXT("HEAT");
	case EDisasterType::Respite:         return TEXT("RESPITE");
	case EDisasterType::Flood:           return TEXT("FLOOD");
	case EDisasterType::Ice:             return TEXT("ICE");
	case EDisasterType::ZombieApocalypse:return TEXT("ZOMBIE");
	default:                             return TEXT("UNKNOWN");
	}
}

FString DTUiChannels::DisasterShape(EDisasterType Type)
{
	switch (Type)
	{
	case EDisasterType::Stockpile:       return TEXT("[=]");
	case EDisasterType::Heat:            return TEXT("{^}");
	case EDisasterType::Respite:         return TEXT("<->");
	case EDisasterType::Flood:           return TEXT("{~}");
	case EDisasterType::Ice:             return TEXT("{*}");
	case EDisasterType::ZombieApocalypse:return TEXT("{X}");
	default:                             return TEXT("[?]");
	}
}

FString DTUiChannels::YesNoShape(bool bValue)
{
	return bValue ? TEXT("<OK>") : TEXT("<X>");
}
