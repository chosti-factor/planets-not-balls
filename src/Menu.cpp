// Planets, not Balls: the in-game settings page (SFSE Menu Framework), in the style of
// Cinematic Conversation Camera SF's.
#include "Menu.h"

#include <cstdio>

#include <SFSEMCP/SFSEMenuFramework.hpp>

namespace PNB::Menu
{
	namespace
	{
		constexpr auto kIniPath = L".\\Data\\SFSE\\Plugins\\PlanetsNotBalls.ini";
		constexpr auto kUserIniPath = L".\\Data\\SFSE\\Plugins\\PlanetsNotBalls_user.ini";

		enum class Kind
		{
			kBool,   // 0/1
			kFloat,  // a range
		};

		struct Entry
		{
			const char* page;
			const char* group;    // a heading within the page
			const char* section;  // INI section
			const char* key;      // INI key
			const char* label;
			Kind        kind;
			float       min{ 0.0f };
			float       max{ 1.0f };
			const char* format{ nullptr };
			const char* help{ nullptr };
			const char* needsSection{ nullptr };  // only does something while this switch is on
			const char* needsKey{ nullptr };
		};

		const Entry kEntries[]{
			// ---- General ----
			{ "General", "The mod", "General", "bEnabled", "Planets, not Balls", Kind::kBool, 0, 1, nullptr,
				"Off: the whole mod stands down and every ship camera is the game's own." },

			// ---- Testing: every option ----
			{ "Testing", "Third-person flight", "Flight", "bEnabled", "Flight camera", Kind::kBool, 0, 1, nullptr,
				"Third-person flight with the zoom and the planets' scale below." },
			{ "Testing", "Third-person flight", "Flight", "fZoom", "Zoom", Kind::kFloat, 1.0f, 8.0f, "x%.2f",
				"Narrows the lens: your ship and everything around it get bigger together, as if the camera moved closer. You see less around the ship. Through the game's own third-person ship lens (Settings > Display), put back when you leave the pilot's seat.",
				"Flight", "bEnabled" },
			{ "Testing", "Third-person flight", "Flight", "fPlanetScale", "Planets vs your ship", Kind::kFloat, 1.0f, 10.0f, "x%.1f",
				"How many times bigger planets, moons, stations far away and the star look next to your ship than in the game's view. The camera moves this many times further back from your ship, so your ship gets smaller while everything far away stays the size the zoom makes it.",
				"Flight", "bEnabled" },

			{ "Testing", "Sensitivity", "Sensitivity", "fFollowZoom", "Sensitivity follows zoom", Kind::kFloat, 0.0f, 100.0f, "%.0f%%",
				"At zoom x4 the picture shows a quarter of the view, so the same stick or mouse movement sweeps across the screen four times as fast. 100%: steering and free look are slowed by the zoom, so the screen moves at your usual speed. 0%: the game's sensitivity. In between: partly. Your settings are put back when you leave the pilot's seat. The game's settings it changes are listed in the INI ([Sensitivity] sSettings)." },

			{ "Testing", "Sensitivity", "Turning", "fFollowZoom", "Turning follows zoom (not in combat)", Kind::kFloat, 0.0f, 100.0f, "%.0f%%",
				"The zoom makes your ship's turns sweep across the screen faster, as many times as it zooms. Outside combat, 100%: your ship turns slower by the zoom, so turns look like the game's on screen. 0%: the game's turn rate. Combat turning (and its perks) is never touched. Put back when you leave the pilot's seat. The game's settings it changes are in the INI ([Turning] sSettings)." },

			{ "Testing", "In combat", "Combat", "bEnabled", "Own camera in combat", Kind::kBool, 0, 1, nullptr,
				"In combat, flight (and far travel) ease over to the zoom and planets below, and back when the fight is over. They're the game's own framing by default, so combat plays as the game has it. Off: the flight camera stays as it is in combat." },
			{ "Testing", "In combat", "Combat", "fZoom", "Zoom", Kind::kFloat, 1.0f, 8.0f, "x%.2f",
				"The zoom in combat (x1.00: the game's lens).", "Combat", "bEnabled" },
			{ "Testing", "In combat", "Combat", "fPlanetScale", "Planets vs your ship", Kind::kFloat, 1.0f, 10.0f, "x%.1f",
				"Planets vs your ship in combat (x1.0: the game's camera distance).", "Combat", "bEnabled" },

			{ "Testing", "Cruise mode", "Cruise", "bEnabled", "Own camera in cruise mode", Kind::kBool, 0, 1, nullptr,
				"While the game's cruise mode is on, flight eases over to the zoom and planets below, and back when it ends. Combat still uses the combat camera. Off: cruise mode uses the flight camera." },
			{ "Testing", "Cruise mode", "Cruise", "fZoom", "Zoom", Kind::kFloat, 1.0f, 8.0f, "x%.2f",
				"The zoom in cruise mode.", "Cruise", "bEnabled" },
			{ "Testing", "Cruise mode", "Cruise", "fPlanetScale", "Planets vs your ship", Kind::kFloat, 1.0f, 10.0f, "x%.1f",
				"Planets vs your ship in cruise mode.", "Cruise", "bEnabled" },
			{ "Testing", "Cruise mode", "Cruise", "fEaseSeconds", "Cruise mode: ease in and out", Kind::kFloat, 0.0f, 6.0f, "%.1f s",
				"How long the camera takes to change into and out of cruise mode's numbers (the other views use the General ease)." },

			{ "Testing", "Grav jumps and far travel", "FarTravel", "bEnabled", "Far travel camera", Kind::kBool, 0, 1, nullptr,
				"The grav jump and far travel camera. With Seamless Grav Jumps, grav jumps stay in the flight camera and use its settings instead." },
			{ "Testing", "Grav jumps and far travel", "FarTravel", "fZoom", "Zoom", Kind::kFloat, 1.0f, 8.0f, "x%.2f",
				"Narrows the lens: your ship and everything around it get bigger together.", "FarTravel", "bEnabled" },
			{ "Testing", "Grav jumps and far travel", "FarTravel", "fPlanetScale", "Planets vs your ship", Kind::kFloat, 1.0f, 10.0f, "x%.1f",
				"How many times bigger planets and the star look next to your ship than in the game's view.", "FarTravel", "bEnabled" },

			{ "Testing", "Ship cinematics (docking, landing, takeoff)", "ShipCinematics", "bEnabled", "Change the cinematics", Kind::kBool, 0, 1, nullptr,
				"The game's ship cinematics. Docking camera mods such as More Visualized Docking use their own camera, which this doesn't reach. Left alone by default; the log records each cinematic's lens and distance either way." },
			{ "Testing", "Ship cinematics (docking, landing, takeoff)", "ShipCinematics", "fPlanetScale", "Planets vs your ship", Kind::kFloat, 1.0f, 10.0f, "x%.1f",
				"How many times bigger planets and stations look next to your ship than in the cinematic's own shot (the camera moves further back; no zoom in cinematics yet).",
				"ShipCinematics", "bEnabled" },

			{ "Testing", "Approach", "Approach", "bEnabled", "Close-up camera on approach", Kind::kBool, 0, 1, nullptr,
				"Flight (and cruise mode) blend from their own zoom and planets to the close-up numbers below as your ship nears what it faces: none of it at the approach distance or further, all of it at the closeness distance or nearer. Combat still uses its own camera." },
			{ "Testing", "Approach", "Approach", "fZoom", "Close-up zoom", Kind::kFloat, 1.0f, 8.0f, "x%.2f",
				"The zoom when you're right up to something (x1.00: the game's).", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "fPlanetScale", "Close-up planets vs your ship", Kind::kFloat, 1.0f, 10.0f, "x%.1f",
				"Planets vs your ship when you're right up to something (x1.0: the game's).", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "fRate", "Blend speed", Kind::kFloat, 0.05f, 3.0f, "%.2f per s",
				"How fast the camera may move between your numbers and the close-up ones (1.00: all the way in a second). Lower is smoother when targets come and go.", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "fAheadAngle", "Ships and stations: ahead within", Kind::kFloat, 2.0f, 90.0f, "%.0f degrees",
				"A ship or station counts as ahead when it's within this many degrees of the crosshair (9: the default).", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "fPlanetsAheadAngle", "Planets and moons: ahead within", Kind::kFloat, 2.0f, 90.0f, "%.0f degrees",
				"A planet or moon counts as ahead when its HUD marker (its centre) is within this many degrees of the crosshair (30: the default).", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "bAnyDirection", "Nearest object in any direction (experimental)", Kind::kBool, 0, 1, nullptr,
				"With nothing selected. Off: the nearest ship HUD target within the angle of the crosshair. On: the nearest target around you, ahead or not.", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "bShips", "Ships", Kind::kBool, 0, 1, nullptr, "Other ships count.", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "fShipsApproach", "Ships: approach distance", Kind::kFloat, 50.0f, 10000.0f, "%.0f m",
				"The blend starts this far from a ship.", "Approach", "bShips" },
			{ "Testing", "Approach", "Approach", "fShipsClose", "Ships: closeness distance", Kind::kFloat, 0.0f, 5000.0f, "%.0f m",
				"All close-up at this distance from a ship or nearer.", "Approach", "bShips" },
			{ "Testing", "Approach", "Approach", "bStations", "Stations and structures", Kind::kBool, 0, 1, nullptr, "Stations, staryards, satellites and other structures count.", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "fStationsApproach", "Stations: approach distance", Kind::kFloat, 50.0f, 20000.0f, "%.0f m",
				"The blend starts this far from a station or structure (from its outside).", "Approach", "bStations" },
			{ "Testing", "Approach", "Approach", "fStationsClose", "Stations: closeness distance", Kind::kFloat, 0.0f, 10000.0f, "%.0f m",
				"All close-up at this distance from a station or structure or nearer.", "Approach", "bStations" },
			{ "Testing", "Approach", "Approach", "bPlanets", "Planets and moons", Kind::kBool, 0, 1, nullptr,
				"Planets and moons count (the ship HUD's targets over 100 km away).", "Approach", "bEnabled" },
			{ "Testing", "Approach", "Approach", "fPlanetsApproach", "Planets: approach distance", Kind::kFloat, 10.0f, 100000.0f, "%.0f km",
				"The blend starts this far from a planet's or moon's surface.", "Approach", "bPlanets" },
			{ "Testing", "Approach", "Approach", "fPlanetsClose", "Planets: closeness distance", Kind::kFloat, 0.0f, 50000.0f, "%.0f km",
				"All close-up this near a planet's or moon's surface.", "Approach", "bPlanets" },

			{ "Testing", "Ship model", "Ship", "fModelScale", "Ship model size", Kind::kFloat, 0.1f, 2.0f, "x%.2f",
				"Switched off for now: 0.2.12 crashed scaling the ship's parts. The setting does nothing until a safer way is found." },

			{ "Testing", "Transitions", "General", "fEaseSeconds", "Ease in (seconds)", Kind::kFloat, 0.0f, 3.0f, "%.2f",
				"How long the camera takes to ease to new numbers: when a ship view starts, and between the flight and combat cameras (0: at once)." },

			// ---- Experimental: other ways of doing things, to try ----
			{ "Experimental", "How the zoom is done", "Experimental", "bZoomThroughSetFov", "Zoom through the game's set-FOV", Kind::kBool, 0, 1, nullptr,
				"Off: the zoom narrows the game's third-person ship lens setting while you fly (the usual way). On: the zoom is put on the lens the game hands its camera each frame instead, at the same three places Cinematic Conversation Camera SF uses for conversations. Try it if the zoom does nothing. Whether those places run during flight isn't known yet: every 5 seconds while you fly, the log says how many times each one ran (\"Experimental zoom x4.00, the last 5 s: ...\")." },

			{ "Experimental", "How the zoom is done", "Experimental", "fSetFovExtra", "Set-FOV extra zoom", Kind::kFloat, 0.25f, 8.0f, "x%.2f",
				"With the set-FOV way on: an extra zoom on top of the usual one, to play with (x1.00: none; below x1 widens).", "Experimental", "bZoomThroughSetFov" },

			{ "Testing", "Log", "Debug", "bShowMessages", "On-screen messages", Kind::kBool, 0, 1, nullptr,
				"While you fly (third-person flight only), what the mod is doing whenever it changes: the view, zoom and planets vs your ship, and how much turning and sensitivity are slowed, e.g. \"flight - zoom x4.0, planets x4.0\", then \"Turning: x0.25 - max turn rate 0.375 [1.5], ...\" and \"Sensitivity: x0.25 - mouse 0.00488 [0.0195], ...\" (in use [the game's])." },
			{ "Testing", "Log", "Debug", "bMessagesStay", "Keep them on screen", Kind::kBool, 0, 1, nullptr,
				"On: the three lines stay in the top-right corner while you fly (third-person flight only), updated as they change, in the look of the game's notifications (the first one goes out as a notification to learn that look). Off: game notifications, each time something changes.",
				"Debug", "bShowMessages" },
			{ "Testing", "Log", "Debug", "bLogCamera", "Log ship cameras", Kind::kBool, 0, 1, nullptr,
				"Each ship view's camera distance and lens in PlanetsNotBalls.log (Documents\\My Games\\Starfield\\SFSE\\Logs), every 5 seconds while it lasts." },
			{ "Testing", "Log", "Debug", "bLogSettings", "Log the game's settings at start", Kind::kBool, 0, 1, nullptr,
				"The game's own INI settings about ships, flight, space and the lens, listed in the log when the game starts (for [GameIniWhileFlying] in the INI)." },
		};

