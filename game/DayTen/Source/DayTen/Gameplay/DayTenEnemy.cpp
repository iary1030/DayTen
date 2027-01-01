#include "DayTenEnemy.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ADayTenEnemy::ADayTenEnemy()
{
	Tags.Add(FName(TEXT("DayTenEnemy")));

	EnemyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EnemyMesh"));
	RootComponent = EnemyMesh;
	EnemyMesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> EngineSphere(
		TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (EngineSphere.Succeeded())
	{
		EnemyMesh->SetStaticMesh(EngineSphere.Object);
	}
}

bool ADayTenEnemy::ApplyHit(float Damage)
{
	if (!bAlive || Damage <= 0.0f)
	{
		return false;
	}
	HP = FMath::Max(0.0f, HP - Damage);
	if (HP > 0.0f)
	{
		return false;
	}
	bAlive = false;
	SetActorHiddenInGame(true);
	EnemyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return true;
}
