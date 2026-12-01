# Changelog

## 0.2.0 - 2026-11-30

### Added
- F1 settings page (SFSE Menu Framework, optional), styled as Cinematic Conversation Camera SF's:
  General (the mod's master switch) and Testing (every option as switches and sliders, with
  default buttons, tooltips and what each view's numbers come to in camera terms).
- The INI is read again within half a second of a change (the page's or your own).

### Changed
- Each view is now set by **Planets vs your ship** (`fPlanetScale`) and **Your ship on screen**
  (`fShipSize`) instead of camera distance and lens zoom. The lens narrows by the two multiplied,
  so a bigger ship keeps the same difference in scale.
- Flight: planets x4, your ship 80% (was x4 and 50%). Far travel: x3 and 80% (was x3 and 50%).
  0.1's `fCameraDistance` and `fLensZoom` keys are no longer read.

## 0.1.0 - 2026-11-30

First test build.

- Third-person flight, grav jumps and far travel: the picture pulls back from your ship and the
  lens narrows (`fCameraDistance`, `fLensZoom`), easing in when a view starts. Planets bigger on
  screen, your ship the same or smaller.
- Ship cinematics (docking, landing, takeoff): hooked but left alone by default; their lens and
  distance are logged to tune flight against.
- Cockpit lens zoom (off by default).
- Test options: `[Ship] fModelScale` (your ship's model drawn smaller, picture only) and
  `[GameIniWhileFlying]` (the game's own INI settings, set while flying and put back after).
- Log: the game's ship, flight, space and lens settings at start; each ship view's camera
  distance and lens.
