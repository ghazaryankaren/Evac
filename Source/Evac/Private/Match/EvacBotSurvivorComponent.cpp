#include "Match/EvacBotSurvivorComponent.h"

#include "AI/EvacAIController.h"
#include "AI/EvacBotDefinition.h"
#include "Characters/EvacSurvivorCharacter.h"
#include "Characters/EvacSurvivorDefinition.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Evac.h"
#include "EvacGameMode.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Match/EvacMatchItems.h"
#include "TimerManager.h"

void UEvacBotSurvivorComponent::StartJoinTimer()
{
	// Shortest delay for a timer, s, because one with a delay of 0 would never run.
	constexpr float ShortestDelay = 0.01f;
	if (IsValid(GetGameMode()->GetBotDefinition()))
	{
		GetWorld()->GetTimerManager().SetTimer(BotTimerHandle, this, &UEvacBotSurvivorComponent::SpawnBotIfAlone,
			FMath::Max(BotJoinDelay, ShortestDelay), /*InbLoop=*/false);
	}
}

void UEvacBotSurvivorComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(BotTimerHandle);
	Super::EndPlay(EndPlayReason);
}

AEvacGameMode* UEvacBotSurvivorComponent::GetGameMode() const
{
	return CastChecked<AEvacGameMode>(GetOwner());
}

void UEvacBotSurvivorComponent::SpawnBotIfAlone()
{
	// How long after BotJoinDelay the bot waits for a connection that never logs in, s.
	constexpr float JoinWaitLimit = 20.f;
	// Delay between checks of the connections, s.
	constexpr float JoinRetryDelay = 0.5f;
	const TArray<AEvacSurvivorCharacter*> Survivors = AEvacSurvivorCharacter::FindAll(GetWorld());
	if (Survivors.Num() >= 2)
	{
		return;
	}
	AEvacGameMode* GameMode = GetGameMode();
	const TSubclassOf<APawn> PawnClass = GameMode->DefaultPawnClass;
	if (!IsValid(PawnClass) || !PawnClass->IsChildOf<AEvacSurvivorCharacter>())
	{
		UE_LOG(LogEvac, Warning, TEXT("%s: no bot, the default pawn class %s is not a survivor's"), *GetNameSafe(GameMode),
			*GetNameSafe(PawnClass));
		return;
	}
	// A guest from the lobby counts as a player at once but gets a survivor only after their machine has loaded the map, and may leave
	// before that. So there is no time limit for them.
	const bool bGuestLoads = GameMode->GetNumPlayers() >= 2;
	// A player who is still joining would have to take over a bot spawned a moment before, so the bot waits for them.
	const UNetDriver* NetDriver = GetWorld()->GetNetDriver();
	const bool bSomebodyJoins = IsValid(NetDriver) && NetDriver->ClientConnections.Num() > GameMode->GetNumPlayers() - 1;
	if (bGuestLoads || (bSomebodyJoins && GetWorld()->GetTimeSeconds() < BotJoinDelay + JoinWaitLimit))
	{
		GetWorld()->GetTimerManager().SetTimer(BotTimerHandle, this, &UEvacBotSurvivorComponent::SpawnBotIfAlone, JoinRetryDelay,
			/*InbLoop=*/false);
		return;
	}
	if (IsValid(FindBotSurvivor()))
	{
		return;
	}

	// Deferred like a player's spawn: the survivor and the bot data are set before BeginPlay and before possession.
	const FTransform Start = FindBotStart(Survivors);
	FActorSpawnParameters SpawnParams;
	SpawnParams.bDeferConstruction = true;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AEvacSurvivorCharacter* Bot = GetWorld()->SpawnActor<AEvacSurvivorCharacter>(PawnClass, Start, SpawnParams);
	if (!IsValid(Bot))
	{
		UE_LOG(LogEvac, Error, TEXT("Game: no bot, the spawn of %s at %s failed"), *GetNameSafe(PawnClass),
			*Start.GetLocation().ToCompactString());
		return;
	}
	if (const UEvacSurvivorDefinition* Survivor = GameMode->ChooseFreeSurvivor(Bot))
	{
		Bot->SetSurvivor(Survivor);
	}
	Bot->SetBotDefinition(GameMode->GetBotDefinition());
	// The controller is spawned with the character, because the bot draws its weapon in BeginPlay and needs the controller for
	// that.
	Bot->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	Bot->FinishSpawning(Start);
	UE_LOG(LogEvac, Log, TEXT("Game: the host is alone, the bot %s plays %s"), *GetNameSafe(Bot), *GetNameSafe(Bot->GetSurvivor()));
	FEvacMatchItems::RemoveSecondPlayerThings(GetWorld());
}

