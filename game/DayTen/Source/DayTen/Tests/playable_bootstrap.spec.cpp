#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Subsystems/WorldSubsystem.h"

#include "../DayTenGameMode.h"
#include "../DayTenPawn.h"
#include "../DayTenSiteBlock.h"
#include "../Core/City/DTCitySubsystem.h"
#include "../Core/Disaster/DTDisasterSubsystem.h"
#include "../Core/Horde/DTHordeSubsystem.h"
#include "../FND/Clock/FNDClockSubsystem.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "../UI/DTMainHudWidget.h"

#if WITH_AUTOMATION_WORKER

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDayTenPlayableBootstrapTest,
	TEXT("DayTen.Playable.BootstrapSmoke"),
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter);

bool FDayTenPlayableBootstrapTest::RunTest(const FString& Parameters)
{
	const ADayTenGameMode* GameModeCdo = GetDefault<ADayTenGameMode>();
	TestNotNull(TEXT("DayTenGameMode CDO exists"), GameModeCdo);
	if (!GameModeCdo)
	{
		return false;
	}
	TestTrue(TEXT("GameMode spawns DayTenPawn"),
		GameModeCdo->DefaultPawnClass == ADayTenPawn::StaticClass());
	TestTrue(TEXT("GameMode uses base PlayerController"),
		GameModeCdo->PlayerControllerClass == APlayerController::StaticClass());

	TestNotNull(TEXT("DayTenPawn class is registered"), ADayTenPawn::StaticClass());
	TestNotNull(TEXT("DayTenSiteBlock class is registered"), ADayTenSiteBlock::StaticClass());
	TestTrue(TEXT("S1 HUD derives from UUserWidget"),
		UDTMainHudWidget::StaticClass() &&
		UDTMainHudWidget::StaticClass()->IsChildOf(UUserWidget::StaticClass()));

	// UWorldSubsystem::DoesSupportWorldType is protected; the real Game-world
	// creation and IF publication path is asserted by the bare-exe smoke log.
	TestTrue(TEXT("Clock system is a WorldSubsystem"),
		UFNDClockSubsystem::StaticClass() &&
		UFNDClockSubsystem::StaticClass()->IsChildOf(UWorldSubsystem::StaticClass()));
	TestTrue(TEXT("Contracts system is a WorldSubsystem"),
		UFNDContractsSubsystem::StaticClass() &&
		UFNDContractsSubsystem::StaticClass()->IsChildOf(UWorldSubsystem::StaticClass()));
	TestTrue(TEXT("Disaster system is a WorldSubsystem"),
		UDTDisasterSubsystem::StaticClass() &&
		UDTDisasterSubsystem::StaticClass()->IsChildOf(UWorldSubsystem::StaticClass()));
	TestTrue(TEXT("City system is a WorldSubsystem"),
		UDTCitySubsystem::StaticClass() &&
		UDTCitySubsystem::StaticClass()->IsChildOf(UWorldSubsystem::StaticClass()));
	TestTrue(TEXT("Horde system is a WorldSubsystem"),
		UDTHordeSubsystem::StaticClass() &&
		UDTHordeSubsystem::StaticClass()->IsChildOf(UWorldSubsystem::StaticClass()));

	TestTrue(TEXT("IF-1..IF-3 publishing chain keeps frozen producer names"),
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF1_Horde, IFExpectedProducer(EIFKind::IF1_Horde)) &&
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF2_Disaster, IFExpectedProducer(EIFKind::IF2_Disaster)) &&
		UFNDContractsSubsystem::IsProducerValid(EIFKind::IF3_City, IFExpectedProducer(EIFKind::IF3_City)));
	return true;
}

#endif // WITH_AUTOMATION_WORKER
