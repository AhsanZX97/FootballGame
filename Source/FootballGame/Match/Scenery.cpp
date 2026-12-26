#include "Match/Scenery.h"
#include "Core/FootballLook.h"
#include "Core/JustFootballSettings.h"
#include "Engine/StaticMesh.h"

namespace
{
	/** The pitch that everything below is laid out for, which is the one for a 1v1. */
	const FVector2D UsualPitch(1500.0, 900.0);

	/** Puts things down, remembering where, so that what is scattered later keeps off them. */
	class FLayout
	{
	public:
		FLayout(const FArenaTuning& InArena, int32 Seed) : Arena(InArena), Random(Seed) {}

		FSurroundings Around;

		/** How much bigger than usual the pitch is, on each side. */
		FVector2D Extra() const { return FVector2D(Arena.HalfLength, Arena.HalfWidth) - UsualPitch; }
		FVector2D Stretch() const { return FVector2D(Arena.HalfLength, Arena.HalfWidth) / UsualPitch; }

		/** Where a spot beside the usual pitch ends up beside this one: just as far from the boards. */
		FVector Beside(const FVector& Spot) const
		{
			const auto Move = [](double Along, double Edge, double By) { return FMath::Abs(Along) < Edge ? Along : Along + FMath::Sign(Along) * By; };
			return FVector(Move(Spot.X, UsualPitch.X, Extra().X), Move(Spot.Y, UsualPitch.Y, Extra().Y), Spot.Z);
		}

		FRandomStream& Dice() { return Random; }

		FScenery& Kind(const TCHAR* Mesh, float Glow = 0.f)
		{
			FScenery* Known = Around.Things.FindByPredicate([Mesh, Glow](const FScenery& Thing) { return Thing.Mesh == Mesh && Thing.Glow == Glow; });
			if (!Known)
			{
				Known = &Around.Things.AddDefaulted_GetRef();
				Known->Mesh = Mesh;
				Known->Glow = Glow;
			}
			return *Known;
		}

		/** At is a spot beside the usual pitch, as it is for everything here that does not say otherwise. */
		void Put(const TCHAR* Mesh, const FVector& At, double Yaw = 0.0, const FVector& Scale = FVector::OneVector)
		{
			PutExactly(Mesh, Beside(At), Yaw, Scale);
		}

		void PutExactly(const TCHAR* Mesh, const FVector& At, double Yaw, const FVector& Scale)
		{
			Kind(Mesh).Places.Add(FTransform(FRotator(0.0, Yaw, 0.0), At, Scale));
			Taken.Add({FVector2D(At), Girth(Mesh) * FMath::Max(Scale.X, Scale.Y)});
		}

		void Put(const TCHAR* Mesh, const FVector& At, double Yaw, double Scale) { Put(Mesh, At, Yaw, FVector(Scale)); }

		/** Here, and turned half round the centre spot, so that it looks the same from either goal. */
		void PutAtBothEnds(const TCHAR* Mesh, const FVector& At, double Yaw = 0.0, double Scale = 1.0)
		{
			Put(Mesh, At, Yaw, Scale);
			Put(Mesh, FVector(-At.X, -At.Y, At.Z), Yaw + 180.0, Scale);
		}

		/** A plain painted shape, which is 100 cm across before it is stretched. It goes exactly there. */
		void Shape(const TCHAR* Mesh, const FVector& Middle, const FVector& Size, const FLinearColor& Colour, float Glow = 0.f)
		{
			FScenery& Shapes = Kind(Mesh, Glow);
			Shapes.Places.Add(FTransform(FRotator::ZeroRotator, Middle, Size / 100.0));
			Shapes.Tints.Add(Colour);
			Shapes.bShadow = false;
		}

		/** Nothing is scattered here, which is also exact. */
		void KeepClear(const FVector2D& Middle, const FVector2D& Size) { Clear.Add(FBox2D(Middle - Size * 0.5, Middle + Size * 0.5)); }

