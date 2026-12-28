#include "Tests/Network/EvacNetworkTest.h"

#if WITH_EDITOR
#if ENABLE_PIE_NETWORK_TEST

#include "AbilitySystemComponent.h"
#include "AI/EvacAIController.h"
#include "AI/EvacBotDefinition.h"
#include "AI/EvacEnemyDefinition.h"
#include "Characters/EvacEnemyCharacter.h"
#include "Characters/EvacMovementComponent.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Combat/EvacAimComponent.h"
#include "Combat/EvacCombatTypes.h"
#include "Combat/EvacHealthSet.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Equipment/EvacInventory.h"
#include "Equipment/EvacWeaponDefinition.h"
#include "EvacGameMode.h"
#include "EvacGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interaction/EvacInteractableComponent.h"
#include "Interaction/EvacInteractionComponent.h"
#include "IPAddress.h"
#include "Match/EvacBotSurvivorComponent.h"
#include "UObject/StrongObjectPtr.h"
#include "Vehicle/EvacFuelTankComponent.h"
#include "Vehicle/EvacGasCan.h"
#include "Vehicle/EvacVehicle.h"

namespace EvacBotTakeoverNetworkTests
{
	/** Not the bot's own weapon, so that the two can be told apart after the takeover. */
	const TCHAR* const ShotgunPath = TEXT("/Game/Evac/Equipment/DA_Weapon_Shotgun.DA_Weapon_Shotgun");

	const TCHAR* const GunnerPath = TEXT("/Game/Evac/AI/DA_Enemy_Gunner.DA_Enemy_Gunner");

	/** Tolerance for the survivor's location in the frame of the takeover, cm, because the bot may walk off at once. */
	constexpr double PlaceTolerance = 50.0;

	/** Damage dealt before the player leaves. If the takeover reset the health, it would be full again. */
	constexpr float Damage = 40.f;

	/** Upper limit for the health regenerated since the player left, far less than the damage. */
	constexpr float HealedAtMost = 10.f;

	/** Time for the guest to return to the main menu and join again, which is two map loads, s. */
	constexpr double RejoinSeconds = 60.0;

	/** Too fast for anyone to get out, km/h. A bot that is told to stop thinking gets out of a slower vehicle. */
	constexpr float TooFastToExitKmh = 15.f;

	/** The engine takes 1.2 s to start, and then the vehicle needs time to travel. */
	constexpr double DriveSeconds = 20.0;

	/** Well within the bot's sight, cm. */
	constexpr double InFront = 600.0;

	/** High above the map, farther than anyone sees, cm. */
	const FVector OutOfSight(0.0, 0.0, 20000.0);
}

/**
 * When a guest leaves, the bot takes over their survivor: the same actor stays where it was, with its health and weapons. A guest
 * who comes back gets that survivor from the bot as is.
 */
