#include "DayTenPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Core/AbilityNuclei/DTAbilityNucleiSubsystem.h"
#include "Core/City/DTCitySubsystem.h"
#include "Core/Growth/DTGrowthSubsystem.h"
#include "Core/Growth/DTGrowthTypes.h"
#include "Core/Space/DTSpaceSubsystem.h"
#include "Core/Survival/DTSurvivalSubsystem.h"
#include "FND/Clock/FNDClockSubsystem.h"
#include "DayTen.h"
#include "Gameplay/DayTenEnemy.h"
#include "Gameplay/DayTenLootItem.h"
#include "Gameplay/DayTenSupplyItem.h"
#include "Gameplay/DayTenSupplyTypes.h"

namespace
{
	/** Derive the fictional SITE_xx name from azimuth; works in cooked builds. */
	FName SiteNameForLocation(const FVector& Location)
	{
		constexpr int32 SiteCount = 6;
		double Angle = FMath::Atan2(static_cast<double>(Location.Y), static_cast<double>(Location.X));
		if (Angle < 0.0)
		{
			Angle += 2.0 * PI;
		}
		const int32 Index = FMath::RoundToInt(Angle / (2.0 * PI / SiteCount)) % SiteCount;
		return FName(*FString::Printf(TEXT("SITE_%02d"), Index));
	}
}

ADayTenPawn::ADayTenPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	// Capsule root supplies collision for horizontal sweeps on the slice floor.
	Body = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Body"));
	Body->InitCapsuleSize(34.0f, 88.0f);
	Body->SetCollisionProfileName(TEXT("Pawn"));
	RootComponent = Body;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Body);
	Camera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
	Camera->bUsePawnControlRotation = true;

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
}

void ADayTenPawn::BeginPlay()
{
	Super::BeginPlay();

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->bShowMouseCursor = false;
		FInputModeGameOnly Mode;
		PC->SetInputMode(Mode);
	}

	UE_LOG(LogDayTen, Display, TEXT("DayTenPawn ready (WASD/arrows move, mouse look, E/Q/F dual-space touch)"));
}

void ADayTenPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	// Movement, look and interaction are polled from the PlayerController in
	// Tick so legacy and EnhancedInputComponent configurations both work
	// without introducing InputAction/InputMappingContext assets in this slice.
}

UDTSpaceSubsystem* ADayTenPawn::GetSpaceSubsystem() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UDTSpaceSubsystem>() : nullptr;
}

ADayTenLootItem* ADayTenPawn::FindNearestTouchable() const
{
	ADayTenLootItem* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	const FVector PawnLoc = GetActorLocation();
	for (TActorIterator<ADayTenLootItem> It(GetWorld()); It; ++It)
	{
		ADayTenLootItem* Item = *It;
		if (!Item || Item->bStored)
		{
			continue;
		}
		if (!DayTenLootLogic::IsWithinTouchRadius(PawnLoc, Item->GetActorLocation(), Item->TouchRadius))
		{
			continue;
		}
		const double DistSq = static_cast<double>(FVector::DistSquared(PawnLoc, Item->GetActorLocation()));
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Item;
		}
	}
	return Best;
}

ADayTenSupplyItem* ADayTenPawn::FindNearestTouchableSupply() const
{
	ADayTenSupplyItem* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	const FVector PawnLoc = GetActorLocation();
	for (TActorIterator<ADayTenSupplyItem> It(GetWorld()); It; ++It)
	{
		ADayTenSupplyItem* Item = *It;
		if (!Item || Item->bConsumed)
		{
			continue;
		}
		if (!DayTenSupplyLogic::IsWithinTouchRadius(
			PawnLoc, Item->GetActorLocation(), Item->TouchRadius))
		{
			continue;
		}
		const double DistSq = static_cast<double>(FVector::DistSquared(
			PawnLoc, Item->GetActorLocation()));
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Item;
		}
	}
	return Best;
}

ADayTenLootItem* ADayTenPawn::FindStoredForbiddenItem() const
{
	for (TActorIterator<ADayTenLootItem> It(GetWorld()); It; ++It)
	{
		if (It->bForbiddenStored && !It->bMindExtracted)
		{
			return *It;
		}
	}
	return nullptr;
}

ADayTenLootItem* ADayTenPawn::FindSpringStoredItem() const
{
	for (TActorIterator<ADayTenLootItem> It(GetWorld()); It; ++It)
	{
		if (It->bSpringStored && !It->bMindExtracted)
		{
			return *It;
		}
	}
	return nullptr;
}

