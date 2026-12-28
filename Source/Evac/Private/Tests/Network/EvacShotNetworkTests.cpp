#include "Tests/Network/EvacRifleNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AI/EvacAIController.h"
#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Combat/EvacHealthSet.h"
#include "HAL/IConsoleManager.h"

namespace EvacShotNetworkTests
{
	const TCHAR* const EnemyClassPath = TEXT("/Game/Evac/Blueprints/BP_EvacEnemy.BP_EvacEnemy_C");
	const TCHAR* const GunnerPath = TEXT("/Game/Evac/AI/DA_Enemy_Gunner.DA_Enemy_Gunner");

	/** With this variable the shooter's machine reports every shot as a hit on the nearest enemy, whatever its trace met. */
	const TCHAR* const FakeHitsName = TEXT("Evac.Debug.FakeHits");

	/**
	 * In front of the shooter, cm. Far enough for the server to check where the shooter looks, which it does not do for a hit
	 * closer than 3 m. The rifle's first shot from standing spreads up to 2.5 degrees, 26 cm at this distance, which is inside
	 * the enemy's body, 42 cm to each side.
	 */
	constexpr double EnemyDistance = 600.0;

	/**
	 * Beside the enemy, cm: where the guest aims for a fake hit that the server still accepts. The shot's trace passes at least
	 * 73 cm from the center of the body and misses it, and as the server sees it the enemy is 4 degrees off the aim, out of the
	 * 17 that the rifle allows.
	 */
	constexpr double BesideEnemy = 100.0;

	/** How close the camera has to aim at the point, degrees. */
	constexpr float AimTolerance = 0.3f;

	/**
	 * How close the server's copy of the guest's view has to be, degrees. The view is compressed when it is sent with the moves.
	 */
	constexpr float ServerAimTolerance = 1.f;

	/** How long the guest's machine loses everything it sends, real time, s: long enough for the shot to be in it. */
	constexpr double LossSeconds = 0.05;
}

