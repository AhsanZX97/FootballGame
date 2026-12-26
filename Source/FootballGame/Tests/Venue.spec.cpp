#include "Match/Venue.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FVenueSpec, "JustFootball.Venue",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FVenueSpec)

void FVenueSpec::Define()
{
	Describe("taking turns", [this]()
	{
		It("goes everywhere once before going back", [this]()
		{
			TSet<EVenue> Been;
			EVenue Venue = EVenue::Rooftop;
			for (int32 Match = 0; Match < Venues::Count; ++Match)
			{
				Venue = Venues::Next(Venue);
				Been.Add(Venue);
			}
			TestEqual("different places", Been.Num(), Venues::Count);
			TestTrue("and round to the start", Venue == EVenue::Rooftop);
		});

		It("starts somebody new at the park", [this]()
		{
			UVenueSave::Forget();
			TestTrue("the park", Venues::Next(UVenueSave::Load()->Last) == EVenue::Park);
		});

		It("copes with a save from a version with more venues", [this]()
		{
			const EVenue Venue = Venues::Next(static_cast<EVenue>(200));
			TestTrue("somewhere real", static_cast<int32>(Venue) < Venues::Count);
		});

		It("remembers the last one after closing the game", [this]()
		{
			UVenueSave* Save = UVenueSave::Load();
			Save->Last = EVenue::City;
			TestTrue("saved", Save->Store());
			TestTrue("loaded", UVenueSave::Load()->Last == EVenue::City);
			UVenueSave::Forget();
		});
	});

	Describe("choosing by name", [this]()
	{
		It("finds each of them, however it is typed", [this]()
		{
			TestTrue("the park", Venues::Named(TEXT("Park")) == EVenue::Park);
			TestTrue("the city", Venues::Named(TEXT("city")) == EVenue::City);
			TestTrue("the desert", Venues::Named(TEXT("DESERT")) == EVenue::Desert);
			TestTrue("the rooftop", Venues::Named(TEXT("Rooftop")) == EVenue::Rooftop);
		});

		It("finds nothing for any other name", [this]()
		{
			for (const TCHAR* Name : {TEXT(""), TEXT("Moon"), TEXT("Venue_MAX"), TEXT("EVenue_MAX"), TEXT("1")})
			{
				TestFalse(Name, Venues::Named(Name).IsSet());
			}
		});
	});
}

#endif
