#pragma once

#include "Commandlets/Commandlet.h"

#include "EvacDumpCommandlet.generated.h"

/**
 * Writes the value of every saved property of the game's own classes and assets to a text file, one sorted line per value. A
 * change that must not alter the game (a refactor, a class split, a rename) leaves the file the same, so two versions of the code
 * can be compared with a plain diff.
 *
 * UnrealEditor-Cmd.exe Evac.uproject -run=EvacDump -Out=<file> [-Maps]
 * -Maps adds the levels in /Game/Evac and their actors, which takes much longer.
 */
UCLASS()
class UEvacDumpCommandlet final : public UCommandlet
{
	GENERATED_BODY()

public:
	UEvacDumpCommandlet();

	virtual int32 Main(const FString& Params) override;
};
