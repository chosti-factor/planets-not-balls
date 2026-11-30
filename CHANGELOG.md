# Changelog

## 0.1.0 - unreleased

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
