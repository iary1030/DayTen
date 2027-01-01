#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "DTUiTypes.h"
#include "DTMainHudWidget.generated.h"

class UCanvasPanel;
class UTextBlock;

/**
 * S1 main HUD. Dynamically builds an ASCII-only UMG tree (four T1 corners,
 * top T3 warning, bottom T2 single objective) from IF-1/IF-2/IF-3 snapshots
 * plus a read-only survival view. No colour/HEX, no hardcoded day/phase,
 * no gameplay state owned by the widget.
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

	const FString& GetDisasterLine() const { return DisasterLine; }
	const FString& GetSurvivalLine() const { return SurvivalLine; }
	const FString& GetCityLine() const { return CityLine; }
	const FString& GetHordeLine() const { return HordeLine; }
	const FString& GetWarningLine() const { return WarningLine; }
	const FString& GetObjectiveLine() const { return ObjectiveLine; }

private:
	void BuildWidgetTree();
	void PushLinesToTextBlocks();
	void HandleIF1Changed(const FIF1HordeState& Snapshot);
	void HandleIF2Changed(const FIF2DisasterState& Snapshot);
	void HandleIF3Changed(const FIF3CityState& Snapshot);
	void RefreshSurvivalLine();
	void RefreshCityLine();
	void RefreshHordeLine();
	void RefreshWarningLine();
	void RefreshObjectiveLine();

	FDelegateHandle IF1Handle;
	FDelegateHandle IF2Handle;
	FDelegateHandle IF3Handle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;

	FDTReadOnlySurvivalView SurvivalView;
	FIF1HordeState LastHorde;
	FIF2DisasterState LastDisaster;
	FIF3CityState LastCity;

	FString DisasterLine;
	FString SurvivalLine;
	FString CityLine;
	FString HordeLine;
	FString WarningLine;
	FString ObjectiveLine;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TopWarningText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TopLeftText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TopRightText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BottomLeftText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BottomRightText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BottomObjectiveText;
};
