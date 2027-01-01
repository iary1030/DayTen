#include "DayTenGameMode.h"

#include "Blueprint/UserWidget.h"
#include "DayTenPawn.h"
#include "DayTenSiteBlock.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "UI/DTMainHudWidget.h"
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
#if WITH_EDITOR
		Block->SetActorLabel(Label.ToString());
#endif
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

		ActiveHud = CreateWidget<UDTMainHudWidget>(World, UDTMainHudWidget::StaticClass());
		if (ActiveHud)
		{
			ActiveHud->AddToViewport();
			UE_LOG(LogDayTen, Display, TEXT("S1 HUD added to viewport (IF: %s | %s | %s)"),
				*ActiveHud->GetDisasterLine(), *ActiveHud->GetCityLine(), *ActiveHud->GetHordeLine());
		}
		else
		{
			UE_LOG(LogDayTen, Error, TEXT("S1 HUD CreateWidget failed"));
		}
	}
}
