#include "UI/Game/EvacHitMarks.h"

void FEvacHitMarks::DropOld(const double Now)
{
	Marks.RemoveAll([Now](const FMark& Mark)
	{
		return Now - Mark.At >= LifeTime;
	});
}

float FEvacHitMarks::GetAngle(const FVector& From, const FVector& Body, const float ViewYaw)
{
	const FVector Direction = (From - Body).GetSafeNormal2D();
	return Direction.IsNearlyZero() ? 0.f : static_cast<float>(FRotator::NormalizeAxis(Direction.Rotation().Yaw - ViewYaw));
}

float FEvacHitMarks::GetStrength(const float Age)
{
	return 1.f - FMath::SmoothStep(WholeTime, LifeTime, FMath::Max(Age, 0.f));
}

void FEvacHitMarks::Note(const FVector& From, const FVector& Body, const double Now)
{
	DropOld(Now);
	const float Angle = GetAngle(From, Body, 0.f);
	FMark* Same = nullptr;
	float SameOff = SameWay;
	for (FMark& Mark : Marks)
	{
		const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(GetAngle(Mark.From, Body, 0.f), Angle));
		if (Off <= SameOff)
		{
			Same = &Mark;
			SameOff = Off;
		}
	}
	if (Same == nullptr && Marks.Num() >= MostMarks)
	{
		// No free slot, so replace the oldest mark.
		Same = &Marks[0];
		for (FMark& Mark : Marks)
		{
			Same = Mark.At < Same->At ? &Mark : Same;
		}
	}
	if (Same == nullptr)
	{
		Same = &Marks.AddDefaulted_GetRef();
	}
	Same->From = From;
	Same->At = Now;
}

bool FEvacHitMarks::HasFrom(const FVector& From, const FVector& Body, const double Since) const
{
	const float Angle = GetAngle(From, Body, 0.f);
	return Marks.ContainsByPredicate([&Body, Since, Angle](const FMark& Mark)
	{
		return Mark.At > Since && FMath::Abs(FMath::FindDeltaAngleDegrees(GetAngle(Mark.From, Body, 0.f), Angle)) <= SameWay;
	});
}

void FEvacHitMarks::GetArcs(const FVector& InBody, const float InViewYaw, const double InNow, TArray<FEvacHitArc>& OutArcs)
{
	DropOld(InNow);
	OutArcs.Reset(Marks.Num());
	for (const FMark& Mark : Marks)
	{
		FEvacHitArc& Arc = OutArcs.AddDefaulted_GetRef();
		Arc.Angle = GetAngle(Mark.From, InBody, InViewYaw);
		Arc.Strength = GetStrength(static_cast<float>(InNow - Mark.At));
	}
}
