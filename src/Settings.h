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

	// Two numbers the player sets (0.2.1):
	//   zoom:        the lens, narrowed this many times: your ship and everything around it bigger
	//                together, as if the camera moved closer. Through the game's own third-person
	//                ship lens (Prefs fTPShipFOV); 0.2.0's frustum change never reached the picture.
	//   planetScale: how many times bigger planets (and anything far away) look next to your ship
	//                than in the game's own view: the camera goes this many times further back.
	// Your ship on screen: zoom / planetScale of the game's. Planets on screen: zoom.
	struct ViewSettings
	{
		bool  enabled{ true };
		float planetScale{ 1.0f };
		float zoom{ 1.0f };

		[[nodiscard]] float Distance() const { return planetScale; }
		[[nodiscard]] float Zoom() const { return zoom; }
		[[nodiscard]] float ShipOnScreen() const { return zoom / planetScale; }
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
		float cruiseEaseSeconds{ 2.5f };  // 0.2.15: in and out of cruise mode, eased this long
		float viewGraceSeconds{ 1.5f };   // 0.2.15: the ship views gone this long before the camera goes back to the game

		ViewSettings views[static_cast<int>(View::kCount)];

		// In combat (0.2.2): flight and far travel switch to these while you're in combat (the game's
		// own framing by default: combat, and the perks that tune it, are left as the game has them).
		// enabled: off keeps the flight numbers in combat too.
		ViewSettings combat{ true, 1.0f, 1.0f };
		// Cruise mode (0.2.5): flight eases over to these while the game's cruise mode is on (combat
		// still wins). Off by default: cruise uses the flight camera.
		ViewSettings cruise{ false, 4.0f, 4.0f };
		// Hails (0.3.0): while a hail's conversation is open in a ship view, the game's own framing.
		bool hailsLeaveToGame{ true };
		// Grav jumps and far travel (0.3.0): the flight camera's numbers unless this is off.
		bool farTravelSameAsFlight{ true };

		// Approach (0.2.8; 0.3.0 layout): third-person flight blends from its own numbers to a
		// close-up camera as your ship nears what it faces: none of the close-up at the approach
		// distance or further, all of it at the closeness distance or nearer. Each kind of target
		// has its own cone, distances and close-up camera. In cruise mode only planets and moons
		// count, with the flight ones unless "Same as flight" is off. Combat and hails still win.
		struct ApproachKind
		{
			bool         enabled{ true };
			float        ahead{ 9.0f };       // counts within this many degrees of the crosshair (selected targets anywhere)
			float        approach{ 1500.0f };  // metres (planets: km)
			float        close{ 200.0f };
			ViewSettings closeUp{ true, 1.0f, 1.0f };
		};
		struct Approach
		{
			bool         enabled{ true };
			int          objects{ 1 };  // 1: locked target, else nearest ahead; 2: nearest any direction (experimental)
			ApproachKind ships{ true, 9.0f, 1500.0f, 200.0f };
			ApproachKind stations{ true, 9.0f, 3000.0f, 500.0f };
			ApproachKind planets{ true, 30.0f, 25000.0f, 5000.0f };  // km, as the ship HUD shows them
			bool         cruisePlanetsSame{ true };                     // cruise mode: the flight planets' settings
			ApproachKind cruisePlanets{ true, 30.0f, 25000.0f, 5000.0f };
			float        minStructureRadius{ 40.0f };  // smaller objects (crates, debris) don't count
			bool         searchObjects{ false };       // experimental: also look through the cell and the 3D scene
			float        rate{ 0.6f };                 // 0.2.15: the blend changes at most this much per second
		};
		Approach approach;

		float cockpitRadius{ 3.0f };  // the camera within this many metres of you: you're in the cockpit

		float shipModelScale{ 1.0f };  // third-person flight only, the picture only

		std::vector<GameIniOverride> gameIni;

		// Sensitivity (0.2.2): while zooming, the game's sensitivity settings in sensitivitySettings
		// are multiplied by zoom^-followZoom (1: the screen moves at your usual speed; 0: the game's
		// sensitivity), and put back after.
		float                    sensitivityFollowsZoom{ 1.0f };
		std::vector<std::string> sensitivitySettings;
		// Turning (0.2.4): outside combat, while zooming, the ship's turn-rate settings are slowed by
		// the zoom the same way, so turns sweep across the screen at the game's usual speed.
		float                    turningFollowsZoom{ 1.0f };
		std::vector<std::string> turningSettings;

		// Experimental (0.2.1): the zoom put on the lens the game hands its camera's set-FOV, at the
		// three places that call it, instead of through the game's ship lens setting.
		bool zoomThroughSetFov{ false };
		float atmoEdgeCoefficient{ 1.0f };  // 0.2.17: the Atmosphere forms' glow around planets' edges, strength
		float atmoEdgeExponent{ 1.0f };     //         and softness (higher: softer)
		float atmoScatteringScale{ 1.0f };  //         and scattering strength
		float atmoHeight{ 1.0f };  // 0.3.2: the atmospheres' height
		float atmoHaze{ 1.0f };    // 0.3.2: and their haze (Mie, aerosols)
		// 0.4.0, experimental: one of the game's photo mode filters (image-space modifiers) fades in
		// as you near a planet or moon, with the planet approach
		bool  lookEnabled{ false };
		float lookFilter{ 1.0f };    // the filter's number in the log's list (1 = the first)
		float lookStrength{ 1.0f };  // its strength at the full close-up
		float lookFadeSeconds{ 1.5f };
		// 0.3.5: image-space modifiers of your own choice, by form ID or editor ID ("0012AB34, SomeIMOD");
		// listed first, before the photo mode filters
		std::string lookModifiers;
		float setFovExtra{ 1.0f };  // 0.2.15: an extra zoom on the set-FOV way, to try things out

		bool logSettings{ true };
		bool logCamera{ true };
		bool showMessages{ true };  // 0.2.5: on-screen messages (zoom, turning, sensitivity)
		bool messagesStay{ true };
		bool logShipHud{ true };    // 0.2.10 research: the ship HUD's text in the log  // 0.2.5: ... kept on screen while flying, not as notifications

		static Settings& Get();
		void             Load();
		// Main thread: reads the INIs again if either changed on disk (the menu writes the _user.ini).
		// True if it did.
		bool ReloadIfChanged();

		const ViewSettings& For(View a_view) const { return views[static_cast<int>(a_view)]; }
	};
}
