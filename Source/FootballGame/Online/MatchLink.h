#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Match/MatchCue.h"
#include "Online/ControlStream.h"
#include "Online/MatchSnapshot.h"
#include "Online/PastMoments.h"
#include "MatchLink.generated.h"

class AFootballer;
class AMatchState;

/**
 * The line between two people playing online, on the joiner's AFootballPlayerController. That exists on both machines,
 * so each end of this does a different job.
 *
 * The joiner sends its controls, and the host plays them on its own copy of the joiner's player. The host decides
 * everything, and sends back a snapshot of the match. The joiner does not wait for one before moving: it plays on with
 * its own copy, and only changes something when the host's news of a moment differs from how it remembers that moment.
 */
UCLASS()
class FOOTBALLGAME_API UMatchLink : public UActorComponent
{
	GENERATED_BODY()

public:
	UMatchLink();

	/** Joiner: passes on what they are doing. To be called every frame, before their player has done it. */
	void Say(const AFootballer& Me, const FFootballerIntent& Intent, bool bThumbs, double DeltaTime);
	void AskForRematch() { ServerAskForRematch(); }

	/** Host: who the joiner plays as. It can be somebody else each time the lobby changes. */
	void Drive(AFootballer* Player);

	/** Host: does what the joiner has done. To be called every frame, before their player moves. */
	void PassOnControls(double DeltaTime);

	/** Joiner: how old the host's news is when it arrives, in seconds. The whole trip there and back. */
	double GetLead() const { return Lead; }

	/** Joiner: how many times the host has put the ball somewhere other than where the joiner thought, and how far off they last were themselves, in cm. */
	int32 GetBallCorrections() const { return BallCorrections; }
	double GetLastError() const { return LastError; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Function) override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION(Server, Reliable) void ServerIntroduce(const FString& Name, const FString& Look);
	UFUNCTION(Server, Reliable) void ServerAskForRematch();
	UFUNCTION(Server, Unreliable) void ServerPlay(const TArray<FControlFrame>& Frames);
	UFUNCTION(Client, Unreliable) void ClientFollow(const FMatchSnapshot& Snapshot);
	UFUNCTION(Client, Reliable) void ClientShow(const TArray<FMatchCue>& NewCues);

	void SendSnapshot(const AMatchState& Match, double DeltaTime);
	void CorrectPlayer(AMatchState& Match, const FFootballerSnapshot& Player, double Then);
	void CorrectBall(AMatchState& Match, const FMatchSnapshot& Snapshot, double Then);

	// The joiner's end.
	FControlSender Sender;
	FPastMoments Past;
	uint32 FrameNumber = 0;
	double Clock = 0.0;
	bool bSaid = false;
	double Lead = 0.0;
	int32 BallCorrections = 0;
	double LastError = 0.0;

	// The host's end.
	FControlReceiver Receiver;
	UPROPERTY() TObjectPtr<AFootballer> Driven;
	TArray<FMatchCue> Unsent;
	double SinceSnapshot = 0.0;

	/** Of the last snapshot sent, or received. */
	uint32 Serial = 0;
};
