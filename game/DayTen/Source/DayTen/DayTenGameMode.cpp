#include "DayTenGameMode.h"

#include "Blueprint/UserWidget.h"
#include "DayTenPawn.h"
#include "DayTenSiteBlock.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Gameplay/DayTenEnemy.h"
#include "Gameplay/DayTenLootItem.h"
#include "Gameplay/DayTenSupplyItem.h"
#include "Gameplay/DayTenSupplyTypes.h"
#include "UI/DTMainHudWidget.h"
#include "UI/DTEndingWidget.h"
#include "UI/DTAchievementsWidget.h"
#include "Core/Achievements/DTAchievementsLogic.h"
#include "Core/Endings/DTEndingsLogic.h"
#include "Core/Endgame/DTEndgameSubsystem.h"
#include "Core/Growth/DTGrowthSubsystem.h"
#include "Core/Growth/DTGrowthTypes.h"
#include "Core/MetaPersistence/DTMetaPersistenceSubsystem.h"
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

	/** Four D45 supplies (2 food + 2 water), clear of loot/enemies/sites. */
	struct FSupplySpawnSpec
	{
		ESupplyKind Kind;
		const TCHAR* Label;
		FVector Location;
	};

	void SpawnDayZeroSupplies(UWorld* World)
	{
		for (TActorIterator<ADayTenSupplyItem> It(World); It; ++It)
		{
			UE_LOG(LogDayTen, Display, TEXT("Day-zero supplies already present; skipping spawn"));
			return;
		}

		static const FSupplySpawnSpec Specs[] = {
			{ ESupplyKind::Food,  TEXT("RATION PACK"), FVector(600.0f, 380.0f, 50.0f) },
			{ ESupplyKind::Food,  TEXT("DRIED RATION"), FVector(-600.0f, -380.0f, 50.0f) },
			{ ESupplyKind::Water, TEXT("CLEAN WATER"), FVector(360.0f, -800.0f, 50.0f) },
			{ ESupplyKind::Water, TEXT("SPRING FLASK"), FVector(-360.0f, 800.0f, 50.0f) }
		};

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		int32 Spawned = 0;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Specs); ++Index)
		{
			ADayTenSupplyItem* Item = World->SpawnActor<ADayTenSupplyItem>(
				Specs[Index].Location, FRotator::ZeroRotator, Params);
			if (!Item)
			{
				continue;
			}
			Item->EntityId = FEntityId(3000ULL + static_cast<uint64>(Index));
			Item->SupplyKind = Specs[Index].Kind;
			Item->Label = Specs[Index].Label;
			Item->TouchRadius = DayTenSupplyLogic::Constants::DefaultTouchRadiusCm;
			Item->SetActorScale3D(FVector(0.55f, 0.55f, 0.55f));
#if WITH_EDITOR
			Item->SetActorLabel(FString::Printf(TEXT("SUPPLY_%02d_%s"), Index, *Item->Label));
#endif
			++Spawned;
		}
		UE_LOG(LogDayTen, Display, TEXT("Day-zero supplies spawned: %d (2 food + 2 water)"), Spawned);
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
	PrimaryActorTick.bCanEverTick = true;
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
		SpawnDayZeroSupplies(World);
		SpawnDayZeroEnemies(World);

		if (UDTMetaPersistenceSubsystem* Meta = World->GetSubsystem<UDTMetaPersistenceSubsystem>())
		{
			UE_LOG(LogDayTen, Display,
				TEXT("META-Persistence initialized: dir=%s run=%s totalRuns=%d endingsSeen=%d achievements=%d/%d writeBlocked=%s"),
				*Meta->GetBaseDirectory(), *Meta->GetCurrentRunId(),
				Meta->GetMeta().TotalRuns, Meta->GetMeta().EndingsSeen.Num(),
				Meta->GetMeta().Achievements.Num(), DTAchievementsLogic::Count(),
				Meta->IsWriteBlocked() ? TEXT("true") : TEXT("false"));
		}

		Endgame = World->GetSubsystem<UDTEndgameSubsystem>();
		if (UDTEndgameSubsystem* EndgamePtr = Endgame.Get())
		{
			RunFailedHandle = EndgamePtr->OnRunFailed.AddUObject(
				this, &ADayTenGameMode::HandleRunFailed);
			VictoryHandle = EndgamePtr->OnVictory.AddUObject(
				this, &ADayTenGameMode::HandleVictory);
		}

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

		// Optional command-line switch used only by automated S8 verification.
		if (FParse::Param(FCommandLine::Get(), TEXT("DayTenDebugLethal")))
		{
			DayTenDebugLethal();
		}
	}
}

