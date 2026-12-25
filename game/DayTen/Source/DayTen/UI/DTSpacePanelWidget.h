#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "../FND/Contracts/FNDContractsSubsystem.h"
#include "DTUiTypes.h"
#include "DTSpacePanelWidget.generated.h"

/**
 * S3 dual-space panel skeleton. Reads IF-4 only through the contracts delegate;
 * it never decides whether time is stopped, nor computes growth or capacity.
 * Forbidden space renders static (shape + text + number, zero VFX, no new hue).
 */
UCLASS()
class DAYTEN_API UDTSpacePanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	const FString& GetForbiddenLine() const { return ForbiddenLine; }
	const FString& GetSpringLine() const { return SpringLine; }
	const FString& GetSpaceLevelLine() const { return SpaceLevelLine; }

private:
	void HandleIF4Changed(const FIF4SpaceState& Snapshot);

	FDelegateHandle IF4Handle;
	TWeakObjectPtr<UFNDContractsSubsystem> Contracts;
	FIF4SpaceState LastSpace;

	FString ForbiddenLine;
	FString SpringLine;
	FString SpaceLevelLine;
};
