#include "DTSpacePanelWidget.h"
#include "Engine/World.h"
#include "../DayTen.h"

void UDTSpacePanelWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld())
	{
		Contracts = World->GetSubsystem<UFNDContractsSubsystem>();
		if (UFNDContractsSubsystem* Gate = Contracts.Get())
		{
			IF4Handle = Gate->OnIF4Changed.AddUObject(this, &UDTSpacePanelWidget::HandleIF4Changed);
			HandleIF4Changed(Gate->GetIF4());
		}
	}
}

void UDTSpacePanelWidget::NativeDestruct()
{
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		if (IF4Handle.IsValid())
		{
			Gate->OnIF4Changed.Remove(IF4Handle);
		}
	}
	IF4Handle.Reset();
	Contracts.Reset();

	Super::NativeDestruct();
}

void UDTSpacePanelWidget::HandleIF4Changed(const FIF4SpaceState& Snapshot)
{
	LastSpace = Snapshot;

	// Static shape + text + number. bTimeStopped is read from IF-4; the widget
	// never computes a time scale and never requests an animation or VFX.
	ForbiddenLine = FString::Printf(
		TEXT("%s FORBID used=%d/%d %s TIER=%d"),
		Snapshot.bTimeStopped ? TEXT("<STOP>") : TEXT("<LIVE>"),
		Snapshot.ForbidUsed,
		Snapshot.ForbidCapacity,
		*DTUiChannels::Bar(static_cast<float>(Snapshot.ForbidUsed), static_cast<float>(Snapshot.ForbidCapacity)),
		Snapshot.ForbidUnlockTier);

	FString GrowthText;
	for (float Progress : Snapshot.SpringGrowthProgress)
	{
		GrowthText += FString::Printf(TEXT("%s(%.0f%%) "),
			*DTUiChannels::Bar(Progress, 1.0f, 4), Progress * 100.0f);
	}

	SpringLine = FString::Printf(TEXT("SPRING slots=%d entities=%d growth=[%s]"),
		Snapshot.SpringSlots, Snapshot.SpringEntityCount, *GrowthText);

	// space.level is published by CORE-Space in IF-4 and reused by IF-6.
	// The panel displays it; it does not own a second copy.
	int32 If6SpaceLevel = 0;
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		If6SpaceLevel = Gate->GetSpaceLevelForIF6();
	}
	SpaceLevelLine = FString::Printf(TEXT("SPACE level=%d IF6-reuse=%d"),
		Snapshot.SpaceLevel, If6SpaceLevel);
}
