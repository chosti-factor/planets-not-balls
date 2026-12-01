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

## Status: 0.2 test build

Each ship view has two settings:

- **Planets vs your ship:** how many times bigger planets, moons, distant stations and the
  star look next to your ship than in the game's own view. The camera moves that many times
  further back.
- **Your ship on screen:** your ship's size compared with the game's own view.

The lens narrows by the two multiplied together. To make your ship bigger without changing the
difference in scale, the lens has to narrow: planets grow too, and you see less around the ship.

- **Third-person flight:** planets ×4 next to your ship, your ship at 80% of its usual size
  (camera 4× as far back, lens 3.2× narrower).
- **Grav jumps and far travel:** planets ×3, your ship at 80%.
- **Ship cinematics (docking, landing, takeoff):** left alone by default. The log records each
  one's lens and distance.
- **Cockpit:** optional lens zoom (off by default).
- **Test options:** draw your ship's model smaller (`[Ship] fModelScale`), and change any of
  the game's INI settings only while flying (`[GameIniWhileFlying]`).
- **F1 settings page** (with SFSE Menu Framework): General (the mod's master switch) and
  Testing (every option). Changes apply at once.

The game's own camera is untouched: only the picture moves, back along the line it looks
down, so the aim point stays at the centre of the screen. The effect eases in over 0.75 s
when a view starts.

Not yet in this build: making the planets themselves bigger (their radius), and changing
the takeoff and landing scenes.

## Requirements

- Starfield 1.16.244
- [SFSE](https://www.nexusmods.com/starfield/mods/106)
- [Address Library for SFSE Plugins](https://www.nexusmods.com/starfield/mods/3256)
- Optional: [SFSE Menu Framework](https://www.nexusmods.com/starfield/mods/18201) for the F1
  settings page

## Install

Download `PlanetsNotBalls-test-build.zip` from the **Test build** pre-release under
**Releases**. Install it with a mod manager, or copy its `SFSE` folder into your Starfield
`Data` folder.

## Settings

Press F1 in game (with SFSE Menu Framework) and open **Planets, not Balls**. Or edit
`Data/SFSE/Plugins/PlanetsNotBalls.ini`, which explains every setting. Changes go in
`PlanetsNotBalls_user.ini` next to it, so mod updates don't overwrite them. The mod reloads
the INI within half a second whenever either file changes.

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
- The SFSE Menu Framework SDK by QTR-Modding (MIT), vendored in `extern/` (see its README).

GPL-3.0-or-later.
