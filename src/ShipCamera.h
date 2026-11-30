#pragma once

#include "Settings.h"

namespace PNB::ShipCamera
{
	// Installs the camera hooks. False if none could be installed.
	bool Install();

	// Every frame, on the main thread: puts the camera back when a ship view has ended, scales
	// the ship's model, and applies the game INI overrides while flying.
	void MainThreadFrame();

	// The game's INI and Prefs settings about ships, flight, space and the lens, written to the
	// log (to find what's worth overriding in [GameIniWhileFlying]).
	void LogGameSettings();
}
