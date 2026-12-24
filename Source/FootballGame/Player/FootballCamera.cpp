#include "Player/FootballCamera.h"
#include "Ball/MatchBall.h"
#include "Camera/CameraComponent.h"
#include "Core/JustFootballSettings.h"
#include "Player/Footballer.h"

AFootballCamera::AFootballCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	GetCameraComponent()->bConstrainAspectRatio = false;
	GetCameraComponent()->SetFieldOfView(70.f);
}

void AFootballCamera::Follow(AFootballer* InPlayer, AMatchBall* InBall)
{
	Player = InPlayer;
	Ball = InBall;
	Snap();
}

void AFootballCamera::CycleMode()
{
	Mode = static_cast<EFootballCameraMode>((static_cast<uint8>(Mode) + 1) % 3);
}

void AFootballCamera::AddZoom(double Amount)
{
	Zoom = FMath::Clamp(Zoom + Amount, 0.7, 1.4);
}

void AFootballCamera::Shake(double Strength)
{
	ShakeAmount = FMath::Max(ShakeAmount, Strength);
}

void AFootballCamera::Snap()
{
	if (Player && Ball)
	{
		GetGoalView(SmoothLocation, SmoothRotation);
		SetActorLocationAndRotation(SmoothLocation, SmoothRotation);
	}
}

void AFootballCamera::GetGoalView(FVector& OutLocation, FRotator& OutRotation) const
{
	const FArenaTuning& Arena = UJustFootballSettings::Get().Arena;
	const FVector PlayerAt = Player->GetActorLocation();
	const FVector BallAt = Ball->GetState().Position;
	const double Forward = Football::AttackSign(Player->GetTeam());

	if (Mode == EFootballCameraMode::Broadcast)
	{
		const double FocusX = FMath::Clamp((PlayerAt.X + BallAt.X) * 0.35, -Arena.HalfLength * 0.4, Arena.HalfLength * 0.4);
		OutLocation = FVector(FocusX, -Forward * (Arena.HalfWidth + 1150.0) * Zoom, 1250.0 * Zoom);
		OutRotation = (FVector(FocusX, Forward * 60.0, 0.0) - OutLocation).Rotation();
		return;
	}

	const bool bClose = Mode == EFootballCameraMode::Action;
	const double Lean = bClose ? 0.2 : 0.4;
	const double BaseDistance = bClose ? 760.0 : 1120.0;
	const double Pitch = bClose ? -19.0 : -27.0;

	FVector Focus = FMath::Lerp(PlayerAt, FVector(BallAt.X, BallAt.Y, PlayerAt.Z), Lean);
	Focus.Y = FMath::Clamp(Focus.Y, -Arena.HalfWidth * 0.6, Arena.HalfWidth * 0.6);
	Focus.Z = 90.0 + FMath::Max(0.0, BallAt.Z - 250.0) * 0.25;

	// Normal jumps stay in shot. Follow the ones on the moon.
	Focus.Z += FMath::Max(0.0, Player->GetFeet().Z - 200.0) * 0.8;

	// A ball behind the player would drop off the bottom of the screen, so back off.
	const double Behind = FMath::Max(0.0, (PlayerAt.X - BallAt.X) * Forward);
	const double Spread = FVector::Dist2D(PlayerAt, BallAt);

	// Step back from a giant, or there is nothing to see but their back.
	const double Huge = FMath::Max(0.0, Player->GetSize() - 1.0) * 260.0;
	const double Distance = (BaseDistance + Spread * 0.22 + Behind * 0.6 + Huge) * Zoom;

	OutRotation = FRotator(Pitch, Forward > 0.0 ? 0.0 : 180.0, 0.0);
	OutLocation = Focus - OutRotation.Vector() * Distance;
}

void AFootballCamera::Tick(float DeltaTime)
{
	constexpr double FollowRate = 5.0;
	constexpr double ShakeDecay = 3.5;
	constexpr double ShakeDistance = 26.0;

	Super::Tick(DeltaTime);
	if (!Player || !Ball)
	{
		return;
	}

	FVector Location;
	FRotator Rotation;
	GetGoalView(Location, Rotation);
	SmoothLocation = FMath::VInterpTo(SmoothLocation, Location, DeltaTime, FollowRate);
	SmoothRotation = FMath::RInterpTo(SmoothRotation, Rotation, DeltaTime, FollowRate);

	constexpr double MoodRate = 4.0;
	SmoothMood = FMath::CInterpTo(SmoothMood, Mood, DeltaTime, MoodRate);
	FPostProcessSettings& Picture = GetCameraComponent()->PostProcessSettings;
	Picture.bOverride_SceneColorTint = true;
	Picture.SceneColorTint = SmoothMood;

	ShakeAmount = FMath::Max(0.0, ShakeAmount - ShakeDecay * DeltaTime);
	ShakeTime += DeltaTime;
	const FVector Jolt = FVector(0.0, FMath::Sin(ShakeTime * 71.0), FMath::Cos(ShakeTime * 87.0)) * (ShakeAmount * ShakeAmount * ShakeDistance);

	SetActorLocationAndRotation(SmoothLocation + SmoothRotation.RotateVector(Jolt), SmoothRotation);
}
