#include "DayTenGameMode.h"

#include "Blueprint/UserWidget.h"
#include "DayTenPawn.h"
#include "DayTenSiteBlock.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Gameplay/DayTenEnemy.h"
#include "Gameplay/DayTenLootItem.h"
#include "UI/DTMainHudWidget.h"
#include "Core/Growth/DTGrowthSubsystem.h"
#include "Core/Growth/DTGrowthTypes.h"
#include "Core/Survival/DTSurvivalSubsystem.h"
#include "FND/Contracts/FNDContractsSubsystem.h"
#include "DayTen.h"

namespace
{
	void SpawnSliceBlock(UWorld* World, const FVector& Location, const FVector& Scale, const FName& Label)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ADayTenSiteBlock* Block = World->SpawnActor<ADayTenSiteBlock>(Location, FRotator::ZeroRotator, Params);
		if (!Block)
		{
			return;
		}
		Block->SetActorScale3D(Scale);
		Block->Tags.Add(FName(TEXT("DayTenSliceSite")));
#if WITH_EDITOR
		Block->SetActorLabel(Label.ToString());
#endif
	}

	/** Day-zero stockpile layout: 12 fictional ASCII items across all five kinds. */
	struct FLootSpawnSpec
	{
		ELootKind Kind;
		const TCHAR* Label;
		FVector Location;
	};

	void SpawnDayZeroLoot(UWorld* World)
	{
		// Idempotent across PIE restarts and level reloads.
		for (TActorIterator<ADayTenLootItem> It(World); It; ++It)
		{
			UE_LOG(LogDayTen, Display, TEXT("Day-zero loot already present; skipping spawn"));
			return;
		}

		static const FLootSpawnSpec Specs[] = {
			{ ELootKind::PreciousMetal,  TEXT("GOLD BAR"),      FVector(220.0f, 40.0f, 50.0f) },
			{ ELootKind::PreciousMetal,  TEXT("SILVER INGOT"),  FVector(-320.0f, 180.0f, 50.0f) },
			{ ELootKind::Antique,        TEXT("BRONZE COIN"),   FVector(760.0f, 210.0f, 50.0f) },
			{ ELootKind::Antique,        TEXT("OLD VASE"),      FVector(-780.0f, -240.0f, 50.0f) },
			{ ELootKind::Jade,           TEXT("JADE SHARD"),    FVector(1180.0f, 360.0f, 50.0f) },
			{ ELootKind::Jade,           TEXT("GREEN STONE"),   FVector(-1180.0f, -360.0f, 50.0f) },
			{ ELootKind::NonMutantPlant, TEXT("WILD HERB"),     FVector(420.0f, -520.0f, 50.0f) },
			{ ELootKind::NonMutantPlant, TEXT("SEED POD"),      FVector(-460.0f, 560.0f, 50.0f) },
			{ ELootKind::NonMutantPlant, TEXT("FERN LEAF"),     FVector(980.0f, -680.0f, 50.0f) },
			{ ELootKind::NonMutantAnimal, TEXT("FIELD CRITTER"), FVector(-980.0f, 680.0f, 50.0f) },
			{ ELootKind::NonMutantAnimal, TEXT("MOTH COCOON"),   FVector(160.0f, -920.0f, 50.0f) },
			{ ELootKind::NonMutantAnimal, TEXT("POND SNAIL"),    FVector(-160.0f, 920.0f, 50.0f) }
		};

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		int32 Spawned = 0;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Specs); ++Index)
		{
			ADayTenLootItem* Item = World->SpawnActor<ADayTenLootItem>(Specs[Index].Location,
				FRotator::ZeroRotator, Params);
			if (!Item)
			{
				continue;
			}
			Item->EntityId = FEntityId(1000ULL + static_cast<uint64>(Index));
			Item->LootKind = Specs[Index].Kind;
			Item->Label = Specs[Index].Label;
			Item->TouchRadius = 180.0f;
#if WITH_EDITOR
			Item->SetActorLabel(FString::Printf(TEXT("LOOT_%02d_%s"), Index, *Item->Label));
#endif
			++Spawned;
		}
		UE_LOG(LogDayTen, Display, TEXT("Day-zero loot spawned: %d items across 5 kinds"), Spawned);
	}

	/** Six placeholder enemies near the fictional sites; idempotent. */
	void SpawnDayZeroEnemies(UWorld* World)
	{
		for (TActorIterator<ADayTenEnemy> It(World); It; ++It)
		{
			UE_LOG(LogDayTen, Display, TEXT("Day-zero enemies already present; skipping spawn"));
			return;
		}

		static const int32 Levels[] = { 0, 0, 1, 1, 2, 3 };
		UDTGrowthSubsystem* Growth = World->GetSubsystem<UDTGrowthSubsystem>();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		int32 Spawned = 0;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Levels); ++Index)
		{
			const float Angle = static_cast<float>(Index) * (2.0f * PI / 6.0f);
			const FVector Location(1150.0f * FMath::Cos(Angle),
				1150.0f * FMath::Sin(Angle), 60.0f);
			ADayTenEnemy* Enemy = World->SpawnActor<ADayTenEnemy>(Location,
				FRotator::ZeroRotator, Params);
			if (!Enemy)
			{
				continue;
			}
			Enemy->EntityId = FEntityId(2000ULL + static_cast<uint64>(Index));
			Enemy->Level = Levels[Index];
			Enemy->HP = 30.0f;
			Enemy->MaxHP = 30.0f;
			if (Growth)
			{
				Growth->AddEnemy(Enemy->EntityId, EGrowthEntityKind::Zombie, Enemy->Level);
			}
#if WITH_EDITOR
			Enemy->SetActorLabel(FString::Printf(TEXT("ENEMY_%02d_L%d"), Index, Enemy->Level));
#endif
			++Spawned;
		}
		UE_LOG(LogDayTen, Display, TEXT("Day-zero enemies spawned: %d near SITE_00..SITE_05"), Spawned);
	}

	FDTReadOnlySurvivalView BuildReadOnlySurvivalView(const FDTSurvivalState& State,
		float StructureIntegrity)
	{
		FDTReadOnlySurvivalView View;
		View.HP = static_cast<float>(FMath::Clamp(State.HP, 0.0, 100.0));
		View.MaxHP = 100.0f;
		View.BodyTemperatureC = static_cast<float>(State.BodyTemperatureIndex);
		View.Satiation = static_cast<float>(FMath::Clamp(State.Satiation, 0.0, 1.0));
		View.Thirst = static_cast<float>(FMath::Clamp(State.Thirst, 0.0, 1.0));
		View.StructureIntegrity = StructureIntegrity;
		View.BuildingMaterials = 0.0f;
		return View;
	}
}

