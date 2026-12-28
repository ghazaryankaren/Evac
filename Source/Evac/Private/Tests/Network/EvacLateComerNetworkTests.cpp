#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "Characters/EvacEnemyCharacter.h"
#include "Combat/EvacRagdollComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Vehicle/EvacRamBarrier.h"
#include "Vehicle/EvacVehicle.h"
#include "World/EvacPushable.h"

namespace EvacLateComerNetworkTests
{
	const TCHAR* const DumpsterPath = TEXT("/Game/Evac/Environment/BP_Dumpster.BP_Dumpster_C");
	const TCHAR* const PanelPath = TEXT("/Game/CityKitBR_V4/Meshes/Props_Construction/SM_TapumeWall_A.SM_TapumeWall_A");

	/** An empty corner of the gym, cm. */
	const FVector2D Spot(-1500.0, 1500.0);

	/** From the middle of the vehicle to what it runs into, cm. */
	constexpr double ObstacleDistance = 500.0;

	/** Cm/s, 36 km/h. */
	constexpr double RamSpeed = 1000.0;

	/** What fell has come to rest on the server by then, game time, s. */
	constexpr double RestSeconds = 7.0;

	/** The largest distance between the resting places on the two machines, cm. */
	constexpr double RestGap = 10.0;

	/** A panel whose up vector is lower than this lies on the ground. */
	constexpr double LyingUp = 0.5;
}