FTransform UEvacBotSurvivorComponent::FindBotStart(const TArray<AEvacSurvivorCharacter*>& Survivors) const
{
	// A start is taken when someone stands closer to it than this, cm.
	constexpr float TakenDistance = 150.f;
	// Without a free start the bot appears this far to the side of the first survivor, cm.
	constexpr float BesideDistance = 200.f;
	FTransform Start = FTransform::Identity;
	bool bFree = false;
	for (TActorIterator<APlayerStart> It(GetWorld()); It && !bFree; ++It)
	{
		bFree = true;
		for (const AEvacSurvivorCharacter* Survivor : Survivors)
		{
			bFree &= FVector::Dist2D(Survivor->GetActorLocation(), It->GetActorLocation()) > TakenDistance;
		}
		Start = It->GetActorTransform();
	}
	if (!bFree && Survivors.Num() > 0)
	{
		Start = Survivors[0]->GetActorTransform();
		Start.AddToTranslation(Survivors[0]->GetActorRightVector() * BesideDistance);
	}
	return Start;
}

bool UEvacBotSurvivorComponent::CanBotTakeOver(const AEvacSurvivorCharacter* Survivor) const
{
	return IsValid(GetGameMode()->GetBotDefinition())
		&& IsValid(Survivor)
		&& !IsValid(Survivor->GetBotDefinition())
		&& !GetWorld()->bIsTearingDown;
}

void UEvacBotSurvivorComponent::TakeOverByBot(AEvacSurvivorCharacter* Survivor)
{
	if (!CanBotTakeOver(Survivor) || IsValid(Survivor->GetController()))
	{
		return;
	}
	UE_LOG(LogEvac, Log, TEXT("Game: the bot takes over %s from a player who left"), *GetNameSafe(Survivor));
	// The order matters: the controller reads the data on possession, and drawing the weapon needs the controller.
	Survivor->SetBotDefinition(GetGameMode()->GetBotDefinition());
	Survivor->SpawnDefaultController();
	Survivor->ApplyBotDefinition();
}

bool UEvacBotSurvivorComponent::HandOverToPlayer(APlayerController* Player)
{
	AEvacSurvivorCharacter* Survivor = FindBotSurvivor();
	if (!IsValid(Player) || IsValid(Player->GetPawn()) || !IsValid(Survivor))
	{
		return false;
	}
	UE_LOG(LogEvac, Log, TEXT("Game: %s takes over %s from the bot"), *GetNameSafe(Player), *GetNameSafe(Survivor));
	if (AController* BotController = Survivor->GetController())
	{
		if (AEvacAIController* AI = Cast<AEvacAIController>(BotController))
		{
			// Leaving the ride state gets the bot out of the vehicle if it is slow enough.
			AI->StopThinking();
		}
		BotController->UnPossess();
		BotController->Destroy();
	}
	Survivor->SetBotDefinition(nullptr);
	// A survivor who is still sitting in a vehicle stays its passenger.
	Player->Possess(Survivor);
	// The client owns its control rotation, so the guest must be told. The engine does that only for a player who spawns.
	Player->ClientSetRotation(FRotator(0.f, Survivor->GetActorRotation().Yaw, 0.f));
	return true;
}

AEvacSurvivorCharacter* UEvacBotSurvivorComponent::FindBotSurvivor() const
{
	for (AEvacSurvivorCharacter* Survivor : AEvacSurvivorCharacter::FindAll(GetWorld()))
	{
		if (IsValid(Survivor->GetBotDefinition()))
		{
			return Survivor;
		}
	}
	return nullptr;
}
