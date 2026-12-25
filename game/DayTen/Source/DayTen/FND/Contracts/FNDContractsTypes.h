#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

/**
 * Pure C++ contract types for IF-1..IF-6 (architecture section 3.5).
 * No USTRUCT/UCLASS here: these are plain snapshot DTOs so the pure-logic
 * tests can exercise them without a world. One IF has exactly one producer.
 * The interface table stops at IF-6; meta.achievements and deathContext are
 * local save data, not interfaces.
 */

/** Lightweight identity key shared by all interfaces. */
struct FEntityId
{
	uint64 Value = 0;

	FEntityId() = default;
	explicit FEntityId(uint64 InValue) : Value(InValue) {}

	bool operator==(const FEntityId& Other) const { return Value == Other.Value; }
	bool operator!=(const FEntityId& Other) const { return Value != Other.Value; }
};

/** Fixed-step time slice broadcast by FND-Clock (ADR-001). */
struct FGameTimeSlice
{
	uint64 TickStart = 0;
	uint64 TickEnd = 0;
	double GameSeconds = 0.0;
	int32 DayIndex = 0;
	float DayPhase = 0.0f;
	bool bIsNight = false;
};

enum class EIFKind : uint8
{
	IF1_Horde,
	IF2_Disaster,
	IF3_City,
	IF4_Space,
	IF5_NpcSocial,
	IF6_AbilityNuclei
};

/** Expected unique producer per interface (control checklist rule 2). */
inline FName IFExpectedProducer(EIFKind Kind)
{
	switch (Kind)
	{
	case EIFKind::IF1_Horde:        return FName(TEXT("CORE-Horde"));
	case EIFKind::IF2_Disaster:     return FName(TEXT("CORE-Disaster"));
	case EIFKind::IF3_City:         return FName(TEXT("CORE-City"));
	case EIFKind::IF4_Space:        return FName(TEXT("CORE-Space"));
	case EIFKind::IF5_NpcSocial:    return FName(TEXT("CORE-Social"));
	case EIFKind::IF6_AbilityNuclei:return FName(TEXT("CORE-AbilityNuclei"));
	default:                        return NAME_None;
	}
}

// ---------------------------------------------------------------------------
// IF-1 - horde direction (05 GDD section 5, six fields)
// ---------------------------------------------------------------------------

enum class EHordeIntensity : uint8 { Weak, Medium, Strong };
enum class EHordePhase : uint8 { Calm, Warning, Assault, Ebb };

struct FIF1HordeState
{
	bool bActive = false;
	int32 DayIndex = 0;
	float AzimuthDeg = 0.0f;
	EHordeIntensity Intensity = EHordeIntensity::Weak;
	int32 NextDay = 0;
	EHordePhase Phase = EHordePhase::Calm;
};

// ---------------------------------------------------------------------------
// IF-2 - disaster type / remaining time (06 GDD section 5, six fields)
// ---------------------------------------------------------------------------

enum class EDisasterType : uint8
{
	Stockpile, Heat, Respite, Flood, Ice, ZombieApocalypse
};

struct FIF2DisasterState
{
	EDisasterType Type = EDisasterType::Stockpile;
	float RemainingDays = 0.0f;
	int32 ClockT = 0;
	float DayPhase = 0.0f;
	bool bIsNight = false;
	float EnvTemp = 0.0f;
};

// ---------------------------------------------------------------------------
// IF-3 - city rebuild state (07 GDD section 5, five fields)
// ---------------------------------------------------------------------------

enum class ESiteTier : uint8 { S0, S1, S2, S3 };

struct FSiteState
{
	FEntityId SiteId;
	ESiteTier Tier = ESiteTier::S0;
};

struct FIF3CityState
{
	float RebuildRate = 0.0f;
	TArray<FSiteState> SiteStates;
	float StructureIntegrity = 0.0f;
	int32 RecoveredSites = 0;
	int32 LevelCapRegion = 0;
};

// ---------------------------------------------------------------------------
// IF-4 - dual space state (01 GDD section 5, eight fields)
// ---------------------------------------------------------------------------

