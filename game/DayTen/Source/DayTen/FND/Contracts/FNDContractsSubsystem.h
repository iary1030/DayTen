#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FNDContractsTypes.h"
#include "FNDContractsSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnIF1Changed, const FIF1HordeState&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnIF2Changed, const FIF2DisasterState&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnIF3Changed, const FIF3CityState&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnIF4Changed, const FIF4SpaceState&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnIF5Changed, const FIF5NpcSocialState&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnIF6Changed, const FIF6View&);

/**
 * FND-Contracts: the single publishing gate for IF-1..IF-6.
 * Consumers read snapshots and subscribe to delegates; they never write.
 * A publisher id is checked against the unique producer registered for
 * each interface. IF-6 does not own a SpaceLevel field.
 */
UCLASS()
class DAYTEN_API UFNDContractsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Publishing returns false and broadcasts nothing when the producer id is
	// not the registered unique owner of that interface.
	bool PublishIF1(const FIF1HordeState& Snapshot, FName ProducerId);
	bool PublishIF2(const FIF2DisasterState& Snapshot, FName ProducerId);
	bool PublishIF3(const FIF3CityState& Snapshot, FName ProducerId);
	bool PublishIF4(const FIF4SpaceState& Snapshot, FName ProducerId);
	bool PublishIF5(const FIF5NpcSocialState& Snapshot, FName ProducerId);
	bool PublishIF6(const FIF6View& Snapshot, FName ProducerId);

	const FIF1HordeState& GetIF1() const { return IF1; }
	const FIF2DisasterState& GetIF2() const { return IF2; }
	const FIF3CityState& GetIF3() const { return IF3; }
	const FIF4SpaceState& GetIF4() const { return IF4; }
	const FIF5NpcSocialState& GetIF5() const { return IF5; }
	const FIF6View& GetIF6() const { return IF6; }

	uint32 GetIFVersion(EIFKind Kind) const;

	/** Pure predicate for the one-IF-one-producer rule (testable without a world). */
	static bool IsProducerValid(EIFKind Kind, FName ProducerId);

	/** Space level is always read from IF-4, never duplicated into IF-6. */
	int32 GetSpaceLevelForIF6() const { return IF6.GetSpaceLevel(); }

	FOnIF1Changed OnIF1Changed;
	FOnIF2Changed OnIF2Changed;
	FOnIF3Changed OnIF3Changed;
	FOnIF4Changed OnIF4Changed;
	FOnIF5Changed OnIF5Changed;
	FOnIF6Changed OnIF6Changed;

private:
	FIF1HordeState IF1;
	FIF2DisasterState IF2;
	FIF3CityState IF3;
	FIF4SpaceState IF4;
	FIF5NpcSocialState IF5;
	FIF6View IF6;

	uint32 IF1Version = 0;
	uint32 IF2Version = 0;
	uint32 IF3Version = 0;
	uint32 IF4Version = 0;
	uint32 IF5Version = 0;
	uint32 IF6Version = 0;
};
