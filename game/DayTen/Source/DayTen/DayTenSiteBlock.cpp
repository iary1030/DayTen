#include "DayTenSiteBlock.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADayTenSiteBlock::ADayTenSiteBlock()
{
	BlockMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlockMesh"));
	RootComponent = BlockMesh;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> EngineCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (EngineCube.Succeeded())
	{
		BlockMesh->SetStaticMesh(EngineCube.Object);
	}
	BlockMesh->SetCollisionProfileName(TEXT("BlockAll"));
}
