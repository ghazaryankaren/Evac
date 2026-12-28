# Evac

A third-person co-op shooter for two players, made with Unreal Engine 5.8.

[![Gameplay: a fight at the gate and a wave at the landing zone](Docs/gameplay.gif)](https://youtu.be/9eC6NFkkvUk)

**[Watch the trailer](https://youtu.be/9eC6NFkkvUk)** (1.5 minutes) | **[Download the game for Windows](../../releases/latest)**

Two survivors leave a basement and fight their way through a yard. They find the keys and the fuel for a pickup, break out through a fence and drive to a guarded gate. At the landing zone they call a helicopter by radio and hold out until it arrives. A survivor who falls can be revived by the other one. If both fall, they go back to the last checkpoint.

- Co-op for two over a local network. One player hosts, the other finds the game in the list or types the address.
- If there is no second player, a bot plays the other survivor.
- The game is in English and Russian.

Engine and systems: C++, Gameplay Ability System, StateTree, Behavior Tree, EQS, Motion Matching, Chaos Vehicles, CommonUI, MVVM.

Tools: Rider, Blender, Claude Code.

## How to play

Download the archive, unzip it and run `Evac.exe`. Choose "Host a game", then "Start game": this is enough to play with the bot. The second player opens "Join a game" on another computer on the same network. The first start takes longer because the game prepares shaders for your graphics card.

## How the code is organized

- **Modules.** `Evac` is the game and its tests. `EvacDebug` has console commands and an autopilot for tests, and it is not in the Shipping build. `EvacEditorTools` writes the values of the game's own assets to a text file, so two versions can be compared.
- **Network.** The host is a listen server. It decides health, inventory, seats, doors, waves and objectives. Most player abilities are predicted on the client.
- **Late join.** Doors, barrels and fallen enemies replicate their state, so a guest who joins in the middle of a match finds the same doors open, the same barrels gone and the same enemies dead.
- **AI.** Brutes run a Behavior Tree: they have a few simple actions that interrupt each other. Gunners and the bot run a StateTree: their states are long and have their own memory. All of them share a base controller and the senses.
- **Data.** Weapons, enemies, the pickup and the waves are Data Assets, so a designer can change them without code. Data validation finds mistakes in the editor, for example a wave with no enemies.

## Four decisions and their price

### The shooter's computer finds the hit, the server checks it

If the server traced the shot without rewinding the enemies, a player with lag would have to aim ahead of a moving enemy. If it trusted the client, any report would do damage. So the client traces the shot, and the server checks that the hit is possible, for example the direction, the walls in between and the rate of fire. It also remembers where the shooter looked a moment ago, because a lost report is sent again and arrives late. One network test reports a made-up hit while the guest looks away from the enemy, and the server refuses it.

The server does not rewind the targets. The hit comes from what the shooter saw, and the tolerances of the check cover the distance an enemy can run during the lag. Rewind would make the check stricter, but the targets are AI enemies.

The price: the tolerances of the check are wide, and the spread of the weapon is calculated on the client, so a modified client can still cheat. A game where players shoot each other would need a stricter check.

### Sprint travels with the movement

Sprint and aiming are two flags in every saved move. The server reads them from the same move, gets the same speed, and does not pull the player back. A gameplay effect that changes the speed would arrive separately from the moves, and with lag the server would correct the player at every start and stop.

The price: custom movement code, which has to restore the current sprint and aim requests after old moves are replayed.

### A bot takes over when the guest leaves

By default the engine destroys the pawn of a player who leaves. Here the guest's survivor stays in the game, and a bot goes on with the same health and score. If the guest comes back, they get the same survivor. So the rule "both have fallen" and the results screen always work with two survivors.

The price: the bot has to follow, fight, revive and ride in the pickup.

### Most of the animation is calculated on worker threads

The game thread prepares what the animation needs and copies it into a plain struct. The solvers work with this copy on a worker thread and never touch an actor. They can also be tested without a running game.

The price: every new input needs its own field in the struct, and every active character is copied in every frame.

## Optimization

- **Waves.** The enemies of a wave appear one per frame, so this work does not fall on a single frame.
- **Camera.** It is calculated only for the player, not for every character.
- **Build size.** Most textures have a size limit and are compressed with Oodle RDO. The build became several times smaller.

In a fight the render thread limits the frame, and these changes did not make that thread faster.

## Build and test

You need Unreal Engine 5.8 from the launcher and Visual Studio 2022 with the C++ tools for games.

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" EvacEditor Win64 Development -Project="<path>\Evac.uproject"
```

The asset packs from the store are not in the repository, and neither is the game map built on them. Without them the code compiles and the unit tests pass, but the maps and the network tests do not work. To play, download the ready build.

To run the tests:

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<path>\Evac.uproject" -ExecCmds="Automation RunTests ^Evac.;Quit" -TestExit="Automation Test Queue Empty" -unattended -nullrhi -nosound
```

- `^Evac.`: these tests check the code without a map.
- `^EvacNet.`: these tests run a host and a guest with lag in one process, mostly on small test maps.

The results are in `Saved/Logs/Evac.log`.

## Where to start reading

1. [EvacAnimInstance.cpp](Source/Evac/Private/Animation/EvacAnimInstance.cpp): what runs on the game thread and what runs on a worker thread.
2. [EvacMovementComponent.cpp](Source/Evac/Private/Characters/EvacMovementComponent.cpp): sprint and aiming inside movement prediction.
3. [EvacGameplayAbility_Fire.cpp](Source/Evac/Private/Combat/EvacGameplayAbility_Fire.cpp) and [EvacShotRules.h](Source/Evac/Private/Combat/EvacShotRules.h): how a shot is reported and checked.
4. [EvacBotSurvivorComponent.cpp](Source/Evac/Private/Match/EvacBotSurvivorComponent.cpp): how the bot takes a survivor and gives them back.
5. [Tests/Network](Source/Evac/Private/Tests/Network): how one test runs a host and a guest together.

## Left out on purpose

- **World Partition.** The map is small and stays in memory as a whole.
- **Iris.** There are only two players and a few dozen enemies. The standard replication is enough.
- **Significance Manager.** It makes distant actors cheaper, mostly on the game thread. In a fight the render thread limits the frame, so it would help little.
- **Push model.** The engine from the launcher is built without it for game targets.

## License

There is no open-source license. The code is published for reading.

## Contact

Karen Ghazaryan, [LinkedIn](https://www.linkedin.com/in/mr-karen-ghazaryan)
