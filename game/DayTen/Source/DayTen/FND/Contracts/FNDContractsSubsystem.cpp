#include "FNDContractsSubsystem.h"
#include "../../DayTen.h"

void UFNDContractsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// IF-6 reads space level from the live IF-4 snapshot; no copy is stored.
	IF6.SpaceSourceForReuse = &IF4;
}

void UFNDContractsSubsystem::Deinitialize()
{
	IF6.SpaceSourceForReuse = nullptr;
	Super::Deinitialize();
}

bool UFNDContractsSubsystem::IsProducerValid(EIFKind Kind, FName ProducerId)
{
	const FName Expected = IFExpectedProducer(Kind);
	if (Expected == NAME_None || ProducerId != Expected)
	{
		// Pure query: expected rejections must not emit Error, otherwise UE
		// Automation treats an intentional negative test case as a failure.
		UE_LOG(LogDayTen, Verbose,
			TEXT("IF producer rejected: interface=%d producer=%s expected=%s"),
			static_cast<int32>(Kind), *ProducerId.ToString(), *Expected.ToString());
		return false;
	}
	return true;
}

bool UFNDContractsSubsystem::PublishIF1(const FIF1HordeState& Snapshot, FName ProducerId)
{
	if (!IsProducerValid(EIFKind::IF1_Horde, ProducerId))
	{
		return false;
	}
	IF1 = Snapshot;
	++IF1Version;
	OnIF1Changed.Broadcast(IF1);
	return true;
}

bool UFNDContractsSubsystem::PublishIF2(const FIF2DisasterState& Snapshot, FName ProducerId)
{
	if (!IsProducerValid(EIFKind::IF2_Disaster, ProducerId))
	{
		return false;
	}
	IF2 = Snapshot;
	++IF2Version;
	OnIF2Changed.Broadcast(IF2);
	return true;
}

bool UFNDContractsSubsystem::PublishIF3(const FIF3CityState& Snapshot, FName ProducerId)
{
	if (!IsProducerValid(EIFKind::IF3_City, ProducerId))
	{
		return false;
	}
	IF3 = Snapshot;
	++IF3Version;
	OnIF3Changed.Broadcast(IF3);
	return true;
}

bool UFNDContractsSubsystem::PublishIF4(const FIF4SpaceState& Snapshot, FName ProducerId)
{
	if (!IsProducerValid(EIFKind::IF4_Space, ProducerId))
	{
		return false;
	}
	IF4 = Snapshot;
	++IF4Version;

	// Keep the IF-6 view pointed at the live IF-4 snapshot. The value is
	// resolved on demand, so IF-6 never carries a duplicated SpaceLevel.
	IF6.SpaceSourceForReuse = &IF4;
	OnIF4Changed.Broadcast(IF4);
	return true;
}

bool UFNDContractsSubsystem::PublishIF5(const FIF5NpcSocialState& Snapshot, FName ProducerId)
{
	if (!IsProducerValid(EIFKind::IF5_NpcSocial, ProducerId))
	{
		return false;
	}
	IF5 = Snapshot;
	++IF5Version;
	OnIF5Changed.Broadcast(IF5);
	return true;
}

bool UFNDContractsSubsystem::PublishIF6(const FIF6View& Snapshot, FName ProducerId)
{
	if (!IsProducerValid(EIFKind::IF6_AbilityNuclei, ProducerId))
	{
		return false;
	}
	IF6 = Snapshot;

	// Rebind after assignment: an incoming view may carry a foreign pointer.
	IF6.SpaceSourceForReuse = &IF4;
	++IF6Version;
	OnIF6Changed.Broadcast(IF6);
	return true;
}

uint32 UFNDContractsSubsystem::GetIFVersion(EIFKind Kind) const
{
	switch (Kind)
	{
	case EIFKind::IF1_Horde:         return IF1Version;
	case EIFKind::IF2_Disaster:      return IF2Version;
	case EIFKind::IF3_City:          return IF3Version;
	case EIFKind::IF4_Space:         return IF4Version;
	case EIFKind::IF5_NpcSocial:     return IF5Version;
	case EIFKind::IF6_AbilityNuclei: return IF6Version;
	default:                         return 0;
	}
}
