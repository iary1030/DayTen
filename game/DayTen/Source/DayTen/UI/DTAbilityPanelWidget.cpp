#include "DTAbilityPanelWidget.h"
#include "Engine/World.h"
#include "../Core/AbilityNuclei/DTNucleiLedger.h"

void UDTAbilityPanelWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld())
	{
		Config = World->GetSubsystem<UFNDDataConfigSubsystem>();
		Contracts = World->GetSubsystem<UFNDContractsSubsystem>();
		if (UFNDContractsSubsystem* Gate = Contracts.Get())
		{
			IF6Handle = Gate->OnIF6Changed.AddUObject(this, &UDTAbilityPanelWidget::HandleIF6Changed);
			RefreshFromView(Gate->GetIF6());
		}
	}
}

void UDTAbilityPanelWidget::NativeDestruct()
{
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		if (IF6Handle.IsValid())
		{
			Gate->OnIF6Changed.Remove(IF6Handle);
		}
	}
	IF6Handle.Reset();
	Contracts.Reset();
	Config.Reset();

	Super::NativeDestruct();
}

void UDTAbilityPanelWidget::HandleIF6Changed(const FIF6View& View)
{
	RefreshFromView(View);
}

void UDTAbilityPanelWidget::RefreshFromView(const FIF6View& View)
{
	// Every row is text + number + static shape. No colour channel is used.
	FString AbilityText;
	for (const FAbilityProgress& Progress : View.PlayerAbilities)
	{
		const float Layers = static_cast<float>(FMath::Clamp(Progress.Level, 1, 5));
		AbilityText += FString::Printf(TEXT(" <%s> L%d %s "),
			*Progress.AbilityId.ToString(), Progress.Level,
			*DTUiChannels::Bar(Layers, 5.0f, 5));
	}
	// Avoid C4458: UWidget already declares a Slot member; do not shadow it.
	for (int32 EmptySlot = View.PlayerAbilities.Num(); EmptySlot < View.AbilitySlotsMax; ++EmptySlot)
	{
		AbilityText += TEXT(" <empty> ");
	}
	int32 SpaceLevel = 0;
	if (UFNDContractsSubsystem* Gate = Contracts.Get())
	{
		SpaceLevel = Gate->GetSpaceLevelForIF6();
	}
	AbilitiesLine = FString::Printf(TEXT("%s SPACE L%d (from IF-4)"), *AbilityText, SpaceLevel);

	// D47: body and primer are separate rows with independent int64 counts.
	const int32 CurrentLevel = View.PlayerAbilities.Num() > 0 ? View.PlayerAbilities[0].Level : 1;
	FDayTenTuning FallbackTuning;
	const FNucleiUpgradeCost Cost = Config.IsValid()
		? Config->GetNucleiUpgradeCost(CurrentLevel)
		: FDayTenMath::NucleiUpgradeCost(CurrentLevel, FallbackTuning);

	const int64 OwnBody = FNucleiLedgerState::StockAt(View.NucleiByLevel, Cost.BodyLevel);
	const int64 OwnPrimer = FNucleiLedgerState::StockAt(View.NucleiByLevel, Cost.PrimerLevel);

	BodyCostLine = FString::Printf(TEXT("<> BODY need %lld x L%d  own %lld/%lld  %s"),
		static_cast<long long>(Cost.BodyCount), Cost.BodyLevel,
		static_cast<long long>(OwnBody), static_cast<long long>(Cost.BodyCount),
		*DTUiChannels::YesNoShape(OwnBody >= Cost.BodyCount));

	PrimerCostLine = FString::Printf(TEXT("<> PRIMER need %lld x L%d  own %lld/%lld  %s"),
		static_cast<long long>(Cost.PrimerCount), Cost.PrimerLevel,
		static_cast<long long>(OwnPrimer), static_cast<long long>(Cost.PrimerCount),
		*DTUiChannels::YesNoShape(OwnPrimer >= Cost.PrimerCount));

	// Threshold chain: name the source level, never promise unlimited growth.
	SourceLine = FString::Printf(
		TEXT("SOURCE: 1 x L%d from a level-%d enemy (zombie / mutant / awakened NPC). Body and primer cannot offset each other."),
		Cost.PrimerLevel, Cost.PrimerLevel);

	FString StockText;
	for (const FNucleusStack& Column : View.NucleiByLevel)
	{
		StockText += FString::Printf(TEXT(" L%d <>x%lld"), Column.L, static_cast<long long>(Column.Count));
	}
	StockLine = FString::Printf(TEXT("BY LEVEL:%s"), *StockText);

	FString RaidText;
	for (const FRaidRecord& Raid : View.RaidLog)
	{
		RaidText += FString::Printf(TEXT(" NPC-%llu took L%d x%lld (tick %llu); reclaimable from corpse. "),
			static_cast<unsigned long long>(Raid.NpcId.Value), Raid.L,
			static_cast<long long>(Raid.Count), static_cast<unsigned long long>(Raid.Timestamp));
	}
	RaidLine = RaidText.IsEmpty() ? TEXT("No raids recorded.") : RaidText;
}