		/** Dots things about between two rectangles round the pitch, given as how far they reach from the centre spot. */
		void Scatter(TConstArrayView<const TCHAR*> Meshes, int32 Count, const FVector2D& Inner, const FVector2D& Outer, double Gap, double Smallest, double Biggest)
		{
			constexpr int32 Patience = 40;
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const TCHAR* Mesh = Meshes[Random.RandHelper(Meshes.Num())];
				const double Scale = Random.FRandRange(Smallest, Biggest);
				const double Yaw = Random.FRandRange(0.0, 360.0);
				for (int32 Try = 0; Try < Patience; ++Try)
				{
					const FVector2D Spot(Random.FRandRange(-Outer.X, Outer.X), Random.FRandRange(-Outer.Y, Outer.Y));
					const bool bInside = FMath::Abs(Spot.X) < Inner.X && FMath::Abs(Spot.Y) < Inner.Y;
					if (!bInside && Fits(Mesh, FVector2D(Beside(FVector(Spot, 0.0))), Scale, Gap))
					{
						Put(Mesh, FVector(Spot, 0.0), Yaw, Scale);
						break;
					}
				}
			}
		}

		FBox BoundsOf(const TCHAR* Mesh) const
		{
			const UStaticMesh* Model = Venues::LoadModel(Mesh);
			return Model ? Model->GetBoundingBox() : FBox(FVector(-100.0), FVector(100.0));
		}

	private:
		struct FSpot
		{
			FVector2D At;
			double Radius;
		};

		double Girth(const TCHAR* Mesh) const
		{
			const FBox Box = BoundsOf(Mesh);
			return FMath::Max(Box.Min.GetAbs().Size2D(), Box.Max.GetAbs().Size2D());
		}

		bool Fits(const TCHAR* Mesh, const FVector2D& Spot, double Scale, double Gap) const
		{
			constexpr int32 Around8 = 8;
			const double Radius = Girth(Mesh) * Scale;
			const double Height = BoundsOf(Mesh).Max.Z * Scale;
			for (int32 Index = 0; Index < Around8; ++Index)
			{
				const FVector2D Edge = Spot + FVector2D(Radius, 0.0).GetRotated(360.0 * Index / Around8);
				if (Height > Venues::Headroom(FVector(Edge, 0.0), Arena))
				{
					return false;
				}
			}
			return !Clear.ContainsByPredicate([&Spot, Radius](const FBox2D& Box) { return Box.ComputeSquaredDistanceToPoint(Spot) < Radius * Radius; })
				&& !Taken.ContainsByPredicate([&Spot, Radius, Gap](const FSpot& Other) { return FVector2D::Distance(Spot, Other.At) < Radius + Other.Radius + Gap; });
		}

