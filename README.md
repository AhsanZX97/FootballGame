# Just Football

1v1 cage football in Unreal Engine 5.9, inspired by Just Volleyball. The cursor aims every touch, matches are best of 3 goals, and power-ups keep dropping onto the pitch: grow huge, set the ball on fire, freeze your rival and more.

Customize on the main menu opens the locker: faces, hair, hats, kits, boots and more, all unlocked, with 12 presets and codes to share your look.

## Setup

1. Install [Git LFS](https://git-lfs.com) before cloning.
2. Open `FootballGame.uproject` and let it build the C++ module.

The idle, walk, jog and sprint clips are adapted from Epic's motion capture, so they are not in this repo. Without them the game runs, but the players do not animate while running, and the tests that check for those clips fail.
