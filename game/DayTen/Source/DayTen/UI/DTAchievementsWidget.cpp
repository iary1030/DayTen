#include "DTAchievementsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "../Core/Achievements/DTAchievementsLogic.h"
#include "../Core/MetaPersistence/DTMetaPersistenceTypes.h"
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
		Text->SetWrapTextAt(1100.0f);
		return Text;
	}
}

void UDTAchievementsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BuildWidgetTree();
	PushLines();
	UE_LOG(LogDayTen, Display, TEXT("S1 ACHIEVEMENTS panel presented: %s | %s"),
		*HeaderLine, *AsciiLine);
}

void UDTAchievementsWidget::BuildWidgetTree()
{
	if (!WidgetTree) { return; }
	WidgetTree->RootWidget = nullptr;
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(
		UCanvasPanel::StaticClass(), TEXT("AchievementsRootCanvas"));
	WidgetTree->RootWidget = RootCanvas;

	HeaderText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("AchHeader"), 60.0f);
	CategoryText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("AchCategories"), 110.0f);
	BodyText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("AchBody"), 160.0f);
	AsciiText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("AchAscii"), 640.0f);
	PromptText = MakeCenteredText(WidgetTree, RootCanvas, TEXT("AchPrompt"), 690.0f);
	PushLines();
}

void UDTAchievementsWidget::PushLines()
{
	if (HeaderText)   { HeaderText->SetText(FText::FromString(HeaderLine)); }
	if (CategoryText) { CategoryText->SetText(FText::FromString(CategoryLine)); }
	if (BodyText)     { BodyText->SetText(FText::FromString(BodyLine)); }
	if (AsciiText)    { AsciiText->SetText(FText::FromString(AsciiLine)); }
	if (PromptText)   { PromptText->SetText(FText::FromString(PromptLine)); }
}

void UDTAchievementsWidget::SetMeta(const FMetaSlot& Meta)
{
	using namespace DTAchievementsLogic;
	HeaderLine = FString::Printf(TEXT("ACHIEVEMENTS %d/%d | EXPLICIT/VAGUE/HIDDEN"),
		Meta.Achievements.Num(), Count());

	TArray<FString> CategoryParts;
	for (int32 Index = 0; Index < CategoryCount; ++Index)
	{
		const ECategory Category = static_cast<ECategory>(Index);
		int32 Unlocked = 0;
		for (const FAchievementDef& Def : AllAchievements())
		{
			if (Def.Category == Category && IsUnlocked(Meta, Def.Id)) { ++Unlocked; }
		}
		CategoryParts.Add(FString::Printf(TEXT("%s %d/%d"),
			DTAchievementsLogic::CategoryName(Category),
			Unlocked, DTAchievementsLogic::CountForCategory(Category)));
	}
	CategoryLine = FString::Join(CategoryParts, TEXT(" | "));

	TArray<FString> Lines;
	for (const FAchievementDef& Def : AllAchievements())
	{
		Lines.Add(FormatPanelLine(Def, Meta));
	}
	BodyLine = FString::Join(Lines, TEXT("\n"));
	AsciiLine = BuildAsciiPanelLine(Meta);
	PushLines();
}