		const FArenaTuning& Arena;
		FRandomStream Random;
		TArray<FSpot> Taken;
		TArray<FBox2D> Clear;
	};

	const TCHAR* const Cube = TEXT("Cube");
	const TCHAR* const Disc = TEXT("Cylinder");

	/** Fills most of the seats of a stand put down with Put. */
	void SeatFans(FLayout& Lay, const FVector& StandAt, double Yaw)
	{
		// As they are modelled in stand(), in scenery.py.
		constexpr int32 Rows = 5;
		constexpr int32 Seats = 20;
		constexpr double Full = 0.62;
		const TCHAR* const Fans[] = {TEXT("Fan_A"), TEXT("Fan_B"), TEXT("Fan_C"), TEXT("Fan_D")};

		const FTransform Stand(FRotator(0.0, Yaw, 0.0), StandAt);
		for (int32 Row = 0; Row < Rows; ++Row)
		{
			for (int32 Seat = 0; Seat < Seats; ++Seat)
			{
				if (Lay.Dice().FRand() < Full)
				{
					const FVector At(-30.0 - Row * 82.0, -589.0 + Seat * 62.0, 66.0 + Row * 40.0);
					Lay.Put(Fans[Lay.Dice().RandHelper(4)], Stand.TransformPosition(At), Yaw + Lay.Dice().FRandRange(-14.0, 14.0));
				}
			}
		}
	}

	void LayPark(FLayout& Lay)
	{
		const FLinearColor Lawn(0.115f, 0.36f, 0.075f);
		const FLinearColor Gravel(0.62f, 0.50f, 0.34f);
		constexpr double Horizon = 90000.0;
		constexpr double PathWidth = 210.0;
		const double PathEnd = 2350.0 + Lay.Extra().X;
		const double PathSide = 1600.0 + Lay.Extra().Y;
		const double Lane = 4300.0 + Lay.Extra().X;
		const double Water = 3250.0 + Lay.Extra().X;
		constexpr double FarEnd = 9500.0;

		const auto Flat = [&Lay](const TCHAR* Mesh, const FVector2D& Middle, const FVector2D& Size, double Top, const FLinearColor& Colour)
		{
			constexpr double Thickness = 10.0;
			Lay.Shape(Mesh, FVector(Middle, Top - Thickness * 0.5), FVector(Size, Thickness), Colour);
		};
		const auto Path = [&Lay, &Flat, &Gravel](const FVector2D& Middle, const FVector2D& Size)
		{
			Flat(Cube, Middle, Size, -2.0, Gravel);
			Lay.KeepClear(Middle, Size);
		};
		Flat(Cube, FVector2D::ZeroVector, FVector2D(Horizon), -6.0, Lawn);

		// A path round the pitch, another across behind each goal, and one joining them past a fountain.
		for (const double Side : {-1.0, 1.0})
		{
			Path(FVector2D(Side * PathEnd, 0.0), FVector2D(PathWidth, PathSide * 2.0));
			Path(FVector2D(0.0, Side * PathSide), FVector2D(PathEnd * 2.0, PathWidth));
			for (const double Flank : {-1.0, 1.0})
			{
				Flat(Disc, FVector2D(Side * PathEnd, Flank * PathSide), FVector2D(PathWidth), -2.0, Gravel);
			}
			Path(FVector2D(Side * (PathEnd + FarEnd + PathWidth) * 0.5, 0.0), FVector2D(FarEnd - PathEnd - PathWidth, PathWidth));
			Path(FVector2D(Side * Lane, 0.0), FVector2D(PathWidth, FarEnd * 2.0));
			Flat(Disc, FVector2D(Side * Water, 0.0), FVector2D(1040.0), -1.0, Gravel);
			Lay.KeepClear(FVector2D(Side * Water, 0.0), FVector2D(1040.0));
		}
		Lay.PutAtBothEnds(TEXT("Fountain"), FVector(3250.0, 0.0, -1.0));
		for (const double Side : {-1.0, 1.0})
		{
			Lay.PutAtBothEnds(TEXT("Bench"), FVector(3250.0, Side * 590.0, -4.0), Side * -90.0, 1.1);
			Lay.PutAtBothEnds(TEXT("Flowers"), FVector(2020.0, Side * 420.0, -4.0), 90.0, 1.5);
			Lay.PutAtBothEnds(TEXT("Flowers"), FVector(2020.0, Side * 860.0, -4.0), 90.0, 1.5);
			Lay.PutAtBothEnds(TEXT("Bush"), FVector(2020.0, Side * 640.0, -4.0), 20.0, 0.9);
			Lay.PutAtBothEnds(TEXT("Floodlight"), FVector(1950.0, Side * 2100.0, -6.0), Side * 90.0 + 180.0 + Side * 42.0);
		}

		// Fans along one touchline, and the clubhouse along the other.
		for (const double Along : {-690.0, 690.0})
		{
			const FVector At(Along, 1800.0, -6.0);
			Lay.Put(TEXT("Stand"), At, -90.0);
			SeatFans(Lay, At, -90.0);
		}
		Lay.Put(TEXT("Clubhouse"), FVector(-150.0, -3050.0, -6.0), 90.0, 1.15);
		for (const double Along : {-1500.0, -1050.0, -600.0, 300.0, 750.0, 1200.0})
		{
			Lay.Put(TEXT("Bench"), FVector(Along, -1790.0, -4.0), 90.0, 1.1);
		}
		Lay.Put(TEXT("Picnic"), FVector(1300.0, -2350.0, -4.0), 25.0, 1.5);
		Lay.PutAtBothEnds(TEXT("Picnic"), FVector(2950.0, 1150.0, -4.0), -15.0, 1.5);
		Lay.PutAtBothEnds(TEXT("Clubhouse"), FVector(5700.0, -2100.0, -6.0), 180.0, 1.2);

		const TCHAR* const Trees[] = {TEXT("Tree_Oak"), TEXT("Tree_Elm"), TEXT("Tree_Oak"), TEXT("Tree_Blossom"), TEXT("Tree_Pine")};
		const TCHAR* const TallTrees[] = {TEXT("Tree_Oak"), TEXT("Tree_Elm"), TEXT("Tree_Pine"), TEXT("Tree_Pine")};
		const TCHAR* const Low[] = {TEXT("Bush"), TEXT("Flowers"), TEXT("Bush")};
		Lay.Scatter(Trees, 46, FVector2D(2500.0, 2300.0), FVector2D(7200.0, 5600.0), 60.0, 0.85, 1.15);
		Lay.Scatter(Low, 40, FVector2D(2500.0, 1900.0), FVector2D(6500.0, 5000.0), 60.0, 0.9, 1.6);
		Lay.Scatter(TallTrees, 60, FVector2D(7200.0, 5600.0), FVector2D(13000.0, 12000.0), 0.0, 1.1, 1.7);

		// Hills all the way round.
		constexpr int32 Hills = 15;
		for (int32 Index = 0; Index < Hills; ++Index)
		{
			const FVector At = FRotator(0.0, 360.0 * Index / Hills, 0.0).Vector() * Lay.Dice().FRandRange(19000.0, 24000.0);
			const double Wide = Lay.Dice().FRandRange(70.0, 105.0);
			Lay.Put(TEXT("Hill"), At - FVector(0.0, 0.0, 20.0), Lay.Dice().FRandRange(0.0, 360.0), FVector(Wide, Wide, Lay.Dice().FRandRange(14.0, 27.0)));
		}

		// People out for a walk behind each goal.
		int32 Walk = 0;
		for (const double Side : {-1.0, 1.0})
		{
			for (const double Way : {-1.0, 1.0})
			{
				FTraffic Walkers;
				Walkers.Mesh = Walk % 2 == 0 ? TEXT("Walker_A") : TEXT("Walker_B");
				Walkers.From = FVector(Side * Lane + Way * 50.0, -Way * FarEnd, -2.0);
				Walkers.To = FVector(Side * Lane + Way * 50.0, Way * FarEnd, -2.0);
				Walkers.Speed = 150.0 + 25.0 * Walk++;
				Walkers.Count = 7;
				Walkers.Scale = 1.1;
				Walkers.Hop = 14.0;
				Walkers.HopLength = 75.0;
				Lay.Around.Traffic.Add(Walkers);
			}
		}
	}

	void LayCity(FLayout& Lay)
	{
		constexpr double Street = -6000.0;
		constexpr double Block = 2600.0;
		constexpr int32 Blocks = 6;
		const FLinearColor Ground(0.012f, 0.012f, 0.035f);
		const FLinearColor Neon[] = {FLinearColor(0.05f, 0.65f, 1.0f), FLinearColor(1.0f, 0.10f, 0.55f), FLinearColor(0.45f, 0.18f, 1.0f)};
		constexpr double Edge = Block * (Blocks * 2 + 1);
		constexpr float RoadGlow = 1.4f;

		Lay.Put(TEXT("Deck"), FVector::ZeroVector, 0.0, FVector(Lay.Stretch(), 1.0));
		Lay.Shape(Cube, FVector(0.0, 0.0, Street - 50.0), FVector(Edge * 2.0, Edge * 2.0, 100.0), Ground);
		for (int32 Index = -Blocks; Index < Blocks; ++Index)
		{
			const double Middle = (Index + 0.5) * Block;
			const FLinearColor& Colour = Neon[(Index + Blocks) % 3];
			for (const double Lane : {-170.0, 170.0})
			{
				Lay.Shape(Cube, FVector(Middle + Lane, 0.0, Street + 6.0), FVector(46.0, Edge, 12.0), Colour, RoadGlow);
				Lay.Shape(Cube, FVector(0.0, Middle + Lane, Street + 6.0), FVector(Edge, 46.0, 12.0), Colour, RoadGlow);
			}
		}

		const TCHAR* const Towers[] = {TEXT("Tower_Slab"), TEXT("Tower_Round"), TEXT("Tower_Steps"), TEXT("Tower_Twist"), TEXT("Tower_Low")};
		for (int32 Row = -Blocks; Row <= Blocks; ++Row)
		{
			for (int32 Column = -Blocks; Column <= Blocks; ++Column)
			{
				const int32 Ring = FMath::Max(FMath::Abs(Row), FMath::Abs(Column));
				if (Ring == 0)
				{
					continue;
				}

				// You look down on the nearest, and up at the ones further off.
				FRandomStream& Dice = Lay.Dice();
				const TCHAR* Tower = Ring == 1 ? TEXT("Tower_Low") : Towers[Dice.RandHelper(5)];
				const double Top = Ring == 1 ? Dice.FRandRange(-1700.0, -700.0) : Dice.FRandRange(-1500.0, 200.0) + (Ring - 1) * Dice.FRandRange(500.0, 1500.0);
				const double Tall = Lay.BoundsOf(Tower).Max.Z;
				const double Stretch = FMath::Max(1.0, (Top - Street + 100.0) / Tall);
				const double Wide = Ring == 1 ? 1.0 : Dice.FRandRange(0.95, 1.25);

				// Between the streets, which stay where they are.
				Lay.PutExactly(Tower, FVector(Row * Block, Column * Block, Top - Tall * Stretch), 90.0 * Dice.RandHelper(4), FVector(Wide, Wide, Stretch));
			}
		}

		for (const double Side : {-1.0, 1.0})
		{
			Lay.PutAtBothEnds(TEXT("Billboard"), FVector(4420.0, Side * 1300.0, -620.0), 180.0);
		}
		Lay.PutAtBothEnds(TEXT("Billboard"), FVector(0.0, 2650.0, -560.0), -90.0);

		const auto Lane = [&Lay](const FVector& From, const FVector& To, double Speed, int32 Count)
		{
			FTraffic Cars;
			Cars.Mesh = TEXT("HoverCar");
			Cars.From = From;
			Cars.To = To;
			Cars.Speed = Speed;
			Cars.Count = Count;
			Cars.Scale = 1.5;
			Lay.Around.Traffic.Add(Cars);
		};
		constexpr double Reach = 15000.0;
		for (const double Side : {-1.0, 1.0})
		{
			Lane(FVector(Side * 3640.0, -Reach, -520.0), FVector(Side * 3640.0, Reach, -520.0), 1500.0, 9);
			Lane(FVector(Side * 4060.0, Reach, -950.0), FVector(Side * 4060.0, -Reach, -950.0), 1850.0, 11);
			Lane(FVector(-Reach, Side * 3640.0, -420.0), FVector(Reach, Side * 3640.0, -420.0), 1650.0, 8);
			Lane(FVector(Reach, Side * 4060.0, -1150.0), FVector(-Reach, Side * 4060.0, -1150.0), 1400.0, 11);
			Lane(FVector(Side * 6500.0, -Reach, 300.0), FVector(Side * 6500.0, Reach, 300.0), 2200.0, 8);
		}
	}

	void LayDesert(FLayout& Lay)
	{
		constexpr double Sand = -5.0;
		const auto At = [](double X, double Y, double Up = 0.0) { return FVector(X, Y, Sand + Up); };
		Lay.Kind(TEXT("Dunes")).Places.Add(FTransform::Identity);

		// Water behind each goal, with a village beyond it.
		Lay.PutAtBothEnds(TEXT("Oasis"), At(3550.0, -250.0), 82.0);
		for (const FVector& Palm : {FVector(4250.0, -900.0, 30.0), FVector(4300.0, 250.0, 160.0), FVector(3950.0, 820.0, 200.0), FVector(3150.0, -1250.0, 300.0), FVector(3650.0, -1350.0, 80.0)})
		{
			Lay.PutAtBothEnds(TEXT("Palm_A"), At(Palm.X, Palm.Y, -4.0), Palm.Z);
		}
		Lay.PutAtBothEnds(TEXT("Palm_B"), At(3050.0, 620.0, -4.0), 40.0);
		Lay.PutAtBothEnds(TEXT("Palm_B"), At(4150.0, -260.0, -4.0), 200.0);
		Lay.PutAtBothEnds(TEXT("Camel"), At(2830.0, -560.0), 25.0, 0.85);
		Lay.PutAtBothEnds(TEXT("Camel"), At(2950.0, 1050.0), 200.0, 0.85);
		Lay.PutAtBothEnds(TEXT("Hut_Dome"), At(5150.0, 500.0), 175.0, 1.2);
		Lay.PutAtBothEnds(TEXT("Hut_Flat"), At(5300.0, 1250.0), 190.0, 1.2);
		Lay.PutAtBothEnds(TEXT("Hut_Flat"), At(5250.0, -900.0), 170.0, 1.25);
		Lay.PutAtBothEnds(TEXT("Hut_Dome"), At(4750.0, 2150.0), 205.0, 1.3);
		Lay.PutAtBothEnds(TEXT("Hut_Flat"), At(6000.0, 150.0), 180.0, 1.4);
		Lay.PutAtBothEnds(TEXT("Hut_Dome"), At(5650.0, -1750.0), 160.0, 1.2);
		Lay.PutAtBothEnds(TEXT("Tent"), At(3350.0, 1950.0), 200.0);
		Lay.PutAtBothEnds(TEXT("Tent"), At(3250.0, -2150.0), 165.0);
		Lay.PutAtBothEnds(TEXT("Pots"), At(4780.0, 780.0), 30.0, 1.3);
		Lay.PutAtBothEnds(TEXT("Pots"), At(2000.0, 700.0), 80.0, 1.1);
		Lay.PutAtBothEnds(TEXT("Pots"), At(1980.0, -760.0), 200.0, 0.9);

		// Awnings along the touchlines, with people under them.
		const TCHAR* const Standing[] = {TEXT("Walker_A"), TEXT("Walker_B")};
		const TCHAR* const Sitting[] = {TEXT("Fan_A"), TEXT("Fan_B"), TEXT("Fan_C"), TEXT("Fan_D")};
		for (const double Along : {-1000.0, 0.0, 1000.0})
		{
			Lay.PutAtBothEnds(TEXT("Tent"), At(Along, 1720.0), -90.0);
			for (int32 Index = 0; Index < 4; ++Index)
			{
				Lay.PutAtBothEnds(Sitting[(Index + (Along > 0.0 ? 1 : 0)) % 4], At(Along - 170.0 + 112.0 * Index, 1650.0, 26.0), -90.0 + 12.0 * (Index - 1.5));
			}
			Lay.PutAtBothEnds(Standing[Along > 0.0 ? 1 : 0], At(Along + 440.0, 1640.0), -95.0);
			Lay.PutAtBothEnds(TEXT("Pots"), At(Along - 470.0, 1700.0), Along);
		}

		const TCHAR* const Dry[] = {TEXT("Cactus"), TEXT("Rock_A"), TEXT("Rock_B"), TEXT("Rock_A")};
		const TCHAR* const Green[] = {TEXT("Palm_A"), TEXT("Palm_B")};
		const TCHAR* const Dunes[] = {TEXT("Dune")};
		const double WeedEnd = 2420.0 + Lay.Extra().X;
		const double WeedSide = 1330.0 + Lay.Extra().Y;
		for (const double Side : {-1.0, 1.0})
		{
			Lay.KeepClear(FVector2D(Side * WeedEnd, 0.0), FVector2D(140.0, 9000.0));
		}
		Lay.Scatter(Dry, 44, FVector2D(2100.0, 2100.0), FVector2D(6400.0, 5700.0), 80.0, 0.7, 1.3);
		Lay.Scatter(Green, 16, FVector2D(2600.0, 2400.0), FVector2D(6300.0, 5600.0), 120.0, 0.9, 1.25);

		// Sights to see on the horizon.
		Lay.Put(TEXT("Pyramid"), At(10300.0, -3700.0), 12.0, 1.2);
		Lay.Put(TEXT("Pyramid"), At(13800.0, 2300.0), 12.0, 1.35);
		Lay.Put(TEXT("Pyramid"), At(8700.0, -7600.0), 12.0, 0.55);
		Lay.Put(TEXT("Mesa"), At(-10800.0, 3600.0), 40.0, 1.0);
		Lay.Put(TEXT("Mesa"), At(-13500.0, -3300.0), 190.0, 1.25);
		Lay.Put(TEXT("Mesa"), At(2500.0, 14000.0), 90.0, 1.2);
		Lay.Put(TEXT("Mesa"), At(-3500.0, -14500.0), 300.0, 1.3);
		Lay.Scatter(Dunes, 22, FVector2D(6400.0, 5700.0), FVector2D(11500.0, 10500.0), -300.0, 9.0, 15.0);

		const auto Weeds = [&Lay](const FVector& From, const FVector& To, double Speed, int32 Count)
		{
			constexpr double Radius = 45.0;
			FTraffic Rolling;
			Rolling.Mesh = TEXT("Tumbleweed");
			Rolling.From = From + FVector(0.0, 0.0, Radius);
			Rolling.To = To + FVector(0.0, 0.0, Radius);
			Rolling.Speed = Speed;
			Rolling.Count = Count;
			Rolling.Roll = Radius;
			Rolling.Hop = 55.0;
			Rolling.HopLength = 420.0;
			Lay.Around.Traffic.Add(Rolling);
		};
		Weeds(At(WeedEnd, -4400.0), At(WeedEnd, 4400.0), 340.0, 2);
		Weeds(At(-WeedEnd, 4400.0), At(-WeedEnd, -4400.0), 310.0, 2);
		Weeds(At(-5200.0, -WeedSide), At(5200.0, -WeedSide), 380.0, 2);
	}
}