/**
 * Under lag the guest shoots at an enemy whose AI stands still. The server hurts it, and both machines count the round once. A
 * hit that the guest's machine fakes away from the aim does not count.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(GuestShot, TEXT("EvacNet"), TEvacRifleNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UClass> EnemyClass;
	TStrongObjectPtr<UEvacEnemyDefinition> Gunner;

	TWeakObjectPtr<AEvacCharacter> ServerEnemy;
	TWeakObjectPtr<AEvacCharacter> GuestEnemy;
	FRotator WantedAim = FRotator::ZeroRotator;

	/** Health before the last shot. */
	float EnemyHealth = 0.f;

	/** Real time, s. */
	double LossEnd = 0.0;

	BEFORE_EACH()
	{
		TEvacRifleNetworkTest::Setup();
		EnemyClass.Reset(LoadClass<AEvacEnemyCharacter>(nullptr, EvacShotNetworkTests::EnemyClassPath));
		Gunner.Reset(LoadObject<UEvacEnemyDefinition>(nullptr, EvacShotNetworkTests::GunnerPath));
		ASSERT_THAT(IsNotNull(EnemyClass.Get(), TEXT("No enemy class")));
		ASSERT_THAT(IsNotNull(Gunner.Get(), TEXT("No gunner asset")));
	}

	TEST_METHOD(GuestShotHurtsEnemy)
	{
		PrepareShooter();
		AimGuest([this]()
		{
			return GuestEnemy->GetActorLocation();
		});
		FireAtEnemy();
		Network
			.ThenServer(TEXT("The enemy is hurt"), [this](FState& State)
			{
				CheckEnemyHurt();
			})
			.UntilGuest(TEXT("The guest has the server's count, the round taken once"), [this](FState& State)
			{
				return HasSettled(State, HasServerMagazine());
			})
			.ThenServer(TEXT("One round less"), [this](FState& State)
			{
				ASSERT_THAT(AreEqual(ServerMagazine - 1, GetMagazineInHand(ServerGuest.Get())));
			});
	}

	/**
	 * First a fake hit that the server has to accept, because the guest looks just past the enemy. Without it, a fake hit that
	 * never left the guest's machine would pass for one that the server refused. Then the same with the guest's back to the
	 * enemy.
	 */
	TEST_METHOD(MadeUpHitOffAimIsRefused)
	{
		PrepareShooter();
		TestCommandBuilder.OnTearDown(TEXT("No more made-up hits"), []()
		{
			if (IConsoleVariable* FakeHits = FindFakeHits())
			{
				FakeHits->Set(0, ECVF_SetByCode);
			}
		});
		Network.ThenGuest(TEXT("The guest's machine makes up its hits"), [this](FState& State)
		{
			MakeUpHits();
		});
		AimGuest([this]()
		{
			return FindPointBesideEnemy();
		});
		FireAtEnemy();
		Network.ThenServer(TEXT("Near the aim the made-up hit counts"), [this](FState& State)
		{
			CheckEnemyHurt();
		});
		// Facing away: the trace hits nothing, but the report says that it hit the enemy.
		AimGuest([this]()
		{
			return GuestSurvivor->GetActorLocation() - (GuestEnemy->GetActorLocation() - GuestSurvivor->GetActorLocation());
		});
		Network.UntilServer(TEXT("The server has forgotten the view before that"), [this](FState& State)
		{
			return HasSettled(State, DoesServerKnowAim());
		});
		FireAtEnemy();
		Network.ThenServer(TEXT("Behind the guest's back it does not"), [this](FState& State)
		{
			CheckEnemyUnhurt();
		});
	}

	/**
	 * The packet with the shot is lost and sent again, and by the time the server has it the guest looks elsewhere. The hit still
	 * counts, because the guest did look there when they fired.
	 */
	TEST_METHOD(LostReportStillCounts)
	{
		PrepareShooter();
		AimGuest([this]()
		{
			return GuestEnemy->GetActorLocation();
		});
		Network
			.ThenServer(TEXT("Before the shot"), [this](FState& State)
			{
				NoteEnemyHealth();
				NoteServerMagazine();
			})
			.ThenGuest(TEXT("The guest's packets are lost"), [this](FState& State)
			{
				SetLoss(State, /*LossPercent=*/ 100);
			})
			.ThenGuest(TEXT("The guest fires"), [this](FState& State)
			{
				ClickTrigger();
				LossEnd = FPlatformTime::Seconds() + EvacShotNetworkTests::LossSeconds;
			})
			.UntilGuest(TEXT("The packets of that moment are gone"), [this](FState& State)
			{
				return FPlatformTime::Seconds() > LossEnd;
			})
			.ThenGuest(TEXT("The guest turns away, and packets pass again"), [this](FState& State)
			{
				LookAside(State);
				SetLoss(State, /*LossPercent=*/ 0);
			})
			.UntilServer(TEXT("The server counts the shot"), [this](FState& State)
			{
				return ServerGuest.IsValid() && GetMagazineInHand(ServerGuest.Get()) == ServerMagazine - 1;
			})
			.ThenServer(TEXT("After the guest turned away, and the enemy is hurt"), [this](FState& State)
			{
				ASSERT_THAT(IsFalse(DoesServerKnowAim(), TEXT("The report came before the turn, the test proves nothing")));
				CheckEnemyHurt();
			});
	}

	/** Puts a rifle in the guest's hands and an enemy in front of the guest, on both machines. */
	void PrepareShooter()
	{
		ArmGuest();
		Network
			.ThenServer(TEXT("An enemy in front of the guest"), [this](FState& State)
			{
				ServerEnemy = SpawnStillEnemy(State.World, GuestSpot + FVector(EvacShotNetworkTests::EnemyDistance, 0.0, 0.0));
				ASSERT_THAT(IsTrue(ServerEnemy.IsValid(), TEXT("No enemy")));
			})
			.UntilGuest(TEXT("The guest's machine sees it"), [this](FState& State)
			{
				GuestEnemy = FindCopy(State.World, ServerEnemy);
				return GuestEnemy.IsValid();
			});
	}

	/** FindPoint runs on the guest's machine in every frame until the guest looks there. */
	void AimGuest(TFunction<FVector()> FindPoint)
	{
		Network
			.UntilGuest(TEXT("The guest looks there"), [this, FindPoint](FState& State)
			{
				return GuestSurvivor.IsValid() && GuestEnemy.IsValid() && TurnGuestToward(State, FindPoint());
			})
			.UntilServer(TEXT("The server has the guest's view"), [this](FState& State)
			{
				return DoesServerKnowAim();
			});
	}

	void FireAtEnemy()
	{
		Network.ThenServer(TEXT("The enemy before the shot"), [this](FState& State)
		{
			NoteEnemyHealth();
		});
		FireOnce();
	}

	void NoteEnemyHealth()
	{
		ASSERT_THAT(IsTrue(ServerEnemy.IsValid(), TEXT("The enemy is gone")));
		// Fake hits never target the dead, and the dead lose no health, so a shot at one would prove nothing.
		ASSERT_THAT(IsFalse(ServerEnemy->IsDead(), TEXT("The enemy is dead before the shot")));
		EnemyHealth = ServerEnemy->GetHealthSet()->GetHealth();
	}

	/**
	 * Spawned the same way as a wave spawns its enemies, facing the shooter. Then its AI is stopped, so it neither moves nor
	 * shoots.
	 */
	AEvacCharacter* SpawnStillEnemy(UWorld* World, const FVector& Location) const
	{
		if (!IsValid(World))
		{
			return nullptr;
		}
		constexpr double TowardShooterYaw = 180.0;
		const FTransform Spot(FRotator(0.0, TowardShooterYaw, 0.0), Location);
		FActorSpawnParameters SpawnParams;
		SpawnParams.bDeferConstruction = true;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AEvacEnemyCharacter* Enemy = World->SpawnActor<AEvacEnemyCharacter>(EnemyClass.Get(), Spot, SpawnParams);
		if (!IsValid(Enemy))
		{
			return nullptr;
		}
		Enemy->SetEnemyDefinition(Gunner.Get());
		Enemy->FinishSpawning(Spot);
		AEvacAIController* Brain = Cast<AEvacAIController>(Enemy->GetController());
		if (!IsValid(Brain))
		{
			Enemy->Destroy();
			return nullptr;
		}
		Brain->StopThinking();
		return Enemy;
	}

	/** Polled. The camera follows the view one frame later and moves with it, so the aim is corrected until it holds. */
	bool TurnGuestToward(const FState& State, const FVector& Point)
	{
		APlayerController* Controller = State.World->GetFirstPlayerController();
		if (!IsValid(Controller))
		{
			return false;
		}
		FVector ViewLocation;
		FRotator ViewRotation;
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
		WantedAim = (Point - ViewLocation).Rotation();
		Controller->SetControlRotation(WantedAim);
		return ViewRotation.Equals(WantedAim, EvacShotNetworkTests::AimTolerance);
	}

	/**
	 * On the guest's right, because the camera looks over the right shoulder. On that side its view runs almost along the line
	 * from the eyes, which the server uses to check the aim.
	 */
	FVector FindPointBesideEnemy() const
	{
		const FVector ToEnemy = (GuestEnemy->GetActorLocation() - GuestSurvivor->GetActorLocation()).GetSafeNormal2D();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, ToEnemy);
		return GuestEnemy->GetActorLocation() + Right * EvacShotNetworkTests::BesideEnemy;
	}

	bool DoesServerKnowAim() const
	{
		const AController* Controller = ServerGuest.IsValid() ? ServerGuest->GetController() : nullptr;
		return IsValid(Controller) && Controller->GetControlRotation().Equals(WantedAim, EvacShotNetworkTests::ServerAimTolerance);
	}

	/** By at least one bullet, whatever body part it hit. An enemy that had not noticed anyone takes more. */
	void CheckEnemyHurt()
	{
		ASSERT_THAT(IsTrue(ServerEnemy.IsValid(), TEXT("The enemy is gone")));
		const FEvacBodyPartDamage& Parts = Rifle->BodyParts;
		const float LeastDamage = Rifle->FireDamage * FMath::Min3(Parts.Head, Parts.Torso, Parts.Limbs);
		const float Taken = EnemyHealth - ServerEnemy->GetHealthSet()->GetHealth();
		ASSERT_THAT(IsTrue(Taken >= LeastDamage - HealthTolerance,
			FString::Printf(TEXT("The enemy lost %.1f health, a bullet takes %.1f at least"), Taken, LeastDamage)));
	}

	void CheckEnemyUnhurt()
	{
		ASSERT_THAT(IsTrue(ServerEnemy.IsValid(), TEXT("The enemy is gone")));
		const float Taken = EnemyHealth - ServerEnemy->GetHealthSet()->GetHealth();
		ASSERT_THAT(IsTrue(FMath::Abs(Taken) <= HealthTolerance,
			FString::Printf(TEXT("A made-up hit behind the guest's back took %.1f health"), Taken)));
	}

	static IConsoleVariable* FindFakeHits()
	{
		return IConsoleManager::Get().FindConsoleVariable(EvacShotNetworkTests::FakeHitsName);
	}

	void MakeUpHits()
	{
		ASSERT_THAT(IsTrue(GuestSurvivor.IsValid() && GuestEnemy.IsValid(), TEXT("The guest or its copy of the enemy is gone")));
		ASSERT_THAT(IsTrue(GuestEnemy->GetTeam() != GuestSurvivor->GetTeam(), TEXT("The guest's machine sees no enemy")));
		IConsoleVariable* FakeHits = FindFakeHits();
		ASSERT_THAT(IsNotNull(FakeHits, TEXT("The game has no Evac.Debug.FakeHits")));
		FakeHits->Set(1, ECVF_SetByCode);
		ASSERT_THAT(AreEqual(1, FakeHits->GetInt(), TEXT("Evac.Debug.FakeHits did not take the value")));
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