void ADayTenGameMode::DayTenDebugLethal()
{
	UDTSurvivalSubsystem* SurvivalPtr = Survival.Get();
	if (!SurvivalPtr || !GetWorld() || SurvivalPtr->IsDead())
	{
		return;
	}
	FString CauseStr = TEXT("Survival.Thirst");
	FParse::Value(FCommandLine::Get(), TEXT("DayTenDebugLethalCause="), CauseStr);
	int32 LevelHint = -1;
	FParse::Value(FCommandLine::Get(), TEXT("DayTenDebugLethalLevel="), LevelHint);
	UE_LOG(LogDayTen, Display,
		TEXT("S8 diagnostic lethal requested: cause=%s level=%d"), *CauseStr, LevelHint);
	SurvivalPtr->ResolveLethal(FName(*CauseStr), FEntityId(), 0.0, LevelHint);
}

void ADayTenGameMode::HandleRunFailed()
{
	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr || ActiveEnding)
	{
		return;
	}
	CloseAchievementsPanel();

	const FDeathContext Death = Survival.IsValid()
		? Survival->GetDeathContext() : FDeathContext();
	const UFNDContractsSubsystem* Contracts =
		WorldPtr->GetSubsystem<UFNDContractsSubsystem>();
	const int32 HordeWaveIndex = Contracts ? Contracts->GetIF1().DayIndex : 0;
	const DTEndingsLogic::FEndingResolution Ending =
		DTEndingsLogic::ResolveEnding(Death, Death.SourceEnemyLevel, HordeWaveIndex);

	UDTMetaPersistenceSubsystem* Meta =
		WorldPtr->GetSubsystem<UDTMetaPersistenceSubsystem>();
	FString CommitError;
	const bool bCommitted = Meta ? Meta->CommitRunEnd(
		Death, Death.Day, FRunStats(), false, Ending.EndId, CommitError) : false;

	UE_LOG(LogDayTen, Display,
		TEXT("S8 ENDING resolved=%s tier=%d cause=%s phase=%s day=%d barrier=%s error=%s"),
		*Ending.EndId, static_cast<int32>(Ending.Tier),
		*Death.CauseTag.ToString(), *Death.Phase.ToString(), Death.Day,
		bCommitted ? TEXT("OK") : TEXT("PENDING"),
		CommitError.IsEmpty() ? TEXT("NONE") : *CommitError);

	if (ActiveHud)
	{
		ActiveHud->SetVisibility(ESlateVisibility::Hidden);
	}
	ActiveEnding = CreateWidget<UDTEndingWidget>(WorldPtr, UDTEndingWidget::StaticClass());
	if (ActiveEnding)
	{
		ActiveEnding->SetEnding(Ending.EndId, Death.CauseTag.ToString(), Death.Day,
			FString::Printf(TEXT("PHASE %s PHASEDAY %d"),
				*Death.Phase.ToString(), Death.PhaseDay),
			Meta ? Meta->GetMeta().EndingsSeen : TArray<FString>());
		ActiveEnding->AddToViewport();
	}
}