void ADayTenPawn::PollInteraction(APlayerController* PC)
{
	UDTSpaceSubsystem* Space = GetSpaceSubsystem();
	ADayTenSupplyItem* NearestSupply = FindNearestTouchableSupply();
	ADayTenLootItem* Nearest = NearestSupply ? nullptr : FindNearestTouchable();

	if (NearestSupply)
	{
		InteractionHint = FString::Printf(TEXT("%s %s"),
			NearestSupply->GetPromptLine(), *NearestSupply->Label);
	}
	else if (Nearest)
	{
		InteractionHint = FString::Printf(TEXT("%s %s (%s)"),
			Nearest->GetPromptVerb(), *Nearest->Label, Nearest->GetKindName());
	}
	else if (FindStoredForbiddenItem())
	{
		InteractionHint = TEXT("[Q] WITHDRAW  |  [F] MIND EXTRACT");
	}
	else if (FindSpringStoredItem())
	{
		InteractionHint = TEXT("[F] MIND EXTRACT");
	}
	else
	{
		InteractionHint = TEXT("WASD MOVE | E STORE / TOUCH");
	}

	const bool bE = PC->IsInputKeyDown(EKeys::E);
	const bool bQ = PC->IsInputKeyDown(EKeys::Q);
	const bool bF = PC->IsInputKeyDown(EKeys::F);

	if (bE && !bWasEPressed)
	{
		if (NearestSupply)
		{
			UDTSurvivalSubsystem* Survival = GetWorld()
				? GetWorld()->GetSubsystem<UDTSurvivalSubsystem>() : nullptr;
			const double Amount = NearestSupply->RestoreAmount();
			const bool bRestored = Survival && (NearestSupply->SupplyKind == ESupplyKind::Water
				? Survival->RestoreThirst(Amount) : Survival->RestoreSatiation(Amount));
			if (bRestored)
			{
				NearestSupply->MarkConsumed();
				InteractionHint = FString::Printf(TEXT("CONSUMED %s (+%.0f%%)"),
					*NearestSupply->Label, Amount * 100.0);
				UE_LOG(LogDayTen, Display,
					TEXT("DayTenPawn: consumed supply %s kind=%s amount=%.2f"),
					*NearestSupply->Label, NearestSupply->GetKindName(), Amount);
			}
			else
			{
				InteractionHint = TEXT("SUPPLY UNAVAILABLE");
			}
		}
		else if (!Nearest || !Space)
		{
			InteractionHint = TEXT("OUT OF TOUCH RANGE");
			UE_LOG(LogDayTen, Verbose, TEXT("DayTenPawn: E refused (no unstored loot in touch radius)"));
		}
		else if (Nearest->IsForbiddenSpaceKind())
		{
			// D4 hard rule: the living player body is always refused entry.
			const bool bBodyAdmitted = Space->TryEnterForbidden(PlayerEntityId, true);
			UE_LOG(LogDayTen, Verbose, TEXT("DayTenPawn: forbidden body entry admitted=%s (always false)"),
				bBodyAdmitted ? TEXT("true") : TEXT("false"));
			if (Space->TryDepositItem(Nearest->EntityId))
			{
				Nearest->SetStoredInForbidden();
				InteractionHint = FString::Printf(TEXT("STORED %s -> FORBIDDEN"), *Nearest->Label);
				UE_LOG(LogDayTen, Display, TEXT("DayTenPawn: stored %s in forbidden space"), *Nearest->Label);
			}
			else
			{
				InteractionHint = TEXT("FORBIDDEN SPACE FULL");
			}
		}
		else if (Nearest->IsSpringSpaceKind())
		{
			const bool bNewClaim = Space->TryAcquireTouchClaim(Nearest->EntityId);
			const bool bHasPlayerClaim = bNewClaim || Space->GetClaims().IsClaimedByPlayer(Nearest->EntityId);
			if (bHasPlayerClaim && Space->TryTouchCollect(Nearest->EntityId))
			{
				Nearest->SetStoredInSpring();
				InteractionHint = FString::Printf(TEXT("TOUCH-COLLECTED %s -> SPRING"), *Nearest->Label);
				UE_LOG(LogDayTen, Display, TEXT("DayTenPawn: touch-collected %s into spring space"), *Nearest->Label);
			}
			else
			{
				InteractionHint = TEXT("TOUCH CLAIM BLOCKED");
			}
		}
	}

	if (bQ && !bWasQPressed && Space)
	{
		if (ADayTenLootItem* Stored = FindStoredForbiddenItem())
		{
			if (Space->TryWithdrawItem(Stored->EntityId))
			{
				Stored->RestoreToWorld();
				InteractionHint = FString::Printf(TEXT("WITHDRAWN %s"), *Stored->Label);
				UE_LOG(LogDayTen, Display, TEXT("DayTenPawn: withdrew %s from forbidden space"), *Stored->Label);
			}
		}
	}

	if (bF && !bWasFPressed && Space)
	{
		if (ADayTenLootItem* Stored = FindSpringStoredItem())
		{
			// D22: mind extraction does not use a touch-distance parameter.
			if (Space->TryMindExtract(Stored->EntityId))
			{
				Stored->MarkMindExtracted();
				InteractionHint = FString::Printf(TEXT("MIND EXTRACT %s"), *Stored->Label);
				UE_LOG(LogDayTen, Display, TEXT("DayTenPawn: mind-extracted %s from spring space"), *Stored->Label);
			}
		}
	}

	bWasEPressed = bE;
	bWasQPressed = bQ;
	bWasFPressed = bF;
}

