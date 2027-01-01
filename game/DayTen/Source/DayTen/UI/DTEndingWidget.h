#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DTEndingWidget.generated.h"

class UCanvasPanel;
class UTextBlock;

/**
 * S8 ending presentation: dynamic UMG tree showing the resolved ending ID,
 * GDD-verbatim Chinese snarky text, an ASCII fallback line and the read-only
 * ending codex. Pure presenter; writes no gameplay or IF state.
 */
UCLASS()
class DAYTEN_API UDTEndingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	void SetEnding(const FString& EndId, const FString& CauseTag, int32 Day,
		const FString& SnapshotLine, const TArray<FString>& EndingsSeen);
	void SetVictory(int32 Day, const TArray<FString>& EndingsSeen);

	const FString& GetEndingLine() const { return EndingLine; }
	const FString& GetTextLine() const { return TextLine; }
	const FString& GetAsciiFallbackLine() const { return AsciiFallbackLine; }
	const FString& GetCodexLine() const { return CodexLine; }
	const FString& GetPromptLine() const { return PromptLine; }

private:
	void BuildWidgetTree();
	void PushLines();

	FString EndingLine = TEXT("S8 ENDING");
	FString TextLine;
	FString AsciiFallbackLine;
	FString CodexLine = TEXT("CODEX 0/15 ???");
	FString PromptLine = TEXT("[ENTER] RESTART");

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EndingIdText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SnarkText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FallbackText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CodexText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptText;
};
