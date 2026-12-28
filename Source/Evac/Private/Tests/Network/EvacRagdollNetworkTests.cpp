#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacEnemyCharacter.h"
#include "Combat/EvacRagdollComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/StrongObjectPtr.h"

namespace EvacRagdollNetworkTests
{
	/** An empty corner of the gym, cm. */
	const FVector2D Spot(-1500.0, 1500.0);

	/** Keeps the body moving, cm/s. */
	const FVector Push(0.0, 0.0, 200.0);

	/** Timeout, s, longer than the body may move. */
	constexpr double FreezeSeconds = 20.0;
}

/** A body in motion costs physics on every machine, so an enemy's body may not move for the rest of the match. */
TEST_CLASS_WITH_BASE_AND_FLAGS(Ragdoll, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	TStrongObjectPtr<UClass> EnemyClass;
	TWeakObjectPtr<AEvacEnemyCharacter> ServerEnemy;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		EnemyClass.Reset(LoadClass<AEvacEnemyCharacter>(nullptr, EnemyClassPath));
		ASSERT_THAT(IsNotNull(EnemyClass.Get()));
	}

	TEST_METHOD(RestlessBodyIsFrozen)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("An enemy dies"), [this](FState& State)
			{
				KillEnemy(State.World);
			})
			.UntilServer(TEXT("Its body freezes although it never comes to rest"), [this](FState& State)
			{
				return IsFrozenDespitePush();
			}, EvacRagdollNetworkTests::FreezeSeconds);
	}

	void KillEnemy(UWorld* World)
	{
		const FVector Location(EvacRagdollNetworkTests::Spot, ServerHost->GetActorLocation().Z);
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ServerEnemy = World->SpawnActor<AEvacEnemyCharacter>(EnemyClass.Get(), FTransform(Location), SpawnParams);
		ASSERT_THAT(IsTrue(ServerEnemy.IsValid(), TEXT("No enemy")));
		ASSERT_THAT(IsTrue(HitDeadly(ServerEnemy.Get()), TEXT("The enemy took no damage")));
		ASSERT_THAT(IsTrue(ServerEnemy->GetRagdoll()->IsRagdolling(), TEXT("The body does not fall")));
	}

	/** Polled every frame. */
	bool IsFrozenDespitePush() const
	{
		if (!ServerEnemy.IsValid())
		{
			return false;
		}
		if (!ServerEnemy->GetRagdoll()->IsRagdolling())
		{
			return true;
		}
		ServerEnemy->GetMesh()->SetAllPhysicsLinearVelocity(EvacRagdollNetworkTests::Push);
		return false;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
