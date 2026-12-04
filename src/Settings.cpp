#include "Settings.h"

namespace PNB
{
	namespace
	{
		// The shipped INI, then the user's own copy over it (a mod-manager update never touches the _user file).
		constexpr auto kIniPath = L".\\Data\\SFSE\\Plugins\\PlanetsNotBalls.ini";
		constexpr auto kUserIniPath = L".\\Data\\SFSE\\Plugins\\PlanetsNotBalls_user.ini";

		std::optional<std::wstring> ReadRaw(const wchar_t* a_path, const wchar_t* a_section, const wchar_t* a_key)
		{
			wchar_t buffer[1024]{};
			constexpr auto kMissing = L"\x01";
			::GetPrivateProfileStringW(a_section, a_key, kMissing, buffer, static_cast<DWORD>(std::size(buffer)), a_path);
			if (std::wstring_view{ buffer } == kMissing) {
				return std::nullopt;
			}
			return std::wstring{ buffer };
		}

		std::optional<std::wstring> Read(const wchar_t* a_section, const wchar_t* a_key)
		{
			if (auto user = ReadRaw(kUserIniPath, a_section, a_key)) {
				return user;
			}
			return ReadRaw(kIniPath, a_section, a_key);
		}

		void ReadInto(const wchar_t* a_section, const wchar_t* a_key, bool& a_out)
		{
			if (const auto v = Read(a_section, a_key)) {
				a_out = std::wcstol(v->c_str(), nullptr, 10) != 0;
			}
		}

		void ReadInto(const wchar_t* a_section, const wchar_t* a_key, float& a_out, float a_min, float a_max)
		{
			if (const auto v = Read(a_section, a_key)) {
				wchar_t*    end = nullptr;
				const float f = std::wcstof(v->c_str(), &end);
				if (end != v->c_str() && std::isfinite(f)) {
					a_out = std::clamp(f, a_min, a_max);
				}
			}
		}

		std::string Narrow(std::wstring_view a_text)
		{
			std::string out;
			for (const wchar_t c : a_text) {
				out.push_back(c < 0x80 ? static_cast<char>(c) : '?');
			}
			return out;
		}

		std::string Trim(std::string a_text)
		{
			const auto first = a_text.find_first_not_of(" \t");
			const auto last = a_text.find_last_not_of(" \t\r\n");
			return first == std::string::npos ? std::string{} : a_text.substr(first, last - first + 1);
		}

		// key=value lines of a section; the user INI's section, if it has one, replaces the shipped one.
		std::vector<GameIniOverride> ReadSection(const wchar_t* a_section)
		{
			std::vector<GameIniOverride> out;
			for (const auto* path : { kUserIniPath, kIniPath }) {
				std::vector<wchar_t> buffer(32768);
				const auto           n = ::GetPrivateProfileSectionW(a_section, buffer.data(), static_cast<DWORD>(buffer.size()), path);
				if (n == 0) {
					continue;
				}
				for (const wchar_t* p = buffer.data(); *p; p += std::wcslen(p) + 1) {
					const std::string line = Trim(Narrow(p));
					if (line.empty() || line[0] == ';' || line[0] == '#') {
						continue;
					}
					const auto eq = line.find('=');
					if (eq == std::string::npos) {
						continue;
					}
					out.push_back({ Trim(line.substr(0, eq)), Trim(line.substr(eq + 1)) });
				}
				break;
			}
			return out;
		}
	}