ADayTenGameMode::ADayTenGameMode()
{
	DefaultPawnClass = ADayTenPawn::StaticClass();
	PlayerControllerClass = APlayerController::StaticClass();
}

void ADayTenGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		// L_PlayableSlice persists its ground and SITE_00..SITE_05 meshes via
		// SubobjectDataSubsystem (see tools/ue/create_playable_slice_map.py).
		// Only fall back to runtime spawning on maps without that authored geometry.
		bool bPersistedSlice = false;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(FName(TEXT("DayTenSliceGround"))))
			{
				bPersistedSlice = true;
				break;
			}
		}
		if (bPersistedSlice)
		{
			UE_LOG(LogDayTen, Display, TEXT("Playable slice geometry loaded from map: 1 ground + 6 sites (SITE_00..SITE_05)"));
		}
		else
		{
			SpawnSliceBlock(World, FVector(0.0, 0.0, -50.0), FVector(80.0, 80.0, 1.0),
				FName(TEXT("DT_Ground")));
			for (int32 Index = 0; Index < 6; ++Index)
			{
				const float Angle = static_cast<float>(Index) * (2.0f * PI / 6.0f);
				const FVector Location(1400.0f * FMath::Cos(Angle),
					1400.0f * FMath::Sin(Angle), 100.0f);
				SpawnSliceBlock(World, Location, FVector(3.0, 3.0, 3.0),
					*FString::Printf(TEXT("SITE_%02d"), Index));
			}
			UE_LOG(LogDayTen, Display, TEXT("Playable slice geometry spawned at runtime: 1 ground + 6 sites (SITE_00..SITE_05)"));
		}

		SpawnDayZeroLoot(World);
		SpawnDayZeroEnemies(World);

		ActiveHud = CreateWidget<UDTMainHudWidget>(World, UDTMainHudWidget::StaticClass());
		if (ActiveHud)
		{
			// Presenter: CORE-Survival owns the values; the widget only renders
			// them. Push before AddToViewport so NativeConstruct sees real data.
			Survival = World->GetSubsystem<UDTSurvivalSubsystem>();
			if (UDTSurvivalSubsystem* SurvivalPtr = Survival.Get())
			{
				SurvivalHandle = SurvivalPtr->OnStateChanged.AddUObject(
					this, &ADayTenGameMode::HandleSurvivalStateChanged);
				PushSurvivalView(SurvivalPtr->GetState());
			}

			ActiveHud->AddToViewport();
			UE_LOG(LogDayTen, Display, TEXT("S1 HUD added to viewport (SURVIVAL: %s | IF: %s | %s | %s | %s | %s)"),
				*ActiveHud->GetSurvivalLine(), *ActiveHud->GetDisasterLine(), *ActiveHud->GetCityLine(),
				*ActiveHud->GetHordeLine(), *ActiveHud->GetSpaceLine(), *ActiveHud->GetInteractionLine());
		}
		else
		{
			UE_LOG(LogDayTen, Error, TEXT("S1 HUD CreateWidget failed"));
		}
	}
}

void ADayTenGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SurvivalHandle.IsValid())
	{
		if (UDTSurvivalSubsystem* SurvivalPtr = Survival.Get())
		{
			SurvivalPtr->OnStateChanged.Remove(SurvivalHandle);
		}
		SurvivalHandle.Reset();
	}
	Survival.Reset();
	Super::EndPlay(EndPlayReason);
}

void ADayTenGameMode::HandleSurvivalStateChanged(const FDTSurvivalState& State)
{
	PushSurvivalView(State);
}

void ADayTenGameMode::PushSurvivalView(const FDTSurvivalState& State)
{
	if (!ActiveHud)
	{
		return;
	}
	const UWorld* WorldPtr = GetWorld();
	const UFNDContractsSubsystem* Contracts = WorldPtr
		? WorldPtr->GetSubsystem<UFNDContractsSubsystem>() : nullptr;
	const float StructureIntegrity = Contracts ? Contracts->GetIF3().StructureIntegrity : 100.0f;
	ActiveHud->SetReadOnlySurvivalView(BuildReadOnlySurvivalView(State, StructureIntegrity));
}
