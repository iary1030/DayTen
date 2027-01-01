#include "DayTenPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Core/Space/DTSpaceSubsystem.h"
#include "DayTen.h"
#include "Gameplay/DayTenLootItem.h"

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
	ADayTenLootItem* Nearest = FindNearestTouchable();

	if (Nearest)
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
		if (!Nearest || !Space)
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
}
