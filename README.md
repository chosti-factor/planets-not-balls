# Planets, not Balls

An SFSE plugin for Starfield that shows the real scale of planets, moons and stations
against your ship.

## Why planets look like balls

The flight camera sits right behind your ship with a wide lens. Up close and wide, your ship
fills the screen and a planet thousands of kilometres away looks small beside it. The game's
docking and landing cinematics (and mods like More Visualized Docking) film from far away
through a narrow lens, and there a station looks as huge as it is.

Planet size on screen depends only on the lens, not on where the camera is. Your ship's size
depends on both. So this mod films flight like the cinematics: it pulls the camera back from
your ship and narrows the lens. Planets get bigger, and your ship gets the same size or smaller.

## Status: 0.1 test build

- **Third-person flight:** camera 4× as far back, lens 2× narrower. Planets are twice as big
  on screen and your ship half its usual size.
- **Grav jumps and far travel:** 3× and 1.5×.
- **Ship cinematics (docking, landing, takeoff):** left alone by default. The log records
  each one's lens and distance, so flight can be tuned to match.
- **Cockpit:** optional lens zoom (off by default).
- **Test options:** draw your ship's model smaller (`[Ship] fModelScale`), and change any of
  the game's INI settings only while flying (`[GameIniWhileFlying]`).

The game's own camera is untouched: only the picture moves, back along the line it looks
down, so the aim point stays at the centre of the screen. The effect eases in over 0.75 s
when a view starts.

Not yet in this build: making the planets themselves bigger (their radius), and changing
the takeoff and landing scenes.

## Requirements

- Starfield 1.16.244
- [SFSE](https://www.nexusmods.com/starfield/mods/106)
- [Address Library for SFSE Plugins](https://www.nexusmods.com/starfield/mods/3256)

## Install

Download `PlanetsNotBalls-test-build.zip` from the **Test build** pre-release under
**Releases**. Install it with a mod manager, or copy its `SFSE` folder into your Starfield
`Data` folder.

## Settings

`Data/SFSE/Plugins/PlanetsNotBalls.ini` explains every setting. Put your changes in
`PlanetsNotBalls_user.ini` next to it (same sections, only the lines you change), so mod
updates don't overwrite them.

Your ship's size on screen is `fLensZoom / fCameraDistance` of the game's. Planets are
`fLensZoom` times as big.

## Log

`Documents/My Games/Starfield/SFSE/Logs/PlanetsNotBalls.log`. The previous session's log is
kept as `PlanetsNotBalls.prev.log`.

## Building

Built on GitHub Actions (Windows, xmake, [CommonLibSF](https://github.com/libxse/commonlibsf)).
Locally: `xmake config -y -m releasedbg && xmake build -y`.

## Credits and licence

- The render-camera technique comes from Cinematic Conversation Camera SF.
- [CommonLibSF](https://github.com/libxse/commonlibsf) (GPL-3.0), SFSE by ianpatt and
  others, and Address Library by meh321.

GPL-3.0-or-later.
