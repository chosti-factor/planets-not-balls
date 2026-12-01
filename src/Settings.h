#pragma once

namespace PNB
{
	// The ship camera states this mod films through.
	enum class View : int
	{
		kFlight = 0,  // flying, third person (and the cockpit, first person)
		kAction,      // the game's ship cinematics: docking, landing, takeoff
		kFarTravel,   // grav jumps and far travel
		kCount
	};
	const char* ViewName(View a_view);

	// Two numbers the player sets; the camera works out its own from them.
	//   planetScale: how many times bigger planets (and anything far away) look next to your ship
	//                than in the game's own view. That's how many times further back the camera goes.
	//   shipSize:    your ship's size on screen, against the game's own view.
	// The lens narrows planetScale * shipSize times: planets on screen grow by that much.
	struct ViewSettings
	{
		bool  enabled{ true };
		float planetScale{ 1.0f };
		float shipSize{ 1.0f };

		[[nodiscard]] float Distance() const { return planetScale; }
		[[nodiscard]] float Zoom() const { return planetScale * shipSize; }
	};

	// An INI or Prefs setting of the game's, changed while you're in a ship camera and put back after.
	struct GameIniOverride
	{
		std::string key;    // "fFlightCameraFOV:FlightCamera"
		std::string value;  // as written
	};

	struct Settings
	{
		bool enabled{ true };
		float easeSeconds{ 0.75f };  // how long the effect takes to come in when a view starts

		ViewSettings views[static_cast<int>(View::kCount)];

		bool  cockpitZoomEnabled{ false };
		float cockpitZoom{ 1.0f };
		float cockpitRadius{ 3.0f };  // the camera within this many metres of you: you're in the cockpit

		float shipModelScale{ 1.0f };  // third-person flight only, the picture only

		std::vector<GameIniOverride> gameIni;

		bool logSettings{ true };
		bool logCamera{ true };

		static Settings& Get();
		void             Load();
		// Main thread: reads the INIs again if either changed on disk (the menu writes the _user.ini).
		// True if it did.
		bool ReloadIfChanged();

		const ViewSettings& For(View a_view) const { return views[static_cast<int>(a_view)]; }
	};
}
