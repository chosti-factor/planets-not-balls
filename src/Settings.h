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

	struct ViewSettings
	{
		bool  enabled{ true };
		float distance{ 1.0f };  // the game's camera distance from your ship, times this
		float zoom{ 1.0f };      // the game's lens, narrowed this many times (planets this much bigger)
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

		const ViewSettings& For(View a_view) const { return views[static_cast<int>(a_view)]; }
	};
}
