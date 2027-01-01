#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DayTenSiteBlock.generated.h"

class UStaticMeshComponent;

/**
 * Minimal placeholder block for the playable slice map. Uses the engine
 * BasicShapes/Cube mesh assigned in the constructor (no custom art, no HEX).
 * No gameplay state, no IF writes.
 */
UCLASS()
class DAYTEN_API ADayTenSiteBlock : public AActor
{
	GENERATED_BODY()

public:
	ADayTenSiteBlock();

private:
	UPROPERTY(VisibleAnywhere, Category = "DayTen|Slice")
	TObjectPtr<UStaticMeshComponent> BlockMesh;
};