ADayTenEnemy* ADayTenPawn::FindNearestAliveEnemy() const
{
	ADayTenEnemy* Best = nullptr;
	double BestDistSq = static_cast<double>(AttackRadius) * static_cast<double>(AttackRadius);
	const FVector PawnLoc = GetActorLocation();
	for (TActorIterator<ADayTenEnemy> It(GetWorld()); It; ++It)
	{
		ADayTenEnemy* Enemy = *It;
		if (!Enemy || !Enemy->bAlive)
		{
			continue;
		}
		const double DistSq = static_cast<double>(FVector::DistSquared(PawnLoc, Enemy->GetActorLocation()));
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Enemy;
		}
	}
	return Best;
}

AActor* ADayTenPawn::FindNearestSite(FName& OutSiteName) const
{
	AActor* Best = nullptr;
	OutSiteName = NAME_None;
	double BestDistSq = static_cast<double>(SiteInteractRadius) * static_cast<double>(SiteInteractRadius);
	const FVector PawnLoc = GetActorLocation();
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Candidate = *It;
		if (!Candidate || !Candidate->ActorHasTag(FName(TEXT("DayTenSliceSite"))))
		{
			continue;
		}
		const double DistSq = static_cast<double>(FVector::DistSquared(PawnLoc, Candidate->GetActorLocation()));
		if (DistSq <= BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Candidate;
			OutSiteName = SiteNameForLocation(Candidate->GetActorLocation());
		}
	}
	return Best;
}

void ADayTenPawn::ToggleTimeDilation()
{
	UWorld* WorldPtr = GetWorld();
	UFNDClockSubsystem* Clock = WorldPtr ? WorldPtr->GetSubsystem<UFNDClockSubsystem>() : nullptr;
	if (!Clock)
	{
		return;
	}
	bFastTime = !bFastTime;
	const double Dilation = bFastTime ? 60.0 : 1.0;
	Clock->SetTimeDilation(Dilation);
	const FString Suffix = bFastTime ? TEXT("TIME 60x") : TEXT("TIME 1x");
	InteractionHint = InteractionHint.Replace(TEXT("TIME 1x"), *Suffix)
		.Replace(TEXT("TIME 60x"), *Suffix);
	UE_LOG(LogDayTen, Display, TEXT("DayTenPawn: clock time dilation -> %.0fx (1 game day = 3600 game s unchanged)"),
		Dilation);
}