		constexpr std::size_t kCount = std::extent_v<decltype(kEntries)>;

		// ---- Reading and writing the INI ----------------------------------------------------

		std::wstring Wide(const char* a_text)
		{
			std::wstring out;
			for (const char* c = a_text; *c; ++c) {
				out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*c)));
			}
			return out;
		}

		std::string Narrow(const wchar_t* a_text)
		{
			std::string out;
			for (const wchar_t* c = a_text; *c; ++c) {
				out.push_back(*c < 0x80 ? static_cast<char>(*c) : '?');
			}
			return out;
		}

		std::optional<std::string> ReadKey(const wchar_t* a_path, const char* a_section, const char* a_key)
		{
			wchar_t    buffer[512]{};
			const auto section = Wide(a_section);
			const auto key = Wide(a_key);
			::GetPrivateProfileStringW(section.c_str(), key.c_str(), L"\x01", buffer, 511, a_path);
			if (buffer[0] == L'\x01') {
				return std::nullopt;
			}
			std::string value = Narrow(buffer);
			if (const auto comment = value.find(';'); comment != std::string::npos) {
				value.erase(comment);
			}
			while (!value.empty() && (value.back() == ' ' || value.back() == '\t')) {
				value.pop_back();
			}
			return value;
		}

		struct Value
		{
			std::string text;           // as in the INI
			bool        mine{ false };  // set in the _user.ini
		};

		std::array<Value, kCount>                      g_values;
		std::array<std::optional<std::string>, kCount> g_defaults;  // the shipped INI's values
		std::chrono::steady_clock::time_point          g_readAt{};
		std::string                                    g_status;

		void ReadAll()
		{
			for (std::size_t i = 0; i < kCount; ++i) {
				const auto& e = kEntries[i];
				if (auto mine = ReadKey(kUserIniPath, e.section, e.key)) {
					g_values[i] = { *mine, true };
				} else if (auto main = ReadKey(kIniPath, e.section, e.key)) {
					g_values[i] = { *main, false };
				} else {
					g_values[i] = { "", false };
				}
				g_defaults[i] = ReadKey(kIniPath, e.section, e.key);
			}
			g_readAt = std::chrono::steady_clock::now();
		}

		int AsInt(const std::string& a_text, int a_default)
		{
			try {
				return a_text.empty() ? a_default : std::stoi(a_text);
			} catch (...) {
				return a_default;
			}
		}

		float AsFloat(const std::string& a_text, float a_default)
		{
			try {
				return a_text.empty() ? a_default : std::stof(a_text);
			} catch (...) {
				return a_default;
			}
		}

		std::optional<std::size_t> IndexOf(const char* a_section, const char* a_key)
		{
			for (std::size_t i = 0; i < kCount; ++i) {
				if (std::string_view{ kEntries[i].section } == a_section && std::string_view{ kEntries[i].key } == a_key) {
					return i;
				}
			}
			return std::nullopt;
		}

		bool Same(const std::string& a_a, const std::string& a_b)
		{
			return std::abs(AsFloat(a_a, 0.0f) - AsFloat(a_b, 0.0f)) < 1.0e-3f;
		}

		// A value as the page shows it, for the default button.
		std::string Shown(const Entry& a_entry, const std::string& a_text)
		{
			if (a_entry.kind == Kind::kBool) {
				return AsInt(a_text, 0) != 0 ? "On" : "Off";
			}
			char buffer[32]{};
			std::snprintf(buffer, sizeof(buffer), a_entry.format ? a_entry.format : "%.2f", AsFloat(a_text, a_entry.min));
			return buffer;
		}

		void Reset(std::size_t a_index)
		{
			const auto& e = kEntries[a_index];
			const auto  section = Wide(e.section);
			const auto  key = Wide(e.key);
			::WritePrivateProfileStringW(section.c_str(), key.c_str(), nullptr, kUserIniPath);  // removes the line
			ReadAll();
			const auto& def = g_defaults[a_index];
			g_status = def ? std::format("[{}] {} is back at its default ({}).", e.section, e.key, Shown(e, *def)) :
			                 std::format("[{}] {} back to the INI's value.", e.section, e.key);
		}

		void Write(std::size_t a_index, const std::string& a_text)
		{
			const auto& e = kEntries[a_index];
			// Back at the default: your line comes out of the _user.ini rather than repeating it.
			if (const auto& def = g_defaults[a_index]; def && Same(a_text, *def)) {
				Reset(a_index);
				return;
			}
			const auto section = Wide(e.section);
			const auto key = Wide(e.key);
			const auto text = Wide(a_text.c_str());
			if (::WritePrivateProfileStringW(section.c_str(), key.c_str(), text.c_str(), kUserIniPath)) {
				g_values[a_index] = { a_text, true };
				g_status = std::format("Saved [{}] {}={} to your _user.ini.", e.section, e.key, a_text);
			} else {
				g_status = std::format("Couldn't write [{}] {} to PlanetsNotBalls_user.ini (Data\\SFSE\\Plugins).", e.section, e.key);
			}
		}

		// ---- Drawing ------------------------------------------------------------------------

		// A group's heading: white and bold (drawn twice, a hair apart; the framework has no bold
		// font), with a line after it to the page's edge.
		void Heading(const char* a_text)
		{
			const auto  pos = ImGuiMCP::GetCursorScreenPos();
			const auto  size = ImGuiMCP::CalcTextSize(a_text);
			const float avail = ImGuiMCP::GetContentRegionAvail().x;
			const float bold = (std::max)(1.0f, ImGuiMCP::GetFontSize() / 28.0f);
			const auto  white = ImGuiMCP::GetColorU32(ImGuiMCP::ImVec4{ 1.0f, 1.0f, 1.0f, 1.0f });
			auto*       list = ImGuiMCP::GetWindowDrawList();
			ImGuiMCP::ImDrawListManager::AddText(list, pos, white, a_text);
			ImGuiMCP::ImDrawListManager::AddText(list, ImGuiMCP::ImVec2{ pos.x + bold, pos.y }, white, a_text);
			const float y = pos.y + size.y * 0.5f;
			const float from = pos.x + size.x + bold + ImGuiMCP::GetFontSize() * 0.5f;
			if (from < pos.x + avail) {
				ImGuiMCP::ImDrawListManager::AddLine(list, ImGuiMCP::ImVec2{ from, y }, ImGuiMCP::ImVec2{ pos.x + avail, y },
					ImGuiMCP::GetColorU32(ImGuiMCP::ImGuiCol_Separator), 1.0f);
			}
			ImGuiMCP::Dummy(ImGuiMCP::ImVec2{ (std::max)(1.0f, avail), size.y });
		}

		std::string g_needsNote;  // while drawing a greyed-out setting: what it needs

		void Help(const Entry& a_entry)
		{
			if (!g_needsNote.empty()) {
				ImGuiMCP::SetItemTooltip("%s%s%s", g_needsNote.c_str(), a_entry.help ? "\n\n" : "", a_entry.help ? a_entry.help : "");
			} else if (a_entry.help) {
				ImGuiMCP::SetItemTooltip("%s", a_entry.help);
			}
		}

		// An on/off switch, as on a phone: a rounded track, green when on and grey when off, its
		// knob at the end that's on; the label beside it. Clicking the switch or the label flips it.
		bool Switch(const Entry& a_entry, bool* a_on)
		{
			const auto  pos = ImGuiMCP::GetCursorScreenPos();
			const float h = ImGuiMCP::GetFrameHeight();
			const float w = h * 1.75f;
			bool        flipped = ImGuiMCP::InvisibleButton("##switch", ImGuiMCP::ImVec2{ w, h });
			const bool  hovered = ImGuiMCP::IsItemHovered();
			Help(a_entry);
			auto*      list = ImGuiMCP::GetWindowDrawList();
			const auto track = *a_on ? ImGuiMCP::ImVec4{ 0.20f, 0.78f, 0.35f, 1.0f } : ImGuiMCP::ImVec4{ 0.40f, 0.40f, 0.43f, 1.0f };
			const auto trackLit = ImGuiMCP::ImVec4{ track.x + 0.06f, track.y + 0.06f, track.z + 0.06f, 1.0f };
			ImGuiMCP::ImDrawListManager::AddRectFilled(list, pos, ImGuiMCP::ImVec2{ pos.x + w, pos.y + h },
				ImGuiMCP::GetColorU32(hovered ? trackLit : track), h * 0.5f, 0);
			const float r = h * 0.5f - 2.0f;
			const float knobX = *a_on ? pos.x + w - h * 0.5f : pos.x + h * 0.5f;
			ImGuiMCP::ImDrawListManager::AddCircleFilled(list, ImGuiMCP::ImVec2{ knobX, pos.y + h * 0.5f }, r,
				ImGuiMCP::GetColorU32(ImGuiMCP::ImVec4{ 1.0f, 1.0f, 1.0f, 1.0f }), 24);
			ImGuiMCP::SameLine();
			ImGuiMCP::AlignTextToFramePadding();
			if (!*a_on) {
				ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Text, ImGuiMCP::GetStyle()->Colors[ImGuiMCP::ImGuiCol_TextDisabled]);
			}
			ImGuiMCP::TextUnformatted(a_entry.label);
			if (!*a_on) {
				ImGuiMCP::PopStyleColor(1);
			}
			if (ImGuiMCP::IsItemClicked()) {
				flipped = true;
			}
			Help(a_entry);
			if (flipped) {
				*a_on = !*a_on;
			}
			return flipped;
		}

		// Under a view's "Your ship on screen": what the two numbers come to, in camera terms.
		void CameraNote(const Entry& a_entry)
		{
			const auto planet = IndexOf(a_entry.section, "fPlanetScale");
			const auto zoomAt = IndexOf(a_entry.section, "fZoom");
			if (!planet) {
				return;
			}
			const float p = AsFloat(g_values[*planet].text, 1.0f);
			const float z = zoomAt ? AsFloat(g_values[*zoomAt].text, 1.0f) : 1.0f;
			ImGuiMCP::TextDisabled("On screen, against the game's view: planets %.1fx, your ship %.0f%%. Camera %.1fx as far back from your ship.", z, 100.0f * z / p, p);
		}

		// The widget for one setting; a change is written straight away (sliders on release).
		void DrawEntry(std::size_t a_index)
		{
			const auto& e = kEntries[a_index];
			auto&       v = g_values[a_index];
			const auto id = std::format("{}.{}", e.section, e.key);
			ImGuiMCP::PushID(id.c_str());
			switch (e.kind) {
			case Kind::kBool:
				{
					bool on = AsInt(v.text, 0) != 0;
					if (Switch(e, &on)) {
						Write(a_index, on ? "1" : "0");
					}
					break;
				}
			case Kind::kFloat:
				{
					float value = std::clamp(AsFloat(v.text, e.min), e.min, e.max);
					ImGuiMCP::SliderFloat(e.label, &value, e.min, e.max, e.format ? e.format : "%.2f");
					Help(e);
					if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
						Write(a_index, std::format("{:.2f}", value));
					} else if (ImGuiMCP::IsItemActive()) {
						v.text = std::format("{:.2f}", value);
					}
					break;
				}
			}
			// A button naming the default, there exactly while the setting isn't at it.
			if (const auto& def = g_defaults[a_index]; def && !Same(v.text, *def)) {
				ImGuiMCP::SameLine();
				const auto label = std::format("Default: {}", Shown(e, *def));
				if (ImGuiMCP::SmallButton(label.c_str())) {
					Reset(a_index);
				}
				const auto tip = std::format("Sets it back to its default ({}) and takes your change out of the _user.ini.", Shown(e, *def));
				ImGuiMCP::SetItemTooltip("%s", tip.c_str());
			} else if (!def && v.mine) {
				ImGuiMCP::SameLine();
				if (ImGuiMCP::SmallButton("Reset")) {
					Reset(a_index);
				}
				ImGuiMCP::SetItemTooltip("%s", "Back to the INI's value (removes your change from the _user.ini).");
			}
			ImGuiMCP::PopID();
		}

		void DrawPage(const char* a_page)
		{
			// Re-read every couple of seconds, so edits made to the files by hand show up too.
			if (std::chrono::steady_clock::now() - g_readAt > std::chrono::seconds(2) && !ImGuiMCP::IsAnyItemActive()) {
				ReadAll();
			}
			ImGuiMCP::PushItemWidth((std::max)(ImGuiMCP::GetContentRegionAvail().x * 0.22f, ImGuiMCP::GetFontSize() * 8.5f));
			const char* group = nullptr;
			for (std::size_t i = 0; i < kCount; ++i) {
				const auto& e = kEntries[i];
				if (std::string_view{ e.page } != a_page) {
					continue;
				}
				if (!group || std::string_view{ group } != e.group) {
					if (group) {
						ImGuiMCP::Spacing();
						ImGuiMCP::Spacing();
					}
					group = e.group;
					Heading(group);
				}
				// Indented under the switch it needs, greyed out while that's off, with a corner line
				// from the setting above, as in a tree.
				const auto  parent = e.needsKey ? IndexOf(e.needsSection, e.needsKey) : std::nullopt;
				const char* off = parent && AsFloat(g_values[*parent].text, 1.0f) == 0.0f ? kEntries[*parent].label : nullptr;
				const float kStep = ImGuiMCP::GetFontSize() * 3.4f;
				if (parent) {
					ImGuiMCP::Indent(kStep);
					const auto  at = ImGuiMCP::GetCursorScreenPos();
					const float h = ImGuiMCP::GetFrameHeight();
					const float x = at.x - kStep * 0.6f;
					const auto  grey = ImGuiMCP::GetColorU32(ImGuiMCP::ImGuiCol_TextDisabled);
					auto*       list = ImGuiMCP::GetWindowDrawList();
					ImGuiMCP::ImDrawListManager::AddLine(list, ImGuiMCP::ImVec2{ x, at.y - h * 0.35f }, ImGuiMCP::ImVec2{ x, at.y + h * 0.5f }, grey, 1.5f);
					ImGuiMCP::ImDrawListManager::AddLine(list, ImGuiMCP::ImVec2{ x, at.y + h * 0.5f }, ImGuiMCP::ImVec2{ at.x - 6.0f, at.y + h * 0.5f }, grey, 1.5f);
				}
				g_needsNote = off ? std::format("Needs \"{}\" on.", off) : std::string{};
				if (off) {
					ImGuiMCP::BeginDisabled(true);
				}
				DrawEntry(i);
				if (std::string_view{ e.key } == "fPlanetScale") {
					CameraNote(e);
				}
				if (off) {
					ImGuiMCP::SameLine();
					ImGuiMCP::TextDisabled("%s", "(off)");
					ImGuiMCP::EndDisabled();
				}
				g_needsNote.clear();
				if (parent) {
					ImGuiMCP::Unindent(kStep);
				}
			}
			ImGuiMCP::PopItemWidth();
			// The page's notes, together at its end, one bullet each.
			ImGuiMCP::Spacing();
			ImGuiMCP::Separator();
			auto note = [](const char* a_text) {
				ImGuiMCP::Bullet();
				ImGuiMCP::SameLine();
				ImGuiMCP::PushTextWrapPos(0.0f);
				ImGuiMCP::TextDisabled("%s", a_text);
				ImGuiMCP::PopTextWrapPos();
			};
			note("Changes apply at once, from the next frame.");
			note("Changes go to PlanetsNotBalls_user.ini (with Mod Organizer, in its overwrite folder). Every setting is explained in PlanetsNotBalls.ini (Data\\SFSE\\Plugins), which also has [GameIniWhileFlying]: the game's own INI settings, changed only while you fly.");
			if (std::string_view{ a_page } == "Experimental") {
				note("Experimental options may not work, and are for trying things out and reporting what the log says.");
			}
			if (std::string_view{ a_page } == "Testing") {
				note("Zoom makes everything bigger, your ship and the universe alike. Planets vs your ship makes your ship smaller next to everything else. Zoom and Planets vs your ship at the same value: your ship at its usual size, everything else that many times bigger.");
			}
			if (!g_status.empty()) {
				ImGuiMCP::TextDisabled("%s", g_status.c_str());
			}
		}

		void __stdcall DrawGeneral() { DrawPage("General"); }
		void __stdcall DrawTesting() { DrawPage("Testing"); }
		void __stdcall DrawExperimental() { DrawPage("Experimental"); }
	}

	void Register()
	{
		if (!SFSEMenuFramework::IsInstalled()) {
			REX::INFO("Settings page: SFSE Menu Framework isn't installed; the INI is the only way to change settings");
			return;
		}
		ReadAll();
		SFSEMenuFramework::SetSection("Planets, not Balls");
		SFSEMenuFramework::AddSectionItem("General", &DrawGeneral);
		SFSEMenuFramework::AddSectionItem("Testing", &DrawTesting);
		SFSEMenuFramework::AddSectionItem("Experimental", &DrawExperimental);
		REX::INFO("Settings page: added to SFSE Menu Framework ({} settings)", kCount);
	}
}
