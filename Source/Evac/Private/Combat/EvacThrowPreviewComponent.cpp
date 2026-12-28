#include "Combat/EvacThrowPreviewComponent.h"

#include "Combat/EvacGrenadeDefinition.h"
#include "Components/DecalComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace EvacThrowPreview
{
	/** Time step of the predicted flight, s. */
	constexpr float Step = 1.f / 60.f;

	/** The dashes move along the path toward the target at DashSpeed. */
	constexpr float DashLength = 34.f;
	constexpr float DashSpacing = 58.f;
	constexpr float DashSpeed = 220.f;

	/** A piece of a dash shorter than this at the end of the path is not shown. */
	constexpr double ShortestDash = 4.0;

	/** The last dash ends this far before the end of the path. */
	constexpr double EndGap = 0.5;

	constexpr int32 MostDashes = 64;

	/** The dashes start out transparent at the hand and reach full opacity this far from it, cm. */
	constexpr float FadeIn = 120.f;

	/** Opacity of the dashes past the first bounce, 1 is full. */
	constexpr float AfterBounce = 0.35f;

	/** Width scale of the dash mesh at full opacity. */
	constexpr float Thickness = 0.026f;

	/** Share of that thickness at the hand, and how much faster it grows than the opacity. */
	constexpr float ThinShare = 0.35f;
	constexpr float ThickenRate = 1.5f;

	/** Below this speed, cm/s, the grenade counts as stopped, the same as in the projectile movement. */
	constexpr float StopSpeed = 5.f;

	/** At most this many bounces within one step. */
	constexpr int32 MaxPasses = 4;

	/** The grenade is moved this far off a surface it touched, cm, so that the next sweep does not start inside. */
	constexpr float SurfaceGap = 0.1f;

	constexpr float RingDepth = 160.f;

	/** The same things the real grenade bounces off (AEvacGrenade): the world, not characters. */
	FCollisionResponseParams GetResponses()
	{
		FCollisionResponseParams Responses(ECR_Ignore);
		Responses.CollisionResponse.SetResponse(ECC_WorldStatic, ECR_Block);
		Responses.CollisionResponse.SetResponse(ECC_WorldDynamic, ECR_Block);
		return Responses;
	}

	struct FFlight
	{
		FVector At = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		bool bAtRest = false;
	};

	/** Advances the grenade by one step, including any bounces within it. The first touch is added to the path. */
	void TakeStep(const UWorld* World, const FCollisionQueryParams& InParams, FFlight& OutFlight, FEvacThrowPath& OutPath)
	{
		if (!IsValid(World))
		{
			return;
		}
		const FVector Gravity(0.f, 0.f, World->GetGravityZ());
		const FCollisionShape Ball = FCollisionShape::MakeSphere(UEvacGrenadeDefinition::CollisionRadius);
		const FCollisionResponseParams Responses = GetResponses();

		float Left = Step;
		for (int32 Pass = 0; Pass < MaxPasses && Left > 0.f; ++Pass)
		{
			const FVector Move = OutFlight.Velocity * Left + Gravity * (0.5f * Left * Left);
			FHitResult Hit;
			const FVector To = OutFlight.At + Move;
			if (!World->SweepSingleByChannel(Hit, OutFlight.At, To, FQuat::Identity, ECC_WorldDynamic, Ball, InParams, Responses))
			{
				OutFlight.At += Move;
				OutFlight.Velocity += Gravity * Left;
				return;
			}
			if (Hit.bStartPenetrating)
			{
				OutFlight.At += Hit.Normal * (Hit.PenetrationDepth + SurfaceGap);
				OutFlight.Velocity = FEvacThrowPath::Bounce(OutFlight.Velocity, Hit.Normal, UEvacGrenadeDefinition::Bounciness,
					UEvacGrenadeDefinition::Friction);
				return;
			}
			OutFlight.At = Hit.Location + Hit.Normal * SurfaceGap;
			OutFlight.Velocity = FEvacThrowPath::Bounce(OutFlight.Velocity + Gravity * (Left * Hit.Time), Hit.Normal,
				UEvacGrenadeDefinition::Bounciness, UEvacGrenadeDefinition::Friction);
			Left *= 1.f - Hit.Time;
			if (OutPath.FirstTouch == INDEX_NONE)
			{
				OutPath.Points.Add(OutFlight.At);
				OutPath.FirstTouch = OutPath.Points.Num() - 1;
			}
			if (OutFlight.Velocity.Size() < StopSpeed)
			{
				OutFlight.bAtRest = true;
				return;
			}
		}
	}
}

