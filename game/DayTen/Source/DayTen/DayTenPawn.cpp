#include "DayTenPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "DayTen.h"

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

	UE_LOG(LogDayTen, Display, TEXT("DayTenPawn ready (WASD/arrows move, mouse look)"));
}

void ADayTenPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	// Movement and mouse look are polled from the PlayerController in Tick so
	// both legacy and EnhancedInputComponent configurations work without
	// introducing InputAction/InputMappingContext assets in this slice.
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
}
