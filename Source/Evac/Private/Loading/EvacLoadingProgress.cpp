#include "Loading/EvacLoadingProgress.h"

#include "HAL/PlatformTime.h"

float FEvacLoadingProgress::Advance()
{
	const double Now = FPlatformTime::Seconds();
	if (Started <= 0.0)
	{
		Started = Now;
		Last = Now;
	}
	const float Step = FMath::Min(static_cast<float>(Now - Last), LongestStep);
	Last = Now;
	float Wanted = Target.load();
	if (bBlind)
	{
		// The line creeps toward this value and slows down as it gets closer.
		constexpr float CreepShare = 0.62f;
		constexpr float CreepSeconds = 4.f;
		const float Crept = CreepShare * (1.f - FMath::Exp(-static_cast<float>(Now - Started) / CreepSeconds));
		Wanted = FMath::Max(Wanted, Crept);
	}
	// The whole line takes at least this long, s, so the player sees the route being drawn.
	constexpr float WholeWaySeconds = 1.5f;
	constexpr float AlmostWhole = 0.999f;
	const float Next = FMath::Max(Shown.load(), FMath::Min(Wanted, Shown.load() + Step / WholeWaySeconds));
	Shown = Next > AlmostWhole ? 1.f : Next;
	return Shown;
}

int32 FEvacLoadingProgress::GetPhase(const float Share)
{
	constexpr float RouteEnd = 0.35f;
	constexpr float DistrictEnd = 0.78f;
	if (Share < RouteEnd)
	{
		return 0;
	}
	if (Share < DistrictEnd)
	{
		return 1;
	}
	return Share < 1.f ? 2 : 3;
}
