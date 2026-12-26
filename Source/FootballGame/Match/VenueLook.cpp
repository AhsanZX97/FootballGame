#include "Match/VenueLook.h"
#include "Core/FootballLook.h"

namespace
{
	const FLinearColor White(0.95f, 0.97f, 1.0f);

	/** The goal at each end is the colour of whoever defends it. */
	FVenuePaint GoalFor(const FLinearColor& Team, float Glow)
	{
		return {FMath::Lerp(White, Team, 0.85f), Glow};
	}

	FVenueLook Rooftop()
	{
		FVenueLook Look;
		Look.Pitch = {FLinearColor(0.13f, 0.47f, 0.17f), 0.f, 0.95f};
		Look.OtherPitch = {FLinearColor(0.09f, 0.37f, 0.13f), 0.f, 0.95f};
		Look.Lines = {White, 0.15f};
		Look.Boards = {FLinearColor(0.06f, 0.09f, 0.20f)};
		Look.Rails = {FLinearColor(1.0f, 0.78f, 0.25f), 0.8f};
		Look.HomeGoal = GoalFor(FootballLook::HomeColour, 0.3f);
		Look.AwayGoal = GoalFor(FootballLook::AwayColour, 0.3f);
		Look.Nets = {White, 0.1f};
		return Look;
	}

	/** A sunny day in a green park. */
	FVenueLook Park()
	{
		FVenueLook Look;
		Look.Pitch = {FLinearColor(0.16f, 0.46f, 0.09f), 0.f, 0.95f};
		Look.OtherPitch = {FLinearColor(0.10f, 0.35f, 0.06f), 0.f, 0.95f};
		Look.Lines = {White, 0.15f};
		Look.Boards = {FLinearColor(0.80f, 0.82f, 0.84f)};
		Look.Panels = {FLinearColor(0.85f, 0.87f, 0.90f), FLinearColor(0.02f, 0.22f, 0.72f), FLinearColor(0.85f, 0.87f, 0.90f), FLinearColor(0.92f, 0.60f, 0.04f), FLinearColor(0.85f, 0.87f, 0.90f), FLinearColor(0.78f, 0.09f, 0.05f)};
		Look.Rails = {FLinearColor(0.03f, 0.20f, 0.10f)};
		Look.HomeGoal = {White, 0.2f, 0.4f};
		Look.AwayGoal = {White, 0.2f, 0.4f};
		Look.Nets = {White, 0.1f};
		Look.Fence = FVenueFence{FLinearColor(0.10f, 0.32f, 0.17f), 0.5f, 0.f, 26.f, 1.8f, true};

		FVenueLight Light;
		Light.Sun = FRotator(-48.0, -32.0, 0.0);
		Light.SunColour = FLinearColor(1.0f, 0.93f, 0.80f);
		Light.SunStrength = 5.2f;
		Light.ShadeStrength = 0.7f;
		Light.PhoneShadeStrength = 1.2f;
		Light.HazeColour = FLinearColor(0.42f, 0.66f, 0.88f);
		Light.HazeDensity = 0.006f;
		Light.HazeStart = 5000.f;
		Light.Sky = FVenueSky{FLinearColor(0.06f, 0.36f, 1.15f), FLinearColor(0.70f, 1.10f, 1.35f), FLinearColor(0.20f, 0.42f, 0.16f), FLinearColor(1.0f, 0.90f, 0.62f), 5.f, 0.f};
		Look.Light = Light;
		return Look;
	}

