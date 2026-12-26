#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/IProjectManager.h"
#include "LoadingScreen.h"
#include "Modules/ModuleManager.h"
#include "MoviePlayer.h"

DEFINE_LOG_CATEGORY_STATIC(LogFootballLoading, Log, All);

namespace
{
	/** Long enough to see what it is when loading takes no time at all. */
	constexpr float ShortestTime = 0.9f;
}

/**
 * Puts SLoadingScreen up while the game starts and whenever it opens a map, by way of Unreal's movie player. That draws on a thread of its own, as the
 * game thread is busy loading. There is none in the editor, so Play In Editor does without.
 */
class FFootballLoadingModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		if (!IsMoviePlayerEnabled() || GUsingNullRHI)
		{
			return;
		}
		Picture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/T_Loading.T_Loading"));
		if (Picture)
		{
			// Kept for good, as it is needed before anything else can be loaded.
			Picture->AddToRoot();
#if WITH_EDITOR
			// It does not know its own size until then.
			Picture->BlockOnAnyAsyncBuild();
#endif
		}

		GetMoviePlayer()->OnPrepareLoadingScreen().AddRaw(this, &FFootballLoadingModule::Prepare);
		IProjectManager::Get().OnLoadingPhaseComplete().AddRaw(this, &FFootballLoadingModule::OnPhase);
		FWorldDelegates::OnPostWorldInitialization.AddRaw(this, &FFootballLoadingModule::OnWorldLoaded);
		FWorldDelegates::OnWorldInitializedActors.AddRaw(this, &FFootballLoadingModule::OnActorsReady);
	}

private:
	/** The movie player asks for a new screen each time. */
	void Prepare()
	{
		Progress = MakeShared<FLoadingProgress>();
		Began = FPlatformTime::Seconds();
		MapFrom = 0.f;
		Report(TEXT("began"), 0.f, bStarted ? MapLoaded : ModulesLoaded);

		FLoadingScreenAttributes Screen;
		Screen.WidgetLoadingScreen = SNew(SLoadingScreen).Picture(Picture).Progress(Progress);
		Screen.MinimumLoadingScreenDisplayTime = ShortestTime;
		Screen.bMoviesAreSkippable = false;
		GetMoviePlayer()->SetupLoadingScreen(Screen);
	}

	void OnPhase(ELoadingPhase::Type Phase, bool bWorked)
	{
		if (bStarted || !Progress)
		{
			return;
		}
		if (Phase == ELoadingPhase::Default)
		{
			Report(TEXT("modules"), ModulesLoaded, EngineReady);
		}
		else if (Phase == ELoadingPhase::PostEngineInit)
		{
			// What is left is opening the first map.
			bStarted = true;
			MapFrom = EngineReady;
			Report(TEXT("engine"), EngineReady, InMap(MapLoaded));
		}
	}

	void OnWorldLoaded(UWorld* World, const UWorld::InitializationValues)
	{
		if (IsOpening(World))
		{
			Report(TEXT("map loaded"), InMap(MapLoaded), InMap(ActorsReady));
		}
	}

	void OnActorsReady(const FActorsInitializedParams& Params)
	{
		if (IsOpening(Params.World))
		{
			Report(TEXT("actors ready"), InMap(ActorsReady), 1.f);
		}
	}

	bool IsOpening(const UWorld* World) const
	{
		return bStarted && Progress && World && World->WorldType == EWorldType::Game;
	}

	/** Opening the first map is only the last part of the bar. */
	float InMap(float Share) const { return FMath::Lerp(MapFrom, 1.f, Share); }

	void Report(const TCHAR* Step, float Share, float Next) const
	{
		Progress->Reached = Share;
		Progress->Next = Next;
		UE_LOG(LogFootballLoading, Log, TEXT("%s: %.0f%% after %.2f s"), Step, Share * 100.f, FPlatformTime::Seconds() - Began);
	}

	// How far along each step is, going by how long they take.
	static constexpr float ModulesLoaded = 0.25f;
	static constexpr float EngineReady = 0.75f;
	static constexpr float MapLoaded = 0.6f;
	static constexpr float ActorsReady = 0.7f;

	UTexture2D* Picture = nullptr;
	TSharedPtr<FLoadingProgress> Progress;
	double Began = 0.0;
	float MapFrom = 0.f;

	/** Whether the engine is up, and only maps are left to load. */
	bool bStarted = false;
};

IMPLEMENT_MODULE(FFootballLoadingModule, FootballLoading);
