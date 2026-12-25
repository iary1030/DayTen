#include "DTMainHudWidget.h"
#include "Engine/World.h"
#include "../DayTen.h"

void UDTMainHudWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld())
	{
		Contracts = World->GetSubsystem<UFNDContractsSubsystem>();
		if (UFNDContractsSubsystem* Gate = Contracts.Get())
		{
			IF2Handle = Gate->OnIF2Changed.AddUObject(this, &UDTMainHudWidget::HandleIF2Changed);
			IF3Handle = Gate->OnIF3Changed.AddUObject(this, &UDTMainHudWidget::HandleIF3Changed);

			// Prime from the current snapshots so the HUD is never blank before
			// the first post-construct broadcast.
			HandleIF2Changed(Gate->GetIF2());
			HandleIF3Changed(Gate->GetIF3());
		}
	}

	RefreshSurvivalLine();
}

void UDTMainHudWidget::NativeDestruct()
{
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		if (IF2Handle.IsValid())
		{
			Gate->OnIF2Changed.Remove(IF2Handle);
		}
		if (IF3Handle.IsValid())
		{
			Gate->OnIF3Changed.Remove(IF3Handle);
		}
	}
	IF2Handle.Reset();
	IF3Handle.Reset();
	Contracts.Reset();

	Super::NativeDestruct();
}

void UDTMainHudWidget::SetReadOnlySurvivalView(const FDTReadOnlySurvivalView& InView)
{
	SurvivalView = InView;
	RefreshSurvivalLine();
}

void UDTMainHudWidget::HandleIF2Changed(const FIF2DisasterState& Snapshot)
{
	LastDisaster = Snapshot;

	// RemainingDays is published by CORE-Disaster from FND-Clock. The UI must
	// never hardcode 10/2 or derive a day from real time.
	DisasterLine = FString::Printf(
		TEXT("%s %s[%d]  remaining=%.1f  day=%d  phase=%.2f  NIGHT %s"),
		*DTUiChannels::DisasterShape(Snapshot.Type),
		*DTUiChannels::DisasterName(Snapshot.Type),
		static_cast<int32>(Snapshot.Type),
		Snapshot.RemainingDays,
		Snapshot.ClockT,
		Snapshot.DayPhase,
		*DTUiChannels::YesNoShape(Snapshot.bIsNight));
}

void UDTMainHudWidget::HandleIF3Changed(const FIF3CityState& Snapshot)
{
	LastCity = Snapshot;
	RefreshCityLine();
}

void UDTMainHudWidget::RefreshSurvivalLine()
{
	// Six D45 values, each with a shape bar + a number + a text label.
	// No colour channel is used; this stays readable in grayscale.
	SurvivalLine = FString::Printf(
		TEXT("HP %s %.0f/%.0f  TEMP %s %.1fC  FOOD %s %.0f  WATER %s %.0f  STRUCT %s %.0f  MATL %s %.0f"),
		*DTUiChannels::Bar(SurvivalView.HP, SurvivalView.MaxHP), SurvivalView.HP, SurvivalView.MaxHP,
		*DTUiChannels::Bar(SurvivalView.BodyTemperatureC, DTUiChannels::TemperatureDisplayMax), SurvivalView.BodyTemperatureC,
		*DTUiChannels::Bar(SurvivalView.Satiation, DTUiChannels::SurvivalDisplayMax), SurvivalView.Satiation,
		*DTUiChannels::Bar(SurvivalView.Thirst, DTUiChannels::SurvivalDisplayMax), SurvivalView.Thirst,
		*DTUiChannels::Bar(SurvivalView.StructureIntegrity, DTUiChannels::SurvivalDisplayMax), SurvivalView.StructureIntegrity,
		*DTUiChannels::Bar(SurvivalView.BuildingMaterials, DTUiChannels::SurvivalDisplayMax), SurvivalView.BuildingMaterials);
}

void UDTMainHudWidget::RefreshCityLine()
{
	CityLine = FString::Printf(
		TEXT("REBUILD %.0f%%  SITES %d  STRUCT(IF-3) %.0f"),
		LastCity.RebuildRate * 100.0f,
		LastCity.RecoveredSites,
		LastCity.StructureIntegrity);
}