TEST_CLASS_WITH_BASE_AND_FLAGS(BotTakeover, TEXT("EvacNet"), TEvacNetworkTest, NetworkTestContext)
{
	/** Strong, to survive the garbage collection when a map loads. */
	TStrongObjectPtr<UEvacWeaponDefinition> Shotgun;

	/** The bot's own weapon. With any other in hand the bot would switch weapons, and the switch alone would end the aim. */
	TStrongObjectPtr<UEvacWeaponDefinition> Rifle;

	TStrongObjectPtr<UClass> EnemyClass;
	TStrongObjectPtr<UEvacEnemyDefinition> Gunner;

	TWeakObjectPtr<AEvacEnemyCharacter> ServerEnemy;

	TWeakObjectPtr<AEvacVehicle> ServerVehicle;
	TWeakObjectPtr<AEvacGasCan> ServerGasCan;

	/** The guest's player controller on the server. */
	TWeakObjectPtr<APlayerController> ServerGuestPlayer;

	FVector CapSpot = FVector::ZeroVector;
	FVector LeaveLocation = FVector::ZeroVector;
	FVector TakeoverLocation = FVector::ZeroVector;
	float LeaveHealth = 0.f;
	int32 ShotgunPlace = INDEX_NONE;

	/** Yaw of the survivor when the guest got it back, degrees. */
	double HandedYaw = 0.0;

	/** The guest's play-in-editor instance. Its world changes when the guest leaves and joins again. */
	int32 GuestInstance = INDEX_NONE;

	/** The world that the guest has left. A world that has lost its connection also counts as standalone. */
	TWeakObjectPtr<UWorld> LeftWorld;

	BEFORE_EACH()
	{
		TEvacNetworkTest::Setup();
		Shotgun.Reset(LoadObject<UEvacWeaponDefinition>(nullptr, EvacBotTakeoverNetworkTests::ShotgunPath));
		ASSERT_THAT(IsNotNull(Shotgun.Get(), TEXT("No shotgun asset")));
		Rifle.Reset(LoadObject<UEvacWeaponDefinition>(nullptr, RiflePath));
		ASSERT_THAT(IsNotNull(Rifle.Get(), TEXT("No rifle asset")));
		EnemyClass.Reset(LoadClass<AEvacEnemyCharacter>(nullptr, EnemyClassPath));
		ASSERT_THAT(IsNotNull(EnemyClass.Get(), TEXT("No enemy class")));
		Gunner.Reset(LoadObject<UEvacEnemyDefinition>(nullptr, EvacBotTakeoverNetworkTests::GunnerPath));
		ASSERT_THAT(IsNotNull(Gunner.Get(), TEXT("No enemy type")));
	}

	TEST_METHOD(LeavingPlayersSurvivorStaysWithBot)
	{
		GiveHurtGuestShotgun();
		LeaveAndWaitForBot();
		Network.ThenServer(TEXT("The same survivor with its place, health and weapons"), [this](FState& State)
		{
			CheckTakenOver();
		});
	}

	TEST_METHOD(DriverLeavesVehicleToBot)
	{
		FindSurvivorsAndVehicle();
		Network
			.ThenServer(TEXT("The guest gets in at the wheel"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerGuest.Get()), TEXT("The guest could not get in")));
			})
			.UntilGuest(TEXT("The guest drives the vehicle"), [this](FState& State)
			{
				return IsDrivingOwnVehicle(State);
			});
		LeaveAndWaitForBot();
		Network.ThenServer(TEXT("The vehicle stays, the survivor is out of it"), [this](FState& State)
		{
			CheckLeftVehicle();
		});
	}

	TEST_METHOD(PassengerStaysInSeatWithBot)
	{
		SeatGuestBesideHost();
		LeaveAndWaitForBot();
		Network.UntilServer(TEXT("The bot sits in the guest's seat and stays there"), [this](FState& State)
		{
			return HasSettled(State, IsInPassengerSeat(ServerGuest.Get(), ServerVehicle.Get()));
		});
	}

	/** Both handovers in one frame: no one may get out in between, and the map is too small to keep driving while a guest joins. */
	TEST_METHOD(PassengerComesBackFromBotInSeat)
	{
		SeatGuestBesideHost();
		DriveTooFastToExit();
		Network
			.ThenServer(TEXT("The bot gets the guest's survivor, and the guest gets it back"), [this](FState& State)
			{
				PassToBotAndBack(State);
			})
			// Check the guest's machine first: the server moves the survivor by the guest's moves, so a fall would start later there.
			.UntilGuest(TEXT("The guest is still in the seat on its machine"), [this](FState& State)
			{
				return HasSettled(State, IsInPassengerSeat(FindOwnSurvivor(State), FindCopy(State.World, ServerVehicle)));
			})
			.UntilServer(TEXT("And on the server"), [this](FState& State)
			{
				return HasSettled(State, IsInPassengerSeat(ServerGuest.Get(), ServerVehicle.Get()));
			});
	}

	TEST_METHOD(BotLeavesSeatWhenAlreadyAlone)
	{
		SeatGuestBesideHost();
		Network.ThenServer(TEXT("The host gets out"), [this](FState& State)
		{
			ASSERT_THAT(IsTrue(ServerVehicle->ExitOccupant(ServerHost.Get()), TEXT("The host could not get out")));
		});
		LeaveAndWaitForBot();
		Network.UntilServer(TEXT("The bot gets out too"), [this](FState& State)
		{
			return HasSettled(State, ServerGuest.IsValid() && !ServerGuest->IsInVehicle());
		});
	}

	/** The vehicle refuses the first attempt to get out, because it is still too fast. */
	TEST_METHOD(BotGetsOutAfterDriverFalls)
	{
		SeatGuestBesideHost();
		Network.ThenServer(TEXT("The bot gets the guest's survivor"), [this](FState& State)
		{
			PassToBot(State);
		});
		DriveTooFastToExit();
		Network
			.ThenServer(TEXT("The host falls at the wheel"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(HitDeadly(ServerHost.Get()), TEXT("The hit was refused")));
			})
			.UntilServer(TEXT("The bot gets out"), [this](FState& State)
			{
				return HasSettled(State, ServerGuest.IsValid() && !ServerGuest->IsInVehicle());
			}, EvacBotTakeoverNetworkTests::DriveSeconds);
	}

	TEST_METHOD(BotDoesNotAimForPlayerWhoLeft)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The guest takes the weapon that the bot uses"), [this](FState& State)
			{
				GiveWeapon(Rifle.Get());
			})
			.UntilGuest(TEXT("The guest holds it"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return IsValid(Guest) && Guest->GetEquipment()->GetActiveWeapon() == Rifle.Get();
			})
			.ThenGuest(TEXT("The guest aims and leans out"), [this](FState& State)
			{
				AimAndLean(State);
			})
			.UntilServer(TEXT("The server knows of both"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->IsAimingDownSights() && ServerGuest->GetLean() == 1;
			});
		LeaveAndWaitForBot();
		Network.UntilServer(TEXT("The bot does not aim"), [this](FState& State)
		{
			return HasSettled(State, ServerGuest.IsValid() && !ServerGuest->IsAimingDownSights());
		});
	}

	/** While the bot is down its senses are off, so nobody tells it that an enemy has gone out of sight. */
	TEST_METHOD(RevivedBotForgetsWhoWasInSight)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("An enemy stands in front of the bot"), [this](FState& State)
			{
				PassToBot(State);
				AddEnemyBeforeBot(State.World);
			})
			.UntilServer(TEXT("The bot sees it"), [this](FState& State)
			{
				return DoesBotSeeTarget();
			})
			.ThenServer(TEXT("The bot falls, and the enemy goes far away"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(HitDeadly(ServerGuest.Get()), TEXT("The hit was refused")));
				ServerEnemy->SetActorLocation(ServerGuest->GetActorLocation() + EvacBotTakeoverNetworkTests::OutOfSight);
			})
			.ThenServer(TEXT("The bot is revived"), [this](FState& State)
			{
				ServerGuest->Revive();
			})
			.UntilServer(TEXT("The bot thinks again and does not see it"), [this](FState& State)
			{
				const AEvacAIController* Brain = GetBotBrain();
				return HasSettled(State, IsValid(Brain) && !Brain->GetActiveBehavior().IsEmpty() && !Brain->IsTargetVisible());
			})
			.ThenServer(TEXT("The enemy comes back"), [this](FState& State)
			{
				ServerEnemy->SetActorLocation(GetSpotBeforeBot());
			})
			.UntilServer(TEXT("The bot sees it again"), [this](FState& State)
			{
				return DoesBotSeeTarget();
			});
	}

	/** AI with nothing to look at turns along its path, while a player's survivor turns with the camera. */
	TEST_METHOD(BodyTurnsWithCameraAfterBot)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The bot gets the guest's survivor"), [this](FState& State)
			{
				PassToBot(State);
			})
			.UntilServer(TEXT("It has nothing to look at"), [this](FState& State)
			{
				return ServerGuest.IsValid() && ServerGuest->GetEvacMovement()->bOrientRotationToMovement;
			})
			.ThenServer(TEXT("The guest gets the survivor back"), [this](FState& State)
			{
				PassBack(State);
			})
			.UntilGuest(TEXT("The guest plays it on its machine"), [this](FState& State)
			{
				const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
				return HasSettled(State, IsValid(Guest) && Guest == FindCopy(State.World, ServerGuest));
			})
			.ThenGuest(TEXT("The guest looks aside"), [this](FState& State)
			{
				LookAside(State);
			})
			.UntilServer(TEXT("The body turns there on the server"), [this](FState& State)
			{
				return FacesAside(ServerGuest.Get());
			});
	}

	TEST_METHOD(ReturningPlayerLooksWhereSurvivorDoes)
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The bot gets the guest's survivor"), [this](FState& State)
			{
				PassToBot(State);
			})
			.UntilGuest(TEXT("The guest has no survivor"), [this](FState& State)
			{
				return !IsValid(FindOwnSurvivor(State));
			})
			.ThenGuest(TEXT("The guest looks elsewhere"), [this](FState& State)
			{
				LookAwayFrom(FindCopy(State.World, ServerGuest), State);
			})
			.ThenServer(TEXT("The guest gets the survivor back"), [this](FState& State)
			{
				PassBack(State);
				HandedYaw = ServerGuest->GetActorRotation().Yaw;
			})
			.UntilGuest(TEXT("The guest looks where the survivor did"), [this](FState& State)
			{
				return HasSettled(State, IsValid(FindOwnSurvivor(State)) && IsLookingAlong(State, HandedYaw));
			});
	}

	TEST_METHOD(HeldPourEndsWithPlayer)
	{
		FindSurvivorsAndVehicle();
		Network
			.UntilServer(TEXT("The vehicle stands"), [this](FState& State)
			{
				return StandsOnWheels(State, ServerVehicle.Get());
			})
			.ThenServer(TEXT("The guest stands at the filler cap with the can"), [this](FState& State)
			{
				BringCanToVehicle(State);
			})
			.UntilGuest(TEXT("The guest's machine has them there"), [this](FState& State)
			{
				return HasCanAtVehicle(State);
			})
			.ThenGuest(TEXT("The guest holds the button"), [this](FState& State)
			{
				HoldPour(State);
			})
			.UntilServer(TEXT("The hold runs"), [this](FState& State)
			{
				return ServerVehicle.IsValid() && ServerVehicle->GetFuelCap()->GetCurrentUser() == ServerGuest.Get()
					&& ServerVehicle->GetFuelCap()->IsHoldRunning();
			});
		LeaveAndWaitForBot();
		Network.ThenServer(TEXT("The filler cap is free for the other player"), [this](FState& State)
		{
			ASSERT_THAT(IsNull(ServerVehicle->GetFuelCap()->GetCurrentUser(), TEXT("The bot still pours")));
		});
	}

	TEST_METHOD(GasCanStaysForOtherPlayer)
	{
		FindSurvivors();
		Network.ThenServer(TEXT("The guest takes the can"), [this](FState& State)
		{
			GiveCanToGuest(State);
		});
		LeaveAndWaitForBot();
		Network.ThenServer(TEXT("The can lies on the ground for anyone"), [this](FState& State)
		{
			CheckCanOnGround();
		});
	}

	TEST_METHOD(ReturningPlayerGetsSurvivorBack)
	{
		GiveHurtGuestShotgun();
		LeaveAndWaitForBot();
		Network.Until(TEXT("The guest's machine is back in the main menu"), [this]()
		{
			return IsGuestAlone();
		}, FTimespan::FromSeconds(EvacBotTakeoverNetworkTests::RejoinSeconds));
		Network.Then(TEXT("The guest joins again"), [this]()
		{
			JoinAgain();
		});
		Network
			.UntilServer(TEXT("The player plays the survivor again, the bot is gone"), [this](FState& State)
			{
				return IsPlayedByGuest(State);
			}, EvacBotTakeoverNetworkTests::RejoinSeconds)
			.ThenServer(TEXT("The survivor as the bot had it"), [this](FState& State)
			{
				CheckHandedBack();
			});
		Network.Until(TEXT("The guest's machine plays that survivor and has its weapons"), [this]()
		{
			return DoesGuestPlayOwnSurvivor();
		}, FTimespan::FromSeconds(EvacBotTakeoverNetworkTests::RejoinSeconds));
	}

	void FindSurvivorsAndVehicle()
	{
		FindSurvivors();
		Network.UntilServer(TEXT("The vehicle on the server"), [this](FState& State)
		{
			ServerVehicle = FindOnly<AEvacVehicle>(State);
			return ServerVehicle.IsValid();
		});
	}

	/** Puts the host at the wheel, because the bot rides only while the other player does. */
	void SeatGuestBesideHost()
	{
		FindSurvivorsAndVehicle();
		Network
			.ThenServer(TEXT("The host at the wheel, the guest beside"), [this](FState& State)
			{
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsDriver(ServerHost.Get()), TEXT("The host could not take the wheel")));
				ASSERT_THAT(IsTrue(ServerVehicle->BoardAsPassenger(ServerGuest.Get()), TEXT("The guest could not get in")));
			})
			.UntilGuest(TEXT("The guest sits there on its machine"), [this](FState& State)
			{
				return IsInPassengerSeat(FindOwnSurvivor(State), FindCopy(State.World, ServerVehicle));
			});
	}

	void DriveTooFastToExit()
	{
		Network
			.ThenServer(TEXT("The host drives off"), [this](FState& State)
			{
				// The gym's vehicle starts with an empty tank.
				ServerVehicle->GetFuelTank()->SetFueled(true);
				ServerVehicle->SetThrottle(1.f);
			})
			.UntilServer(TEXT("The vehicle is too fast to get out"), [this](FState& State)
			{
				return ServerVehicle.IsValid() && ServerVehicle->GetForwardSpeedKmh() > EvacBotTakeoverNetworkTests::TooFastToExitKmh;
			}, EvacBotTakeoverNetworkTests::DriveSeconds);
	}

	/** Survivor and Vehicle must be copies from the same machine. */
	static bool IsInPassengerSeat(const AEvacSurvivorCharacter* Survivor, const AEvacVehicle* Vehicle)
	{
		// The center of the capsule is right at the seat. A survivor who falls out is this far below it after a quarter of a second,
		// cm.
		constexpr double Tolerance = 30.0;
		if (!IsValid(Survivor) || !IsValid(Vehicle) || Survivor->GetCurrentVehicle() != Vehicle)
		{
			return false;
		}
		return FVector::Dist(Survivor->GetActorLocation(), Vehicle->GetPassengerSeat()->GetComponentLocation()) < Tolerance;
	}

	/** Same steps as in the game mode when a player leaves. */
	void PassToBot(const FState& State)
	{
		AEvacGameMode* GameMode = State.World->GetAuthGameMode<AEvacGameMode>();
		ServerGuestPlayer = ServerGuest.IsValid() ? Cast<APlayerController>(ServerGuest->GetController()) : nullptr;
		ASSERT_THAT(IsTrue(IsValid(GameMode) && ServerGuestPlayer.IsValid()));
		ServerGuestPlayer->UnPossess();
		GameMode->GetBotSurvivorComponent()->TakeOverByBot(ServerGuest.Get());
		ASSERT_THAT(IsTrue(ServerGuest->IsBot(), TEXT("The bot did not take over")));
	}

	AEvacAIController* GetBotBrain() const
	{
		return ServerGuest.IsValid() ? Cast<AEvacAIController>(ServerGuest->GetController()) : nullptr;
	}

	bool DoesBotSeeTarget() const
	{
		const AEvacAIController* Brain = GetBotBrain();
		return IsValid(Brain) && Brain->IsTargetVisible();
	}

	FVector GetSpotBeforeBot() const
	{
		return ServerGuest->GetActorLocation() + ServerGuest->GetActorForwardVector() * EvacBotTakeoverNetworkTests::InFront;
	}

	/** The enemy does nothing: it is there to be seen. */
	void AddEnemyBeforeBot(UWorld* World)
	{
		const FTransform Spot(GetSpotBeforeBot());
		FActorSpawnParameters SpawnParams;
		SpawnParams.bDeferConstruction = true;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AEvacEnemyCharacter* Enemy = World->SpawnActor<AEvacEnemyCharacter>(EnemyClass.Get(), Spot, SpawnParams);
		ASSERT_THAT(IsTrue(IsValid(Enemy), TEXT("No enemy")));
		Enemy->AutoPossessAI = EAutoPossessAI::Disabled;
		Enemy->SetEnemyDefinition(Gunner.Get());
		Enemy->FinishSpawning(Spot);
		Enemy->GetCharacterMovement()->DisableMovement();
		// The bot shoots at it.
		Enemy->GetAbilitySystemComponent()->AddLooseGameplayTag(UE::Evac::GameplayTags::State_Invulnerable);
		ServerEnemy = Enemy;
	}

	/** Same steps as in the game mode when a player joins. */
	void PassBack(const FState& State)
	{
		AEvacGameMode* GameMode = State.World->GetAuthGameMode<AEvacGameMode>();
		ASSERT_THAT(IsTrue(IsValid(GameMode) && ServerGuestPlayer.IsValid() && ServerGuest.IsValid()));
		GameMode->HandleStartingNewPlayer(ServerGuestPlayer.Get());
		ASSERT_THAT(IsTrue(ServerGuest->GetController() == ServerGuestPlayer.Get(), TEXT("The guest did not get the survivor back")));
	}

	void LookAwayFrom(const AEvacSurvivorCharacter* Survivor, const FState& State)
	{
		constexpr double Away = 120.0;
		APlayerController* Player = State.World->GetFirstPlayerController();
		ASSERT_THAT(IsTrue(IsValid(Player) && IsValid(Survivor), TEXT("No player or no survivor on the guest's machine")));
		Player->SetControlRotation(FRotator(0.0, Survivor->GetActorRotation().Yaw + Away, 0.0));
	}

	static bool IsLookingAlong(const FState& State, const double Yaw)
	{
		constexpr double Tolerance = 5.0;
		const APlayerController* Player = State.World->GetFirstPlayerController();
		return IsValid(Player) && FMath::Abs(FMath::FindDeltaAngleDegrees(Player->GetControlRotation().Yaw, Yaw)) < Tolerance;
	}

	void PassToBotAndBack(const FState& State)
	{
		PassToBot(State);
		PassBack(State);
		ASSERT_THAT(IsTrue(ServerVehicle.IsValid()));
		ServerVehicle->SetThrottle(0.f);
		ServerVehicle->SetHandbrake(true);
	}

	void AimAndLean(const FState& State)
	{
		AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		ASSERT_THAT(IsNotNull(Guest, TEXT("The guest has no survivor")));
		Guest->GetAbilitySystemComponent()->AbilityLocalInputPressed(static_cast<int32>(EEvacAbilityInputID::Aim));
		Guest->GetAim()->SetLean(1);
	}

	void GiveHurtGuestShotgun()
	{
		FindSurvivors();
		Network
			.ThenServer(TEXT("The guest is hit and takes a shotgun from the floor"), [this](FState& State)
			{
				HurtAndArmOnServer();
			})
			.UntilGuest(TEXT("The guest holds it"), [this](FState& State)
			{
				return HoldsShotgun(FindOwnSurvivor(State));
			});
	}

	/**
	 * The guest's machine runs the console command that a player would type. Its world and connection are destroyed with it, so
	 * from here on the component's steps for the guest would read freed memory.
	 */
	void LeaveAndWaitForBot()
	{
		Network
			.ThenServer(TEXT("The survivor as the player leaves it"), [this](FState& State)
			{
				RememberGuest();
			})
			.ThenGuest(TEXT("The guest leaves"), [this](FState& State)
			{
				Leave(State);
			})
			.UntilServer(TEXT("A bot plays the survivor"), [this](FState& State)
			{
				return IsTakenOver();
			});
	}

	void HurtAndArmOnServer()
	{
		// Without an attacker: the game's only damage function, with no side that would weaken the hit.
		const bool bHurt = UEvacDamageLibrary::ApplyDamage(/*Source=*/ nullptr, ServerGuest.Get(),
			EvacBotTakeoverNetworkTests::Damage, FHitResult());
		ASSERT_THAT(IsTrue(bHurt, TEXT("The hit was refused")));
		GiveWeapon(Shotgun.Get());
		ShotgunPlace = ServerGuest->GetEquipment()->FindPlace(Shotgun.Get());
	}

	void GiveWeapon(const UEvacWeaponDefinition* Weapon)
	{
		int32 SpareLeft = 0;
		const FEvacWeaponRounds Rounds = FEvacInventoryRules::MakeNewRounds(Weapon);
		ASSERT_THAT(IsTrue(ServerGuest->GetEquipment()->TakeFromFloor(Weapon, Rounds, SpareLeft), TEXT("Not taken")));
	}

	bool HoldsShotgun(const AEvacSurvivorCharacter* Survivor) const
	{
		return IsValid(Survivor) && Survivor->GetEquipment()->GetActiveWeapon() == Shotgun.Get();
	}

	void RememberGuest()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid()));
		LeaveLocation = ServerGuest->GetActorLocation();
		LeaveHealth = ServerGuest->GetHealthSet()->GetHealth();
	}

	void Leave(const FState& State)
	{
		const FWorldContext* Context = GEngine->GetWorldContextFromWorld(State.World);
		ASSERT_THAT(IsNotNull(Context));
		GuestInstance = Context->PIEInstance;
		LeftWorld = State.World;
		GEngine->Exec(State.World, TEXT("disconnect"));
	}

	/**
	 * Polled every frame, so it also records where the survivor stands in the frame when the bot takes over. Also returns true if
	 * the survivor is gone, so that the following check reports why.
	 */
	bool IsTakenOver()
	{
		if (!ServerGuest.IsValid())
		{
			return true;
		}
		if (!IsValid(Cast<AEvacAIController>(ServerGuest->GetController())))
		{
			return false;
		}
		TakeoverLocation = ServerGuest->GetActorLocation();
		return true;
	}

	void CheckTakenOver()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid(), TEXT("The survivor left with the player")));
		ASSERT_THAT(IsTrue(ServerGuest->IsBot(), TEXT("Played by an AI that is not the bot")));
		const double Moved = FVector::Dist(LeaveLocation, TakeoverLocation);
		ASSERT_THAT(IsTrue(Moved < EvacBotTakeoverNetworkTests::PlaceTolerance, FString::Printf(TEXT("Moved %.0f cm"), Moved)));
		CheckHealthKept();
		const UEvacEquipmentComponent* Equipment = ServerGuest->GetEquipment();
		ASSERT_THAT(AreEqual(ShotgunPlace, Equipment->FindPlace(Shotgun.Get()), TEXT("The player's shotgun is not where it was")));
		// The bot draws its own weapon, which is added to what the survivor carries.
		ASSERT_THAT(IsTrue(Equipment->GetActiveWeapon() == ServerGuest->GetBotDefinition()->Weapon, TEXT("Not the bot's weapon in hand")));
	}

	void CheckHealthKept()
	{
		const UEvacHealthSet* Health = ServerGuest->GetHealthSet();
		ASSERT_THAT(IsFalse(ServerGuest->IsDead()));
		ASSERT_THAT(IsTrue(LeaveHealth < Health->GetMaxHealth(), TEXT("The survivor was not hurt when the player left")));
		const bool bKept = Health->GetHealth() >= LeaveHealth
			&& Health->GetHealth() <= LeaveHealth + EvacBotTakeoverNetworkTests::HealedAtMost;
		ASSERT_THAT(IsTrue(bKept, FString::Printf(TEXT("Health %.0f, was %.0f"), Health->GetHealth(), LeaveHealth)));
	}

	bool IsDrivingOwnVehicle(const FState& State) const
	{
		const APlayerController* Controller = State.World->GetFirstPlayerController();
		const AEvacVehicle* Copy = FindCopy(State.World, ServerVehicle);
		return IsValid(Controller) && IsValid(Copy) && Controller->GetPawn() == Copy;
	}

	void GiveCanToGuest(const FState& State)
	{
		ServerGasCan = FindOnly<AEvacGasCan>(State);
		ASSERT_THAT(IsTrue(ServerGasCan.IsValid(), TEXT("No can on the map")));
		ServerGasCan->FindComponentByClass<UEvacInteractableComponent>()->CompleteUse(ServerGuest.Get());
		ASSERT_THAT(IsTrue(ServerGuest->GetCarriedGasCan() == ServerGasCan.Get(), TEXT("Not taken")));
	}

	void BringCanToVehicle(const FState& State)
	{
		GiveCanToGuest(State);
		ASSERT_THAT(IsTrue(ServerVehicle.IsValid()));
		MoveToOpenFloor(ServerVehicle.Get());
		// In front of the cap first: the spot is on the side where the survivor stands, and from the other side it is inside the vehicle.
		constexpr double Ahead = 200.0;
		const UEvacInteractableComponent* Cap = ServerVehicle->GetFuelCap();
		PlaceAt(ServerGuest.Get(), FVector2D(Cap->GetComponentLocation() + Cap->GetForwardVector() * Ahead));
		float Yaw = 0.f;
		ASSERT_THAT(IsTrue(Cap->TryGetUseSpot(ServerGuest.Get(), CapSpot, Yaw), TEXT("No spot at the filler cap")));
		CapSpot = PlaceAt(ServerGuest.Get(), FVector2D(CapSpot));
		ASSERT_THAT(IsTrue(ServerVehicle->GetFuelCap()->CanBeUsedBy(ServerGuest.Get()), TEXT("The guest cannot pour from here")));
	}

	/** The guest's machine: the vehicle, the survivor and the can are where the server put them. */
	bool HasCanAtVehicle(const FState& State) const
	{
		const AEvacSurvivorCharacter* Guest = FindOwnSurvivor(State);
		const AEvacVehicle* Vehicle = FindCopy(State.World, ServerVehicle);
		constexpr double Tolerance = 30.0;
		const bool bVehicleThere = IsValid(Vehicle)
			&& FVector::Dist(Vehicle->GetActorLocation(), ServerVehicle->GetActorLocation()) < Tolerance;
		return bVehicleThere && IsAt(Guest, CapSpot) && IsValid(Guest->GetCarriedGasCan());
	}

	void HoldPour(const FState& State)
	{
		const AEvacVehicle* Vehicle = FindCopy(State.World, ServerVehicle);
		ASSERT_THAT(IsTrue(IsValid(Vehicle), TEXT("The guest has no vehicle")));
		FindOwnSurvivor(State)->GetInteraction()->StartInteractWith(Vehicle->GetFuelCap());
	}

	void CheckCanOnGround()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid() && ServerGasCan.IsValid(), TEXT("The survivor or the can is gone")));
		ASSERT_THAT(IsNull(ServerGuest->GetCarriedGasCan(), TEXT("The bot has kept the can")));
		ASSERT_THAT(IsTrue(ServerGasCan->GetState() == EEvacGasCanState::OnGround, TEXT("The can does not lie on the ground")));
	}

	void CheckLeftVehicle()
	{
		ASSERT_THAT(IsTrue(ServerGuest.IsValid(), TEXT("The survivor left with the player")));
		ASSERT_THAT(IsTrue(ServerVehicle.IsValid(), TEXT("The vehicle left with the player")));
		ASSERT_THAT(IsNull(ServerVehicle->GetDriver(), TEXT("Somebody is still at the wheel")));
		ASSERT_THAT(IsFalse(ServerGuest->IsInVehicle(), TEXT("The bot sits in the vehicle")));
		ASSERT_THAT(IsTrue(ServerGuest->IsBot(), TEXT("Played by an AI that is not the bot")));
	}

	/** Null while the instance has no world. */
	UWorld* FindGuestWorld() const
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.PIEInstance == GuestInstance)
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	bool IsGuestAlone() const
	{
		const UWorld* World = FindGuestWorld();
		return IsValid(World) && World != LeftWorld && World->GetNetMode() == NM_Standalone && World->HasBegunPlay();
	}

	void JoinAgain()
	{
		UWorld* World = FindGuestWorld();
		ASSERT_THAT(IsTrue(IsValid(World) && ServerWorld.IsValid()));
		const int32 Port = ServerWorld->GetNetDriver()->GetLocalAddr()->GetPort();
		// The new connection gets its lag from the address, because the component set it on the old connection.
		GEngine->Exec(World, *FString::Printf(TEXT("open 127.0.0.1:%d?PktLag=%d"), Port, LagMilliseconds));
	}

	bool IsPlayedByGuest(const FState& State) const
	{
		if (!ServerGuest.IsValid())
		{
			return false;
		}
		const APlayerController* Player = Cast<APlayerController>(ServerGuest->GetController());
		return IsValid(Player) && Player != State.World->GetFirstPlayerController() && !ServerGuest->IsBot();
	}

	void CheckHandedBack()
	{
		CheckHealthKept();
		const UEvacEquipmentComponent* Equipment = ServerGuest->GetEquipment();
		ASSERT_THAT(AreEqual(ShotgunPlace, Equipment->FindPlace(Shotgun.Get()), TEXT("The player's shotgun is not where it was")));
		ASSERT_THAT(IsNotNull(Equipment->GetActiveWeapon(), TEXT("The hands the bot left are empty")));
	}

	bool DoesGuestPlayOwnSurvivor() const
	{
		const UWorld* World = FindGuestWorld();
		const APlayerController* Controller = IsValid(World) ? World->GetFirstPlayerController() : nullptr;
		const AEvacSurvivorCharacter* Copy = FindCopy(World, ServerGuest);
		if (!IsValid(Controller) || !IsValid(Copy) || Controller->GetPawn() != Copy)
		{
			return false;
		}
		return Copy->GetEquipment()->FindPlace(Shotgun.Get()) == ShotgunPlace;
	}
};

#endif // ENABLE_PIE_NETWORK_TEST
#endif // WITH_EDITOR
