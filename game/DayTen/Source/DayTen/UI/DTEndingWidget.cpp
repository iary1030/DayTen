#include "DTEndingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "../Core/Endings/DTEndingsLogic.h"
#include "../DayTen.h"

namespace
{
	UTextBlock* MakeCenteredText(UWidgetTree* Tree, UCanvasPanel* Canvas,
		const FName& Name, float YOffset)
	{
		UTextBlock* Text = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Text);
		Slot->SetAnchors(FAnchors(0.5f, 0.0f, 0.5f, 0.0f));
		Slot->SetAlignment(FVector2D(0.5f, 0.0f));
		Slot->SetPosition(FVector2D(0.0f, YOffset));
		Slot->SetAutoSize(true);
		// Multi-line Chinese snark needs wrapping and a generous width.
		Text->SetWrapTextAt(960.0f);
		return Text;
	}
}

void UDTEndingWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BuildWidgetTree();
	PushLines();
	UE_LOG(LogDayTen, Display, TEXT("S8 ENDING presented: %s | %s | %s"),
		*EndingLine, *AsciiFallbackLine, *CodexLine);
}

void UDTEndingWidget::BuildWidgetTree()
{
	if (!WidgetTree) { return; }
	WidgetTree->RootWidget = nullptr;
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("S8RootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	EndingIdText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("S8EndingId"), 140.0f);
	SnarkText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("S8SnarkText"), 210.0f);
	FallbackText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("S8AsciiFallback"), 380.0f);
	CodexText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("S8Codex"), 440.0f);
	PromptText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("S8Prompt"), 510.0f);
	PushLines();
}

void UDTEndingWidget::PushLines()
{
	if (EndingIdText)   { EndingIdText->SetText(FText::FromString(EndingLine)); }
	if (SnarkText)      { SnarkText->SetText(FText::FromString(TextLine)); }
	if (FallbackText)   { FallbackText->SetText(FText::FromString(AsciiFallbackLine)); }
	if (CodexText)      { CodexText->SetText(FText::FromString(CodexLine)); }
	if (PromptText)     { PromptText->SetText(FText::FromString(PromptLine)); }
}

void UDTEndingWidget::SetEnding(const FString& EndId, const FString& CauseTag,
	int32 Day, const FString& SnapshotLine, const TArray<FString>& EndingsSeen)
{
	EndingLine = FString::Printf(TEXT("S8 ENDING %s  |  %s  |  DAY %d"),
		*EndId, *CauseTag, Day);
	TextLine = DTEndingsLogic::TextForEnding(EndId);
	AsciiFallbackLine = FString::Printf(TEXT("ENDING %s | CAUSE %s | DAY %d%s"),
		*EndId, *CauseTag, Day,
		SnapshotLine.IsEmpty() ? TEXT("") : *(TEXT(" | ") + SnapshotLine));
	CodexLine = DTEndingsLogic::BuildAsciiCodexLine(EndingsSeen);
	PromptLine = TEXT("[ENTER] RESTART");
	PushLines();
}

void UDTEndingWidget::SetVictory(int32 Day, const TArray<FString>& EndingsSeen)
{
	EndingLine = FString::Printf(TEXT("S8 VICTORY  |  RECOVERED DAY %d"), Day);
	TextLine = TEXT("云湖城已全图收复，你终于把城市从废墟里拉了回来。");
	AsciiFallbackLine = FString::Printf(TEXT("VICTORY | FULL MAP RECOVERED | DAY %d"), Day);
	CodexLine = DTEndingsLogic::BuildAsciiCodexLine(EndingsSeen);
	PromptLine = TEXT("[ENTER] RESTART");
	PushLines();
}
