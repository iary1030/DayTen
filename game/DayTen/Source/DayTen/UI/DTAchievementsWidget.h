#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DTAchievementsWidget.generated.h"

class UCanvasPanel;
class UTextBlock;
struct FMetaSlot;

/**
 * Read-only achievements panel (SYS-11). Dynamic UMG tree, ASCII header and
 * category lines, Explicit/Vague/Hidden locked presentation, no HEX, no IF
 * and no gameplay state owned by the widget.
 */
UCLASS()
class DAYTEN_API UDTAchievementsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;

	void SetMeta(const FMetaSlot& Meta);

	const FString& GetHeaderLine() const { return HeaderLine; }
	const FString& GetAsciiLine() const { return AsciiLine; }
	const FString& GetCategoryLine() const { return CategoryLine; }
	const FString& GetBodyLine() const { return BodyLine; }

private:
	void BuildWidgetTree();
	void PushLines();

	FString HeaderLine = TEXT("ACHIEVEMENTS 0/36");
	FString AsciiLine;
	FString CategoryLine;
	FString BodyLine;
	FString PromptLine = TEXT("[C] OR [ESC] CLOSE");

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeaderText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CategoryText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BodyText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AsciiText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptText;
};
