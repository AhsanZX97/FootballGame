# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Just Football: 1v1 and 2v2 cage football in Unreal Engine 5.9, inspired by *Just Volleyball*, against the computer or somebody on another one. The cursor aims every touch (on a phone the left stick aims a shot, and the game everything else), matches are best of 3 goals (5 in a 2v2), nine power-ups drop onto the pitch during play, and each match is at the next of four venues: a rooftop, a park, a futuristic city and a desert. The game is one C++ module (`Source/FootballGame`), with a small one beside it for the loading screen (`Source/FootballLoading`). No Blueprints.

## Mobile comes first

The phone version is the priority.
- Gameplay changes go into both versions, PC as well as phone, unless asked otherwise.
- Investigations, testing and research are about the phone version first: how it plays with thumbs, looks on a small screen and runs on a phone, and what other mobile games do. When a report does not say which version it is about, assume the phone.
- Testing for the phone is still done on the PC, with `?Touch`, `JustFootball.PlayTouch`, `-JFThumbs` and `-FeatureLevelES31`. Only install on or use a real phone when asked to.

## Commands

PowerShell, from the repo root. The build fails with "Unable to build while Live Coding is active" if the editor is open: ask the user to close it rather than killing it. Tests run fine alongside it.

```powershell
$ue = 'C:\Program Files\Epic Games\UE_5.9\Engine'
$proj = "$PWD\FootballGame.uproject"
$cmd = "$ue\Binaries\Win64\UnrealEditor-Cmd.exe"

# Build
& "$ue\Build\BatchFiles\Build.bat" FootballGameEditor Win64 Development "-Project=$proj" -WaitMutex

# Logic tests, headless (~15 s). Join filters with +; a filter can be a group or one full test name
& $cmd $proj "-ExecCmds=Automation RunTests JustFootball.Gait+JustFootball.TouchSolver;Quit" -unattended -nullrhi -nosplash -nosound "-abslog=$PWD\Saved\Logs\test.log" | Out-Null

# Play tests (~40 s): the real map driven through simulated keys and mouse. Need -game and rendering
& $cmd $proj /Game/Maps/Arena1v1 -game "-ExecCmds=Automation RunTests JustFootball.Play;Quit" -unattended -nosplash -nosound -RenderOffScreen -windowed -ResX=1600 -ResY=900 -UseFixedTimeStep -FPS=60 "-JFShots=$($PWD.Path -replace '\\','/')/Saved/Shots" "-abslog=$PWD\Saved\Logs\play.log" | Out-Null

# Online tests (~80 s): two copies of the game play each other, so neither side passes alone
foreach ($side in 'host', 'join') { Start-Process $cmd "`"$proj`" /Game/Maps/Arena1v1 -game `"-ExecCmds=t.MaxFPS 60,Automation RunTests JustFootball.Online.$side;Quit`" -JFSave=$side -NoEOS -unattended -nosplash -nosound -RenderOffScreen -windowed -ResX=1280 -ResY=720 `"-abslog=$PWD\Saved\Logs\online_$side.log`"" }

# Results
Select-String Saved\Logs\*.log -Pattern 'Test Completed\. Result=|LogAutomationController: Error'

# Android test app, Binaries\Android\FootballGame-arm64.apk. Unreal needs its Android option from the Epic Games Launcher, and Java from Android Studio
$env:NDKROOT = "$env:LOCALAPPDATA\Android\Sdk\ndk\28.2.13676358"; $env:JAVA_HOME = 'C:\Program Files\Android\Android Studio\jbr'
$android = '-ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]'
& "$ue\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$proj" -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -stage -pak -package -unattended "$android`:PackageName=com.justfootball.game.test" "$android`:ApplicationDisplayName=JF-Test" "$android`:bEnableBundle=False"
```

- To see the game as a phone draws it, add `-FeatureLevelES31` to a play test. The first run spends several minutes on shaders, and is grey until they are ready.
- `-FeatureLevelES31` and `?Touch` do not show everything a phone does differently: saving and the camera hole have only gone wrong on a real one. Install with `adb install -r Binaries\Android\FootballGame-arm64.apk`.
- `Play Just Football on Phone.bat` builds the Android test app if anything has changed, installs it and opens it. That app is `com.justfootball.game.test`, called JF-Test, because Google Play signs its own copy and no other build can replace that one. Only a build for Google Play (Shipping, `-distribution`) leaves those three overrides out.
- Test runs share save files, so give each one a `-JFSave=` name of its own to run several at once. Three at a time is about what 16 GB holds.
- `JustFootball` on its own runs every logic test. Play tests only run with `-game`.
- `JustFootball.Play` also runs the power-up play tests, `JustFootball.PlayPowerUps`. The other play tests open the map with `?game=Match?NoPowerUps`, so a power-up cannot upset them, and with `?Venue=Rooftop`, so their pictures can be compared. It runs `JustFootball.PlayLocker` too, which clicks through the customize screen and then checks the match for what it picked, `JustFootball.PlayShop`, which buys a look and finds it in the locker, `JustFootball.PlayTouch`, which plays with simulated thumbs, `JustFootball.PlayTeams`, which plays 2v2, `JustFootball.PlayTutorial`, which goes through the tutorial with keys and with thumbs, and `JustFootball.PlayVenues`, which checks that matches move on and visits each venue. With `-JFShots` that one takes a picture from every camera, with `-JFThumbs` it does so with the touch controls up, and with `-JFMode=2v2` on the bigger pitch.
- `JustFootball.OnlineLeaving` is the other pair of online tests, run the same way: somebody walks out in the middle of a match. Run one pair at a time, and never with `-UseFixedTimeStep`, which lets the two copies drift apart.
- Both pairs play a 1v1. Add `-JFPlayers=Together` or `-JFPlayers=Against` to both sides for a 2v2 with the two of them on the same team or not.
- The online tests go through Epic when they can. The host and the joiner would then be the same player, so start the joiner once the host's log says `Signed in to Epic`, and give it `-JFNewPlayer`, which signs in as somebody new. With `-NoEOS` on both sides they test the local network instead, and can start together, as in the commands above. Run each pair both ways. `"-ini:Engine:[SocketSubsystemEOS]:RelayControl=ForceRelays"` on both sides plays through Epic's relays, as players whose routers will not connect do.
- For a bad connection add `-PktLag=40 -PktLagVariance=8 -PktLoss=2` to both sides, and `-JFBestOf=5` for a longer match. Each side writes where it showed everything to `Saved/Online/*.csv`, by the same clock.
- `JustFootball.FeedbackForm` sends a real answer to the feedback form, so it needs the internet too, and leaves a line there that says it is from a test. Run it like the play tests. Neither `JustFootball.Play` nor anything else that is tested sends any.
- `JustFootball.EpicLogin` signs in to Epic for real, so it needs the internet and `Config/EpicKeys.ini`. Run it like the play tests, without `-UseFixedTimeStep`. `JustFootball.Play` does not include it.
- To play against yourself, start two copies with `-game -windowed`, one of them with `-JFSave=Two` so that it keeps a name, a look and coins of its own. Add `-JFNewPlayer` to that one too, and open Play vs Human in the other one first.
- `-JFShots` is optional and saves screenshots at the key moments of each play test. It has to be a forward-slash path.
- The game opens on the main menu. To go straight into a match, open `/Game/Maps/Arena1v1?game=Match` with `-game`, or type `open Arena1v1?game=Match` in the console during Play In Editor.
- For two on each side add `?Mode=2v2` after `?game=Match`.
- To always play at one venue, add `?Venue=Park` (or `Rooftop`, `City`, `Desert`) after `?game=Match`. It then stays there, and does not count towards whose turn it is.
- For the tutorial, open `/Game/Maps/Arena1v1?game=Match?Tutorial`. To be somebody new, whose Play is the tutorial, start the game with a `-JFSave=` name that has not been used before.
- Touch controls: press T in a match, or add `?Touch` to the URL. On the menu's URL (`/Game/Maps/Arena1v1?Touch`) it shows the menus as they are on a phone, and carries over into the match. The mouse acts as a finger, and WASD and Space stand in for the left thumb and the small button.
- `JustFootball.Balance` (run it like the play tests, or with `-nullrhi` in place of the rendering options) measures how hard the touch game is: a clumsy bot plays whole matches through the touchscreen and logs a `BALANCE won … lost …` line. `-JFMatches=20` sets how many; fewer than about 40 in total says little. It should win about 65-75%. The line also says how many of its goals came straight from a tackle, and `-JFSpam` has it do nothing but run at the ball and hammer the big button, which should win no more than half. Forty matches can be 15% out, so compare 120 of each before settling on a number. Try a tuning without rebuilding with `"-ini:Game:[/Script/FootballGame.JustFootballSettings]:Easy=(Rival=(AimError=280.0))"`, one field at a time. `JustFootball.BalanceTeams` is the same for a 2v2, where the bot has a teammate, and should win a little more. At the moment it wins about 60%. Rivals there are `Easy.Pair`, and reacting slower and winding up for longer is what makes them easier: worse aim does nothing, as they score from close in, and passing less makes them harder to beat.
- `JustFootball.WatchTeams` (run the same way) lets the computer play itself and logs a `TEAMS` line: goals, shots, passes and how many got there, and how far apart teammates stay. `-JFSeconds=300` sets how long, and `-JFMode=1v1` watches that instead. About 2 or 3 goals and 25 passes a minute, over 90% of which get there.
- `JustFootball.Listen` plays from the menu to the end of a match and logs a `LISTEN` line for each thing that happens. Run it like the play tests, but with `-DeterministicAudio` in place of `-nosound`, which makes the sound without playing it aloud, `-FPS=30`, or the recording runs at another speed than the match, and `"-JFSound=C:/some/folder"` to save it there as `listen.wav`. To hear only the effects, turn the music off with `"-ini:Game:[/Script/FootballGame.JustFootballSettings]:Music=(MenuVolume=0,PlayVolume=0,MatchPointVolume=0,HushedVolume=0,PausedVolume=0)"`.
- AI vs AI: open `/Game/Maps/Arena1v1?game=Match?Autoplay` with `-game`. It rematches forever, so the process has to be stopped. Add `-LogCmds="LogJustFootball Verbose"` to log every touch. After gameplay changes, compare runs at `-UseFixedTimeStep -FPS=30` and `-FPS=120`: frame-rate-dependent bugs have happened here before.

## Architecture

**Pure logic, thin actors.** The rules live in plain structs and namespaces with no world access: `BallPhysics`, `TouchSolver`, `Tackling`, `ChargeMeter`, `CursorAim`, `FTouchscreen`, `FThumbPlay`, `FSkillKeys`, `FBallClaim`, `Skills`, `DribbleFoot`, `Gait`, `FMatchRules`, `FStyleChain`, `FPowerUps`, `FFootballBrain`, `FLockerSession`, `Lookalikes`, `FWallet`, `MatchPay`, `FMusicMix`, `Commentary`, `Bounce`, `FShowOff`, and for playing online `Lobby`, `FControlSender`, `FControlReceiver` and `FPastMoments`. They take their tuning as parameters and are what the logic specs cover. Actors gather state, call them and apply the result.

**One frame of play:**
1. `AFootballPlayerController` (human, through `FThumbPlay` on a touchscreen) or `AFootballAIController` → `FFootballBrain` (AI) fills an `FFootballerIntent`. This is the only way to control a player, so the AI gets no abilities a human lacks. Keep it that way.
2. `AFootballer` turns the intent into movement, charge meters, lunges, tricks and dribbling. Releasing strike or flick opens a short swing window; if the ball comes within reach, `TouchSolver` turns the context (aim, facing, charge, move keys, ball height) into velocity, spin and style moves.
3. `AMatchBall::Strike` applies that and broadcasts `OnTouched`, `OnBounced`, `OnNutmeg` and `OnGoal`.
4. `AFootballMatch` (the game mode) listens, and drives `FMatchRules`, `FStyleChain` and `FPowerUps`. All there is to see and hear is in `AMatchState` (the game state): the players, the ball, the score, sounds, popups and slow motion. The HUD and the effects only read from that. The game mode does not exist on a joiner's computer, so nothing that draws or plays may ask for it.

**1v1 and 2v2.** `EMatchMode` is how many there are on each side. It comes from the map URL (`?Mode=2v2`) or the lobby, and `AMatchState::GetMode` and `HasTeams` say which it is.
- Everybody has a seat: 0 and 1 are the first home and away players, 2 and 3 the second. So a 3v3 only adds seats 4 and 5. `AMatchState::GetPlayers` goes by seat, and `Football::TeamOf` and `SeatOf` convert. `GetPlayer(EFootballTeam)` is the first of a team, which in a 2v2 is hardly ever what is wanted.
- The player is always the same footballer, and the computer plays everybody who is not a person.
- The pitch and the number of goals depend on the mode. Before a match ask `UJustFootballSettings::GetArena` and `GetBestOf`, and during one `AMatchBall::GetArena` or `AMatchState::GetArena`, never `Settings.Arena`, which is the 1v1's. `FTwoVsTwoTuning` holds what is different. It is 36 x 21.6 m against 30 x 18 m, which leaves room for a 3v3 at about 42 x 26. The cameras, the scenery and the spots power-ups land on follow from it.
- In a 2v2 home always plays in blue and away in red (`Looks::InTeamKit`), whatever they picked in the locker. The rest of their look stays. In a 1v1 everybody wears their own kit.
- `Formation` says where they line up for a kickoff.
- With a teammate `FFootballBrain` first picks a role: attack, defend, support (find space for whoever has the ball) or cover (watch whoever is free). Only one of a team goes for the ball at a time. `FBrainTuning::Teamwork` is how readily it passes.

**Passing** is `FFootballerIntent::bPassHeld`: right click with the ball, or the PASS button. `AFootballer::FindReceiver` picks who to, and `TouchSolver::Pass` how. While a teammate has the ball the same button calls for it, and a computer teammate passes as soon as it safely can. Otherwise right click tackles, and which of the two it is gets decided as it goes down, by `FBallClaim`. So a ball that is on its way to them can be passed on first time. A tap of left click still passes to the cursor.
- `TouchSolver::Pass` tries about sixty passes, to their feet or ahead of them, to either side of a rival, harder, softer or over the top, and plays the one that they are first to by the most (`Safety`). Everybody is an `FRunner` to it, who runs for the ball flat out once they have seen it. With nobody about it is the plain one: along the ground, into their path. Rivals count with `StrikeReach`, as they only have to get a foot to it: with the reach they dribble from, 65% of passes got there and not 75%.
- It is only lifted if there is no way through along the ground, and room to clear everybody. That is hardly ever, as a rival who turns and runs is back under it before it lands, and a ball at somebody's feet cannot get over anybody who is close. It used to be lifted over anybody near its path, and only one in ten of those got there.
- `AMatchBall::GetMeantFor` is who a pass is on its way to. The computer always comes for one (`FBrainView::bPassedTo`), whoever it thinks will be there first.

**Whose ball it is about to be** is `FBallClaim`, which the touch buttons and right click go by. It runs the same race to the ball as the computer does (`BallRace::Run`), so they change before a loose ball arrives and not after the first touch. The numbers are in `FClaimTuning`.
- It is ours with a clear head start, and theirs again as soon as a rival is favourite or has it at their feet. In between it stays as it was, so nothing flickers. Of two who can both be there before the ball, the nearer one is favourite (`Nearness`). Letting a rival be even 0.05 s ahead before giving it up doubled how often SHOOT was wrong.
- `IsOurs` is for the big button. `IsMine` is for tricks: also soon, low, and slow enough to trap. `IsToPass` is for passing and calling.

**Tackles** go by pace and angle, which `Tackling::Solve` works out as a slide gets to the ball. The numbers are in `FTackleTuning`.
- From the side the ball is on it is clean: the tackler slides on until the ball is at their feet and gets up with it, and the cursor can only turn it `SteerAngle` away from the slide. Whoever had it is carried on by their own pace (`Stumble` with a momentum), 3 to 4 m from a sprint, and knocked the way of the slide and off the ball (`Shove`), a good step even from a standstill. They reel from side to side on the way (`Reel`), and `UFootballerAvatar::Sway` tips them over that way and back, which is only for show. That is how much time the tackler gets.
- Through the body of whoever has it (`Tackling::IsInTheWay`) it is a scramble: both are down for as long, and the ball spills out as far from one as from the other.
- A slide that gets to nothing costs `MissRecovery`, longer than either.
- The ball never goes further than a few metres. Tackles used to send it 46 m on a 30 m pitch, and a fifth of all goals went straight in off one.
- `SlowStumble` has to stay above `MaxSlideOn` and `CleanRecovery` together, or a slow rival is up first and takes the ball back. Much above, and every tackle is a free run at goal, which shows in `JustFootball.Balance` before it does between two AIs.
- The computer does not slide when the ball is shielded (`FBrainView::IsShielded`), and on a touchscreen neither does a thumb that stays down on TACKLE: it runs round to a clean side first. A tap goes in at once.

**Tricks** are `ESkill`: the flick, which `TouchSolver` plays as a touch like any other, and six on the ground. `FFootballerIntent::Skill` says which one is wanted for as long as its button is down, and `Move` the way out of it.
- On the PC they are all on E, and `FSkillKeys` goes by what else is held as it is pressed: nothing flicks, A or D is a step-over (E again makes it an elastico), W a roulette, S a drag-back, Shift with A or D a ball roll, and left click a fake shot. On a touchscreen the small button always does one on the ground, a different one each time, and says which (`FThumbPlay::PickTrick`). Only keeping hold of it past the end of the trick flicks the ball up, so the flick is never what the button says.
- `Skills` works out the ground ones from tables of beats: how fast they go, which way they face and where the ball is. `AFootballer::TickSkill` follows that, so a trick goes just as far at any frame rate, and it goes round a rival rather than into them.
- Nobody can win the ball in the middle of one (`AFootballer::IsBallSafe`), but there is a rest after each. A rival who is close and moving falls for it (`FallFor`) and stumbles. Somebody holding still or in close control does not, nor somebody who fell for the same one a moment ago, so tricks can be defended. It only counts as style when it fools somebody. How often the computer holds its ground is `FBrainTuning::Composure`.
- The numbers are in `FSkillTuning`. `JustFootball.PlaySkills` plays each trick through the keys against a rival running in.
- To add one: extend `ESkill`, `EStyleMove` and `EAvatarAction` (at the end, but before `Celebrate` in the last), give it a table and a duration in `Skills`, keys in `FSkillKeys`, and a clip for each foot in `moves.py` that lasts as long as the trick and 0.14 s more.

**The ball is not a Chaos body.** `BallPhysics` steps it at 240 Hz, and the same code solves launches onto the cursor (`SolveLaunch`), predicts landings and lets the AI and lunges look ahead. A change to flight or bounce belongs there, or aiming and prediction will disagree with what the ball does.

**Power-ups.** `FPowerUps` decides what is on the pitch, who has what and for how long. Each frame `AFootballMatch` hands the result to the players and the ball as `FPlayerPowers` and `FBallPowers`, which return adjusted copies of the normal tuning. So read `AFootballer::Stats` and `AMatchBall::GetTuning()` during play, not the project settings, or a giant or a beach ball will be handled at normal size. In a 2v2 the good ones are only for whoever finds them, the bad ones get both rivals, and the ones for everybody get all four (`Football::PowerUpActsOn`). The look of them is in `Effects/`, which never affects the rules. Deep Freeze ices the ball as well as the rival (`FBallState::bIced`), so it is never a free goal: nobody can touch the ball or wind up a shot until it thaws, and whoever had it still has it then. Dizzy Spell acts on both players, and the computer gets the hang of it after `FBrainTuning::DizzyLag`. To add one, extend `EPowerUp` and `Football::PowerUpCount`, then its name, colour, duration, effect, and icon, both on the pitch and in the HUD's sheet.

**Venues.** `EVenue` is where a match is. They are all the one map and the one cage, which only grows with the mode, so the pitch, the ball and the rules are the same everywhere, and nothing about a venue may affect play. `AFootballArena::Show` puts one up: it repaints the cage, rebuilds what is around it, and changes the sun, haze and sky.
- `Venues::Next` is whose turn it is. `AFootballMatch::ChooseVenue` asks it before every match, rematches and online ones included, and `UVenueSave` remembers the last one between games. `AMatchState` replicates the choice, so a joiner sees the host's. The main menu is always on the rooftop.
- `VenueLook.cpp` holds the colours and the light, and `Scenery.cpp` what stands where, as plain lists (`FSurroundings`), including what moves (`FTraffic`). The `Scenery` specs check that every model exists and that nothing gets between a camera and the pitch: `Venues::Headroom` says how tall a thing can be at a spot.
- Models are drawn as instances with `M_Scenery`, coloured by their vertices, which can also glow. The tint of each instance is multiplied over that. `M_Fence` has one side, so the fence nearest the camera does not hide the pitch, and `M_Sky` is a painted sky. The rooftop has glass and the real sky in their place, and its city is still made of plain boxes.
- To add one: extend `EVenue` and `Venues::Count` (at the end, as it is saved), give it a `Venues::Title`, a look and a layout, and add its name to `FPlayVenueTest`.

**Playing somebody else** is peer to peer: a listen server, where the host's copy runs the match and the joiner connects straight to it. `UMatchLobbies` hosts, finds and joins. Signed in to Epic, lobbies are listed for everybody (`FEpicLobbies`) and matches connect by player rather than by address (`NetDriverEOS`), so nobody touches their router. Without Epic it falls back to the local network: the Null online subsystem finds lobbies, and they can be joined by address on UDP port 7777. A lobby is one or the other, and the option `bIsLanMatch` on the host's map URL means the local network.
- The host opens the map with `?listen?game=Match?Online`. The match waits in a lobby (`AMatchState::IsInLobby`, screen `SLobby`) until the host starts it, and goes back there if the joiner leaves. Settings, people and `bPlaying` are ordinary replicated properties of `AMatchState`.
- Nothing on the pitch is replicated by Unreal. Each side has its own ball and footballers, and `UMatchLink`, a component on the joiner's controller, keeps them together. The joiner sends `FControlFrame`s, and the host answers with an `FMatchSnapshot` 60 times a second. New state that both should see has to go in the snapshot.
- The joiner plays on without waiting. `FPastMoments` remembers what it showed, so a snapshot is compared with the moment it is about: small differences are nudged away, and a ball that went another way is played forward to now and glides there. Everybody else on the joiner's screen is a puppet (`AFootballer::SetPuppet`) that only shows the snapshots.
- Things that happen once (sounds, popups, sparks) are `FMatchCue`s, shown with `AMatchState::Show`, which passes them on. What each side can work out for itself, such as bounces and new phases, is shown with `bOnlyHere`.
- There are two people at most, also in a 2v2, where the host picks whether they are together or against each other (`FLobbySettings::bTogether`) and the host's computer plays the other two. The host has seat 0 and the joiner `FLobbySettings::GetGuestSeat`. Use `AMatchState::GetMyTeam` and `GetMe` for "you", never `EFootballTeam::Home`.
- `UEpicLogin` signs in to Epic Online Services when Play vs Human opens, by device, so nobody needs an account. Epic only knows a lobby as a notice with the host in it. The password and everything about the match stay between the two players. `FootballGame.Build.cs` compiles in the keys from `Config/EpicKeys.ini`, which is gitignored and must never be committed, printed or logged. Without the file the game does without Epic. Keep hold of the platform handle: the SDK shuts down, or hangs, when the last one goes.
- Unreal's online plugins also have an `Online` folder of headers, so a file in `Source/FootballGame/Online` cannot share a name with one of theirs (`Lobbies.h`, `Sessions.h`, `Auth.h`...).
- Slow motion only happens online after a goal, as the two computers cannot slow down together.

**Touch controls** are a game of their own, not the PC controls on glass: a stick, one big button and one small one, and in a 2v2 a third for passing, which turns into CALL while a teammate has the ball. Tests and code call them "thumbs", as "touch" means a touch of the ball here.
- `FTouchscreen` turns fingers into an `FThumbReading`, in 1080p pixels like the HUD, which draws the same circles.
- `FThumbPlay` turns that into an `FFootballerIntent`. It reads the moment to decide what each button means (`EThumbMove`: shoot, smash, tackle or save, and trick or jump), and which trick, then does the aiming, timing and running for it. It sees the same `FBrainView` as the AI, from `Football::See`, and goes through the intent like everybody else.
- A button never changes while it is held, and for `FTouchscreenTuning::Grace` after it changes between attack and defence it still does what it said before, for a thumb that was already on its way. A shot at goal is the exception, as SAVE cannot wait. So a test has to wait that long after moving everybody about.
- SAVE is only for a ball that is going in or just past the post. Any other hard one goes by whose ball it is about to be.
- Shots and tricks can both be asked for early. A trick starts as they trap the ball, so they step into its way and let it come: running at it makes it too fast to trap.
- **Shooting** stops them (`FThumbPlay::Shoot`): they stand over the ball for at least `Easy.PlantTime`, however short the press and however often it is pressed again, and the left stick aims in the meantime. A ball that is coming to them can still be hit first time.
- The wind-up alone does not keep a tackle and a tap from being a goal. It also takes a rushed shot being soft (`Easy.SoftShotSpeed`, `ShotCurve` and `LongestFlight`), with power only for as long as the thumb is down (`FFootballerIntent::bStrikeWaits`): from further out it drops short and rolls, and a rival can run it down. It must not look like a pass either, so near the goal even a tap goes at `Easy.NearShotSpeed`. Nothing with a foot on the ground may get round that, while smashes keep all of `StrikeCharge.MinPower`. And a rival who pokes the ball away from somebody winding up has got it (`AFootballer::TickRobbed`), also if the ball is still in reach, where a dribbler would take the pace off it. If the ball leaves them the shot is called off (`bCallOff`), as letting go of `bStrikeHeld` is a swing.
- Firm taps only work because a rival can stop them. A rushed one never goes through anybody's legs (`Easy.NutmegPower`), as a rival running in would be nutmegged every time. Everybody can trap a faster ball (`Easy.Trap`), the computer runs after a slow ball instead of waiting to save it (`FFootballBrain::TrySave`), and whoever shot stays put for `Easy.FollowThrough`, so they cannot run on to their own tap. After making taps harder, run `-JFSpam`.
- `FThumbPlay::FollowStick` spreads the stick across the goal, with the corners `CornerAngle` either side of straight at it. A bit further misses, and well away from the goal it goes exactly that way. The game neither picks a corner for them nor lifts it over a rival in the way: with the stick let go it goes down the middle, into whoever is standing there.
- Sliding on SHOOT is `FThumbReading::Swipe`: sideways bends the shot (`FFootballerIntent::Curl`), up and down is how high. `AFootballer::ForeseeStrike` is the way it will go, as far as the first thing or body in the way, which `SMatchHUD` draws as dots.
- SMASH is still one tap, with the run, the leap and the timing done for them, and it aims for itself. The stick only picks the corner once it has moved from the way they were running.
- `FBrainTuning::bPlants` has the computer stop to shoot as well, and is on for `Easy.Rival`, `Easy.Pair` and `Easy.Mate`. With keyboard and mouse nobody has to.
- `UJustFootballSettings::Easy` holds what is made easier: a stickier ball, no stamina, simpler charging and gentler computers (`Easy.Rival` for a rival, `Easy.Pair` for each of two of them and `Easy.Mate` for a teammate, in place of `Opponent`). `AFootballMatch::HelpThumbs` switches it on only while the touch controls are up, so keyboard and mouse play must not change with it.
- Saves go out wide (`FBrainView::FindClearance`), and tackles are turned that way. Saves sent straight can roll the length of the pitch into an empty net.
- Unreal moves the HUD clear of a phone's camera hole, but not the touches. So `AFootballHUD` takes the whole screen back (`FWholeScreen`), and `SMatchHUD` and `FTouchscreen` both keep clear by the same `GetSafeLeft` and `GetSafeRight`. Use those for anything near the sides.
- They come up by themselves on Android and iOS. The mouse is made into a finger in the controller, not with Slate's `SetGameIsFakingTouchEvents`, which CommonInput switches off.

**Tuning** lives in `UJustFootballSettings` (Project Settings > Game > Just Football). Units are cm and seconds. Home attacks +X; use `Football::AttackSign` rather than assuming a direction.

**The HUD** is in two halves, and both look like the logo: a white edge, dark ink, a glossy face and fat letters.
- `AFootballHUD` draws what lies on the pitch, such as the aim and the rings round everybody's feet. It also puts up `SMatchHUD`, a Slate widget that paints everything else on the screen and never takes a click.
- `SMatchHUD` draws with `FStickerPainter`, which has the plates, bursts, lettering, icons and confetti, in 1080p pixels. So use those rather than plain boxes and text, and do not go below about size 15 for lettering, which clogs up.
- How things pop, drop and shake is in `Bounce`, worked out from how long ago something happened (`TSinceChange`). Its clock does not slow down for a goal, but does stop for the pause menu.
- `PaintBackdrop` comes first, so that the rays, rain and confetti never cover anything there is to read.
- `Commentary` picks the headline and the line under it. `AMatchState` has them as `GetHeadline` and `GetQuip`, and each computer picks its own, as they are about whoever is at the screen. New lines go there.
- `SFullTime` has the buttons at the end of a match: the rematch, the lobby and the way out. `AFootballPlayerController` opens it a second after the result, and it has the mouse and the keyboard until the next match. Whatever closes a screen should call `PassControlsOn`, which gives them to whatever is left.
- The controls are listed until the first goal and then fold away. H brings them back.

**Characters.** `UFootballerAvatar` is purely visual and must never affect the rules. It wears an `FAppearance`: the head is the leader mesh, clothes are skinned parts that follow its pose, and hair, hats and the like are static meshes hung on bones. Faces are drawn by `M_Face` from the cells of `T_Face`. To put a material over a whole footballer use `Cover`, not `SetOverlayMaterial`, which only reaches the head. There is no animation blueprint: each frame it stacks `FPoseLayer`s (running, stances, one-off moves), which `UFootballerAnimInstance` blends on a worker thread. The ball leaves on the frame a move starts, so strike clips must reach contact about 0.06 s in; the `FootballerClips` spec checks the ground strikes and the volley.

**The game starts on the main menu.** `AMainMenuMode` is the default game mode (`GlobalDefaultGameMode` in `Config/DefaultEngine.ini`) and runs on the arena map: `AMainMenuStage` is the scene behind it and `SMainMenu` the Slate screen, in the logo's sticker style (`SStickerButton`). Play asks who to play: 1v1 vs CPU and 2v2 vs CPU reopen the map as `AFootballMatch`, and Play vs Human opens `SVersus`, to host a lobby or join one. Any map URL that should go straight into a match needs `?game=Match`. The way back is `SPauseMenu`, which `AFootballPlayerController` opens for the pause button, Escape or a phone's back button. `FPlayScript` steps run on match time, so they stop while it is open. Online it does not pause anything.
- The menu is one column of buttons on the left (`SMainMenu::MakeColumn`), the logo in the middle and the player's own footballer on the right. Whatever a button opens takes the place of the column, and nothing may cover the footballer: `PlayerFromRight` and `PlayerHalfWidth` say where they are, and the stage puts the camera where that comes out right for the shape of the window.
- Gold is for the one button most people want, such as Play or Send, and every other one is blue, Back included.
- `FShowOff` has the footballer do a flip or a cheer now and then, and when they are tapped. `AMainMenuStage::Poke` works out whether they were.

**Settings and feedback** are pages of `SMainMenu`, on the left where the buttons were. `SSettings` has the volumes, the daily reminder's switch, the tutorial and the privacy policy, so that the menu itself only has what most people come for. The switch is only there with the phone layout.

**Bringing people back** is in `Community/`, and all of it works without a server. How often is in `UJustFootballSettings::Reminders` and `Feedback`.
- `UReminders` has the phone remind them once a day. `Reminders::Plan` writes the next 30, at about the time of day they last played, and starting the game or finishing a match plans them again from tomorrow. So nobody is reminded on a day they have played. The phone keeps them, also through a restart. On a computer it only remembers the switch.
- Android 13 and later asks people first, which happens the first time the main menu opens (`AskOnce`). Once they have said no twice Android stops asking, so the switch then opens the phone's own settings.
- `ic_notification_simple.xml` and `reminders.xml` in `Build/Android/res` are the notification's icon and what the phone's settings call it. Unreal looks for both by name.
- `SFeedback` asks for a face and maybe a comment, from the Feedback button on the main menu or from a slip in the corner at full time. `FFeedbackAsk` says when that slip is due: after the third match, once more some days later, and never again once they have sent something. It never comes up online or after the tutorial, and must never be in the way of Rematch.
- `Feedback::Send` posts to a Google Form, and keeps what did not arrive for the next time the menu opens. The answers are in the Responses tab of "Just Football: feedback from the game", in the Google account for the game. `PRIVACY.md` and the Data safety form in the Play Console say what is sent, so change those along with it.
- New saves should take their file's name from `SaveFile::NameOf`, which keeps tests and `-JFSave=` apart from the player's own.

**Updates.** `Updates` asks Google Play whether there is a newer version than this one, each time the main menu opens or comes back to the front. If there is, `SUpdateScreen` covers the menu until they have updated, and its button opens the game's page there. It never comes up during a match.
- No answer means nobody is kept out: offline, on a computer, or in a copy that did not come from Google Play, which JF-Test never does. `-JFUpdate` shows the screen on a computer.
- Everybody on an older version has to update as soon as a release reaches them, so only release what everybody should have.
- The Java half is in `Updates_UPL.xml`, which adds Google's `app-update` library to the Android build.

**The tutorial** is a match with nobody else on the pitch (`?Tutorial`): run to the ball, do a trick, pass, tackle, jump, score. The first goal ends it, and it pays nothing.
- `FTutorial` is the lesson they are on. `AFootballMatch::Teach` moves it on the moment they have done what it asks, and `SMatchHUD::PaintTutorial` shows it in place of the score, with arrows to what it is about. Keep it that short: it should take well under a minute.
- With no teammate to pass to, `AFootballer::SetPassSpot` puts a ring on the pitch in place of one, only for that lesson. The pass goes there as it would to a teammate, and the PASS button is there for as long as the ring is. With no rival either, `SetDrill` is what brings up the TACKLE and JUMP buttons, and keeps the ball from their feet until they have tackled it.
- It starts by itself once, in place of the first Play. `UTutorialSave` notes that as it starts, so leaving halfway does not bring it back, and nobody who has already played a match gets it. After that it is behind Settings on the main menu.
- A test that presses Play on the real menu has to call `UTutorialSave::NoteSeen` first.
- `GetPlayers` has only one in it then, so anything that looks for a rival has to do without.

**The loading screen** is `SLoadingScreen`, in a module of its own because the engine wants it before the game's module is loaded. `FFootballLoadingModule` puts it up while the game starts and whenever a map opens, through Unreal's movie player. There is none in Play In Editor or with `-nullrhi`, and `-NoLoadingScreen` leaves it out.
- It is drawn on another thread while the game thread loads, so it must not touch the world. `FLoadingBar` glides between the few steps the module hears about.
- When it goes, the movie player gives the keyboard to the game viewport. A screen that opens along with its map has to take it back, as `AMainMenuController::TakeKeyboard` does.

**Customizing.** Customize on the main menu opens `SLocker`, modelled on Just Volleyball's locker. Anything can be tried on, but only what is free or bought can be worn out of there.
- `FAppearance` is everything about a look, and `Wardrobe` lists the items. `FLockerSession` holds the changes with undo and redo, and `ULockerSave` stores the look being worn, at least 12 presets and the `FWallet`.
- Lookalikes are whole looks to buy, from Shop on the main menu (`SShop`). It tries on whoever is picked, and `ULockerSave::BuyLookalike` puts what is bought in the first empty preset, or in one more if they are all full. `Wardrobe` lists their names and prices as `EWardrobe::Lookalike`, and `Lookalikes.cpp` has how they look. The names are only a wink at who they are meant to be: no real name may be in the game, the code or the store page, nor a badge or sponsor on a kit.
- A lookalike always costs `Money.Star` or `Money.Legend`, whatever somebody has already, and brings everything it wears. `Lookalikes::Behind` goes by the skin, hair and beard, so one in another kit, or from a friend's code, still has to be paid for in the locker. To add one, give it a line in both files, with an id that never changes.
- Presets can be shared as `LookCode` strings, which only hold what differs from a blank `FAppearance`. So never change the defaults in that struct, rename an item's id or reorder an enum: old codes would come out differently.
- Both menus have a phone layout. `FLockerSizes` holds every size in the locker for the mouse and for thumbs, so take sizes from there rather than writing them in. The specs check on every page that nothing is too small to press or read, cut short or in need of a keyboard. Fingers scroll the page from anywhere: cards use `PreciseTap`, and a slider only takes hold once the finger moves sideways.
- `FLockerControls` builds the rows and cards on each page, and the shop's, `AMainMenuStage` moves the camera, and `APictureBooth` photographs items for the cards.
- `Wardrobe` constants have to be `constexpr`, as specs ask for the items before `Wardrobe.cpp` has been set up.
- To add an item: sculpt it in `wardrobe.py` (or draw it in `draw_textures.py`), rebuild as below, and give it a line in `Wardrobe.cpp`. It costs the common price unless it is in one of the `Sell` lists there. The card, the saving and the tests follow from that.

**Sound.** `UGameAudio` plays everything there is to hear, as only it knows the player's volumes. Nothing else may play a sound for itself. It lasts as long as the game does, so the music carries on while a map loads.
- The match asks with an `FMatchCue`. With a location a sound comes from that side of the pitch, though never fainter for being far away. Screens ask with `MenuSound::Play`, as they know nothing of the world: `SStickerButton` and `SPlate` already do, and a button that goes back needs `.Sound(EMenuSound::Back)`.
- `SoundFiles` finds a file by the name in its enum: `SFX_` for `EMatchSound`, `UI_` for `EMenuSound` and `MUS_` for `EMusicTrack`. So a new sound needs a name there, a line in `make_sounds.py`, and a rebuild as below. Whatever is heard all the time has several takes.
- `FMusicMix` works out which track is on and how loud and bright it is, from an `EMusicMood`. A match holds the treble back until the next goal could win it, and the music dips for goals and the final whistle. So any track that loops will do. The numbers are in `UJustFootballSettings::Music`.
- `UVolumeSave` keeps the volumes. `SVolumeDials` has the sliders, behind Settings on the main menu and in the pause menu.
- A phone's speaker plays next to nothing below about 400 Hz, so whatever has to be heard on one needs something above that.

**Money.** Matches pay coins, and coins buy what is in the locker. It is all kept on the device, so anybody who edits the file can have what they like.
- `FWallet` holds the coins and what has been bought, by `Wardrobe::Key`, so those keys can never change. Coins from playing and coins paid for with money are counted apart. Nothing sells coins yet, and before anything does they need a server.
- `MatchPay` works out what a match pays from an `FMatchReport`. `AMatchState::PayUp` pays whoever is at this screen, host or joiner, as the last goal goes in. `RivalLeft` pays whoever stays when the other walks out, and leaving pays nothing. There is no pay with `?Autoplay`.
- Prices and pay are in `UJustFootballSettings::Money`. A win pays about 90, so a common thing takes about 2 wins, a nice one 8 and the best 28.
- Everything on `Looks::Default` has to be free. What is worn is always theirs, as `ULockerSave::Load` takes back anything else. Presets can hold things to save up for.

**Content is loaded by path from C++**, as are the materials, sounds and clips. A new content folder needs a `DirectoriesToAlwaysCook` entry in `Config/DefaultGame.ini`, or it will be missing from packaged builds. The arena, HUD and input mappings are built in code; the map only holds the arena actor and lighting.

## Repo rules

- Binaries (`.uasset`, `.umap`, `.blend`, ...) are in Git LFS.
- The repo is public. The idle, walk, jog and sprint clips, `mocap.npz` and `Art/Footballer/local/` are adapted from Epic's motion capture, so they are gitignored and exist only on the owner's machine. Never commit or delete them. Without them, running is not animated and the clip tests fail.
- Leave `SecurityToken=` empty in `Config/DefaultEngine.ini`. If the line is removed, the editor generates a token and writes it back.

## Rebuilding the app icon and loading picture

`python Art/App/make_app_art.py` makes them from `Icon.png` and `Feature.png` beside it. The Android icons and launch picture go to `Build/Android/res`, the only part of `Build` that is in the repo. For the loading screen, then run `Art/App/import_loading.py` as it says at the top.

## Rebuilding the sounds

`Art/Audio/audio.ps1` makes the sound effects (`make_sounds.py`) and the music (`make_music.py`) from nothing but Python, and imports them into `Content/Audio`; `-Only Kick` is quicker. The music is a stand-in. To use a real track, save it as `Art/Audio/music/MUS_Menu.wav` or `MUS_Match.wav`, which go in place of the made ones, and run `audio.ps1 -Only MUS_Menu`. The repo is public, so gitignore any track whose licence does not allow passing the file on, both the WAV and what is imported from it.

## Rebuilding the HUD's icons

`python Art/Hud/draw_icons.py` draws `Icons.png`, a sheet of 4 x 4 with the power-ups first, in the order of `EPowerUp`, and then `EHudIcon`. Then run `Art/Hud/import_icons.py` as it says at the top.

## Rebuilding the coin

`python Art/Menu/draw_coin.py` draws `Coin.png`. Then run `Art/Menu/import_coin.py` as it says at the top.

## Rebuilding the power-up materials

`Art/PowerUps/materials.ps1` generates `M_Spark`, `M_Aura`, `M_Outline` and `M_Rim` in `Content/Materials` from `make_materials.py`.

## Rebuilding the venues

`Art/Venues/scenery.py` models everything around the pitch with Blender 5.2: in Git Bash run `Art/Venues/scenery.sh`, adding names for only those (`scenery.sh Tree Bush`), or setting `JF_SHEET=sheet.png` for a picture of them all. Then run `Art/Venues/venues.ps1` to import them into `Content/Venues`; `-Only materials` or `-Only Tree,Bush` is quicker.

## Rebuilding the characters

`Art/Footballer/scripts` generates both footballers with Blender 5.2 and needs `mocap.npz`. In Git Bash run `go.sh model`, `go.sh anim`, then `go.sh export`; then run `characters.ps1` to import them, which overwrites `Content/Characters/Footballer`. Body and clothes are in `model.py`, football moves in `moves.py`. To import only some clips, set `JF_ONLY=A_Flick_L,A_Flick_R` first; either way it saves `M_Footballer` again, so put that back if nothing about it has changed. After changing only shapes, `go.sh parts` is enough in place of the last two, and does not need `mocap.npz`.

## Rebuilding the locker's items

Hair, hats, beards and accessories are sculpted by `wardrobe.py`: in Git Bash run `Art/Footballer/scripts/go.sh wardrobe`, adding `hair`, `face`, `head` or `body` for only one group, or setting `JF_PARTS=Cap,Crown` for only those. Eyes, brows, mouths, cheeks and shirt numbers are drawn by `Art/Locker/draw_textures.py`. Then run `Art/Locker/locker.ps1` to import them into `Content/Locker`; `-Only materials` or `-Only Cap,Crown` is quicker.