FTransform FTraffic::At(int32 Index, double Time) const
{
	const FVector Way = (To - From).GetSafeNormal();
	const double Length = FMath::Max(1.0, FVector::Dist(From, To));
	const double Gone = FMath::Fmod(Time * Speed + Length * Index / FMath::Max(1, Count), Length);
	const FVector Place = From + Way * Gone + FVector(0.0, 0.0, Hop * FMath::Abs(FMath::Sin(UE_DOUBLE_PI * Gone / HopLength)));

	FQuat Turn = FRotator(0.0, Way.Rotation().Yaw, 0.0).Quaternion();
	if (Roll > 0.0)
	{
		Turn *= FRotator(-FMath::RadiansToDegrees(Gone / Roll), 0.0, 0.0).Quaternion();
	}
	return FTransform(Turn, Place, FVector(Scale));
}

double Venues::Headroom(const FVector& Spot, const FArenaTuning& Arena)
{
	constexpr double Boards = 95.0;
	constexpr double Flat = 0.5;
	constexpr double Any = 1000000.0;

	// Set by how low the cameras can be when they are that far back. Past the reach they are always in front.
	constexpr double EndRise = 0.5;
	constexpr double SideRise = 0.85;
	constexpr double FurtherBack = 0.4;
	const double Longer = Arena.HalfLength - UsualPitch.X;
	const double Wider = Arena.HalfWidth - UsualPitch.Y;
	const double EndReach = 2600.0 + Longer * FurtherBack;
	const double EndHalfWidth = 1200.0 + Wider;
	const double SideReach = 2000.0 + Wider * FurtherBack;
	const double SideHalfLength = 2200.0 + Longer;

	const double X = FMath::Abs(Spot.X);
	const double Y = FMath::Abs(Spot.Y);
	const bool bOnPitch = X < Arena.HalfLength && Y < Arena.HalfWidth;
	const bool bInGoal = X < Arena.HalfLength + Arena.GoalDepth && Y < Arena.GoalHalfWidth;
	if (bOnPitch || bInGoal)
	{
		return Flat;
	}
	const double PastEnd = X - Arena.HalfLength;
	const double PastSide = Y - Arena.HalfWidth;
	double Room = Any;
	if (PastEnd >= 0.0 && PastEnd < EndReach && Y < EndHalfWidth)
	{
		Room = Boards + PastEnd * EndRise;
	}
	if (PastSide >= 0.0 && PastSide < SideReach && X < SideHalfLength)
	{
		Room = FMath::Min(Room, Boards + PastSide * SideRise);
	}
	return Room;
}

UStaticMesh* Venues::LoadModel(const FString& Mesh)
{
	if (Mesh == Cube)
	{
		return FootballLook::Shape(FootballLook::EShape::Cube);
	}
	if (Mesh == Disc)
	{
		return FootballLook::Shape(FootballLook::EShape::Cylinder);
	}
	return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Venues/SM_%s.SM_%s"), *Mesh, *Mesh));
}

FSurroundings Venues::Surroundings(EVenue Venue, const FArenaTuning& Arena)
{
	constexpr int32 Seed = 11;
	FLayout Lay(Arena, Seed);
	switch (Venue)
	{
	case EVenue::Park: LayPark(Lay); break;
	case EVenue::City: LayCity(Lay); break;
	case EVenue::Desert: LayDesert(Lay); break;
	default: break;
	}
	return MoveTemp(Lay.Around);
}
