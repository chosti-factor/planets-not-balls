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

## Status: 0.3 test build

Each ship view has two settings:

- **Zoom:** narrows the lens. Your ship and everything around it get bigger together, as if
  the camera moved closer, and you see less around the ship. It uses the game's own
  third-person ship lens (Settings > Display), and puts it back when you leave the pilot's seat.
- **Planets vs your ship:** how many times bigger planets, moons, distant stations and the
  star look next to your ship than in the game's own view. The camera moves that many times
  further back, so your ship gets smaller next to everything else.

Your ship's size on screen is zoom ÷ planets. With both at the same value, your ship keeps
its usual size and everything else is that many times bigger.

- **Third-person flight:** zoom ×4, planets ×4. Your ship looks as big as usual, and planets
  and stations look four times as big.
- **Sensitivity follows zoom:** steering and free look are slowed by the zoom, so the screen
  moves at your usual speed (100% by default, 0% for the game's sensitivity).
- **In combat:** the game's own framing by default (zoom ×1, planets ×1), eased in and out as
  a fight starts and ends. It has its own zoom and planets settings.
- **Grav jumps and far travel:** ×3 and ×3. With Seamless Grav Jumps, grav jumps stay in the
  flight camera and use its settings.
- **Ship cinematics (docking, landing, takeoff):** left alone by default. Docking camera mods
  such as More Visualized Docking use their own camera.
- **Cockpit:** left as the game has it.
- **Approach camera (0.3):** a second set of zoom and planets settings for close-ups, blended
  in by distance to what your ship faces: your selected target or cruise course, or else the
  nearest ship, station, planet or moon near the crosshair (9 degrees for ships and stations,
  30 for planets). It reads the ship HUD's own targets and the distances it shows. Each kind has
  its own approach and closeness distances (ships 1500 to 200 m, stations 3000 to 500 m, planets
  25,000 to 5,000 km) and its own close-up zoom and planets, all on the F1 page. In cruise mode
  only planets and moons count.
- **Test options:** draw your ship's model smaller (`[Ship] fModelScale`), and change any of
  the game's INI settings only while flying (`[GameIniWhileFlying]`).
- **F1 settings pages** (with SFSE Menu Framework): General, Flight, Cruise, Situations (combat
  and hails), Ship cinematics (with grav jumps and far travel), Controls, Experimental and Debug.
  Changes apply at once.

Only the picture moves back, along the line the camera looks down, so the aim point stays at
the centre of the screen. The effect eases in over 0.75 s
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
