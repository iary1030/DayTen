#include "DTMainHudWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "../DayTen.h"
#include "../DayTenPawn.h"

namespace
{
	UTextBlock* MakeSlotText(UWidgetTree* Tree, UCanvasPanel* Canvas,
		const FName& Name, FVector2D AnchorMin, FVector2D AnchorMax,
		FVector2D Alignment, FVector2D Position)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Text);
		Slot->SetAnchors(FAnchors(AnchorMin.X, AnchorMin.Y, AnchorMax.X, AnchorMax.Y));
		Slot->SetAlignment(Alignment);
		Slot->SetPosition(Position);
		Slot->SetAutoSize(true);
		return Text;
	}

	const TCHAR* HordePhaseName(EHordePhase Phase)
	{
		switch (Phase)
		{
		case EHordePhase::Warning: return TEXT("WARN");
		case EHordePhase::Assault: return TEXT("ASSAULT");
		case EHordePhase::Ebb:     return TEXT("EBB");
		default:                   return TEXT("CALM");
		}
	}

	const TCHAR* HordeIntensityName(EHordeIntensity Intensity)
	{
		switch (Intensity)
		{
		case EHordeIntensity::Medium: return TEXT("MED");
		case EHordeIntensity::Strong: return TEXT("STRONG");
		default:                      return TEXT("WEAK");
		}
	}
}