FVector FEvacThrowPath::GetStart(const AActor* Thrower, const UEvacGrenadeDefinition* Grenade, const FRotator& Aim)
{
	// Gap between the grenade and a wall, cm.
	constexpr float WallGap = 1.f;
	if (!IsValid(Thrower) || !IsValid(Grenade))
	{
		return IsValid(Thrower) ? Thrower->GetActorLocation() : FVector::ZeroVector;
	}
	const FVector Middle = Thrower->GetActorLocation() + FVector(0.f, 0.f, Grenade->ReleaseOffset.Z);
	const FVector Hand = Thrower->GetActorLocation() + FRotator(0.f, Aim.Yaw, 0.f).RotateVector(Grenade->ReleaseOffset);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacThrowStart), /*bInTraceComplex=*/false, Thrower);
	const FCollisionShape Shape = FCollisionShape::MakeSphere(UEvacGrenadeDefinition::CollisionRadius + WallGap);
	FHitResult Wall;
	// The same things stop the hand and the grenade: a closed door as well as a wall.
	const bool bWall = Thrower->GetWorld()->SweepSingleByChannel(Wall, Middle, Hand, FQuat::Identity, ECC_WorldDynamic, Shape, Params,
		EvacThrowPreview::GetResponses());
	return bWall ? FVector(Wall.Location) : Hand;
}

FVector FEvacThrowPath::Bounce(const FVector& Velocity, const FVector& Normal, const float Bounciness, const float Friction)
{
	const double Into = FVector::DotProduct(Velocity, Normal);
	if (Into > 0.0)
	{
		return Velocity;
	}
	const FVector Back = Normal * -Into;
	return (Velocity + Back) * FMath::Clamp(1.f - Friction, 0.f, 1.f) + Back * FMath::Max(Bounciness, 0.f);
}

FEvacThrowPath FEvacThrowPath::Predict(const UWorld* World, const FVector& Start, const FVector& Velocity,
	const UEvacGrenadeDefinition* Grenade, const AActor* Thrower)
{
	if (!IsValid(World) || !IsValid(Grenade))
	{
		return FEvacThrowPath();
	}
	FEvacThrowPath Path;
	Path.Points.Add(Start);
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(EvacThrowPreview), /*bInTraceComplex=*/false, Thrower);
	EvacThrowPreview::FFlight Flight;
	Flight.At = Start;
	Flight.Velocity = Velocity;
	for (float Time = 0.f; Time < Grenade->Fuse && !Flight.bAtRest; Time += EvacThrowPreview::Step)
	{
		EvacThrowPreview::TakeStep(World, Params, Flight, Path);
		// A point within 1 cm of the last one adds nothing.
		if (FVector::DistSquared(Flight.At, Path.Points.Last()) > 1.0)
		{
			Path.Points.Add(Flight.At);
		}
	}
	Path.End = Flight.At;
	if (Path.FirstTouch == INDEX_NONE)
	{
		Path.FirstTouch = Path.Points.Num() - 1;
	}
	return Path;
}

double FEvacThrowPath::GetLength(const TConstArrayView<FVector> Path)
{
	double Sum = 0.0;
	for (int32 Index = 1; Index < Path.Num(); ++Index)
	{
		Sum += FVector::Dist(Path[Index - 1], Path[Index]);
	}
	return Sum;
}

bool FEvacThrowPath::TryGetPointAt(const TConstArrayView<FVector> InPath, const double InDistance, FVector& OutPoint, FVector& OutWay)
{
	double Left = InDistance;
	for (int32 Index = 1; Index < InPath.Num(); ++Index)
	{
		const double Piece = FVector::Dist(InPath[Index - 1], InPath[Index]);
		if (Left <= Piece && Piece > UE_KINDA_SMALL_NUMBER)
		{
			OutWay = (InPath[Index] - InPath[Index - 1]) / Piece;
			OutPoint = InPath[Index - 1] + OutWay * Left;
			return true;
		}
		Left -= Piece;
	}
	return false;
}

UEvacThrowPreviewComponent::UEvacThrowPreviewComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

USplineMeshComponent* UEvacThrowPreviewComponent::GetDash(const int32 Index, const UEvacGrenadeDefinition* Grenade)
{
	if (!IsValid(Grenade))
	{
		return nullptr;
	}
	if (!Dashes.IsValidIndex(Index))
	{
		USplineMeshComponent* Dash = NewObject<USplineMeshComponent>(GetOwner(), NAME_None, RF_Transient);
		Dash->SetMobility(EComponentMobility::Movable);
		Dash->SetStaticMesh(Grenade->PreviewMesh);
		// The engine's cylinder is aligned with its Z axis.
		Dash->SetForwardAxis(ESplineMeshAxis::Z, /*bUpdateMesh=*/false);
		if (IsValid(Grenade->PreviewMaterial))
		{
			Dash->SetMaterial(0, Grenade->PreviewMaterial);
		}
		Dash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Dash->SetCastShadow(false);
		Dash->SetCanEverAffectNavigation(false);
		Dash->SetOnlyOwnerSee(false);
		Dash->RegisterComponent();
		Dashes.Add(Dash);
	}
	return Dashes[Index];
}

