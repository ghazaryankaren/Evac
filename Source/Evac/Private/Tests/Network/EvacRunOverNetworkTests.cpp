#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "AI/EvacAIController.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Combat/EvacHealthSet.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/StrongObjectPtr.h"
#include "Vehicle/EvacVehicle.h"

namespace EvacRunOverNetworkTests
{
	/** Cm/s, 36 km/h: fast enough to hit an enemy, who is then looked for 2.4 m ahead of the bumper. */
	constexpr double RamSpeed = 1000.0;

	/** From the bumper, cm. */
	constexpr double WallDistance = 110.0;
	constexpr double EnemyDistance = 180.0;

	/** Half the size of the wall, cm. */
	const FVector WallExtent(10.0, 300.0, 150.0);

	/** Longer than the vehicle takes to reach the enemy and to pass, game time, s. */
	constexpr double PassSeconds = 1.5;

	/** Enough to survive being run over in every frame. */
	constexpr float GreatHealth = 1000000.f;
}

/** Whom the vehicle hits, and how often. All of it happens on the server. */
TEST_CLASS_WITH_BASE_AND_FLAGS(RunOver, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UClass> EnemyClass;

	TWeakObjectPtr<AEvacVehicle> Vehicle;
	TWeakObjectPtr<AEvacEnemyCharacter> Enemy;
	double DriveTime = 0.0;
	float LastHealth = 0.f;
	int32 Blows = 0;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		EnemyClass.Reset(LoadClass<AEvacEnemyCharacter>(nullptr, EnemyClassPath));
		ASSERT_THAT(IsNotNull(EnemyClass.Get()));
	}

	TEST_METHOD(EnemyBehindWallIsNotHit)
	{
		PlaceVehicleAndEnemy();
		Network.ThenServer(TEXT("A wall between them"), [this](FState& State)
		{
			BuildWall(State.World);
		});
		DriveAtEnemy();
		Network.ThenServer(TEXT("The enemy is unhurt"), [this](FState& State)
		{
			ASSERT_THAT(AreEqual(0, Blows, TEXT("The vehicle hit the enemy through the wall")));
		});
	}

	TEST_METHOD(OneTouchIsOneBlow)
	{
		PlaceVehicleAndEnemy();
		DriveAtEnemy();
		Network.ThenServer(TEXT("The enemy was hit once"), [this](FState& State)
		{
			ASSERT_THAT(AreEqual(1, Blows, TEXT("Blows while the vehicle passed")));
		});
	}

	void PlaceVehicleAndEnemy()
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle stands on the server"), [this](FState& State)
			{
				Vehicle = FindOnly<AEvacVehicle>(State);
				return StandsOnWheels(State, Vehicle.Get());
			})
			.ThenServer(TEXT("An enemy right in front of it"), [this](FState& State)
			{
				SpawnEnemy(State.World);
			});
	}

	/** Returns a place on the vehicle's line, that far ahead of its bumper and as high as the middle of a survivor. */
	FVector GetPlaceAhead(const double Distance) const
	{
		const FBoxSphereBounds Body = Vehicle->GetMesh()->CalcLocalBounds();
		const FVector Bumper(Body.Origin.X + Body.BoxExtent.X, Body.Origin.Y, 0.0);
		const FVector Forward = Vehicle->GetActorForwardVector().GetSafeNormal2D();
		FVector Place = Vehicle->GetMesh()->GetComponentTransform().TransformPosition(Bumper) + Forward * Distance;
		Place.Z = ServerHost->GetActorLocation().Z;
		return Place;
	}

	void SpawnEnemy(UWorld* World)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Place(GetPlaceAhead(EvacRunOverNetworkTests::EnemyDistance));
		Enemy = World->SpawnActor<AEvacEnemyCharacter>(EnemyClass.Get(), Place, SpawnParams);
		ASSERT_THAT(IsTrue(Enemy.IsValid(), TEXT("No enemy")));
		if (AEvacAIController* Brain = Cast<AEvacAIController>(Enemy->GetController()))
		{
			Brain->StopThinking();
		}
		UAbilitySystemComponent* Abilities = Enemy->GetAbilitySystemComponent();
		Abilities->SetNumericAttributeBase(UEvacHealthSet::GetMaxHealthAttribute(), EvacRunOverNetworkTests::GreatHealth);
		Abilities->SetNumericAttributeBase(UEvacHealthSet::GetHealthAttribute(), EvacRunOverNetworkTests::GreatHealth);
		LastHealth = Enemy->GetHealthSet()->GetHealth();
	}

	void BuildWall(UWorld* World)
	{
		AActor* Wall = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
		Box->SetBoxExtent(EvacRunOverNetworkTests::WallExtent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Wall->SetRootComponent(Box);
		Box->RegisterComponent();
		const FVector Place = GetPlaceAhead(EvacRunOverNetworkTests::WallDistance);
		Wall->SetActorLocationAndRotation(Place, Vehicle->GetActorForwardVector().Rotation());
	}

	void DriveAtEnemy()
	{
		Network
			.ThenServer(TEXT("The vehicle drives at the enemy"), [this](FState& State)
			{
				Vehicle->GetMesh()->SetPhysicsLinearVelocity(Vehicle->GetActorForwardVector() * EvacRunOverNetworkTests::RamSpeed);
				DriveTime = State.World->GetTimeSeconds();
			})
			.UntilServer(TEXT("It has passed"), [this](FState& State)
			{
				CountBlows();
				return State.World->GetTimeSeconds() > DriveTime + EvacRunOverNetworkTests::PassSeconds;
			});
	}

	/** Polled every frame: each frame in which the enemy lost health is a blow. */
	void CountBlows()
	{
		const float Health = Enemy.IsValid() ? Enemy->GetHealthSet()->GetHealth() : LastHealth;
		if (Health < LastHealth)
		{
			++Blows;
		}
		LastHealth = Health;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