void ADayTenGameMode::HandleVictory()
{
	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr || ActiveEnding)
	{
		return;
	}
	CloseAchievementsPanel();
	const UFNDContractsSubsystem* Contracts =
		WorldPtr->GetSubsystem<UFNDContractsSubsystem>();
	const int32 Day = Contracts ? Contracts->GetIF2().ClockT : 0;
	UDTMetaPersistenceSubsystem* Meta =
		WorldPtr->GetSubsystem<UDTMetaPersistenceSubsystem>();
	FString CommitError;
	const bool bCommitted = Meta ? Meta->CommitRunEnd(
		FDeathContext(), Day, FRunStats(), true, FString(), CommitError) : false;
	UE_LOG(LogDayTen, Display,
		TEXT("S8 VICTORY day=%d barrier=%s totalRuns=%d"),
		Day, bCommitted ? TEXT("OK") : TEXT("PENDING"),
		Meta ? Meta->GetMeta().TotalRuns : 0);

	if (ActiveHud)
	{
		ActiveHud->SetVisibility(ESlateVisibility::Hidden);
	}
	ActiveEnding = CreateWidget<UDTEndingWidget>(WorldPtr, UDTEndingWidget::StaticClass());
	if (ActiveEnding)
	{
		ActiveEnding->SetVictory(Day, Meta ? Meta->GetMeta().EndingsSeen : TArray<FString>());
		ActiveEnding->AddToViewport();
	}
}

void ADayTenGameMode::PollEndingRestart()
{
	if (!ActiveEnding)
	{
		return;
	}
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const bool bEnter = PC && PC->IsInputKeyDown(EKeys::Enter);
	const bool bEdge = bEnter && !bWasEnterPressed;
	bWasEnterPressed = bEnter;
	if (!bEdge)
	{
		return;
	}

	// Write barrier: never enter a new run with unpersisted meta.
	UDTMetaPersistenceSubsystem* Meta =
		GetWorld()->GetSubsystem<UDTMetaPersistenceSubsystem>();
	if (Meta && !Meta->CanRestart())
	{
		FString Error;
		Meta->RetryPendingCommit(Error);
		if (!Meta->CanRestart())
		{
			UE_LOG(LogDayTen, Warning,
				TEXT("S8 restart blocked by meta write barrier: %s"), *Error);
			return;
		}
	}
	UE_LOG(LogDayTen, Display, TEXT("S8 RESTART requested; meta retained, starting new run"));
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void ADayTenGameMode::CloseAchievementsPanel()
{
	if (ActiveAchievements)
	{
		ActiveAchievements->RemoveFromParent();
		ActiveAchievements = nullptr;
		UE_LOG(LogDayTen, Display, TEXT("S1 ACHIEVEMENTS panel closed"));
	}
}

void ADayTenGameMode::PollAchievementsPanel()
{
	if (ActiveEnding)
	{
		return;
	}
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const bool bC = PC && PC->IsInputKeyDown(EKeys::C);
	const bool bEsc = PC && PC->IsInputKeyDown(EKeys::Escape);

	if ((bC && !bWasCPressed) || (bEsc && !bWasEscPressed && ActiveAchievements))
	{
		if (ActiveAchievements)
		{
			CloseAchievementsPanel();
		}
		else
		{
			UWorld* WorldPtr = GetWorld();
			UDTMetaPersistenceSubsystem* Meta = WorldPtr
				? WorldPtr->GetSubsystem<UDTMetaPersistenceSubsystem>() : nullptr;
			ActiveAchievements = CreateWidget<UDTAchievementsWidget>(
				WorldPtr, UDTAchievementsWidget::StaticClass());
			if (ActiveAchievements)
			{
				if (Meta)
				{
					ActiveAchievements->SetMeta(Meta->GetMeta());
				}
				ActiveAchievements->AddToViewport();
			}
		}
	}
	bWasCPressed = bC;
	bWasEscPressed = bEsc;
}

void ADayTenGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PollEndingRestart();
	PollAchievementsPanel();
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
	if (UDTEndgameSubsystem* EndgamePtr = Endgame.Get())
	{
		if (RunFailedHandle.IsValid())
		{
			EndgamePtr->OnRunFailed.Remove(RunFailedHandle);
		}
		if (VictoryHandle.IsValid())
		{
			EndgamePtr->OnVictory.Remove(VictoryHandle);
		}
	}
	RunFailedHandle.Reset();
	VictoryHandle.Reset();
	Survival.Reset();
	Endgame.Reset();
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
