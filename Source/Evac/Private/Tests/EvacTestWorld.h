#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

/** An empty world for one test. BeginPlay never runs in it. */
struct FEvacTestWorld
{
	FEvacTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/ false, TEXT("EvacTest"));
		FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
		Context.SetCurrentWorld(World);
	}

	~FEvacTestWorld()
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(/*bInformEngineOfWorld=*/ false);
	}

	FEvacTestWorld(const FEvacTestWorld&) = delete;
	FEvacTestWorld& operator=(const FEvacTestWorld&) = delete;

	/** Adds an actor made of a single 100 x 400 x 400 cm box centered at Middle. */
	UBoxComponent* AddBox(const FVector& Middle, const FName Profile) const
	{
		AActor* Actor = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
		Box->SetBoxExtent(FVector(50.f, 200.f, 200.f));
		Box->SetCollisionProfileName(Profile);
		Actor->SetRootComponent(Box);
		Box->RegisterComponent();
		Actor->SetActorLocation(Middle);
		return Box;
	}

	UWorld* World = nullptr;
};

#endif
