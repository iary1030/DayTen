#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "DTUiTypes.h"
#include "DTMainHudWidget.generated.h"

/**
 * S1 main HUD skeleton. Reads IF-2 (disaster / clock) through the contracts
 * delegate and a read-only survival view supplied by a presenter. It never
 * computes a game day, remaining time, or space state itself and holds no
 * gameplay state of its own. No colour or HEX is used: text + number + shape.
 */
UCLASS()
class DAYTEN_API UDTMainHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	/** Presenter pushes the six D45 values; the widget only renders them. */
	void SetReadOnlySurvivalView(const FDTReadOnlySurvivalView& InView);

	/** Multi-channel lines for future UMG TextBlock bindings. */
	const FString& GetDisasterLine() const { return DisasterLine; }
	const FString& GetSurvivalLine() const { return SurvivalLine; }
	const FString& GetCityLine() const { return CityLine; }

private:
	void HandleIF2Changed(const FIF2DisasterState& Snapshot);
	void HandleIF3Changed(const FIF3CityState& Snapshot);
	void RefreshSurvivalLine();
	void RefreshCityLine();

	FDelegateHandle IF2Handle;
	FDelegateHandle IF3Handle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;

	FDTReadOnlySurvivalView SurvivalView;
	FIF2DisasterState LastDisaster;
	FIF3CityState LastCity;

	FString DisasterLine;
	FString SurvivalLine;
	FString CityLine;
};