void UDTMainHudWidget::BuildWidgetTree()
{
	if (!WidgetTree)
	{
		return;
	}
	WidgetTree->RootWidget = nullptr;

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("S1RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	TopWarningText = MakeSlotText(WidgetTree, RootCanvas, TEXT("S1TopWarning"),
		FVector2D(0.5f, 0.0f), FVector2D(0.5f, 0.0f), FVector2D(0.5f, 0.0f), FVector2D(0.0f, 14.0f));
	TopLeftText = MakeSlotText(WidgetTree, RootCanvas, TEXT("S1TopLeft"),
		FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(0.0f, 0.0f), FVector2D(18.0f, 18.0f));
	TopRightText = MakeSlotText(WidgetTree, RootCanvas, TEXT("S1TopRight"),
		FVector2D(1.0f, 0.0f), FVector2D(1.0f, 0.0f), FVector2D(1.0f, 0.0f), FVector2D(-18.0f, 18.0f));
	BottomLeftText = MakeSlotText(WidgetTree, RootCanvas, TEXT("S1BottomLeft"),
		FVector2D(0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(0.0f, 1.0f), FVector2D(18.0f, -18.0f));
	BottomRightText = MakeSlotText(WidgetTree, RootCanvas, TEXT("S1BottomRight"),
		FVector2D(1.0f, 1.0f), FVector2D(1.0f, 1.0f), FVector2D(1.0f, 1.0f), FVector2D(-18.0f, -18.0f));
	BottomObjectiveText = MakeSlotText(WidgetTree, RootCanvas, TEXT("S1BottomObjective"),
		FVector2D(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FVector2D(0.0f, -18.0f));
	BottomHintText = MakeSlotText(WidgetTree, RootCanvas, TEXT("S1BottomHint"),
		FVector2D(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FVector2D(0.5f, 1.0f), FVector2D(0.0f, -44.0f));

	PushLinesToTextBlocks();
}

void UDTMainHudWidget::PushLinesToTextBlocks()
{
	if (TopWarningText)  { TopWarningText->SetText(FText::FromString(WarningLine)); }
	if (TopLeftText)     { TopLeftText->SetText(FText::FromString(SurvivalLine)); }
	if (TopRightText)    { TopRightText->SetText(FText::FromString(DisasterLine)); }
	if (BottomLeftText)  { BottomLeftText->SetText(FText::FromString(CityLine)); }
	if (BottomRightText) { BottomRightText->SetText(FText::FromString(HordeLine)); }
	if (BottomObjectiveText) { BottomObjectiveText->SetText(FText::FromString(ObjectiveLine)); }
	if (BottomHintText)
	{
		BottomHintText->SetText(FText::FromString(
			InteractionLine + TEXT("  |  ") + SpaceLine + TEXT("  |  [C] ACHIEVEMENTS")));
	}
}

void UDTMainHudWidget::NativeConstruct()
{
	Super::NativeConstruct();

	BuildWidgetTree();

	if (UWorld* World = GetWorld())
	{
		Contracts = World->GetSubsystem<UFNDContractsSubsystem>();
		if (UFNDContractsSubsystem* Gate = Contracts.Get())
		{
			IF1Handle = Gate->OnIF1Changed.AddUObject(this, &UDTMainHudWidget::HandleIF1Changed);
			IF2Handle = Gate->OnIF2Changed.AddUObject(this, &UDTMainHudWidget::HandleIF2Changed);
			IF3Handle = Gate->OnIF3Changed.AddUObject(this, &UDTMainHudWidget::HandleIF3Changed);
			IF4Handle = Gate->OnIF4Changed.AddUObject(this, &UDTMainHudWidget::HandleIF4Changed);

			// Prime every line from the live IF snapshots published by CORE-*.
			HandleIF1Changed(Gate->GetIF1());
			HandleIF2Changed(Gate->GetIF2());
			HandleIF3Changed(Gate->GetIF3());
			HandleIF4Changed(Gate->GetIF4());
		}
	}

	RefreshSurvivalLine();
	RefreshHordeLine();
	RefreshWarningLine();
	RefreshObjectiveLine();
	RefreshSpaceLine();
	PushLinesToTextBlocks();

	UE_LOG(LogDayTen, Display,
		TEXT("S1 HUD constructed: %s | %s | %s | %s | %s | %s"),
		*WarningLine, *SurvivalLine, *DisasterLine, *CityLine, *SpaceLine, *InteractionLine);
}

void UDTMainHudWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Read-only presenter pull of the transient interaction hint; the widget
	// never owns or mutates gameplay state.
	APlayerController* PC = GetOwningPlayer();
	ADayTenPawn* Pawn = PC ? Cast<ADayTenPawn>(PC->GetPawn()) : nullptr;
	if (Pawn)
	{
		const FString& NewHint = Pawn->GetInteractionHint();
		if (!NewHint.Equals(InteractionLine, ESearchCase::CaseSensitive))
		{
			InteractionLine = NewHint;
			PushLinesToTextBlocks();
		}
	}
}

void UDTMainHudWidget::NativeDestruct()
{
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		if (IF1Handle.IsValid()) { Gate->OnIF1Changed.Remove(IF1Handle); }
		if (IF2Handle.IsValid()) { Gate->OnIF2Changed.Remove(IF2Handle); }
		if (IF3Handle.IsValid()) { Gate->OnIF3Changed.Remove(IF3Handle); }
		if (IF4Handle.IsValid()) { Gate->OnIF4Changed.Remove(IF4Handle); }
	}
	IF1Handle.Reset();
	IF2Handle.Reset();
	IF3Handle.Reset();
	IF4Handle.Reset();
	Contracts.Reset();

	Super::NativeDestruct();
}

void UDTMainHudWidget::SetReadOnlySurvivalView(const FDTReadOnlySurvivalView& InView)
{
	SurvivalView = InView;
	RefreshSurvivalLine();
	PushLinesToTextBlocks();
}

void UDTMainHudWidget::HandleIF1Changed(const FIF1HordeState& Snapshot)
{
	LastHorde = Snapshot;
	RefreshHordeLine();
	RefreshWarningLine();
	PushLinesToTextBlocks();
}

void UDTMainHudWidget::HandleIF2Changed(const FIF2DisasterState& Snapshot)
{
	LastDisaster = Snapshot;
	// Body temperature display is read from IF-2 env.temp (dimensionless index).
	SurvivalView.BodyTemperatureC = Snapshot.EnvTemp;

	// RemainingDays and ClockT are published by CORE-Disaster from FND-Clock.
	// The UI never hardcodes 10/2 or derives a day from real time.
	DisasterLine = FString::Printf(
		TEXT("DAY %d PHASE %.2f NIGHT %s | %s %s[%d] REM %.1f"),
		Snapshot.ClockT,
		Snapshot.DayPhase,
		*DTUiChannels::YesNoShape(Snapshot.bIsNight),
		*DTUiChannels::DisasterShape(Snapshot.Type),
		*DTUiChannels::DisasterName(Snapshot.Type),
		static_cast<int32>(Snapshot.Type),
		Snapshot.RemainingDays);

	RefreshSurvivalLine();
	RefreshHordeLine();
	RefreshWarningLine();
	PushLinesToTextBlocks();
}

void UDTMainHudWidget::HandleIF3Changed(const FIF3CityState& Snapshot)
{
	LastCity = Snapshot;
	RefreshCityLine();
	RefreshObjectiveLine();
	PushLinesToTextBlocks();
}

void UDTMainHudWidget::HandleIF4Changed(const FIF4SpaceState& Snapshot)
{
	LastSpace = Snapshot;
	RefreshSpaceLine();
	PushLinesToTextBlocks();
}

void UDTMainHudWidget::RefreshSpaceLine()
{
	// D46: warn before the forbidden-space load threshold; never kill the run.
	const bool bLoadWarning = LastSpace.ForbidCapacity > 0 &&
		LastSpace.ForbidUsed >= LastSpace.ForbidCapacity - DTUiChannels::ForbidLoadWarningMarginSlots;
	SpaceLine = FString::Printf(
		TEXT("FORBID %d/%d %s | SPRING %d | LEVEL %d%s"),
		LastSpace.ForbidUsed,
		LastSpace.ForbidCapacity,
		*DTUiChannels::YesNoShape(LastSpace.bTimeStopped),
		LastSpace.SpringEntityCount,
		LastSpace.SpaceLevel,
		bLoadWarning ? TEXT(" | LOAD WARNING") : TEXT(""));
}

void UDTMainHudWidget::RefreshSurvivalLine()
{
	// Six D45 values, each with a shape bar + a number + a text label.
	// No colour channel is used; this stays readable in grayscale.
	// D45 satiation/thirst are [0,1] internally; show percent on S1 with a
	// shape bar + number (grayscale safe, no colour-only encoding).
	const float FoodPct = FMath::Clamp(SurvivalView.Satiation, 0.0f, 1.0f) * 100.0f;
	const float WaterPct = FMath::Clamp(SurvivalView.Thirst, 0.0f, 1.0f) * 100.0f;
	SurvivalLine = FString::Printf(
		TEXT("HP %s %.0f/%.0f  TEMP %s %.1f  FOOD %s %.0f%%  WATER %s %.0f%%  STRUCT %s %.0f  MATL %s %.0f"),
		*DTUiChannels::Bar(SurvivalView.HP, SurvivalView.MaxHP), SurvivalView.HP, SurvivalView.MaxHP,
		*DTUiChannels::Bar(SurvivalView.BodyTemperatureC, DTUiChannels::TemperatureDisplayMax), SurvivalView.BodyTemperatureC,
		*DTUiChannels::Bar(FoodPct, DTUiChannels::SurvivalDisplayMax), FoodPct,
		*DTUiChannels::Bar(WaterPct, DTUiChannels::SurvivalDisplayMax), WaterPct,
		*DTUiChannels::Bar(SurvivalView.StructureIntegrity, DTUiChannels::SurvivalDisplayMax), SurvivalView.StructureIntegrity,
		*DTUiChannels::Bar(SurvivalView.BuildingMaterials, DTUiChannels::SurvivalDisplayMax), SurvivalView.BuildingMaterials);
}

void UDTMainHudWidget::RefreshCityLine()
{
	CityLine = FString::Printf(
		TEXT("CITY REBUILD %.0f%%  SITES %d  STRUCT(IF-3) %.0f  CAP %d"),
		LastCity.RebuildRate * 100.0f,
		LastCity.RecoveredSites,
		LastCity.StructureIntegrity,
		LastCity.LevelCapRegion);
}

void UDTMainHudWidget::RefreshHordeLine()
{
	const int32 DaysToHorde = FMath::Max(0, LastHorde.NextDay - LastDisaster.ClockT);
	HordeLine = FString::Printf(
		TEXT("HORDE IN %dD  PHASE %s  #%d  AZ %.0f  INT %s"),
		DaysToHorde,
		HordePhaseName(LastHorde.Phase),
		LastHorde.DayIndex,
		LastHorde.AzimuthDeg,
		HordeIntensityName(LastHorde.Intensity));
}

void UDTMainHudWidget::RefreshWarningLine()
{
	if (LastHorde.Phase == EHordePhase::Warning || LastHorde.Phase == EHordePhase::Assault ||
		LastHorde.Phase == EHordePhase::Ebb)
	{
		WarningLine = FString::Printf(
			TEXT(">>> HORDE %s #%d  AZ %.0f  INT %s"),
			HordePhaseName(LastHorde.Phase),
			LastHorde.DayIndex,
			LastHorde.AzimuthDeg,
			HordeIntensityName(LastHorde.Intensity));
	}
	else if (LastDisaster.Type != EDisasterType::Stockpile && LastDisaster.Type != EDisasterType::Respite)
	{
		WarningLine = FString::Printf(
			TEXT(">>> %s %s  REM %.1fD"),
			*DTUiChannels::DisasterShape(LastDisaster.Type),
			*DTUiChannels::DisasterName(LastDisaster.Type),
			LastDisaster.RemainingDays);
	}
	else
	{
		WarningLine = TEXT("S1 READY  [WASD MOVE] [MOUSE LOOK] [C] ACHIEVEMENTS");
	}
}

void UDTMainHudWidget::RefreshObjectiveLine()
{
	ObjectiveLine = FString::Printf(
		TEXT("OBJECTIVE: RECOVER SITES  REBUILD %.0f%%  SITES %d"),
		LastCity.RebuildRate * 100.0f,
		LastCity.RecoveredSites);
}
