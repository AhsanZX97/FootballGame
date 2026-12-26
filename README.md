# Just Football

1v1 cage football in Unreal Engine 5.9, inspired by Just Volleyball. The cursor aims every touch, step-overs, roulettes and other skill moves get you past your rival, matches are best of 3 goals, and power-ups keep dropping onto the pitch: grow huge, set the ball on fire, freeze your rival and more. Every match is somewhere new: a rooftop, a football pitch in the park, a neon city of the future and the desert take turns.

Play against the computer, or against somebody else: one of you hosts a lobby and the other joins it. Lobbies show up by themselves for anybody online, on a PC or a phone, through Epic Online Services. Nobody needs an account. That takes the keys of an Epic product in `Config/EpicKeys.ini`, which is not in this repo. Without them, or without the internet, lobbies on the same network still find each other.

Customize on the main menu opens the locker: faces, hair, hats, kits, boots and more, with 12 presets and codes to share your look. About a third of it is free, and the rest is bought with coins from playing. Winning pays the most, with extra for goals, tricks, playing online and the first win of the day.

## Setup

1. Install [Git LFS](https://git-lfs.com) before cloning.
2. Open `FootballGame.uproject` and let it build the C++ module.

The idle, walk, jog and sprint clips are adapted from Epic's motion capture, so they are not in this repo. Without them the game runs, but the players do not animate while running, and the tests that check for those clips fail.