	namespace
	{
		std::uint64_t WriteTime(const wchar_t* a_path)
		{
			WIN32_FILE_ATTRIBUTE_DATA data{};
			if (!::GetFileAttributesExW(a_path, GetFileExInfoStandard, &data)) {
				return 0;
			}
			return (static_cast<std::uint64_t>(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime;
		}

		std::uint64_t g_mainTime = 0;
		std::uint64_t g_userTime = 0;
	}

	namespace
	{
		// 0.3.0: the approach settings moved to a section per kind of target. Lines of yours under
		// the old names move to the new ones in your _user.ini (once; a new name you already have wins).
		void MigrateUserIni()
		{
			struct Move
			{
				const wchar_t* fromSection;
				const wchar_t* fromKey;
				std::vector<std::pair<const wchar_t*, const wchar_t*>> to;
			};
			const Move moves[]{
				{ L"Approach", L"fZoom", { { L"FlightShips", L"fZoom" }, { L"FlightStations", L"fZoom" }, { L"FlightPlanets", L"fZoom" } } },
				{ L"Approach", L"fPlanetScale", { { L"FlightShips", L"fPlanetScale" }, { L"FlightStations", L"fPlanetScale" }, { L"FlightPlanets", L"fPlanetScale" } } },
				{ L"Approach", L"fAheadAngle", { { L"FlightShips", L"fAheadAngle" }, { L"FlightStations", L"fAheadAngle" } } },
				{ L"Approach", L"fPlanetsAheadAngle", { { L"FlightPlanets", L"fAheadAngle" } } },
				{ L"Approach", L"bShips", { { L"FlightShips", L"bEnabled" } } },
				{ L"Approach", L"fShipsApproach", { { L"FlightShips", L"fApproach" } } },
				{ L"Approach", L"fShipsClose", { { L"FlightShips", L"fClose" } } },
				{ L"Approach", L"bStations", { { L"FlightStations", L"bEnabled" } } },
				{ L"Approach", L"fStationsApproach", { { L"FlightStations", L"fApproach" } } },
				{ L"Approach", L"fStationsClose", { { L"FlightStations", L"fClose" } } },
				{ L"Approach", L"bPlanets", { { L"FlightPlanets", L"bEnabled" } } },
				{ L"Approach", L"fPlanetsApproach", { { L"FlightPlanets", L"fApproach" } } },
				{ L"Approach", L"fPlanetsClose", { { L"FlightPlanets", L"fClose" } } },
			};
			for (const auto& m : moves) {
				const auto value = ReadRaw(kUserIniPath, m.fromSection, m.fromKey);
				if (!value) {
					continue;
				}
				for (const auto& [section, key] : m.to) {
					if (!ReadRaw(kUserIniPath, section, key)) {
						::WritePrivateProfileStringW(section, key, value->c_str(), kUserIniPath);
					}
				}
				::WritePrivateProfileStringW(m.fromSection, m.fromKey, nullptr, kUserIniPath);
				REX::INFO("Your _user.ini: [{}] {}={} moved to its 0.3.0 place(s)", Narrow(m.fromSection), Narrow(m.fromKey), Narrow(*value));
			}
		}
	}

	bool Settings::ReloadIfChanged()
	{
		const auto mainTime = WriteTime(kIniPath);
		const auto userTime = WriteTime(kUserIniPath);
		if (mainTime == g_mainTime && userTime == g_userTime) {
			return false;
		}
		REX::INFO("The INI changed; reading it again");
		Load();
		return true;
	}

	const char* ViewName(View a_view)
	{
		switch (a_view) {
		case View::kFlight:
			return "flight";
		case View::kAction:
			return "ship cinematic";
		case View::kFarTravel:
			return "far travel";
		default:
			return "?";
		}
	}

	Settings& Settings::Get()
	{
		static Settings settings;
		return settings;
	}

	void Settings::Load()
	{
		MigrateUserIni();

		// Defaults, also used for anything an INI leaves out.
		*this = Settings{};
		views[static_cast<int>(View::kFlight)] = { true, 4.0f, 4.0f };
		views[static_cast<int>(View::kAction)] = { false, 1.0f, 1.0f };
		views[static_cast<int>(View::kFarTravel)] = { true, 3.0f, 3.0f };

		ReadInto(L"General", L"bEnabled", enabled);
		ReadInto(L"General", L"fEaseSeconds", easeSeconds, 0.0f, 10.0f);
		ReadInto(L"Cruise", L"fEaseSeconds", cruiseEaseSeconds, 0.0f, 10.0f);
		ReadInto(L"General", L"fViewGraceSeconds", viewGraceSeconds, 0.0f, 5.0f);

		struct Section
		{
			View           view;
			const wchar_t* name;
		};
		for (const auto& [view, name] : { Section{ View::kFlight, L"Flight" }, Section{ View::kAction, L"ShipCinematics" }, Section{ View::kFarTravel, L"FarTravel" } }) {
			auto& v = views[static_cast<int>(view)];
			ReadInto(name, L"bEnabled", v.enabled);
			ReadInto(name, L"fPlanetScale", v.planetScale, 1.0f, 20.0f);
			ReadInto(name, L"fZoom", v.zoom, 1.0f, 8.0f);
			// 0.2.0's "your ship on screen" (fShipSize) in your _user.ini, with no zoom of your own:
			// the zoom it meant (0.2.0 multiplied the two).
			if (const auto ship = ReadRaw(kUserIniPath, name, L"fShipSize"); ship && !ReadRaw(kUserIniPath, name, L"fZoom")) {
				const float shipSize = std::wcstof(ship->c_str(), nullptr);
				if (std::isfinite(shipSize) && shipSize > 0.0f) {
					v.zoom = std::clamp(v.planetScale * shipSize, 1.0f, 8.0f);
					REX::INFO("[{}] fShipSize={:.2f} in your _user.ini (0.2.0's setting): zoom x{:.2f}", Narrow(name), shipSize, v.zoom);
				}
			}
		}

		ReadInto(L"Combat", L"bEnabled", combat.enabled);
		ReadInto(L"Combat", L"fZoom", combat.zoom, 1.0f, 8.0f);
		ReadInto(L"Combat", L"fPlanetScale", combat.planetScale, 1.0f, 20.0f);
		ReadInto(L"Cruise", L"bEnabled", cruise.enabled);
		ReadInto(L"Cruise", L"fZoom", cruise.zoom, 1.0f, 8.0f);
		ReadInto(L"Cruise", L"fPlanetScale", cruise.planetScale, 1.0f, 20.0f);

		ReadInto(L"Hails", L"bLeaveToGame", hailsLeaveToGame);
		ReadInto(L"FarTravel", L"bSameAsFlight", farTravelSameAsFlight);

		ReadInto(L"Approach", L"bEnabled", approach.enabled);
		{
			bool anyDirection = approach.objects == 2;
			ReadInto(L"Approach", L"bAnyDirection", anyDirection);
			approach.objects = anyDirection ? 2 : 1;
		}
		ReadInto(L"Approach", L"fMinStructureRadius", approach.minStructureRadius, 0.0f, 1000.0f);
		ReadInto(L"Approach", L"bSearchObjects", approach.searchObjects);
		ReadInto(L"Approach", L"fRate", approach.rate, 0.05f, 10.0f);
		ReadInto(L"CruisePlanets", L"bSameAsFlight", approach.cruisePlanetsSame);
		for (auto [kind, section] : { std::pair{ &approach.ships, L"FlightShips" }, std::pair{ &approach.stations, L"FlightStations" },
				 std::pair{ &approach.planets, L"FlightPlanets" }, std::pair{ &approach.cruisePlanets, L"CruisePlanets" } }) {
			ReadInto(section, L"bEnabled", kind->enabled);
			ReadInto(section, L"fAheadAngle", kind->ahead, 2.0f, 90.0f);
			ReadInto(section, L"fApproach", kind->approach, 1.0f, 1000000.0f);
			ReadInto(section, L"fClose", kind->close, 0.0f, 1000000.0f);
			kind->close = std::min(kind->close, kind->approach * 0.99f);
			ReadInto(section, L"fZoom", kind->closeUp.zoom, 1.0f, 8.0f);
			ReadInto(section, L"fPlanetScale", kind->closeUp.planetScale, 1.0f, 20.0f);
		}

		ReadInto(L"Cockpit", L"fCockpitRadius", cockpitRadius, 0.5f, 20.0f);

		ReadInto(L"Ship", L"fModelScale", shipModelScale, 0.05f, 4.0f);

		gameIni = ReadSection(L"GameIniWhileFlying");

		ReadInto(L"Experimental", L"bZoomThroughSetFov", zoomThroughSetFov);
		ReadInto(L"Experimental", L"fSetFovExtra", setFovExtra, 0.25f, 8.0f);
		ReadInto(L"Experimental", L"fAtmosphereEdgeGlow", atmoEdgeCoefficient, 0.0f, 20.0f);
		ReadInto(L"Experimental", L"fAtmosphereEdgeSoftness", atmoEdgeExponent, 0.1f, 10.0f);
		ReadInto(L"Experimental", L"fAtmosphereScattering", atmoScatteringScale, 0.0f, 10.0f);
		ReadInto(L"Experimental", L"fAtmosphereHeight", atmoHeight, 0.1f, 10.0f);
		ReadInto(L"Experimental", L"fAtmosphereHaze", atmoHaze, 0.0f, 20.0f);
		ReadInto(L"PlanetLook", L"bEnabled", lookEnabled);
		ReadInto(L"PlanetLook", L"fFilter", lookFilter, 1.0f, 200.0f);
		ReadInto(L"PlanetLook", L"fStrength", lookStrength, 0.0f, 2.0f);
		ReadInto(L"PlanetLook", L"fFadeSeconds", lookFadeSeconds, 0.0f, 10.0f);
		if (auto v = Read(L"PlanetLook", L"sModifiers")) {
			lookModifiers.clear();
			for (wchar_t c : *v) {
				lookModifiers.push_back(c < 0x80 ? static_cast<char>(c) : '?');
			}
		}

		auto readList = [&](const wchar_t* a_section, std::vector<std::string>& a_out) {
			a_out.clear();
			if (const auto list = Read(a_section, L"sSettings")) {
				std::string text = Narrow(*list);
				for (std::size_t at = 0; at <= text.size();) {
					auto next = text.find(',', at);
					if (next == std::string::npos) {
						next = text.size();
					}
					if (auto name = Trim(text.substr(at, next - at)); !name.empty()) {
						a_out.push_back(std::move(name));
					}
					at = next + 1;
				}
			}
		};
		float followPercent = 100.0f;
		ReadInto(L"Sensitivity", L"fFollowZoom", followPercent, 0.0f, 100.0f);
		sensitivityFollowsZoom = followPercent / 100.0f;
		readList(L"Sensitivity", sensitivitySettings);
		float turningPercent = 100.0f;
		ReadInto(L"Turning", L"fFollowZoom", turningPercent, 0.0f, 100.0f);
		turningFollowsZoom = turningPercent / 100.0f;
		readList(L"Turning", turningSettings);

		ReadInto(L"Debug", L"bLogSettings", logSettings);
		ReadInto(L"Debug", L"bLogCamera", logCamera);
		ReadInto(L"Debug", L"bShowMessages", showMessages);
		ReadInto(L"Debug", L"bMessagesStay", messagesStay);
		ReadInto(L"Debug", L"bLogShipHud", logShipHud);

		g_mainTime = WriteTime(kIniPath);
		g_userTime = WriteTime(kUserIniPath);

		REX::INFO("Settings: enabled={}, ease {:.2f} s", enabled, easeSeconds);
		for (int i = 0; i < static_cast<int>(View::kCount); ++i) {
			const auto& v = views[i];
			REX::INFO("  {}: {} - zoom x{:.2f}, planets x{:.2f} next to your ship (camera x{:.2f} as far back; your ship {:.0f}% of the game's size on screen, planets x{:.2f})",
				ViewName(static_cast<View>(i)), v.enabled ? "on" : "off", v.zoom, v.planetScale, v.Distance(), 100.0f * v.ShipOnScreen(), v.zoom);
		}
		REX::INFO("  sensitivity follows the zoom {:.0f}% ({} setting(s))", sensitivityFollowsZoom * 100.0f, sensitivitySettings.size());
		REX::INFO("  turning follows the zoom outside combat {:.0f}% ({} setting(s))", turningFollowsZoom * 100.0f, turningSettings.size());
		REX::INFO("  in combat: {} - zoom x{:.2f}, planets x{:.2f}", combat.enabled ? "its own camera" : "the flight camera", combat.zoom, combat.planetScale);
		REX::INFO("  in cruise mode: {} - zoom x{:.2f}, planets x{:.2f}", cruise.enabled ? "its own camera" : "the flight camera", cruise.zoom, cruise.planetScale);
		auto kindText = [](const char* a_name, const ApproachKind& k, const char* a_unit) {
			return std::format("{} {} within {:.0f} deg, {:.0f}-{:.0f} {}, close-up zoom x{:.2f} planets x{:.2f}", a_name, k.enabled ? "on" : "off", k.ahead,
				k.approach, k.close, a_unit, k.closeUp.zoom, k.closeUp.planetScale);
		};
		REX::INFO("  approach: {}{}; {}; {}; {}; cruise mode: planets {}", approach.enabled ? "on" : "off",
			approach.objects == 2 ? " (nearest target in any direction, experimental)" : "", kindText("ships", approach.ships, "m"),
			kindText("stations", approach.stations, "m"), kindText("planets", approach.planets, "km"),
			approach.cruisePlanetsSame ? std::string{ "as in flight" } : kindText("", approach.cruisePlanets, "km"));
		REX::INFO("  hails: {}; grav jumps and far travel: {}", hailsLeaveToGame ? "the game's camera" : "your flight camera",
			farTravelSameAsFlight ? "the flight camera's numbers" : "their own numbers");
		REX::INFO("  ship model scale x{:.2f}; {} game INI override(s) while flying; zoom through {}", shipModelScale, gameIni.size(),
			zoomThroughSetFov ? "the game's set-FOV (experimental)" : "the game's ship lens setting");
	}
}