void ADayTenPawn::PollCombatAndCity(APlayerController* PC)
{
	UWorld* WorldPtr = GetWorld();
	if (!WorldPtr)
	{
		return;
	}

	const bool bAttack = PC->IsInputKeyDown(EKeys::LeftMouseButton) ||
		PC->IsInputKeyDown(EKeys::SpaceBar);
	if (bAttack && !bWasAttackPressed)
	{
		if (ADayTenEnemy* Enemy = FindNearestAliveEnemy())
		{
			const bool bKilled = Enemy->ApplyHit(AttackDamage);
			if (bKilled)
			{
				const int32 Level = FMath::Max(0, Enemy->Level);
				UDTAbilityNucleiSubsystem* Nuclei =
					WorldPtr->GetSubsystem<UDTAbilityNucleiSubsystem>();
				// D30: level 0 drops no nucleus; level N drops one L(N) nucleus.
				bool bDropped = false;
				if (Level > 0 && Nuclei)
				{
					Nuclei->AddStock(Level, 1);
					bDropped = true;
				}
				UDTGrowthSubsystem* Growth = WorldPtr->GetSubsystem<UDTGrowthSubsystem>();
				if (Growth && !Growth->FindEnemy(Enemy->EntityId))
				{
					Growth->AddEnemy(Enemy->EntityId, EGrowthEntityKind::Zombie, Level);
				}
				UE_LOG(LogDayTen, Display,
					TEXT("DayTenPawn: killed enemy %llu level=%d nucleus=%s"),
					static_cast<unsigned long long>(Enemy->EntityId.Value), Level,
					bDropped ? *FString::Printf(TEXT("L(%d)+1"), Level) : TEXT("NONE"));
				InteractionHint = bDropped
					? FString::Printf(TEXT("KILLED L%d | NUCLEUS L(%d)+1"), Level, Level)
					: FString::Printf(TEXT("KILLED L%d | NO NUCLEUS"), Level);
			}
			else
			{
				UE_LOG(LogDayTen, Verbose, TEXT("DayTenPawn: hit enemy %llu HP=%.0f"),
					static_cast<unsigned long long>(Enemy->EntityId.Value), Enemy->HP);
			}
		}
		else
		{
			InteractionHint = TEXT("NO ENEMY IN ATTACK RANGE");
		}
	}
	bWasAttackPressed = bAttack;

	const bool bR = PC->IsInputKeyDown(EKeys::R);
	if (bR && !bWasRPressed)
	{
		FName SiteName = NAME_None;
		AActor* SiteActor = FindNearestSite(SiteName);
		UDTCitySubsystem* City = WorldPtr->GetSubsystem<UDTCitySubsystem>();
		if (SiteActor && City && SiteName != NAME_None)
		{
			float CurrentProgress = 0.0f;
			for (const FSiteRecord& Record : City->GetCityState().Sites)
			{
				if (Record.SiteName == SiteName)
				{
					CurrentProgress = Record.RebuildProgress;
					break;
				}
			}
			const float NextProgress = FMath::Clamp(CurrentProgress + 0.25f, 0.0f, 1.0f);
			if (City->SetSiteRebuildProgress(SiteName, NextProgress))
			{
				UE_LOG(LogDayTen, Display,
					TEXT("DayTenPawn: rebuilt %s progress %.2f -> %.2f"),
					*SiteName.ToString(), CurrentProgress, NextProgress);
				InteractionHint = FString::Printf(TEXT("REBUILD %s %.0f%%"),
					*SiteName.ToString(), NextProgress * 100.0f);
			}
		}
		else
		{
			InteractionHint = TEXT("NO SITE IN REBUILD RANGE");
		}
	}
	bWasRPressed = bR;

	const bool bT = PC->IsInputKeyDown(EKeys::T);
	if (bT && !bWasTPressed)
	{
		ToggleTimeDilation();
	}
	bWasTPressed = bT;
}

void ADayTenPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}

	float Forward = 0.0f;
	float Right = 0.0f;
	if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up))
	{
		Forward += 1.0f;
	}
	if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down))
	{
		Forward -= 1.0f;
	}
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right))
	{
		Right += 1.0f;
	}
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left))
	{
		Right -= 1.0f;
	}

	const FRotator YawRotation(0.0f, PC->GetControlRotation().Yaw, 0.0f);
	const FVector MoveDir =
		FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X) * Forward +
		FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y) * Right;
	if (!MoveDir.IsNearlyZero())
	{
		AddActorWorldOffset(MoveDir.GetSafeNormal() * MoveSpeedCmPerSec * DeltaSeconds, true);
	}

	float MouseDX = 0.0f;
	float MouseDY = 0.0f;
	PC->GetInputMouseDelta(MouseDX, MouseDY);
	if (!FMath::IsNearlyZero(MouseDX) || !FMath::IsNearlyZero(MouseDY))
	{
		AddControllerYawInput(MouseDX);
		AddControllerPitchInput(-MouseDY);
	}

	PollInteraction(PC);
	PollCombatAndCity(PC);
}
