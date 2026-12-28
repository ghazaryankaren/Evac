#pragma once

#include "CoreMinimal.h"

class AEvacCharacter;

/**
 * Where a remote shooter stood and looked over the last moments, as the server saw it. The report of a shot is sent again when its
 * packet is lost, while the shooter's moves go on arriving. Checked against the present alone, a good hit of a shooter who has
 * turned away in the meantime would be refused.
 */
class FEvacAimHistory
{
public:
	struct FSample
	{
		/** The hit has to be in line with the eyes, see GetShotOrigin for the shoulder. */
		FVector Eye = FVector::ZeroVector;
		FVector Shoulder = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;

		/** World time, s. */
		double Time = 0.0;
	};

	/** Returns where the shooter stands and looks now. */
	static FSample MakeSample(const AEvacCharacter* Shooter);

	/** Samples have to come in the order of their time. */
	void Add(const FSample& Sample);

	/** Returns the samples that are not older than KeptSeconds at this world time, the oldest first. */
	TConstArrayView<FSample> GetRecent(const double Now) const;

	/** Long enough for one lost report at a ping of 300 ms. A longer memory would accept hits far off the present aim. */
	static constexpr double KeptSeconds = 0.5;

private:
	TArray<FSample> Samples;
};
