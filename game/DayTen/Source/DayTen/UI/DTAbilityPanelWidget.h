#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "../FND/DataConfig/FNDDataConfigSubsystem.h"
#include "DTUiTypes.h"
#include "DTAbilityPanelWidget.generated.h"

/**
 * S2 ability / nuclei panel skeleton. Read-only consumer of IF-6 through the
 * contracts delegate. Body and primer are shown on separate rows with their
 * real D47 threshold and source hint; no fake progress, no "unlimited upgrade"
 * wording, no HEX and no new functional hue.
 */
UCLASS()
class DAYTEN_API UDTAbilityPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	const FString& GetAbilitiesLine() const { return AbilitiesLine; }
	const FString& GetBodyCostLine() const { return BodyCostLine; }
	const FString& GetPrimerCostLine() const { return PrimerCostLine; }
	const FString& GetSourceLine() const { return SourceLine; }
	const FString& GetStockLine() const { return StockLine; }
	const FString& GetRaidLine() const { return RaidLine; }

private:
	void HandleIF6Changed(const FIF6View& View);
	void RefreshFromView(const FIF6View& View);

	FDelegateHandle IF6Handle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	TWeakObjectPtr<UFNDDataConfigSubsystem> Config;

	FString AbilitiesLine;
	FString BodyCostLine;
	FString PrimerCostLine;
	FString SourceLine;
	FString StockLine;
	FString RaidLine;
};
