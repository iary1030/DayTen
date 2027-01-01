#include "DayTenLootItem.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADayTenLootItem::ADayTenLootItem()
{
	Tags.Add(FName(TEXT("DayTenLootItem")));

	ItemMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ItemMesh"));
	RootComponent = ItemMesh;
	ItemMesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> EngineCube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (EngineCube.Succeeded())
	{
		ItemMesh->SetStaticMesh(EngineCube.Object);
	}
}

void ADayTenLootItem::SetStoredInForbidden()
{
	bStored = true;
	bForbiddenStored = true;
	bSpringStored = false;
	SetActorHiddenInGame(true);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADayTenLootItem::SetStoredInSpring()
{
	bStored = true;
	bSpringStored = true;
	bForbiddenStored = false;
	SetActorHiddenInGame(true);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void ADayTenLootItem::RestoreToWorld()
{
	bStored = false;
	bForbiddenStored = false;
	bSpringStored = false;
	SetActorHiddenInGame(false);
	ItemMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
}

void ADayTenLootItem::MarkMindExtracted()
{
	bStored = false;
	bSpringStored = false;
	bMindExtracted = true;
}
