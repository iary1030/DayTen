#include "DTNPCSocialSubsystem.h"
#include "Subsystems/SubsystemCollection.h"
#include "Engine/World.h"
#include "../../DayTen.h"

void UDTNPCSocialSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// The nucleus subsystem owns the delegate and must be initialised first.
	Collection.InitializeDependency<UDTAbilityNucleiSubsystem>();
	Collection.InitializeDependency<UFNDContractsSubsystem>();

	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr)
	{
		return;
	}

	Contracts = WorldPtr->GetSubsystem<UFNDContractsSubsystem>();
	Nuclei = WorldPtr->GetSubsystem<UDTAbilityNucleiSubsystem>();

	if (UDTAbilityNucleiSubsystem* NucleiPtr = Nuclei.Get())
	{
		RaidHandle = NucleiPtr->OnNucleiRaided.AddUObject(
			this, &UDTNPCSocialSubsystem::HandleNucleiRaided);
	}
}

void UDTNPCSocialSubsystem::Deinitialize()
{
	if (RaidHandle.IsValid())
	{
		if (UDTAbilityNucleiSubsystem* NucleiPtr = Nuclei.Get())
		{
			NucleiPtr->OnNucleiRaided.Remove(RaidHandle);
		}
		RaidHandle.Reset();
	}

	Nuclei.Reset();
	Contracts.Reset();
	Super::Deinitialize();
}

void UDTNPCSocialSubsystem::HandleNucleiRaided(const FRaidRecord& Record, const FNucleiRaidSource& Source)
{
	// Verbose only: an intentional negative test must never emit Error.
	UE_LOG(LogDayTen, Verbose,
		TEXT("CORE-Social: mapping raid npc=%llu L=%d count=%lld into IF-5 attack.alert"),
		static_cast<unsigned long long>(Record.NpcId.Value), Record.L,
		static_cast<long long>(Record.Count));

	// Pure mapping writes only the four AttackAlert fields.
	DTNpcSocialRaidLogic::ApplyRaidSourceToIf5(If5State, Source);

	UFNDContractsSubsystem* GatePtr = Contracts.Get();
	if (!GatePtr)
	{
		UE_LOG(LogDayTen, Warning, TEXT("CORE-Social: IF-5 publish skipped; contracts gate unavailable"));
		return;
	}
	GatePtr->PublishIF5(If5State, IFExpectedProducer(EIFKind::IF5_NpcSocial));
}
