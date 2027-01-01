#include "DayTenSupplyItem.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADayTenSupplyItem::ADayTenSupplyItem()
{
	Tags.Add(FName(TEXT("DayTenSupplyItem")));

	SupplyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SupplyMesh"));
	RootComponent = SupplyMesh;
	SupplyMesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> EngineCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (EngineCube.Succeeded())
	{
		SupplyMesh->SetStaticMesh(EngineCube.Object);
	}
}

void ADayTenSupplyItem::MarkConsumed()
{
	bConsumed = true;
	SetActorHiddenInGame(true);
	if (SupplyMesh)
	{
		SupplyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}