	/** High up among towers at night, lit by neon. */
	FVenueLook City()
	{
		FVenueLook Look;
		Look.Pitch = {FLinearColor(0.055f, 0.115f, 0.31f), 0.f, 0.6f};
		Look.OtherPitch = {FLinearColor(0.040f, 0.082f, 0.235f), 0.f, 0.6f};
		Look.Lines = {FLinearColor(0.25f, 0.95f, 1.0f), 1.1f};
		Look.Boards = {FLinearColor(0.045f, 0.040f, 0.12f), 0.f, 0.4f};
		Look.Rails = {FLinearColor(1.0f, 0.10f, 0.62f), 2.2f};
		Look.HomeGoal = GoalFor(FootballLook::HomeColour, 1.6f);
		Look.AwayGoal = GoalFor(FootballLook::AwayColour, 1.6f);
		Look.Nets = {FLinearColor(0.55f, 0.85f, 1.0f), 0.5f};
		Look.Fence = FVenueFence{FLinearColor(0.10f, 0.75f, 1.0f), 0.28f, 0.03f, 70.f, 2.2f, true};

		FVenueLight Light;
		Light.Sun = FRotator(-56.0, 30.0, 0.0);
		Light.SunColour = FLinearColor(0.66f, 0.74f, 1.0f);
		Light.SunStrength = 3.0f;
		Light.ShadeColour = FLinearColor(0.80f, 0.72f, 1.0f);
		Light.ShadeStrength = 2.0f;
		Light.PhoneShadeStrength = 1.2f;
		Light.HazeColour = FLinearColor(0.16f, 0.06f, 0.30f);
		Light.HazeDensity = 0.02f;
		Light.HazeStart = 2500.f;
		Light.Sky = FVenueSky{FLinearColor(0.012f, 0.012f, 0.075f), FLinearColor(0.42f, 0.10f, 0.42f), FLinearColor(0.05f, 0.02f, 0.10f), FLinearColor(0.95f, 0.62f, 0.90f), 9.f, 1.6f};
		Look.Light = Light;
		return Look;
	}

	/** Late in the day, on sand. */
	FVenueLook Desert()
	{
		FVenueLook Look;
		Look.Pitch = {FLinearColor(0.70f, 0.41f, 0.17f), 0.f, 0.95f};
		Look.OtherPitch = {FLinearColor(0.60f, 0.33f, 0.13f), 0.f, 0.95f};
		Look.Lines = {White, 0.35f};
		Look.Boards = {FLinearColor(0.52f, 0.23f, 0.10f), 0.f, 0.9f};
		Look.Panels = {FLinearColor(0.50f, 0.21f, 0.09f), FLinearColor(0.62f, 0.31f, 0.14f), FLinearColor(0.50f, 0.21f, 0.09f), FLinearColor(0.05f, 0.33f, 0.38f)};
		Look.Rails = {FLinearColor(0.30f, 0.15f, 0.06f)};
		Look.HomeGoal = GoalFor(FootballLook::HomeColour, 0.3f);
		Look.AwayGoal = GoalFor(FootballLook::AwayColour, 0.3f);
		Look.Nets = {White, 0.1f};
		Look.Fence = FVenueFence{FLinearColor(0.62f, 0.44f, 0.24f), 0.55f, 0.f, 38.f, 2.4f, false};

		FVenueLight Light;
		Light.Sun = FRotator(-34.0, -46.0, 0.0);
		Light.SunColour = FLinearColor(1.0f, 0.82f, 0.58f);
		Light.SunStrength = 5.4f;
		Light.ShadeStrength = 0.7f;
		Light.PhoneShadeStrength = 1.2f;
		Light.HazeColour = FLinearColor(0.88f, 0.56f, 0.30f);
		Light.HazeDensity = 0.007f;
		Light.HazeStart = 5000.f;
		Light.Sky = FVenueSky{FLinearColor(0.03f, 0.40f, 1.05f), FLinearColor(1.30f, 1.02f, 0.62f), FLinearColor(0.62f, 0.38f, 0.18f), FLinearColor(1.0f, 0.78f, 0.42f), 6.f, 0.f};
		Look.Light = Light;
		return Look;
	}
}

FVenueLook Venues::Look(EVenue Venue)
{
	switch (Venue)
	{
	case EVenue::Park: return Park();
	case EVenue::City: return City();
	case EVenue::Desert: return Desert();
	default: return Rooftop();
	}
}