struct FIF4SpaceState
{
	int32 ForbidCapacity = 0;
	int32 ForbidUsed = 0;
	bool bTimeStopped = true;
	int32 ForbidUnlockTier = 0;
	int32 SpringSlots = 0;
	TArray<float> SpringGrowthProgress;
	int32 SpringEntityCount = 0;
	int32 SpaceLevel = 0;
};

// ---------------------------------------------------------------------------
// IF-5 - NPC social state (04 GDD section 5, eight field groups)
// attack.alert stays independent from IF-1; never share the snapshot.
// ---------------------------------------------------------------------------

enum class ERelationState : uint8 { Friendly, Neutral, Allied, Hostile, Betrayer };
enum class EBehaviorState : uint8 { Fighting, Breaking, Looting, Injured, Dead };
enum class EHealthTier : uint8 { Healthy, Injured, Critical };

struct FRelationVec
{
	float Affinity = 0.0f;
	float Trust = 0.0f;
	float Hatred = 0.0f;
};

struct FAttackAlert
{
	FEntityId AttackerId;
	FName SceneType;
	float AzimuthDeg = 0.0f;
	uint64 Timestamp = 0;
};

struct FNpcNeed
{
	float Hunger = 0.0f;
	float Safety = 0.0f;
	float Supply = 0.0f;
	float Social = 0.0f;
};

struct FMemoryMark
{
	FName Type;
	float Strength = 0.0f;
};

struct FIF5NpcSocialState
{
	ERelationState RelationState = ERelationState::Neutral;
	FRelationVec RelationVec;
	EBehaviorState BehaviorState = EBehaviorState::Fighting;
	FAttackAlert AttackAlert;
	EHealthTier HealthTier = EHealthTier::Healthy;
	FNpcNeed Needs;
	TArray<FMemoryMark> MemoryMarks;
	FName Intent;
};

// ---------------------------------------------------------------------------
// IF-6 - composite view (02 GDD section 5, ten field groups)
// IMPORTANT: this struct deliberately does NOT declare a SpaceLevel field.
// SpaceLevel is read live from IF-4 through the transient source pointer.
// ---------------------------------------------------------------------------

struct FAbilityProgress
{
	FGameplayTag AbilityId;
	int32 Level = 0;
	double Progress = 0.0;
};

struct FNucleusStack
{
	int32 L = 0;
	int64 Count = 0;
};

struct FLockedNucleusStack
{
	int32 L = 0;
	int64 Count = 0;
	FEntityId LockedBy;
};

struct FRaidRecord
{
	FEntityId NpcId;
	int32 L = 0;
	int64 Count = 0;
	uint64 Timestamp = 0;
};

struct FEnemyLevel
{
	FEntityId EntityId;
	FName Kind;
	int32 Level = 0;
};

struct FEnemyAwakened
{
	FEntityId EntityId;
	FName Kind;
	double Rate = 0.0;
	FGameplayTag AbilityId;
};

struct FNpcAwakened
{
	FEntityId NpcId;
	FGameplayTag AbilityId;
	int32 Level = 0;
};

struct FUpgradeStage
{
	FName Kind;
	int32 StageValue = 0;
};

struct FIF6View
{
	TArray<FAbilityProgress> PlayerAbilities;
	int32 AbilitySlotsMax = 3;
	TArray<FNucleusStack> NucleiByLevel;
	TArray<FLockedNucleusStack> NucleiLocked;
	TArray<FRaidRecord> RaidLog;
	TArray<FEnemyLevel> EnemyLevels;
	TArray<FEnemyAwakened> EnemyAwakened;
	TArray<FNpcAwakened> NpcAwakened;
	TArray<FUpgradeStage> UpgradeStages;

	// Transient link to IF-4. Not a serialized data field; the value is
	// always read from IF-4, never copied into IF-6 (ADR-002 decision 3).
	const FIF4SpaceState* SpaceSourceForReuse = nullptr;

	int32 GetSpaceLevel() const
	{
		return SpaceSourceForReuse ? SpaceSourceForReuse->SpaceLevel : 0;
	}
};