/**
 * The guest's machine first gets an actor after everything has happened to it, as for a player who joins later or comes back into
 * range. What fell long ago has to lie there and not fall again.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(LateComer, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UClass> EnemyClass;
	TStrongObjectPtr<UClass> DumpsterClass;
	TStrongObjectPtr<UStaticMesh> PanelMesh;

	TWeakObjectPtr<AEvacEnemyCharacter> ServerEnemy;
	TWeakObjectPtr<AEvacVehicle> ServerVehicle;
	TWeakObjectPtr<AActor> ServerThing;

	/** The server's world time of the event, s. */
	double HappenedAt = 0.0;

	bool bSeenFalling = false;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		EnemyClass.Reset(LoadClass<AEvacEnemyCharacter>(nullptr, EnemyClassPath));
		DumpsterClass.Reset(LoadClass<AEvacPushable>(nullptr, EvacLateComerNetworkTests::DumpsterPath));
		PanelMesh.Reset(LoadObject<UStaticMesh>(nullptr, EvacLateComerNetworkTests::PanelPath));
		ASSERT_THAT(IsNotNull(EnemyClass.Get()));
		ASSERT_THAT(IsNotNull(DumpsterClass.Get()));
		ASSERT_THAT(IsNotNull(PanelMesh.Get()));
	}

	TEST_METHOD(DeadEnemyIsNotSeenFalling)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("An enemy that the guest does not know dies"), [this](FState& State)
			{
				KillUnknownEnemy(State);
			})
			.UntilServer(TEXT("It lies still"), [this](FState& State)
			{
				return IsLongAgo(State) && ServerEnemy.IsValid() && !ServerEnemy->GetRagdoll()->IsRagdolling();
			})
			.ThenServer(TEXT("The guest gets it"), [this](FState& State)
			{
				Reveal(ServerEnemy.Get());
			})
			.UntilGuest(TEXT("The guest sees it lie"), [this](FState& State)
			{
				return IsSeenLying(FindCopy(State.World, ServerEnemy));
			})
			.ThenGuest(TEXT("And never saw it fall"), [this](FState& State)
			{
				ASSERT_THAT(IsFalse(bSeenFalling, TEXT("The body fell again before the guest's eyes")));
			});
	}

	TEST_METHOD(KnockedDumpsterLiesWhereServerHasIt)
	{
		RamUnknown([this](UWorld* World, const FTransform& Place) -> AActor*
		{
			return World->SpawnActor<AEvacPushable>(DumpsterClass.Get(), Place);
		});
		Network.UntilGuest(TEXT("On the guest's machine it lies in the same place at once"), [this](FState& State)
		{
			return HasArrived(State);
		});
		Network.ThenGuest(TEXT("And does not fly"), [this](FState& State)
		{
			CheckDumpster(FindCopy(State.World, ServerThing));
		});
	}

	TEST_METHOD(BrokenFenceLies)
	{
		// In the game the fence stands in the level with its panels set. A spawned one gets them on each machine before it is built.
		Network
			.ThenServer(TEXT("Panels for the server's fence"), [this](FState& State)
			{
				GivePanelsToFences(State.World);
			})
			.ThenGuest(TEXT("Panels for the guest's fence"), [this](FState& State)
			{
				GivePanelsToFences(State.World);
			});
		RamUnknown([](UWorld* World, const FTransform& Place) -> AActor*
		{
			return World->SpawnActor<AEvacRamBarrier>(AEvacRamBarrier::StaticClass(), Place);
		});
		Network.UntilGuest(TEXT("On the guest's machine its panels lie at once"), [this](FState& State)
		{
			return HasArrived(State);
		});
		Network.ThenGuest(TEXT("And do not fall"), [this](FState& State)
		{
			CheckPanels(FindCopy(State.World, ServerThing));
		});
	}

	/** With this flag the server sends an actor without an owner to nobody. */
	static void Conceal(AActor* Actor)
	{
		Actor->bOnlyRelevantToOwner = true;
	}

	static void Reveal(AActor* Actor)
	{
		if (IsValid(Actor))
		{
			Actor->bOnlyRelevantToOwner = false;
			Actor->ForceNetUpdate();
		}
	}

	/** On the guest's machine. */
	bool HasArrived(const FState& State) const
	{
		const AActor* Copy = FindCopy(State.World, ServerThing);
		return IsValid(Copy) && Copy->HasActorBegunPlay();
	}

	bool IsLongAgo(const FState& State) const
	{
		return State.World->GetTimeSeconds() > HappenedAt + EvacLateComerNetworkTests::RestSeconds;
	}

	void KillUnknownEnemy(const FState& State)
	{
		const FVector Location(EvacLateComerNetworkTests::Spot, ServerHost->GetActorLocation().Z);
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ServerEnemy = State.World->SpawnActor<AEvacEnemyCharacter>(EnemyClass.Get(), FTransform(Location), SpawnParams);
		ASSERT_THAT(IsTrue(ServerEnemy.IsValid(), TEXT("No enemy")));
		Conceal(ServerEnemy.Get());
		ASSERT_THAT(IsTrue(HitDeadly(ServerEnemy.Get()), TEXT("The enemy took no damage")));
		HappenedAt = State.World->GetTimeSeconds();
	}

	/** Polled every frame. Also notes a body that falls in sight. */
	bool IsSeenLying(const AEvacEnemyCharacter* Copy)
	{
		if (!IsValid(Copy) || !Copy->HasActorBegunPlay())
		{
			return false;
		}
		const bool bFalls = Copy->GetRagdoll()->IsRagdolling();
		bSeenFalling |= bFalls && !Copy->IsHidden();
		return !bFalls && !Copy->IsHidden() && Copy->GetRagdoll()->IsShowingRestPose();
	}

	/** Spawn runs on the server and gets a place on the floor. The vehicle runs into what it returns, unknown to the guest. */
	void RamUnknown(TFunction<AActor*(UWorld*, const FTransform&)> Spawn)
	{
		FindSurvivors();
		Network
			.UntilServer(TEXT("The vehicle stands on the server"), [this](FState& State)
			{
				ServerVehicle = FindOnly<AEvacVehicle>(State);
				return StandsOnWheels(State, ServerVehicle.Get());
			})
			.ThenServer(TEXT("It runs into something that the guest does not know"), [this, Spawn](FState& State)
			{
				Ram(State, Spawn);
			})
			.UntilServer(TEXT("What fell lies"), [this](FState& State)
			{
				return IsLongAgo(State);
			})
			.ThenServer(TEXT("The guest gets it"), [this](FState& State)
			{
				Reveal(ServerThing.Get());
			});
	}

	void Ram(const FState& State, const TFunction<AActor*(UWorld*, const FTransform&)>& Spawn)
	{
		const FVector Forward = ServerVehicle->GetActorForwardVector().GetSafeNormal2D();
		FVector Place = ServerVehicle->GetActorLocation() + Forward * EvacLateComerNetworkTests::ObstacleDistance;
		Place.Z = ServerHost->GetActorLocation().Z - ServerHost->GetSimpleCollisionHalfHeight();
		ServerThing = Spawn(State.World, FTransform(Forward.Rotation(), Place));
		ASSERT_THAT(IsTrue(ServerThing.IsValid(), TEXT("Nothing to run into")));
		Conceal(ServerThing.Get());
		ServerVehicle->GetMesh()->SetPhysicsLinearVelocity(Forward * EvacLateComerNetworkTests::RamSpeed);
		HappenedAt = State.World->GetTimeSeconds();
	}

	void CheckDumpster(const AActor* Copy)
	{
		const UStaticMeshComponent* Body = Copy->FindComponentByClass<UStaticMeshComponent>();
		const UStaticMeshComponent* ServerBody = ServerThing->FindComponentByClass<UStaticMeshComponent>();
		ASSERT_THAT(IsTrue(IsValid(Body) && IsValid(ServerBody)));
		const bool bKnocked = ServerBody->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
		ASSERT_THAT(IsTrue(bKnocked, TEXT("The dumpster was not knocked aside on the server")));
		const double Gap = FVector::Dist(Body->GetComponentLocation(), ServerBody->GetComponentLocation());
		ASSERT_THAT(IsFalse(Body->IsSimulatingPhysics(), TEXT("The dumpster flies again on the guest's machine")));
		ASSERT_THAT(IsTrue(Gap < EvacLateComerNetworkTests::RestGap, FString::Printf(TEXT("It lies %.0f cm away"), Gap)));
	}

	void CheckPanels(const AActor* Copy)
	{
		ASSERT_THAT(IsTrue(CastChecked<AEvacRamBarrier>(ServerThing.Get())->IsBroken(), TEXT("The fence stands on the server")));
		TInlineComponentArray<UStaticMeshComponent*> Panels(Copy);
		ASSERT_THAT(IsTrue(Panels.Num() > 0, TEXT("The fence has no panels")));
		for (const UStaticMeshComponent* Panel : Panels)
		{
			ASSERT_THAT(IsFalse(Panel->IsSimulatingPhysics(), TEXT("A panel falls again on the guest's machine")));
			ASSERT_THAT(IsTrue(Panel->GetUpVector().Z < EvacLateComerNetworkTests::LyingUp, TEXT("A panel stands on the guest's machine")));
		}
	}

	void GivePanelsToFences(const UWorld* World)
	{
		UStaticMesh* const Mesh = PanelMesh.Get();
		World->AddOnActorPreSpawnInitialization(FOnActorSpawned::FDelegate::CreateWeakLambda(Mesh, [Mesh](AActor* Actor)
		{
			const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(AEvacRamBarrier::StaticClass(), TEXT("PanelMesh"));
			if (Property != nullptr && IsValid(Cast<AEvacRamBarrier>(Actor)))
			{
				Property->SetObjectPropertyValue_InContainer(Actor, Mesh);
			}
		}));
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
