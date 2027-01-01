#include "DayTenGameMode.h"

#include "GameFramework/SpectatorPawn.h"

ADayTenGameMode::ADayTenGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
}
