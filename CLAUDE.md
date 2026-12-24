# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Just Football: 1v1 cage football in Unreal Engine 5.9, inspired by *Just Volleyball*. The cursor aims every touch, matches are best of 3 goals, and nine power-ups drop onto the pitch during play. One C++ module (`Source/FootballGame`), no Blueprints.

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

# Results
Select-String Saved\Logs\*.log -Pattern 'Test Completed\. Result=|LogAutomationController: Error'
```

- `JustFootball` on its own runs every logic test. Play tests only run with `-game`.
- `JustFootball.Play` also runs the power-up play tests, `JustFootball.PlayPowerUps`. The other play tests open the map with `?game=Match?NoPowerUps`, so a power-up cannot upset them. It runs `JustFootball.PlayLocker` too, which clicks through the customize screen and then checks the match for what it picked.
- `-JFShots` is optional and saves screenshots at the key moments of each play test. It has to be a forward-slash path.
- The game opens on the main menu. To go straight into a match, open `/Game/Maps/Arena1v1?game=Match` with `-game`, or type `open Arena1v1?game=Match` in the console during Play In Editor.
- AI vs AI: open `/Game/Maps/Arena1v1?game=Match?Autoplay` with `-game`. It rematches forever, so the process has to be stopped. Add `-LogCmds="LogJustFootball Verbose"` to log every touch. After gameplay changes, compare runs at `-UseFixedTimeStep -FPS=30` and `-FPS=120`: frame-rate-dependent bugs have happened here before.

## Architecture

**Pure logic, thin actors.** The rules live in plain structs and namespaces with no world access: `BallPhysics`, `TouchSolver`, `ChargeMeter`, `CursorAim`, `DribbleFoot`, `Gait`, `FMatchRules`, `FStyleChain`, `FPowerUps`, `FFootballBrain`, `FLockerSession`. They take their tuning as parameters and are what the logic specs cover. Actors gather state, call them and apply the result.

**One frame of play:**
1. `AFootballPlayerController` (human) or `AFootballAIController` → `FFootballBrain` (AI) fills an `FFootballerIntent`. This is the only way to control a player, so the AI gets no abilities a human lacks. Keep it that way.
2. `AFootballer` turns the intent into movement, charge meters, lunges and dribbling. Releasing strike or flick opens a short swing window; if the ball comes within reach, `TouchSolver` turns the context (aim, facing, charge, move keys, ball height) into velocity, spin and style moves.
3. `AMatchBall::Strike` applies that and broadcasts `OnTouched`, `OnBounced`, `OnNutmeg` and `OnGoal`.
4. `AFootballMatch` (the game mode) listens, drives `FMatchRules`, `FStyleChain` and `FPowerUps`, and owns sounds, popups, headlines and slow motion. `AFootballHUD` only reads from it.

**The ball is not a Chaos body.** `BallPhysics` steps it at 240 Hz, and the same code solves launches onto the cursor (`SolveLaunch`), predicts landings and lets the AI and lunges look ahead. A change to flight or bounce belongs there, or aiming and prediction will disagree with what the ball does.

**Power-ups.** `FPowerUps` decides what is on the pitch, who has what and for how long. Each frame `AFootballMatch` hands the result to the players and the ball as `FPlayerPowers` and `FBallPowers`, which return adjusted copies of the normal tuning. So read `AFootballer::Stats` and `AMatchBall::GetTuning()` during play, not the project settings, or a giant or a beach ball will be handled at normal size. The look of them is in `Effects/`, which never affects the rules. To add one, extend `EPowerUp` and `Football::PowerUpCount`, then its name, colour, duration, icon and effect.

**Tuning** lives in `UJustFootballSettings` (Project Settings > Game > Just Football). Units are cm and seconds. Home attacks +X; use `Football::AttackSign` rather than assuming a direction.

**Characters.** `UFootballerAvatar` is purely visual and must never affect the rules. It wears an `FAppearance`: the head is the leader mesh, clothes are skinned parts that follow its pose, and hair, hats and the like are static meshes hung on bones. Faces are drawn by `M_Face` from the cells of `T_Face`. To put a material over a whole footballer use `Cover`, not `SetOverlayMaterial`, which only reaches the head. There is no animation blueprint: each frame it stacks `FPoseLayer`s (running, stances, one-off moves), which `UFootballerAnimInstance` blends on a worker thread. The ball leaves on the frame a move starts, so strike clips must reach contact about 0.06 s in; the `FootballerClips` spec checks the ground strikes and the volley.

**The game starts on the main menu.** `AMainMenuMode` is the default game mode (`GlobalDefaultGameMode` in `Config/DefaultEngine.ini`) and runs on the arena map: `AMainMenuStage` is the scene behind it and `SMainMenu` the Slate screen, in the logo's sticker style (`SStickerButton`). Play Now reopens the map as `AFootballMatch`. Any map URL that should go straight into a match needs `?game=Match`.

**Customizing.** Customize on the main menu opens `SLocker`, modelled on Just Volleyball's locker. Everything is unlocked.
- `FAppearance` is everything about a look, and `Wardrobe` lists the items. `FLockerSession` holds the changes with undo and redo, and `ULockerSave` stores the look being worn and 12 presets.
- Presets can be shared as `LookCode` strings, which only hold what differs from a blank `FAppearance`. So never change the defaults in that struct, rename an item's id or reorder an enum: old codes would come out differently.
- `FLockerControls` builds the rows and cards on each page, `AMainMenuStage` moves the camera, and `APictureBooth` photographs items for the cards.
- To add an item: sculpt it in `wardrobe.py` (or draw it in `draw_textures.py`), rebuild as below, and give it a line in `Wardrobe.cpp`. The card, the saving and the tests follow from that.

**Content is loaded by path from C++**, as are the materials, sounds and clips. A new content folder needs a `DirectoriesToAlwaysCook` entry in `Config/DefaultGame.ini`, or it will be missing from packaged builds. The arena, HUD and input mappings are built in code; the map only holds the arena actor and lighting.

## Repo rules

- Binaries (`.uasset`, `.umap`, `.blend`, ...) are in Git LFS.
- The repo is public. The idle, walk, jog and sprint clips, `mocap.npz` and `Art/Footballer/local/` are adapted from Epic's motion capture, so they are gitignored and exist only on the owner's machine. Never commit or delete them. Without them, running is not animated and the clip tests fail.
- Leave `SecurityToken=` empty in `Config/DefaultEngine.ini`. If the line is removed, the editor generates a token and writes it back.

## Rebuilding the power-up materials

`Art/PowerUps/materials.ps1` generates `M_Spark`, `M_Aura`, `M_Outline` and `M_Rim` in `Content/Materials` from `make_materials.py`.

## Rebuilding the characters

`Art/Footballer/scripts` generates both footballers with Blender 5.2 and needs `mocap.npz`. In Git Bash run `go.sh model`, `go.sh anim`, then `go.sh export`; then run `characters.ps1` to import them, which overwrites `Content/Characters/Footballer`. Body and clothes are in `model.py`, football moves in `moves.py`. After changing only shapes, `go.sh parts` is enough in place of the last two, and does not need `mocap.npz`.

## Rebuilding the locker's items

Hair, hats, beards and accessories are sculpted by `wardrobe.py`: in Git Bash run `Art/Footballer/scripts/go.sh wardrobe`, adding `hair`, `face`, `head` or `body` for only one group, or setting `JF_PARTS=Cap,Crown` for only those. Eyes, brows, mouths, cheeks and shirt numbers are drawn by `Art/Locker/draw_textures.py`. Then run `Art/Locker/locker.ps1` to import them into `Content/Locker`; `-Only materials` or `-Only Cap,Crown` is quicker.
