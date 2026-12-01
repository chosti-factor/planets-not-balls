#pragma once

#include "Settings.h"

namespace PNB::ShipCamera
{
	// Installs the camera hooks. False if none could be installed.
	bool Install();

	// The experimental zoom route: hooks the three calls that hand the lens to the camera's set-FOV
	// (they only change the value while that route is on and you fly in third person).
	void InstallSetFovHooks();

	// Every frame, on the main thread: puts the camera back when a ship view has ended, scales
	// the ship's model, and applies the game INI overrides while flying.
	// Called from the plugin's load, on the game's main thread.
	void SetMainThread();
	void MainThreadFrame();

	// The game's INI and Prefs settings about ships, flight, space and the lens, written to the
	// log (to find what's worth overriding in [GameIniWhileFlying]).
	void LogGameSettings();
}