void UEvacThrowPreviewComponent::Show(const UEvacGrenadeDefinition* Grenade, const FVector& Start, const FVector& Velocity)
{
	if (!IsValid(Grenade))
	{
		return;
	}
	const UWorld* World = GetWorld();
	if (!IsValid(World) || !IsValid(Grenade->PreviewMesh))
	{
		return;
	}
	const FEvacThrowPath Path = FEvacThrowPath::Predict(World, Start, Velocity, Grenade, GetOwner());
	bShown = true;
	ShowDashes(Grenade, Path);
	ShowRing(Grenade, Path.End);
}

void UEvacThrowPreviewComponent::ShowDashes(const UEvacGrenadeDefinition* Grenade, const FEvacThrowPath& Path)
{
	if (!IsValid(Grenade) || Path.Points.IsEmpty())
	{
		return;
	}
	const double Whole = FEvacThrowPath::GetLength(Path.Points);
	const double ToTouch = FEvacThrowPath::GetLength(MakeArrayView(Path.Points.GetData(), Path.FirstTouch + 1));

	// The dashes move along the path: the whole row shifts by one spacing and then starts over.
	const double Shift = FMath::Fmod(GetWorld()->GetTimeSeconds() * EvacThrowPreview::DashSpeed,
		static_cast<double>(EvacThrowPreview::DashSpacing));
	int32 Used = 0;
	for (double From = Shift; From < Whole && Used < EvacThrowPreview::MostDashes; From += EvacThrowPreview::DashSpacing)
	{
		FVector DashStart;
		FVector StartWay;
		FVector DashEnd;
		FVector EndWay;
		const double Until = FMath::Min(From + EvacThrowPreview::DashLength, Whole - EvacThrowPreview::EndGap);
		if (Until - From < EvacThrowPreview::ShortestDash
			|| !FEvacThrowPath::TryGetPointAt(Path.Points, From, DashStart, StartWay)
			|| !FEvacThrowPath::TryGetPointAt(Path.Points, Until, DashEnd, EndWay))
		{
			break;
		}
		USplineMeshComponent* Dash = GetDash(Used++, Grenade);
		const double Long = Until - From;
		const float Strength = From > ToTouch ? EvacThrowPreview::AfterBounce : 1.f;
		const float Alpha = static_cast<float>(FMath::Clamp(From / EvacThrowPreview::FadeIn, 0.0, 1.0)) * Strength;
		const float Width = EvacThrowPreview::Thickness
			* FMath::Lerp(EvacThrowPreview::ThinShare, 1.f, FMath::Min(1.f, Alpha * EvacThrowPreview::ThickenRate));
		Dash->SetStartScale(FVector2D(Width, Width), /*bUpdateMesh=*/false);
		Dash->SetEndScale(FVector2D(Width, Width), /*bUpdateMesh=*/false);
		// The spline points are in world space, so the component stays at the origin.
		Dash->SetWorldTransform(FTransform::Identity);
		Dash->SetStartAndEnd(DashStart, StartWay * Long, DashEnd, EndWay * Long, /*bUpdateMesh=*/true);
		Dash->SetCustomPrimitiveDataFloat(0, Alpha);
		Dash->SetVisibility(true);
	}
	for (int32 Index = Used; Index < Dashes.Num(); ++Index)
	{
		Dashes[Index]->SetVisibility(false);
	}
}

void UEvacThrowPreviewComponent::ShowRing(const UEvacGrenadeDefinition* Grenade, const FVector& Place)
{
	if (!IsValid(Grenade) || !IsValid(Grenade->PreviewRing))
	{
		return;
	}
	if (!IsValid(Ring))
	{
		Ring = NewObject<UDecalComponent>(GetOwner(), NAME_None, RF_Transient);
		Ring->SetUsingAbsoluteLocation(true);
		Ring->SetUsingAbsoluteRotation(true);
		Ring->SetUsingAbsoluteScale(true);
		Ring->SetDecalMaterial(Grenade->PreviewRing);
		Ring->SetFadeScreenSize(0.f);
		Ring->RegisterComponent();
	}
	// A decal projects along its X axis: point it down and make it as wide as the blast.
	Ring->DecalSize = FVector(EvacThrowPreview::RingDepth, Grenade->Radius, Grenade->Radius);
	Ring->SetWorldLocationAndRotation(Place, FRotator(-90.f, 0.f, 0.f));
	Ring->MarkRenderStateDirty();
	Ring->SetVisibility(true);
}

void UEvacThrowPreviewComponent::Hide()
{
	if (!bShown)
	{
		return;
	}
	bShown = false;
	for (USplineMeshComponent* Dash : Dashes)
	{
		if (IsValid(Dash))
		{
			Dash->SetVisibility(false);
		}
	}
	if (IsValid(Ring))
	{
		Ring->SetVisibility(false);
	}
}

void UEvacThrowPreviewComponent::OnComponentDestroyed(const bool bDestroyingHierarchy)
{
	Dashes.Reset();
	Ring = nullptr;
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}
