#include "ShipCamera.h"

#include "Look.h"

#include "Hud.h"

// How it works
// ------------
// In third-person flight the game's camera sits a few ship-lengths behind your ship with a wide
// lens. Up close and wide, the ship fills the screen and a planet thousands of kilometres away
// looks like a ball next to it. The ship cinematics (docking, landing) film from much further
// away through a narrower lens, which is why a station looks enormous in them.
//
// So, after the game has placed its ship camera each frame, this moves the picture (the render
// camera under the camera root, as Cinematic Conversation Camera SF does) straight back along
// the way the camera looks, further from the ship, and narrows the lens. Planets, moons and the
// star grow by the lens zoom; your ship's size on screen becomes zoom / distance of what it was.
// The player sets two numbers (Settings.h): planets against your ship (the distance) and your
// ship on screen (zoom / distance). The game's own camera (aim, controls) is untouched, and
// pulling back along the view line keeps the aim point at the centre of the screen.

namespace PNB::ShipCamera
{
	namespace
	{
		using Clock = std::chrono::steady_clock;

		// TESCameraState's per-frame update: the same slot Cinematic Conversation Camera SF hooks
		// for the first-person, third-person and dialogue states (Starfield 1.16.244).
		constexpr std::size_t kUpdateSlot = 12;

		RE::NiPoint3 Sub(const RE::NiPoint3& a, const RE::NiPoint3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
		RE::NiPoint3 Add(const RE::NiPoint3& a, const RE::NiPoint3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
		RE::NiPoint3 Mul(const RE::NiPoint3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
		float        Dot(const RE::NiPoint3& a, const RE::NiPoint3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
		float        Length(const RE::NiPoint3& a) { return std::sqrt(Dot(a, a)); }
		bool         Finite(const RE::NiPoint3& a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

		float MatrixError(const RE::NiMatrix3& a, const RE::NiMatrix3& b)
		{
			float err = 0.0f;
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 3; ++c) {
					err = std::max(err, std::abs(a.entry[r][c] - b.entry[r][c]));
				}
			}
			return err;
		}

		// Starfield's camera stores side / forward / up as rows 0 / 1 / 2 (measured for
		// Cinematic Conversation Camera SF).
		RE::NiPoint3 Forward(const RE::NiMatrix3& a_m) { return { a_m.entry[1][0], a_m.entry[1][1], a_m.entry[1][2] }; }

		RE::NiAVObject* Root3D(RE::TESObjectREFR* a_ref)
		{
			if (!a_ref) {
				return nullptr;
			}
			auto  lock = a_ref->loadedData.LockRead();
			auto* data = *lock;
			return data ? data->data3D.get() : nullptr;
		}

		// ---- object class names from MSVC RTTI (no version-specific addresses) ----

		const char* ClassNameUnsafe(const void* a_obj)
		{
			const auto* vtbl = *reinterpret_cast<const std::uintptr_t* const*>(a_obj);
			const auto* col = reinterpret_cast<const std::uint32_t*>(vtbl[-1]);
			if (col[0] != 1) {
				return "";
			}
			const auto imageBase = reinterpret_cast<std::uintptr_t>(col) - col[5];
			return reinterpret_cast<const char*>(imageBase + col[3] + 16);
		}

		const char* ClassName(const void* a_obj)
		{
			if (!a_obj) {
				return "";
			}
			__try {
				return ClassNameUnsafe(a_obj);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return "";
			}
		}

		bool IsClass(const void* a_obj, const char* a_mangled)
		{
			const char* name = ClassName(a_obj);
			__try {
				return std::strcmp(name, a_mangled) == 0;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		// The render camera hangs off the camera root, possibly one node down.
		RE::NiAVObject* FindRenderCamera(RE::NiAVObject* a_root, bool a_log)
		{
			if (!a_root || (!IsClass(a_root, ".?AVNiNode@@") && !IsClass(a_root, ".?AVBSFadeNode@@"))) {
				if (a_log) {
					REX::WARN("Camera root is a {}, not a node; can't search it", ClassName(a_root));
				}
				return nullptr;
			}
			for (auto& childPtr : static_cast<RE::NiNode*>(a_root)->children) {
				auto* child = childPtr.get();
				if (!child) {
					continue;
				}
				if (a_log) {
					REX::INFO("  camera root child {:p}: {}", static_cast<void*>(child), ClassName(child));
				}
				if (IsClass(child, ".?AVNiCamera@@")) {
					return child;
				}
				if (IsClass(child, ".?AVNiNode@@")) {
					for (auto& grandPtr : static_cast<RE::NiNode*>(child)->children) {
						auto* grand = grandPtr.get();
						if (grand && IsClass(grand, ".?AVNiCamera@@")) {
							return grand;
						}
					}
				}
			}
			return nullptr;
		}

		// ---- the camera root's world transform for this frame ----
		// The game sets the root's local transform for this frame before our hook runs, but may
		// not have refreshed its world transform yet. Computed from local once that has been
		// seen to agree with the stored world transform for a run of frames.

		RE::NiTransform FreshWorld(const RE::NiAVObject* a_node)
		{
			const auto* parent = a_node->parent;
			if (!parent) {
				return a_node->local;
			}
			const auto&     pw = parent->world;
			RE::NiTransform out = a_node->world;
			out.rotate = a_node->local.rotate * pw.rotate;
			out.translate = Add(pw.translate, Mul(pw.rotate.Transpose() * a_node->local.translate, pw.scale));
			out.scale = pw.scale * a_node->local.scale;
			return out;
		}

		bool          g_trustLocal = false;
		std::uint32_t g_localAgreeFrames = 0;

		RE::NiTransform RootWorld(const RE::NiAVObject* a_root)
		{
			const auto fresh = FreshWorld(a_root);
			if (!g_trustLocal) {
				const bool agree = Length(Sub(fresh.translate, a_root->world.translate)) < 0.02f && MatrixError(fresh.rotate, a_root->world.rotate) < 0.02f;
				g_localAgreeFrames = agree ? g_localAgreeFrames + 1 : 0;
				if (g_localAgreeFrames >= 20) {
					g_trustLocal = true;
					REX::INFO("Camera root local transform is kept current by the game; using it for per-frame placement");
				}
				return a_root->world;
			}
			return fresh;
		}

		// ---- what the main thread measures for the camera hooks ----

		std::atomic<float> g_shipDistance{ 0.0f };     // camera root to your ship's centre, metres (0: unknown)
		std::atomic_bool   g_inCockpit{ false };       // the camera is at you: first person
		std::atomic<float> g_forwardSign{ 1.0f };      // +1: the camera root's row 1 points the way it looks
		std::atomic<float> g_shipRadius{ 0.0f };
		// The camera's usual distance from your ship (0.2.1): follows it down at once and up only
		// slowly, so the few seconds of a boost or a grav jump (the game moves the camera back to
		// 63-89 m from about 51) aren't multiplied by the pull-back.
		std::atomic<float> g_normalDistance{ 0.0f };
		std::atomic<float> g_zoomNow{ 1.0f };          // the eased zoom the hook is at, for the main thread's lens
		std::atomic<float> g_distanceNow{ 1.0f };      // the eased planets-vs-ship scale, for the on-screen message
		std::atomic_bool   g_inCombat{ false };        // you're in combat (main thread, the game's own check)
		std::atomic_bool   g_inCruise{ false };        // the game's cruise mode is on (main thread)
		// Approach (0.2.8): how far the flight camera is towards set 2 (0..1), from the main thread's
		// look at what your ship faces; and the target zoom the camera eases to, for the message.
		std::atomic<float> g_approachT{ 0.0f };
		std::atomic<int>   g_approachKind{ 0 };  // 0.3.0: the ApproachKind the blend is for (its close-up camera)
		std::atomic_bool   g_inHail{ false };   // 0.3.0: a hail's conversation is open (main thread)

		enum class ApproachKind : int
		{
			kNone = 0,
			kShip,
			kStation,
			kPlanet,
		};

		// 0.3.0: the settings for each kind of target in the mode you're in. In cruise mode only
		// planets and moons count (the flight ones unless "Same as flight" is off).
		struct ActiveKinds
		{
			const Settings::ApproachKind* ships;
			const Settings::ApproachKind* stations;
			const Settings::ApproachKind* planets;
		};
		ActiveKinds Kinds(const Settings& a_s, bool a_cruise)
		{
			static const Settings::ApproachKind kOff{ false };
			const auto& a = a_s.approach;
			if (a_cruise) {
				return { &kOff, &kOff, a.cruisePlanetsSame ? &a.planets : &a.cruisePlanets };
			}
			return { &a.ships, &a.stations, &a.planets };
		}
		const Settings::ApproachKind& KindSettings(const ActiveKinds& a_k, ApproachKind a_kind)
		{
			return a_kind == ApproachKind::kPlanet ? *a_k.planets : a_kind == ApproachKind::kStation ? *a_k.stations : *a_k.ships;
		}
		std::atomic<float> g_targetZoom{ 1.0f };

		// Cruise mode (0.2.5): Papyrus Game.IsCruiseModeActive() (ID 1016812) is
		// "movzx eax, byte [rip+x]; ret": the flag is read from that byte. Checked before use.
		const std::uint8_t* g_cruiseFlag = nullptr;
		bool                g_cruiseChecked = false;

		const std::uint8_t* CruiseFlag()
		{
			if (g_cruiseChecked) {
				return g_cruiseFlag;
			}
			g_cruiseChecked = true;
			const auto  at = REL::ID(1016812).address();
			const auto* code = reinterpret_cast<const std::uint8_t*>(at);
			if (code[0] == 0x0F && code[1] == 0xB6 && code[2] == 0x05 && code[7] == 0xC3) {
				std::int32_t rel = 0;
				std::memcpy(&rel, code + 3, 4);
				g_cruiseFlag = reinterpret_cast<const std::uint8_t*>(at + 7 + rel);
				REX::INFO("Cruise mode: found the game's flag");
			} else {
				REX::WARN("Cruise mode: Game.IsCruiseModeActive isn't the expected code (another game version?); cruise settings off");
			}
			return g_cruiseFlag;
		}

		// ---- the picture we've taken over ----

		struct Owned
		{
			RE::NiAVObject* root{ nullptr };
			RE::NiAVObject* cam{ nullptr };
			RE::NiTransform l0{};             // the render camera's own local transform, put back after
			bool            owned{ false };
			float           distance{ 1.0f };  // the pull-back and the zoom now, easing towards the settings
			float           zoom{ 1.0f };
			bool            combat{ false };
			bool            cruise{ false };
			Clock::time_point last{};
			Clock::time_point cruiseChanged{};  // 0.2.15: in or out of cruise mode, eased over [Cruise] fEaseSeconds
			float           approachT{ 0.0f };  // 0.2.15: the approach blend, changing at most so fast
			int             view{ -1 };
			bool            cockpit{ false };
			Clock::time_point lastLog{};
		};
		Owned      g_own;
		std::mutex g_mutex;
		std::atomic<std::int64_t> g_lastFrame{ 0 };  // when a ship view last ran (steady clock ticks)
		std::atomic_int           g_activeView{ -1 };
		bool                      g_loggedSearch = false;

		RE::NiTransform Compose(const RE::NiTransform& a_parentWorld, const RE::NiTransform& a_local)
		{
			RE::NiTransform out;
			out.rotate = a_local.rotate * a_parentWorld.rotate;
			out.translate = Add(a_parentWorld.translate, Mul(a_parentWorld.rotate.Transpose() * a_local.translate, a_parentWorld.scale));
			out.scale = a_parentWorld.scale * a_local.scale;
			return out;
		}

		float LensDegrees(const RE::NiFrustum& a_f)
		{
			// Horizontal, from the frustum as if it were plain maths (the game's may carry a scale;
			// the ratio between two views is exact either way).
			return 2.0f * std::atan(a_f.right) * 180.0f / std::numbers::pi_v<float>;
		}

		// Caller holds g_mutex.
		void RestoreLocked(const char* a_why)
		{
			if (!g_own.owned || !g_own.cam) {
				g_own.owned = false;
				return;
			}
			auto* cam = g_own.cam;
			cam->local = g_own.l0;
			if (g_own.root && cam->parent == g_own.root) {
				cam->world = Compose(g_own.root->world, g_own.l0);
			}
			g_own.owned = false;
			g_own.distance = 1.0f;
			g_own.zoom = 1.0f;
			g_zoomNow.store(1.0f, std::memory_order_relaxed);
			g_distanceNow.store(1.0f, std::memory_order_relaxed);
			g_own.view = -1;
			g_activeView.store(-1, std::memory_order_relaxed);
			if (Settings::Get().logCamera) {
				REX::INFO("Camera given back to the game ({})", a_why);
			}
		}

		void Frame(View a_view)
		{
			std::unique_lock lock(g_mutex, std::try_to_lock);
			if (!lock.owns_lock()) {
				return;  // the main thread is putting the camera back; never stall the engine
			}
			const auto& s = Settings::Get();
			// 0.3.0: grav jumps and far travel take the flight camera's numbers unless their own are on.
			const auto& vs = a_view == View::kFarTravel && s.farTravelSameAsFlight && s.For(View::kFarTravel).enabled ? s.For(View::kFlight) : s.For(a_view);
			const auto  now = Clock::now();
			g_lastFrame.store(now.time_since_epoch().count(), std::memory_order_relaxed);

			auto* camera = RE::PlayerCamera::GetSingleton();
			auto* root = camera ? camera->cameraRoot.get() : nullptr;
			if (!root) {
				return;
			}
			if (root != g_own.root || !g_own.cam || g_own.cam->parent != root) {
				if (g_own.owned) {
					RestoreLocked("camera root changed");
				}
				g_own.root = root;
				g_own.cam = FindRenderCamera(root, !g_loggedSearch);
				if (!g_loggedSearch) {
					g_loggedSearch = true;
					REX::INFO("Render camera search: {}", g_own.cam ? "found NiCamera under the camera root" : "not found; nothing will change");
				}
			}
			auto* cam = g_own.cam;
			if (!cam || cam->parent != root) {
				return;
			}

			const bool cockpit = g_inCockpit.load(std::memory_order_relaxed);
			const int  view = static_cast<int>(a_view);
			auto&      frustum = static_cast<RE::NiCamera*>(cam)->viewFrustum;

			// What the camera looks like, for the log (the lens is the one on screen: the game's, or
			// ours through the game's ship lens setting).
			if (s.logCamera && (view != g_own.view || cockpit != g_own.cockpit || now - g_own.lastLog > 5s)) {
				REX::INFO("View: {}{} - the game's camera {:.1f} m from your ship (usually {:.1f} m), lens on screen {:.1f} degrees (frustum {:.4f} x {:.4f})",
					ViewName(a_view), cockpit ? " (cockpit)" : "", g_shipDistance.load(std::memory_order_relaxed), g_normalDistance.load(std::memory_order_relaxed),
					LensDegrees(frustum), frustum.right, frustum.top);
				g_own.lastLog = now;
			}

			const bool wanted = s.enabled && vs.enabled && !cockpit;
			if (!wanted) {
				if (g_own.owned) {
					RestoreLocked(cockpit ? "cockpit" : "view off");
				}
				g_own.view = view;
				g_own.cockpit = cockpit;
				g_activeView.store(view, std::memory_order_relaxed);
				return;
			}

			if (!g_own.owned) {
				g_own.l0 = cam->local;
				g_own.owned = true;
				g_own.distance = 1.0f;
				g_own.zoom = 1.0f;
				g_own.last = now;
				if (s.logCamera) {
					REX::INFO("Taking the picture: render camera local offset ({:.3f}, {:.3f}, {:.3f})", g_own.l0.translate.x, g_own.l0.translate.y, g_own.l0.translate.z);
				}
			}
			g_own.view = view;
			g_own.cockpit = cockpit;
			g_activeView.store(view, std::memory_order_relaxed);

			// The numbers to be at: the view's, the combat camera's in combat (flight and far
			// travel), or cruise mode's in cruise (flight; 0.2.5).
			// 0.3.0: a hail's conversation takes the game's own framing (Situations > Hails).
			const bool hail = s.hailsLeaveToGame && g_inHail.load(std::memory_order_relaxed) && a_view != View::kAction;
			const bool combat = hail || (s.combat.enabled && g_inCombat.load(std::memory_order_relaxed) && a_view != View::kAction);
			const bool cruise = !combat && s.cruise.enabled && g_inCruise.load(std::memory_order_relaxed) && a_view == View::kFlight;
			ViewSettings target = hail ? ViewSettings{ true, 1.0f, 1.0f } : combat ? s.combat : cruise ? s.cruise : vs;
			// Approach (0.2.8): flight and cruise blend towards the close-up numbers as your ship
			// nears what it faces (by ratio, so x4 to x1 passes x2 halfway). Combat still wins.
			// 0.2.15: the blend moves at most fApproachRate per second (0.2.14's test: a target that
			// came and went, or the nearest one changing, swung the camera back and forth).
			const float dtA = std::clamp(std::chrono::duration<float>(now - g_own.last).count(), 0.0f, 0.1f);
			{
				const float want = !combat && a_view == View::kFlight && s.approach.enabled ? std::clamp(g_approachT.load(std::memory_order_relaxed), 0.0f, 1.0f) : 0.0f;
				const float step = s.approach.rate * dtA;
				g_own.approachT += std::clamp(want - g_own.approachT, -step, step);
			}
			if (!combat && a_view == View::kFlight && s.approach.enabled) {
				const float t = g_own.approachT;
				if (t > 0.0f) {
					const auto  kinds = Kinds(s, g_inCruise.load(std::memory_order_relaxed));
					const auto& c = KindSettings(kinds, static_cast<ApproachKind>(g_approachKind.load(std::memory_order_relaxed))).closeUp;
					target.zoom = std::pow(target.zoom, 1.0f - t) * std::pow(c.zoom, t);
					target.planetScale = std::pow(target.planetScale, 1.0f - t) * std::pow(c.planetScale, t);
				}
			}
			g_targetZoom.store(target.Zoom(), std::memory_order_relaxed);
			if (combat != g_own.combat || cruise != g_own.cruise) {
				if (cruise != g_own.cruise) {
					g_own.cruiseChanged = now;
				}
				const bool wasCombat = g_own.combat;
				g_own.combat = combat;
				g_own.cruise = cruise;
				if (s.logCamera) {
					REX::INFO("{}: easing to zoom x{:.2f}, planets x{:.2f}", hail ? "Hail" : combat ? "Combat" : cruise ? "Cruise mode" : wasCombat ? "Out of combat" : "Out of cruise mode", target.Zoom(), target.Distance());
				}
			}

			// Eased towards them (0.2.2: also between the flight and combat cameras, smoothly, where
			// 0.2.1 started each view again from the game's framing): about 95% of the way in the
			// ease time.
			const float dt = std::clamp(std::chrono::duration<float>(now - g_own.last).count(), 0.0f, 0.1f);
			g_own.last = now;
			// 0.2.15: in and out of cruise mode over its own, longer ease (0.2.14: too abrupt).
			const bool  cruiseEase = now - g_own.cruiseChanged < std::chrono::duration<float>(s.cruiseEaseSeconds);
			const float ease = cruiseEase ? s.cruiseEaseSeconds : s.easeSeconds;
			const float k = ease > 0.0f ? 1.0f - std::exp(-3.0f * dt / ease) : 1.0f;
			g_own.distance += (target.Distance() - g_own.distance) * k;
			g_own.zoom += (target.Zoom() - g_own.zoom) * k;
			g_zoomNow.store(g_own.zoom, std::memory_order_relaxed);
			g_distanceNow.store(g_own.distance, std::memory_order_relaxed);

			// The picture the game would draw, then moved back along the way it looks, by the pull-back
			// times your usual distance from the ship (not the game's longer one during a jump).
			const float distanceMult = g_own.distance;
			const auto  pw = RootWorld(root);
			const auto  base = Compose(pw, g_own.l0);
			const auto  forward = Mul(Forward(pw.rotate), g_forwardSign.load(std::memory_order_relaxed));
			// Until the usual distance is known (half a second of settled flight after a load), no
			// pull-back (0.2.7: the camera's distance of the moment could be hundreds of metres).
			const float usual = g_normalDistance.load(std::memory_order_relaxed);
			RE::NiPoint3 position = base.translate;
			if (usual > 0.0f && distanceMult != 1.0f && Finite(forward) && Length(forward) > 0.5f) {
				position = Sub(base.translate, Mul(forward, (distanceMult - 1.0f) * usual));
			}
			if (!Finite(position)) {
				return;
			}
			const float invScale = pw.scale > 1e-6f ? 1.0f / pw.scale : 1.0f;
			cam->world.rotate = base.rotate;
			cam->world.translate = position;
			cam->local.rotate = g_own.l0.rotate;
			cam->local.translate = Mul(pw.rotate * Sub(position, pw.translate), invScale);
		}

		template <View V>
		struct UpdateHook
		{
			static void Thunk(void* a_state, void* a_arg)
			{
				Hook(a_state, a_arg);
				Frame(V);
			}
			static inline REL::THookVFT<void(void*, void*)> Hook{
				V == View::kFlight ? "PNB_FlightCamera" : V == View::kAction ? "PNB_ShipActionCamera" : "PNB_ShipFarTravelCamera",
				REL::EHookStep::None,
				V == View::kFlight ? RE::VTABLE::FlightCameraState[0] : V == View::kAction ? RE::VTABLE::ShipActionCameraState[0] : RE::VTABLE::ShipFarTravelCameraState[0],
				kUpdateSlot,
				Thunk
			};
		};

		// ---- main-thread pieces ----


		struct AppliedOverride
		{
			RE::Setting* setting{ nullptr };
			std::string  key;
			std::string  previous;
		};
		std::vector<AppliedOverride> g_applied;
		bool                         g_overridesActive = false;

		RE::Setting* FindGameSetting(std::string_view a_key)
		{
			// No section: a game setting (GMST), e.g. fSpaceshipMaxAngularVelocityScale.
			if (a_key.find(':') == std::string_view::npos) {
				auto*             gmst = RE::GameSettingCollection::GetSingleton();
				const std::string key{ a_key };
				return gmst ? gmst->GetSetting(key.c_str()) : nullptr;
			}
			if (auto* prefs = RE::INIPrefSettingCollection::GetSingleton()) {
				if (auto* s = prefs->GetSetting(a_key)) {
					return s;
				}
			}
			if (auto* ini = RE::INISettingCollection::GetSingleton()) {
				return ini->GetSetting(a_key);
			}
			return nullptr;
		}

		std::string ValueText(const RE::Setting& a_s)
		{
			const auto key = a_s.GetKey();
			switch (key.empty() ? '\0' : key[0]) {
			case 'f':
				return std::format("{}", a_s.GetValue<float>(0.0f));
			case 'i':
				return std::format("{}", a_s.GetValue<std::int32_t>(0));
			case 'u':
				return std::format("{}", a_s.GetValue<std::uint32_t>(0));
			case 'b':
				return a_s.GetValue<bool>(false) ? "1" : "0";
			default:
				return "?";
			}
		}

		bool SetFromText(RE::Setting& a_s, const std::string& a_text)
		{
			const auto key = a_s.GetKey();
			try {
				switch (key.empty() ? '\0' : key[0]) {
				case 'f':
					return a_s.SetValue<float>(std::stof(a_text));
				case 'i':
					return a_s.SetValue<std::int32_t>(std::stoi(a_text));
				case 'u':
					return a_s.SetValue<std::uint32_t>(static_cast<std::uint32_t>(std::stoul(a_text)));
				case 'b':
					return a_s.SetValue<bool>(std::stoi(a_text) != 0);
				default:
					return false;
				}
			} catch (...) {
				return false;
			}
		}

		void ApplyOverrides(bool a_active)
		{
			const auto& s = Settings::Get();
			if (a_active == g_overridesActive) {
				return;
			}
			g_overridesActive = a_active;
			if (a_active) {
				for (const auto& o : s.gameIni) {
					auto* setting = FindGameSetting(o.key);
					if (!setting) {
						REX::WARN("[GameIniWhileFlying] {}: the game has no such setting (written as name:Section, e.g. fFlightCameraFOV:FlightCamera)", o.key);
						continue;
					}
					const auto previous = ValueText(*setting);
					if (SetFromText(*setting, o.value)) {
						g_applied.push_back({ setting, o.key, previous });
						REX::INFO("While flying: {} = {} (was {})", o.key, o.value, previous);
					} else {
						REX::WARN("[GameIniWhileFlying] {}: couldn't set it to {}", o.key, o.value);
					}
				}
			} else {
				for (const auto& a : g_applied) {
					SetFromText(*a.setting, a.previous);
				}
				if (!g_applied.empty()) {
					REX::INFO("Left the ship views: {} game setting(s) put back", g_applied.size());
				}
				g_applied.clear();
			}
		}

		// Ship model size: switched off (0.2.13). 0.2.7 scaled the ship's root (nothing on screen:
		// the game writes the root's transform itself); 0.2.8-0.2.12 scaled the parts under it, and
		// the 0.2.12 test crashed there (ScaleShip, ShipCamera.cpp:567): walking a node's children
		// isn't safe in this game version (CommonLibSF's NiNode layout; CCC SF crashed the same way
		// on the player's 3D). Kept as a setting for a later, safer way.
		void ScaleShip(RE::NiAVObject*, bool a_active, float)
		{
			static bool told = false;
			if (a_active && !told) {
				told = true;
				REX::INFO("Ship model size is switched off in this version (0.2.12 crashed scaling the ship's parts); the setting does nothing for now");
			}
		}

		// ---- approach (0.2.8): what your ship faces, and how close it is ----

		// The cell's references (0.2.9). 0.2.8 read them where CommonLibSF puts them (cell +0x80,
		// the reference's cell at +0xB0) and found none: the 12-02 log said "0 reference(s)" and your
		// ship "isn't in its cell's list". So both are found by looking, once: the reference's cell is
		// the pointer near the start of your ship's reference whose object is a TESObjectCELL; the
		// list is the {size, capacity, data} array in the cell whose entries point back to that cell
		// and that holds your ship. Raw pointers only under the guards: nothing here to unwind.
		std::ptrdiff_t g_cellOffset = -1;   // in a reference: its cell
		std::ptrdiff_t g_listOffset = -1;   // in a cell: its references
		bool           g_layoutLogged = false;

		void* ReadPtr(const void* a_base, std::ptrdiff_t a_offset)
		{
			__try {
				return *reinterpret_cast<void* const*>(static_cast<const std::uint8_t*>(a_base) + a_offset);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return nullptr;
			}
		}

		void* CellOf(const void* a_ref)
		{
			return g_cellOffset >= 0 && a_ref ? ReadPtr(a_ref, g_cellOffset) : nullptr;
		}

		bool FindCellOffset(const void* a_ship)
		{
			for (std::ptrdiff_t off = 0x40; off <= 0x180; off += 8) {
				const void* p = ReadPtr(a_ship, off);
				if (p && IsClass(p, ".?AVTESObjectCELL@@")) {
					g_cellOffset = off;
					return true;
				}
			}
			return false;
		}

		// How many of the array's entries (up to 256 looked at) point back to the cell; whether the ship is one of them.
		int ProbeList(const void* a_cell, std::ptrdiff_t a_off, const void* a_ship, bool& a_hasShip)
		{
			a_hasShip = false;
			__try {
				const auto* at = static_cast<const std::uint8_t*>(a_cell) + a_off;
				const auto  size = *reinterpret_cast<const std::uint32_t*>(at);
				const auto  cap = *reinterpret_cast<const std::uint32_t*>(at + 4);
				auto* const* data = *reinterpret_cast<void* const* const*>(at + 8);
				if (size == 0 || size > 200000 || cap < size || !data) {
					return 0;
				}
				int back = 0;
				for (std::uint32_t i = 0; i < size; ++i) {
					void* r = data[i];
					if (r == a_ship) {
						a_hasShip = true;
					}
					if (i < 256 && r && *reinterpret_cast<void* const*>(static_cast<const std::uint8_t*>(r) + g_cellOffset) == a_cell) {
						++back;
					}
				}
				return back;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return 0;
			}
		}

		bool FindListOffset(const void* a_cell, const void* a_ship)
		{
			int            bestBack = 0;
			std::ptrdiff_t best = -1;
			for (std::ptrdiff_t off = 0x20; off <= 0x400; off += 8) {
				bool      hasShip = false;
				const int back = ProbeList(a_cell, off, a_ship, hasShip);
				if (hasShip && back > bestBack) {
					bestBack = back;
					best = off;
				}
			}
			g_listOffset = best;
			return best >= 0;
		}

		std::size_t CollectRefs(const void* a_cell, RE::TESObjectREFR** a_out, std::size_t a_max)
		{
			if (g_listOffset < 0 || g_cellOffset < 0) {
				return 0;
			}
			__try {
				const auto* at = static_cast<const std::uint8_t*>(a_cell) + g_listOffset;
				const auto  size = *reinterpret_cast<const std::uint32_t*>(at);
				auto* const* data = *reinterpret_cast<void* const* const*>(at + 8);
				if (size > 200000 || !data) {
					return 0;
				}
				const std::size_t n = std::min<std::size_t>(size, a_max);
				std::size_t       kept = 0;
				for (std::size_t i = 0; i < n; ++i) {
					void* r = data[i];
					if (r && *reinterpret_cast<void* const*>(static_cast<const std::uint8_t*>(r) + g_cellOffset) == a_cell) {
						a_out[kept++] = static_cast<RE::TESObjectREFR*>(r);
					}
				}
				return kept;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return 0;
			}
		}

		const char* KindName(ApproachKind a_kind)
		{
			switch (a_kind) {
			case ApproachKind::kShip:
				return "ship";
			case ApproachKind::kStation:
				return "station or structure";
			case ApproachKind::kPlanet:
				return "planet or moon";
			default:
				return "nothing";
			}
		}

		struct ApproachPick
		{
			RE::TESObjectREFR* ref{ nullptr };
			ApproachKind       kind{ ApproachKind::kNone };
			float              distance{ 0.0f };  // to its surface (bound), metres
			float              radius{ 0.0f };
			float              angle{ 0.0f };     // degrees off where the camera looks
			float              t{ 0.0f };
		};

		float Smooth(float a_x)
		{
			const float x = std::clamp(a_x, 0.0f, 1.0f);
			return x * x * (3.0f - 2.0f * x);
		}

		// How far towards set 2 an object at this distance puts the camera.
		float ApproachT(const Settings::ApproachKind& a_kind, float a_distance)
		{
			if (!a_kind.enabled || a_distance >= a_kind.approach) {
				return 0.0f;
			}
			if (a_distance <= a_kind.close) {
				return 1.0f;
			}
			return Smooth((a_kind.approach - a_distance) / std::max(1.0f, a_kind.approach - a_kind.close));
		}

		std::string ApproachText(const ApproachPick& a_pick)
		{
			if (a_pick.kind == ApproachKind::kNone) {
				return "nothing near";
			}
			return std::format("{} {:.0f} m - {:.0f}% close-up", KindName(a_pick.kind), a_pick.distance, a_pick.t * 100.0f);
		}
		std::mutex  g_approachTextMutex;
		std::string g_approachText;

		// The scene (0.2.10): the 0.2.9 log found the cell's list where CommonLibSF says (+0x80) but
		// it held only your ship ("1 reference(s)") next to two ships and a staryard. So the objects
		// are also gathered from the 3D scene: your ship's model sits in a node with the others'.
		// A model's reference is the pointer in it that leads back to the reference (found on your
		// ship's model, checked on yours).
		std::ptrdiff_t g_nodeRefOffset = -1;
		bool           g_nodeRefSearched = false;

		void FindNodeRefOffset(const void* a_shipRoot, const void* a_ship, const void* a_playerRoot, const void* a_player)
		{
			g_nodeRefSearched = true;
			for (std::ptrdiff_t off = 0x08; off <= 0x300; off += 8) {
				if (ReadPtr(a_shipRoot, off) == a_ship) {
					const bool checked = a_playerRoot && ReadPtr(a_playerRoot, off) == a_player;
					g_nodeRefOffset = off;
					REX::INFO("Approach: a model's reference at +0x{:X} ({})", off, checked ? "checked on yours too" : "not checked on yours");
					return;
				}
			}
			REX::WARN("Approach: no pointer back to your ship in its model (+0x08 to +0x300); objects come from the cell's list only");
		}

		bool IsRefClass(const void* a_obj)
		{
			const char* name = ClassName(a_obj);
			__try {
				return std::strcmp(name, ".?AVTESObjectREFR@@") == 0;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		// Up to a_max models' references under a node, two levels down.
		void GatherScene(RE::NiAVObject* a_node, int a_depth, RE::TESObjectREFR** a_out, std::size_t& a_n, std::size_t a_max, int& a_nodes)
		{
			if (!a_node || a_depth > 2 || a_n >= a_max || (!IsClass(a_node, ".?AVNiNode@@") && !IsClass(a_node, ".?AVBSFadeNode@@"))) {
				return;
			}
			for (auto& childPtr : static_cast<RE::NiNode*>(a_node)->children) {
				auto* child = childPtr.get();
				if (!child || a_n >= a_max) {
					continue;
				}
				++a_nodes;
				void* r = ReadPtr(child, g_nodeRefOffset);
				if (r && IsRefClass(r) && Root3D(static_cast<RE::TESObjectREFR*>(r)) == child) {
					a_out[a_n++] = static_cast<RE::TESObjectREFR*>(r);
				} else if (a_depth < 2) {
					GatherScene(child, a_depth + 1, a_out, a_n, a_max, a_nodes);
				}
			}
		}

		// ---- the ship HUD's own target list (0.2.11) ----
		// The game feeds the ship HUD from a data provider in SpaceshipHudMenu (constructor at ID
		// 89293, provider at menu +0x8D8, vtable RVA 0x4C72540 in 1.16.244): "targetArray", one
		// 0x220-byte entry per target the HUD tracks (name, screen position, distance,
		// angleToCrosshair, ...), and "iInfoTargetIndex" (the target you selected) and
		// "iHoverTargetIndex". Each value is a 0x20-byte UI value whose number sits at one offset
		// in it; that offset and where the array keeps its entries are found by looking, once, and
		// checked on every read.
		constexpr std::ptrdiff_t kHudProvider = 0x8D8;
		constexpr std::uintptr_t kHudProviderVtableRva = 0x4C72540;
		constexpr std::ptrdiff_t kHudTargetArray = 0x48;    // provider + 0x20 + 0x28
		constexpr std::ptrdiff_t kHudInfoIndex = 0x2E8;     // provider + 0x48 + 0x2A0
		constexpr std::ptrdiff_t kHudHoverIndex = 0x308;    // provider + 0x48 + 0x2C0
		constexpr std::size_t    kHudEntrySize = 0x220;
		constexpr std::ptrdiff_t kEntryName = 0x30;
		constexpr std::ptrdiff_t kEntryScreenX = 0x50;
		constexpr std::ptrdiff_t kEntryScreenY = 0x70;
		constexpr std::ptrdiff_t kEntryDistance = 0xF0;
		constexpr std::ptrdiff_t kEntryAngle = 0x110;

		struct HudTarget
		{
			char  name[64]{};
			float distance{ 0.0f };  // as the game gives it (metres, expected)
			float angle{ 0.0f };     // degrees from the crosshair, expected
			float x{ 0.0f };
			float y{ 0.0f };
		};

		struct HudLayout
		{
			bool           tried{ false };
			bool           ok{ false };
			std::ptrdiff_t first{ 0 };         // in the array value: begin/end here (second < 0), or a pointer to follow
			std::ptrdiff_t second{ -1 };       // in the object that pointer leads to: begin/end
			std::ptrdiff_t valueOffset{ -1 };  // the number inside each 0x20-byte UI value
			std::string    why;
		};
		HudLayout g_hud;

		bool ReadBytes(const void* a_at, void* a_out, std::size_t a_n)
		{
			__try {
				std::memcpy(a_out, a_at, a_n);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		// A {begin, end} pair that holds whole entries (count 0-512).
		bool EntryPair(const std::uint8_t* a_at, const std::uint8_t*& a_begin, std::size_t& a_count)
		{
			std::uintptr_t pair[2]{};
			if (!ReadBytes(a_at, pair, sizeof(pair))) {
				return false;
			}
			if (pair[0] == 0 && pair[1] == 0) {
				a_begin = nullptr;
				a_count = 0;
				return true;
			}
			if (pair[0] < 0x10000 || pair[1] < pair[0] || (pair[1] - pair[0]) % kHudEntrySize != 0 || (pair[1] - pair[0]) / kHudEntrySize > 512) {
				return false;
			}
			a_begin = reinterpret_cast<const std::uint8_t*>(pair[0]);
			a_count = (pair[1] - pair[0]) / kHudEntrySize;
			return true;
		}

		// The entries along a path: the array value + first, or the object whose pointer sits there + second.
		bool HudEntries(const std::uint8_t* a_provider, std::ptrdiff_t a_first, std::ptrdiff_t a_second, const std::uint8_t*& a_begin, std::size_t& a_count)
		{
			const std::uint8_t* value = a_provider + kHudTargetArray;
			if (a_second < 0) {
				return EntryPair(value + a_first, a_begin, a_count);
			}
			std::uintptr_t p = 0;
			if (!ReadBytes(value + a_first, &p, sizeof(p)) || p < 0x10000) {
				return false;
			}
			return EntryPair(reinterpret_cast<const std::uint8_t*>(p) + a_second, a_begin, a_count);
		}

		bool Printable(const char* a_s)
		{
			if (!a_s || !a_s[0]) {
				return false;
			}
			for (int i = 0; i < 63 && a_s[i]; ++i) {
				if (static_cast<unsigned char>(a_s[i]) < 0x20) {
					return false;
				}
			}
			return true;
		}

		// The name: a game string (BSFixedString) or a plain char pointer, copied out.
		void ReadName(const void* a_at, char (&a_out)[64])
		{
			a_out[0] = 0;
			__try {
				const char* s = reinterpret_cast<const RE::BSFixedString*>(a_at)->c_str();
				if (!Printable(s)) {
					s = *reinterpret_cast<const char* const*>(a_at);
				}
				if (Printable(s)) {
					std::size_t i = 0;
					for (; i < 63 && s[i]; ++i) {
						a_out[i] = s[i];
					}
					a_out[i] = 0;
				}
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				a_out[0] = 0;
			}
		}

		float FloatAt(const std::uint8_t* a_entry, std::ptrdiff_t a_field, std::ptrdiff_t a_value)
		{
			float f = std::numeric_limits<float>::quiet_NaN();
			ReadBytes(a_entry + a_field + a_value, &f, sizeof(f));
			return f;
		}

		const std::uint8_t* g_hudMenu = nullptr;  // the ship HUD menu as UI::GetMenu gives it (main thread)

		const std::uint8_t* HudProvider()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				return nullptr;
			}
			static const RE::BSFixedString name{ "SpaceshipHudMenu" };
			if (!ui->IsMenuOpen(name)) {
				return nullptr;
			}
			auto  menu = ui->GetMenu(name);
			auto* m = reinterpret_cast<const std::uint8_t*>(menu.get());
			g_hudMenu = m;
			if (!m) {
				return nullptr;
			}
			// Where the constructor put it (+0x8D8); if the menu pointer is another base of the
			// object, looked for nearby, once.
			static std::ptrdiff_t at = kHudProvider;
			static bool           searched = false;
			const std::uintptr_t  want = REL::Offset(kHudProviderVtableRva).address();
			std::uintptr_t        vt = 0;
			if (!ReadBytes(m + at, &vt, sizeof(vt)) || vt != want) {
				if (searched) {
					return nullptr;
				}
				searched = true;
				at = -1;
				for (std::ptrdiff_t off = -0x400; off <= 0x3000; off += 8) {
					if (ReadBytes(m + off, &vt, sizeof(vt)) && vt == want) {
						at = off;
						break;
					}
				}
				if (at < -0x400 || at == -1) {
					g_hud.why = std::format("the ship HUD menu ({}) has no target provider near it", ClassName(m));
					REX::WARN("HUD targets: {}; the approach camera has nothing to go on", g_hud.why);
					at = kHudProvider;
					return nullptr;
				}
				REX::INFO("HUD targets: the target provider is at menu {}0x{:X} (expected +0x{:X})", at < 0 ? "-" : "+", at < 0 ? -at : at, kHudProvider);
			}
			return m + at;
		}

		// How many of the first entries (up to 8) look like targets: a name, and a distance that's a
		// number from 0 to about 1,000 AU (numbers at +0x18 in each value, from the game's code).
		int EntriesLookRight(const std::uint8_t* a_begin, std::size_t a_count)
		{
			if (!a_begin || a_count == 0) {
				return 0;
			}
			int good = 0;
			for (std::size_t i = 0; i < a_count && i < 8; ++i) {
				const auto* e = a_begin + i * kHudEntrySize;
				char        name[64];
				ReadName(e + kEntryName + 0x18, name);
				const float d = FloatAt(e, kEntryDistance, 0x18);
				if (!name[0] || !std::isfinite(d) || d < 0.0f || d > 1.5e14f) {
					return 0;  // one wrong entry: not the list
				}
				++good;
			}
			return good;
		}

		// The list, looked for once it has entries (0.2.13): every {begin, end} pair in the array
		// value (+0x000 to +0x2F8) and in the objects its pointers lead to (+0x00 to +0xF8), kept if
		// its entries have names and distances. 0.2.11 and 0.2.12 guessed one place each and missed.
		void LearnHudLayout(const std::uint8_t* a_provider)
		{
			const std::uint8_t* value = a_provider + kHudTargetArray;
			int                 bestGood = 0;
			for (std::ptrdiff_t first = 0; first <= 0x2F8; first += 8) {
				for (std::ptrdiff_t second = -1; second <= 0xF8; second += (second < 0 ? 1 : 8)) {
					const std::uint8_t* begin = nullptr;
					std::size_t         count = 0;
					if (!HudEntries(a_provider, first, second, begin, count) || count == 0) {
						if (second < 0) {
							std::uintptr_t p = 0;
							if (!ReadBytes(value + first, &p, sizeof(p)) || p < 0x10000) {
								break;  // not a pointer: nothing to follow
							}
						}
						continue;
					}
					const int good = EntriesLookRight(begin, count);
					if (good > bestGood) {
						bestGood = good;
						g_hud.ok = true;
						g_hud.first = first;
						g_hud.second = second;
						g_hud.valueOffset = 0x18;
					}
				}
			}
			if (g_hud.ok) {
				REX::INFO("HUD targets: found the ship HUD's target list at the array value +0x{:X}{} ({} entr{} checked)", g_hud.first,
					g_hud.second < 0 ? std::string{} : std::format(", then +0x{:X} in the object it points to", g_hud.second), bestGood, bestGood == 1 ? "y" : "ies");
			}
		}

		// Once, for decoding: the array value and the objects its first pointers lead to, raw.
		void DumpHudValue(const std::uint8_t* a_provider)
		{
			const std::uint8_t* value = a_provider + kHudTargetArray;
			const auto          dump = [](const std::uint8_t* a_at, std::size_t a_n) {
				std::string hex;
				for (std::size_t i = 0; i < a_n; i += 8) {
					std::uint64_t q = 0;
					ReadBytes(a_at + i, &q, 8);
					hex += std::format("{}{:016X}", i % 0x40 == 0 ? std::format("\n    +{:03X}:", i) : std::string{ " " }, q);
				}
				return hex;
			};
			REX::INFO("HUD targets: the array value at {:X}, raw:{}", reinterpret_cast<std::uintptr_t>(value), dump(value, 0x300));
			int followed = 0;
			for (std::ptrdiff_t off = 0; off < 0x300 && followed < 12; off += 8) {
				std::uintptr_t p = 0;
				if (ReadBytes(value + off, &p, sizeof(p)) && p >= 0x10000 && (p >> 44) == 0 && (p & 7) == 0) {
					std::uint8_t probe = 0;
					if (ReadBytes(reinterpret_cast<const void*>(p), &probe, 1)) {
						++followed;
						REX::INFO("HUD targets:   +0x{:X} -> {:X}:{}", off, p, dump(reinterpret_cast<const std::uint8_t*>(p), 0x100));
					}
				}
			}
		}

		// Main thread. False if the list can't be read; a_info / a_hover: -1 if none.
		bool ReadHudTargets(std::vector<HudTarget>& a_out, int& a_info, int& a_hover)
		{
			a_out.clear();
			a_info = a_hover = -1;
			const auto* provider = HudProvider();
			if (!provider) {
				return false;
			}
			if (!g_hud.ok) {
				static auto nextLearn = Clock::now();
				if (Clock::now() < nextLearn) {
					return false;
				}
				nextLearn = Clock::now() + 1s;  // a few thousand guarded reads: once a second at most
				LearnHudLayout(provider);
				static bool dumpedValue = false;
				static auto firstTry = Clock::now();
				if (!g_hud.ok && !dumpedValue && Clock::now() - firstTry > 20s) {
					dumpedValue = true;  // twenty seconds of flight without finding it: the raw data, once
					DumpHudValue(provider);
				}
				if (!g_hud.ok) {
					return false;
				}
			}
			const std::uint8_t* begin = nullptr;
			std::size_t         count = 0;
			if (!HudEntries(provider, g_hud.first, g_hud.second, begin, count)) {
				return false;
			}
			static bool dumped = false;
			if (!dumped && count > 0) {
				dumped = true;
				std::string hex;
				for (std::size_t i = 0; i < 0x140; i += 8) {
					std::uint64_t q = 0;
					ReadBytes(begin + i, &q, 8);
					hex += std::format("{}{:016X}", i % 0x40 == 0 ? std::format("\n    +{:03X}:", i) : std::string{ " " }, q);
				}
				REX::INFO("HUD targets: the first entry, raw:{}", hex);
			}
			for (std::size_t i = 0; i < count && i < 256; ++i) {
				const auto* e = begin + i * kHudEntrySize;
				HudTarget   t;
				ReadName(e + kEntryName + g_hud.valueOffset, t.name);
				t.distance = FloatAt(e, kEntryDistance, g_hud.valueOffset);
				t.angle = FloatAt(e, kEntryAngle, g_hud.valueOffset);
				t.x = FloatAt(e, kEntryScreenX, g_hud.valueOffset);
				t.y = FloatAt(e, kEntryScreenY, g_hud.valueOffset);
				a_out.push_back(t);
			}
			std::int32_t info = -1, hover = -1;
			ReadBytes(provider + kHudInfoIndex + g_hud.valueOffset, &info, sizeof(info));
			ReadBytes(provider + kHudHoverIndex + g_hud.valueOffset, &hover, sizeof(hover));
			a_info = info >= 0 && static_cast<std::size_t>(info) < a_out.size() ? info : -1;
			a_hover = hover >= 0 && static_cast<std::size_t>(hover) < a_out.size() ? hover : -1;
			return true;
		}

		// ---- the ship HUD's tracked targets, decoded (0.2.15) ----
		// From the 0.2.14 dump: the array value's entries sit at +0x88 (begin) / +0x90 (end),
		// 0x430 bytes each (10 entries that time), and each is the HUD's "low frequency" target
		// record. Its fields (0x20-byte UI values, the number at +0x18), from the record's
		// constructor: uniqueID, handle, name, uTargetType, isInfoTarget, bIsHoverTarget,
		// bIsCelestialParentBody, iLevel, bIsCruiseTargetLock. The constructor's offsets count from
		// +0x10 into the entry (the 0.2.15 dump: the first value's vtable at +0x50, not +0x40; 0.2.15
		// read the values' owner pointers instead), so kTrackedField adds 0x10.
		constexpr std::size_t    kTrackedSize = 0x430;
		constexpr std::ptrdiff_t kTrackedBegin = 0x88;
		constexpr std::ptrdiff_t kTrackedField = 0x10 + 0x18;  // + the field's constructor offset
		constexpr std::uint32_t  kHudTypeShip2 = 2;
		constexpr std::uint32_t  kHudTypeStation = 4;
		constexpr std::uint32_t  kHudTypeShip = 5;
		constexpr std::uint32_t  kHudTypePlanet = 7;

		struct Tracked
		{
			std::uint32_t formID{ 0 };
			char          name[64]{};
			std::uint32_t type{ 0 };
			bool          info{ false };
			bool          hover{ false };
			bool          celestial{ false };
			bool          cruise{ false };  // bIsCruiseTargetLock (+0x3E0): the course locked in cruise mode
		};

		// False if the list isn't there or doesn't look right.
		bool ReadTracked(std::vector<Tracked>& a_out)
		{
			a_out.clear();
			const auto* provider = HudProvider();
			if (!provider) {
				return false;
			}
			const std::uint8_t* value = provider + kHudTargetArray;
			std::uintptr_t      pair[2]{};
			if (!ReadBytes(value + kTrackedBegin, pair, sizeof(pair))) {
				return false;
			}
			if (pair[0] == 0 && pair[1] == 0) {
				return true;  // nothing tracked
			}
			if (pair[0] < 0x10000 || pair[1] < pair[0] || (pair[1] - pair[0]) % kTrackedSize != 0 || (pair[1] - pair[0]) / kTrackedSize > 256) {
				return false;
			}
			const std::size_t count = (pair[1] - pair[0]) / kTrackedSize;
			std::uintptr_t    vt0 = 0;
			ReadBytes(reinterpret_cast<const void*>(pair[0]), &vt0, sizeof(vt0));
			for (std::size_t i = 0; i < count; ++i) {
				const auto*    e = reinterpret_cast<const std::uint8_t*>(pair[0] + i * kTrackedSize);
				std::uintptr_t vt = 0;
				if (!ReadBytes(e, &vt, sizeof(vt)) || vt != vt0) {
					return false;  // not a list of the same records
				}
				Tracked t;
				ReadBytes(e + kTrackedField + 0x40, &t.formID, sizeof(t.formID));
				ReadName(e + kTrackedField + 0x80, t.name);
				ReadBytes(e + kTrackedField + 0xA0, &t.type, sizeof(t.type));
				std::uint8_t b = 0;
				ReadBytes(e + kTrackedField + 0xC0, &b, 1);
				t.info = b != 0;
				b = 0;
				ReadBytes(e + kTrackedField + 0xE0, &b, 1);
				t.hover = b != 0;
				b = 0;
				ReadBytes(e + kTrackedField + 0x1C0, &b, 1);
				t.celestial = b != 0;
				b = 0;
				ReadBytes(e + kTrackedField + 0x3E0, &b, 1);
				t.cruise = b != 0;
				t.info = t.info || t.cruise;  // the cruise course counts like a selected target
				a_out.push_back(t);
			}
			return true;
		}

		// ---- experiment (0.2.15): the HUD's distances list ----
		// The HUD code also walks 0x220-byte target entries (name +0x30, distance +0xF0, angle
		// +0x110) from another object in the menu: looked for in the menu (+0x0000-0x3FF8, and one
		// pointer deeper +0x00-0xF8), accepted when its entries have names and distances. It's
		// where planets' distances should be.
		std::ptrdiff_t g_distFirst = -1;
		std::ptrdiff_t g_distSecond = -2;  // -1: the pair sits in the menu itself
		bool           g_distGiveUp = false;

		bool DistEntries(const std::uint8_t* a_menu, const std::uint8_t*& a_begin, std::size_t& a_count)
		{
			if (g_distSecond < 0) {
				return EntryPair(a_menu + g_distFirst, a_begin, a_count);
			}
			std::uintptr_t p = 0;
			if (!ReadBytes(a_menu + g_distFirst, &p, sizeof(p)) || p < 0x10000) {
				return false;
			}
			return EntryPair(reinterpret_cast<const std::uint8_t*>(p) + g_distSecond, a_begin, a_count);
		}

		void FindDistList(const std::uint8_t* a_menu)
		{
			static auto next = Clock::now();
			static int  tries = 0;
			if (g_distGiveUp || Clock::now() < next) {
				return;
			}
			next = Clock::now() + 2s;
			int bestGood = 0;
			for (std::ptrdiff_t first = 0; first < 0x4000; first += 8) {
				const std::uint8_t* begin = nullptr;
				std::size_t         count = 0;
				if (EntryPair(a_menu + first, begin, count) && count > 0) {
					const int good = EntriesLookRight(begin, count);
					if (good > bestGood) {
						bestGood = good;
						g_distFirst = first;
						g_distSecond = -1;
					}
				}
				std::uintptr_t p = 0;
				if (!ReadBytes(a_menu + first, &p, sizeof(p)) || p < 0x10000 || (p >> 47) != 0 || (p & 7) != 0) {
					continue;
				}
				for (std::ptrdiff_t second = 0; second < 0x100; second += 8) {
					if (EntryPair(reinterpret_cast<const std::uint8_t*>(p) + second, begin, count) && count > 0) {
						const int good = EntriesLookRight(begin, count);
						if (good > bestGood) {
							bestGood = good;
							g_distFirst = first;
							g_distSecond = second;
						}
					}
				}
			}
			if (bestGood > 0) {
				REX::INFO("HUD distances: found the list at menu +0x{:X}{} ({} entr{} checked)", g_distFirst,
					g_distSecond < 0 ? std::string{} : std::format(", then +0x{:X} in the object it points to", g_distSecond), bestGood, bestGood == 1 ? "y" : "ies");
			} else if (++tries >= 15) {
				g_distGiveUp = true;
				REX::INFO("HUD distances: no list of named targets with distances in the ship HUD menu (looked 15 times); planets' distances stay unread");
			}
		}

		// Distance (metres, as the HUD has it) of the HUD target with this name; -1 if not found.
		float HudDistanceByName(std::string_view a_name)
		{
			if (!g_hudMenu || a_name.empty()) {
				return -1.0f;
			}
			if (g_distSecond == -2) {
				FindDistList(g_hudMenu);
				if (g_distSecond == -2) {
					return -1.0f;
				}
			}
			const std::uint8_t* begin = nullptr;
			std::size_t         count = 0;
			if (!DistEntries(g_hudMenu, begin, count) || !begin) {
				return -1.0f;
			}
			for (std::size_t i = 0; i < count && i < 256; ++i) {
				const auto* e = begin + i * kHudEntrySize;
				char        name[64];
				ReadName(e + kEntryName + 0x18, name);
				if (a_name == name) {
					const float d = FloatAt(e, kEntryDistance, 0x18);
					return std::isfinite(d) && d >= 0.0f ? d : -1.0f;
				}
			}
			return -1.0f;
		}

		// ---- the ship's selected target (0.2.14) ----
		// The game keeps the form ID of the target selected in the ship's reticle in one global
		// (RVA 0x5E6D6C8 in 1.16.244: the ship HUD's own target code reads it, and so does a
		// Papyrus extender's "GetReticleTarget"). It may be a reference (a ship, a station, a map
		// marker), a planet or a star.
		constexpr std::uintptr_t kReticleTargetRva = 0x5E6D6C8;

		RE::TESForm* ReticleTarget(std::uint32_t& a_id)
		{
			a_id = 0;
			ReadBytes(reinterpret_cast<const void*>(REL::Offset(kReticleTargetRva).address()), &a_id, sizeof(a_id));
			return a_id ? RE::TESForm::LookupByID(a_id) : nullptr;
		}

		// The reference under the crosshair (0.2.14, another route): the game's crosshair pick
		// (a pointer at exe RVA 0x61EFF10, then its object's +0xD0; the same chain a Papyrus
		// extender's "GetCrosshairRef" reads), checked by its form ID.
		constexpr std::uintptr_t kCrosshairPickRva = 0x61EFF10;

		RE::TESObjectREFR* CrosshairRef()
		{
			std::uintptr_t p = 0, q = 0, r = 0;
			if (!ReadBytes(reinterpret_cast<const void*>(REL::Offset(kCrosshairPickRva).address()), &p, sizeof(p)) || p < 0x10000 ||
				!ReadBytes(reinterpret_cast<const void*>(p), &q, sizeof(q)) || q < 0x10000 ||
				!ReadBytes(reinterpret_cast<const void*>(q + 0xD0), &r, sizeof(r)) || r < 0x10000) {
				return nullptr;
			}
			std::uint32_t id = 0;
			if (!ReadBytes(reinterpret_cast<const void*>(r + 0x28), &id, sizeof(id)) || id == 0) {
				return nullptr;
			}
			auto* form = RE::TESForm::LookupByID(id);
			if (reinterpret_cast<std::uintptr_t>(form) != r) {
				return nullptr;  // not a form that is what it says it is
			}
			const auto type = form->GetFormType();
			return type == RE::FormType::kREFR || type == RE::FormType::kACHR ? static_cast<RE::TESObjectREFR*>(form) : nullptr;
		}

		// A reference measured from your ship: to its bounds, its kind by its base form.
		bool MeasureRef(RE::TESObjectREFR* a_ref, RE::TESObjectREFR* a_ship, RE::NiAVObject* a_shipRoot, float& a_distance, float& a_radius, bool& a_isShip)
		{
			auto* obj = a_ref ? Root3D(a_ref) : nullptr;
			if (!obj || obj == a_shipRoot || a_ref == a_ship) {
				return false;
			}
			RE::NiPoint3 centre = obj->worldBound.center;
			a_radius = obj->worldBound.radius;
			if (!(a_radius > 0.0f && a_radius < 50000.0f) || !Finite(centre)) {
				centre = obj->world.translate;
				a_radius = 0.0f;
			}
			const float centreDistance = Length(Sub(centre, a_shipRoot->world.translate));
			if (!std::isfinite(centreDistance)) {
				return false;
			}
			a_distance = std::max(0.0f, centreDistance - a_radius);
			auto* base = a_ref->data.objectReference.get();
			auto  shipBase = a_ship->GetBaseObject();
			a_isShip = base && shipBase && base->GetFormType() == shipBase->GetFormType();
			return true;
		}

		void SetApproach(float a_t, ApproachKind a_kind)
		{
			g_approachT.store(a_t, std::memory_order_relaxed);
			if (a_t > 0.0f) {
				g_approachKind.store(static_cast<int>(a_kind), std::memory_order_relaxed);
			}
		}

		// Main thread, a few times a second: the object your ship faces (the nearest one ahead, or in
		// any direction in the experimental mode), by kind, and the blend it calls for. Ships are the
		// references whose base is the same kind of form as your own ship's; stations and structures
		// are the other references bigger than fMinStructureRadius. The locked target and planets
		// aren't found yet (0.2.8): the nearest object ahead stands in for the target.
		void ScanApproach(RE::TESObjectREFR* a_ship, RE::NiAVObject* a_shipRoot, RE::NiAVObject* a_cameraRoot, bool a_active)
		{
			const auto& a = Settings::Get().approach;
			const auto  kinds = Kinds(Settings::Get(), g_inCruise.load(std::memory_order_relaxed));
			const auto& ships = *kinds.ships;
			const auto& stations = *kinds.stations;
			const auto& planets = *kinds.planets;
			static ApproachPick last{};
			static void* lastCell = nullptr;
			static auto nextLog = Clock::now();
			if (!a_active || !a.enabled || !a_ship || !a_shipRoot || !a_cameraRoot) {
				if (last.kind != ApproachKind::kNone || g_approachT.load(std::memory_order_relaxed) != 0.0f) {
					last = {};
					SetApproach(0.0f, ApproachKind::kNone);
					std::scoped_lock lock(g_approachTextMutex);
					g_approachText.clear();
				}
				return;
			}
			// 0.2.15: the HUD's tracked targets (form IDs), each reference measured here; the nearest
			// one ahead (or around you) wins. Planets in it are logged (their distance isn't read yet).
			{
				static std::vector<Tracked> tracked;
				if (ReadTracked(tracked)) {
					static std::string lastList;
					std::string        list;
					const auto         forward = Mul(Forward(a_cameraRoot->world.rotate), g_forwardSign.load(std::memory_order_relaxed));
					ApproachPick       best{};
					const Tracked*     bestT = nullptr;
					// 0.2.17: planets' distances from the HUD's own target icons (the distance it shows
					// under each name), and how far off the crosshair the icon sits.
					static std::vector<Hud::TargetIcon> icons;
					Hud::ReadTargetIcons(icons);
					const float tanTop = g_own.cam ? static_cast<RE::NiCamera*>(g_own.cam)->viewFrustum.top : 0.5625f;
					{
						static auto nextIconLog = Clock::now();
						if (!icons.empty() && Clock::now() >= nextIconLog) {
							nextIconLog = Clock::now() + 10s;
							std::string line;
							for (const auto& i : icons) {
								line += std::format("{}'{}' \"{}\" at {:.2f},{:.2f} ({:.0f} deg)", line.empty() ? "" : "; ", i.name, i.text, i.x, i.y,
									std::atan(std::hypot(i.x, i.y) * tanTop) * 180.0f / std::numbers::pi_v<float>);
							}
							REX::INFO("HUD target icons ({}): {}", icons.size(), line);
						}
					}
					for (const auto& t : tracked) {
						list += std::format("{}{:08X} '{}' type {}{}{}{}", list.empty() ? "" : "; ", t.formID, static_cast<const char*>(t.name), t.type,
							t.celestial ? " planet/moon" : "", t.cruise ? " cruise course" : t.info ? " selected" : "", t.hover ? " hovered" : "");
						if (t.type == kHudTypePlanet || t.celestial || (t.formID && !t.name[0])) {
							// A planet or moon (HUD type 7): the distance its HUD icon shows, when on screen.
							const auto icon = std::ranges::find_if(icons, [&](const Hud::TargetIcon& i) { return i.name == t.name; });
							if (icon == icons.end() || icon->metres < 0.0f) {
								continue;
							}
							const float off = std::atan(std::hypot(icon->x, icon->y) * tanTop) * 180.0f / std::numbers::pi_v<float>;
							if (!t.info && a.objects != 2 && off > planets.ahead) {
								continue;
							}
							const float d = icon->metres;
							const float t01 = ApproachT(planets, d / 1000.0f);
							if (t.info || (!(bestT && bestT->info) && (best.kind == ApproachKind::kNone || t01 > best.t || (t01 == best.t && d < best.distance)))) {
								best = { nullptr, ApproachKind::kPlanet, d, 0.0f, off, t01 };
								bestT = &t;
							}
							continue;
						}
						auto* form = t.formID ? RE::TESForm::LookupByID(t.formID) : nullptr;
						auto* ref = form && (form->GetFormType() == RE::FormType::kREFR || form->GetFormType() == RE::FormType::kACHR) ? static_cast<RE::TESObjectREFR*>(form) : nullptr;
						float distance = 0.0f, radius = 0.0f;
						bool  isShip = false;
						if (!ref || !MeasureRef(ref, a_ship, a_shipRoot, distance, radius, isShip)) {
							continue;
						}
						auto* obj = Root3D(ref);
						const auto  to = Sub(obj->world.translate, a_shipRoot->world.translate);
						const float len = Length(to);
						const float cosA = len > 0.01f ? Dot(to, forward) / len : 1.0f;
						// HUD types (0.2.16 log): 5 ships (2 for some ships, e.g. once selected), 4 stations,
						// staryards and signals, 7 planets and moons, 1 star systems. Names as a fallback.
						const std::string_view n{ t.name };
						static constexpr std::array kStationWords{ "Staryard", "Station", "Starstation", "Outpost", "The Den", "The Eye", "The Key", "Shipyard",
							"Spacedock", "Hub", "Relay", "Satellite", "Platform", "Port" };
						const bool  station = t.type == kHudTypeStation ||
						                     (t.type != kHudTypeShip && t.type != kHudTypeShip2 &&
												 std::ranges::any_of(kStationWords, [&](const char* w) { return n.find(w) != std::string_view::npos; }));
						const auto  kind = station ? ApproachKind::kStation : ApproachKind::kShip;
						const auto& ks = station ? stations : ships;
						if (!t.info && a.objects != 2 && cosA < std::cos(ks.ahead * std::numbers::pi_v<float> / 180.0f)) {
							continue;  // not ahead (your selected target counts wherever it is)
						}
						const float t01 = ApproachT(ks, distance);
						const bool  better = t.info || (!(bestT && bestT->info) && (best.kind == ApproachKind::kNone || t01 > best.t || (t01 == best.t && distance < best.distance)));
						if (better) {
							best = { ref, kind, distance, radius, std::acos(std::clamp(cosA, -1.0f, 1.0f)) * 180.0f / std::numbers::pi_v<float>, t01 };
							bestT = &t;
						}
					}
					if (list != lastList) {
						lastList = list;
						REX::INFO("HUD tracked targets ({}): {}", tracked.size(), list.empty() ? "none" : list);
					}
					if (bestT) {
						SetApproach(best.t, best.kind);
						{
							std::scoped_lock lock(g_approachTextMutex);
							g_approachText = best.kind == ApproachKind::kPlanet ?
							                     std::format("{} (planet or moon) {:.0f} km - {:.0f}% close-up", static_cast<const char*>(bestT->name), best.distance / 1000.0f, best.t * 100.0f) :
							                     std::format("{} ({}) {:.0f} m - {:.0f}% close-up", static_cast<const char*>(bestT->name), KindName(best.kind), best.distance, best.t * 100.0f);
						}
						static std::uint32_t lastId = 0;
						static auto          nextLog = Clock::now();
						static float         lastT = -1.0f;
						if (bestT->formID != lastId || (Clock::now() >= nextLog && std::abs(best.t - lastT) > 0.05f)) {
							nextLog = Clock::now() + 5s;
							lastId = bestT->formID;
							lastT = best.t;
							REX::INFO("Approach: HUD target '{}' {:08X} ({}, type {}) {} away, {:.0f} degrees off ahead - {:.0f}% of the way to the close-up camera",
								static_cast<const char*>(bestT->name), bestT->formID, KindName(best.kind), bestT->type,
								best.kind == ApproachKind::kPlanet ? std::format("{:.0f} km", best.distance / 1000.0f) : std::format("{:.0f} m", best.distance), best.angle, best.t * 100.0f);
						}
						return;
					}
				}
			}

			// 0.2.14: the target you selected with the ship's reticle, measured here when it's a
			// reference with a model (ships, stations); planets and stars go on to the HUD's list.
			{
				static std::uint32_t lastId = 0;
				std::uint32_t        id = 0;
				RE::TESForm*         form = ReticleTarget(id);
				auto*                ref = form && (form->GetFormType() == RE::FormType::kREFR || form->GetFormType() == RE::FormType::kACHR) ?
				                               static_cast<RE::TESObjectREFR*>(form) : nullptr;
				if (id != lastId) {
					lastId = id;
					if (id) {
						auto* base = ref ? ref->data.objectReference.get() : nullptr;
						REX::INFO("Selected target: {:08X}, a {} (form type 0x{:02X}){}", id, form ? ClassName(form) : "form not found",
							form ? static_cast<std::uint8_t>(form->GetFormType()) : 0,
							base ? std::format(", base {:08X} form type 0x{:02X}", base->GetFormID(), static_cast<std::uint8_t>(base->GetFormType())) : std::string{});
					} else {
						REX::INFO("Selected target: none");
					}
				}
				auto* obj = ref ? Root3D(ref) : nullptr;
				if (obj && obj != a_shipRoot) {
					RE::NiPoint3 centre = obj->worldBound.center;
					float        radius = obj->worldBound.radius;
					if (!(radius > 0.0f && radius < 50000.0f) || !Finite(centre)) {
						centre = obj->world.translate;
						radius = 0.0f;
					}
					const float centreDistance = Length(Sub(centre, a_shipRoot->world.translate));
					if (std::isfinite(centreDistance)) {
						const float distance = std::max(0.0f, centreDistance - radius);
						auto*       base = ref->data.objectReference.get();
						auto        shipBase = a_ship->GetBaseObject();
						const bool  isShip = base && shipBase && base->GetFormType() == shipBase->GetFormType();
						const auto  kind = isShip ? ApproachKind::kShip : ApproachKind::kStation;
						const float t01 = ApproachT(isShip ? ships : stations, distance);
						SetApproach(t01, kind);
						{
							std::scoped_lock lock(g_approachTextMutex);
							g_approachText = std::format("selected {} {:.0f} m - {:.0f}% close-up", KindName(kind), distance, t01 * 100.0f);
						}
						static auto  nextLog = Clock::now();
						static float lastT = -1.0f;
						if (Clock::now() >= nextLog && std::abs(t01 - lastT) > 0.05f) {
							nextLog = Clock::now() + 5s;
							lastT = t01;
							REX::INFO("Approach: your selected target {:08X} ({}) {:.0f} m away ({:.0f} m across) - {:.0f}% of the way to the close-up camera",
								id, KindName(kind), distance, radius * 2.0f, t01 * 100.0f);
						}
						return;
					}
				}
			}

			// 0.2.14, second route: the reference under the crosshair (when nothing is selected).
			{
				static RE::TESObjectREFR* lastRef = nullptr;
				auto*                     ref = CrosshairRef();
				float                     distance = 0.0f, radius = 0.0f;
				bool                      isShip = false;
				const bool                measured = ref && MeasureRef(ref, a_ship, a_shipRoot, distance, radius, isShip);
				if (ref != lastRef) {
					lastRef = ref;
					if (ref) {
						auto* base = ref->data.objectReference.get();
						REX::INFO("Under the crosshair: {:08X} (base {:08X}, form type 0x{:02X}){}", ref->GetFormID(), base ? base->GetFormID() : 0,
							base ? static_cast<std::uint8_t>(base->GetFormType()) : 0, measured ? std::format(", {:.0f} m away", distance) : std::string{ ", not measurable" });
					} else {
						REX::INFO("Under the crosshair: nothing");
					}
				}
				if (measured) {
					const auto  kind = isShip ? ApproachKind::kShip : ApproachKind::kStation;
					const float t01 = ApproachT(isShip ? ships : stations, distance);
					SetApproach(t01, kind);
					{
						std::scoped_lock lock(g_approachTextMutex);
						g_approachText = std::format("crosshair {} {:.0f} m - {:.0f}% close-up", KindName(kind), distance, t01 * 100.0f);
					}
					static auto  nextLog = Clock::now();
					static float lastT = -1.0f;
					if (Clock::now() >= nextLog && std::abs(t01 - lastT) > 0.05f) {
						nextLog = Clock::now() + 5s;
						lastT = t01;
						REX::INFO("Approach: under the crosshair {:08X} ({}) {:.0f} m away ({:.0f} m across) - {:.0f}% of the way to the close-up camera",
							ref->GetFormID(), KindName(kind), distance, radius * 2.0f, t01 * 100.0f);
					}
					return;
				}
			}

			// 0.2.11: the ship HUD's own target list first (the game's measure, every target it tracks).
			{
				static std::vector<HudTarget> hud;
				int                           info = -1, hover = -1;
				if (ReadHudTargets(hud, info, hover)) {
					ApproachPick best{};
					const char*  source = "";
					const auto   consider = [&](int i, const char* a_source) {
						const auto&  t = hud[i];
						ApproachKind kind = ApproachKind::kShip;
						float        t01 = 0.0f;
						if (t.distance > 100000.0f) {  // over 100 km: a planet or moon (ships and stations show within a few km)
							kind = ApproachKind::kPlanet;
							t01 = ApproachT(planets, t.distance / 1000.0f);
						} else {
							// Ship or station: by the name for now (the type is in another HUD list, not read yet).
							static constexpr std::array kStationWords{ "Staryard", "Station", "Outpost", "The Den", "The Eye", "The Key", "Shipyard",
								"Spacedock", "Hub", "Relay", "Satellite", "Platform", "Port" };
							const std::string_view n{ t.name };
							if (std::ranges::any_of(kStationWords, [&](const char* w) { return n.find(w) != std::string_view::npos; })) {
								kind = ApproachKind::kStation;
							}
							t01 = ApproachT(kind == ApproachKind::kStation ? stations : ships, t.distance);
						}
						const bool better = best.kind == ApproachKind::kNone || t01 > best.t || (t01 == best.t && t.distance < best.distance);
						if (better) {
							best = { nullptr, kind, t.distance, 0.0f, t.angle, t01 };
							source = a_source;
						}
						return better;
					};
					static int pickedIndex = -1;
					int        picked = -1;
					if (info >= 0) {
						consider(info, "your selected target");
						picked = info;
					} else {
						for (int i = 0; i < static_cast<int>(hud.size()); ++i) {
							if (!std::isfinite(hud[i].distance) || hud[i].distance < 0.0f || !std::isfinite(hud[i].angle)) {
								continue;  // not a number we understand
							}
							const bool ahead = a.objects == 2 || std::abs(hud[i].angle) <= ships.ahead;
							if (ahead && consider(i, a.objects == 2 ? "the nearest target around you" : "the nearest target ahead")) {
								picked = i;
							}
						}
					}
					if (best.t <= 0.0f) {
						best.t = 0.0f;
					}
					SetApproach(best.t, best.kind);
					{
						std::scoped_lock lock(g_approachTextMutex);
						g_approachText = picked < 0 ? "nothing near" :
						                 std::format("{} ({}) {} - {:.0f}% close-up", static_cast<const char*>(hud[picked].name), KindName(best.kind),
											 best.kind == ApproachKind::kPlanet ? std::format("{:.0f} km", best.distance / 1000.0f) : std::format("{:.0f} m", best.distance), best.t * 100.0f);
					}
					// The log: the list once, then the pick when it changes (and every 5 s while blending).
					static bool listed = false;
					static auto nextLog = Clock::now();
					static float lastT = -1.0f;
					const auto now = Clock::now();
					if (!listed && !hud.empty()) {
						listed = true;
						std::string list;
						for (std::size_t i = 0; i < hud.size() && i < 12; ++i) {
							list += std::format("{}'{}' {:.0f} m, {:.0f} deg", i ? "; " : "", static_cast<const char*>(hud[i].name), hud[i].distance, hud[i].angle);
						}
						REX::INFO("HUD targets: {} tracked (selected #{}, under the crosshair #{}): {}", hud.size(), info, hover, list);
					}
					if (picked != pickedIndex || (now >= nextLog && std::abs(best.t - lastT) > 0.05f)) {
						nextLog = now + 5s;
						pickedIndex = picked;
						lastT = best.t;
						if (picked >= 0) {
							REX::INFO("Approach: {} '{}' ({}, by its name) {:.0f} m away, {:.0f} degrees off the crosshair - {:.0f}% of the way to the close-up camera",
								source, static_cast<const char*>(hud[picked].name), KindName(best.kind), best.distance, best.angle, best.t * 100.0f);
						} else {
							REX::INFO("Approach: no HUD target {} ({} tracked); the camera's own numbers", a.objects == 2 ? "around you" : "ahead", hud.size());
						}
					}
					return;
				}
			}

			// The old search (0.2.8-0.2.10): the cell's list held only your ship and the scene gave
			// nothing; CCC SF crashed on load reading cells' references. Experimental, off by default.
			if (!a.searchObjects) {
				if (g_approachT.load(std::memory_order_relaxed) != 0.0f) {
					SetApproach(0.0f, ApproachKind::kNone);
				}
				std::scoped_lock lock(g_approachTextMutex);
				g_approachText = "nothing ahead";
				return;
			}
			if (g_cellOffset < 0 && !FindCellOffset(a_ship)) {
				if (!g_layoutLogged) {
					g_layoutLogged = true;
					REX::WARN("Approach: couldn't find your ship's cell in its reference (looked at +0x40 to +0x180); the approach camera can't see anything");
				}
				return;
			}
			void* cell = CellOf(a_ship);
			auto  shipBase = a_ship->GetBaseObject();
			if (!cell || !shipBase) {
				return;
			}
			static void* listCell = nullptr;
			if (cell != listCell) {
				listCell = cell;
				const auto before = g_listOffset;
				if (!FindListOffset(cell, a_ship)) {
					g_listOffset = before;  // keep the one found before, if any
				}
				REX::INFO("Approach: a reference's cell at +0x{:X} (CommonLibSF: +0xB0); the cell's references at {} (CommonLibSF: +0x80)",
					g_cellOffset, g_listOffset >= 0 ? std::format("+0x{:X}", g_listOffset) : std::string{ "not found (no array there holds your ship)" });
			}
			const auto shipBaseType = static_cast<std::uint8_t>(shipBase->GetFormType());

			static std::array<RE::TESObjectREFR*, 4096> refs{};
			std::size_t       n = CollectRefs(cell, refs.data(), refs.size());
			const std::size_t fromCell = n;
			int               sceneNodes = 0;
			if (!g_nodeRefSearched) {
				auto* you = RE::PlayerCharacter::GetSingleton();
				FindNodeRefOffset(a_shipRoot, a_ship, Root3D(you), you);
			}
			RE::NiAVObject* sceneRoot = a_shipRoot->parent;
			if (g_nodeRefOffset >= 0 && sceneRoot) {
				std::size_t m = n;
				GatherScene(sceneRoot, 0, refs.data(), m, refs.size(), sceneNodes);
				if (sceneRoot->parent) {  // and the level above (other kinds of object may hang there)
					GatherScene(sceneRoot->parent, 1, refs.data(), m, refs.size(), sceneNodes);
				}
				// Each reference once.
				std::sort(refs.begin(), refs.begin() + m);
				n = static_cast<std::size_t>(std::unique(refs.begin(), refs.begin() + m) - refs.begin());
			}

			const RE::NiPoint3 shipAt = a_shipRoot->world.translate;
			const RE::NiPoint3 forward = Mul(Forward(a_cameraRoot->world.rotate), g_forwardSign.load(std::memory_order_relaxed));
			const float        cosAhead = std::cos(ships.ahead * std::numbers::pi_v<float> / 180.0f);
			auto*              player = RE::PlayerCharacter::GetSingleton();

			ApproachPick best{};
			int counts[3]{};
			for (std::size_t i = 0; i < n; ++i) {
				auto* ref = refs[i];
				if (!ref || ref == a_ship || ref == player || ref->IsDisabled() || ref->IsDeleted() || ref->GetFormType() != RE::FormType::kREFR) {
					continue;
				}
				auto* base = ref->data.objectReference.get();
				auto* obj = Root3D(ref);
				if (!base || !obj || obj == a_shipRoot) {
					continue;
				}
				RE::NiPoint3 centre = obj->worldBound.center;
				float        radius = obj->worldBound.radius;
				if (!(radius > 0.0f && radius < 50000.0f) || !Finite(centre)) {
					centre = obj->world.translate;
					radius = 0.0f;
				}
				ApproachKind kind = ApproachKind::kNone;
				if (static_cast<std::uint8_t>(base->GetFormType()) == shipBaseType) {
					kind = ApproachKind::kShip;
					++counts[0];
				} else if (radius >= a.minStructureRadius) {
					kind = ApproachKind::kStation;
					++counts[1];
				} else {
					++counts[2];
					continue;
				}
				const auto  to = Sub(centre, shipAt);
				const float centreDistance = Length(to);
				if (!std::isfinite(centreDistance) || centreDistance < 0.01f) {
					continue;
				}
				const float cosA = Dot(to, forward) / centreDistance;
				if (a.objects != 2 && cosA < cosAhead && centreDistance > radius) {
					continue;  // not ahead (unless you're inside its bounds)
				}
				const float distance = std::max(0.0f, centreDistance - radius);
				const float t = ApproachT(kind == ApproachKind::kShip ? ships : stations, distance);
				if (t > best.t || (t == best.t && best.ref && distance < best.distance) || (!best.ref && t > 0.0f)) {
					best = { ref, kind, distance, radius, std::acos(std::clamp(cosA, -1.0f, 1.0f)) * 180.0f / std::numbers::pi_v<float>, t };
				}
			}
			if (best.t <= 0.0f) {
				best = {};
			}
			SetApproach(best.t, best.kind);
			{
				std::scoped_lock lock(g_approachTextMutex);
				g_approachText = ApproachText(best);
			}

			const auto now = Clock::now();
			static auto       nextCount = Clock::now();
			static std::size_t lastCount = 0;
			if (n != lastCount && now >= nextCount) {
				nextCount = now + 10s;
				lastCount = n;
				REX::INFO("Approach: {} object(s) around: {} from the cell's list, {} from the scene ({} model(s) under your ship's {} '{}'): {} ship(s), {} station(s) or structure(s), {} smaller left out",
					n, fromCell, n - std::min(n, fromCell), sceneNodes, sceneRoot ? ClassName(sceneRoot) : "nothing", sceneRoot ? sceneRoot->name.c_str() : "", counts[0], counts[1], counts[2]);
			}
			if (cell != lastCell) {
				lastCell = cell;
				const bool foundShip = std::find(refs.begin(), refs.begin() + n, a_ship) != refs.begin() + n;
				REX::INFO("Approach: your ship ({}) {} in its cell's list", ClassName(a_ship), foundShip ? "is" : "isn't (the list may not be what it seems)");
				REX::INFO("Approach: this space has {} reference(s): {} ship(s) (your ship's base is form type 0x{:02X}, a {}), {} station(s) or structure(s), {} smaller object(s) left out",
					n, counts[0], shipBaseType, ClassName(shipBase.get()), counts[1], counts[2]);
			}
			const bool changed = best.ref != last.ref;
			if (changed || (best.ref && now >= nextLog && std::abs(best.t - last.t) > 0.05f)) {
				nextLog = now + 5s;
				if (best.ref) {
					auto* base = best.ref->data.objectReference.get();
					REX::INFO("Approach: {} {:08X} (base {:08X}, form type 0x{:02X}, {}) {:.0f} m away ({:.0f} m across), {:.0f} degrees off ahead - {:.0f}% of the way to the close-up camera",
						KindName(best.kind), best.ref->GetFormID(), base ? base->GetFormID() : 0, base ? static_cast<std::uint8_t>(base->GetFormType()) : 0,
						ClassName(base), best.distance, best.radius * 2.0f, best.angle, best.t * 100.0f);
				} else if (changed) {
					REX::INFO("Approach: nothing within range {}; the camera's own numbers", a.objects == 2 ? "around you" : "ahead");
				}
				last = best;
			}
		}

		std::uint32_t g_signVotes = 0;

		// ---- the experimental lens route: the value handed to the camera's set-FOV (0.2.1) ----
		// The player camera's set-FOV (Address Library 113443; writes PlayerCamera +0x280 and the
		// render frustum) is called from three places (Cinematic Conversation Camera SF, 1.16.244):
		// the camera's lens update (64682 +0xF43) and two others (113316 +0x1FD, 113488 +0x498).
		// Cinematic Conversation Camera SF changes the value at the same three calls during
		// conversations; this one chains onto whatever is there (that mod's hook or the game's
		// call) and changes it only while you fly in third person with the route on. Whether any of
		// the three runs in flight is unknown: the log counts them.
		std::atomic<float> g_setFovZoom{ 1.0f };  // the eased zoom to put on (1: leave it)

		struct SetFovCaller
		{
			const char*                name;
			std::uint64_t              id;
			std::size_t                offset;
			std::uintptr_t             original{ 0 };
			std::atomic<std::uint32_t> calls{ 0 };
			std::atomic<float>         asked{ 0.0f };
			std::atomic<float>         given{ 0.0f };
		};
		SetFovCaller g_setFov[3]{
			{ "the camera's lens update", 64682, 0xF43 },
			{ "the second caller", 113316, 0x1FD },
			{ "the third caller", 113488, 0x498 },
		};

		float NarrowerLens(float a_degrees, float a_zoom);

		template <int I>
		void SetFovThunk(void* a_camera, float a_fov)
		{
			auto&       c = g_setFov[I];
			const float zoom = g_setFovZoom.load(std::memory_order_relaxed);
			float       fov = a_fov;
			if (zoom > 1.001f && a_fov > 1.0f && a_fov < 179.0f) {
				fov = NarrowerLens(a_fov, zoom);
				c.calls.fetch_add(1, std::memory_order_relaxed);
				c.asked.store(a_fov, std::memory_order_relaxed);
				c.given.store(fov, std::memory_order_relaxed);
			}
			reinterpret_cast<void (*)(void*, float)>(c.original)(a_camera, fov);
		}

		std::uint8_t ReadByte(std::uintptr_t a_at)
		{
			__try {
				return *reinterpret_cast<const std::uint8_t*>(a_at);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return 0;
			}
		}

		// ---- settings that follow the zoom: sensitivity (0.2.2) and turning (0.2.4) ----
		// At zoom z the picture shows 1/z of the view, so the same stick or mouse movement, and the
		// same turn, sweeps across the screen z times as fast. The game settings named in the INI are
		// multiplied by z^-p while active (p 1: your usual speed on screen), put back after.
		struct ScaledSetting
		{
			std::string  key;
			RE::Setting* setting{ nullptr };
			float        original{ 0.0f };
		};
		struct FollowGroup
		{
			const char*                label;
			std::vector<ScaledSetting> list;
			bool                       active{ false };
			float                      factor{ 1.0f };
			float                      logged{ 1.0f };
			Clock::time_point          nextLog{};
			std::vector<std::string>   names;
			bool                       loaded{ false };
		};
		FollowGroup g_sensitivity{ "Sensitivity" };
		FollowGroup g_turning{ "Turning" };

		void ApplyFollow(FollowGroup& g, bool a_active, float a_zoom, float a_follow, const std::vector<std::string>& a_names)
		{
			// The list changed (the INI): put back what was changed, find the new ones.
			if (!g.loaded || a_names != g.names) {
				if (g.active) {
					for (auto& s : g.list) {
						s.setting->SetValue<float>(s.original);
					}
					g.active = false;
				}
				g.list.clear();
				g.names = a_names;
				g.loaded = true;
				for (const auto& name : a_names) {
					auto* setting = FindGameSetting(name);
					if (!setting || !setting->Is<float>()) {
						REX::WARN("[{}] {}: the game has no such number setting; skipped", g.label, name);
						continue;
					}
					g.list.push_back({ name, setting, 0.0f });
				}
				REX::INFO("{}: {} of the game's settings follow the zoom", g.label, g.list.size());
			}
			const float factor = std::clamp(std::pow(std::max(a_zoom, 1.0f), -a_follow), 0.05f, 1.0f);
			const bool  on = a_active && factor < 0.999f && !g.list.empty();
			if (on && !g.active) {
				g.active = true;
				std::string list;
				for (auto& s : g.list) {
					s.original = s.setting->GetValue<float>(1.0f);
					list += std::format("{}{} {:.4g}", list.empty() ? "" : ", ", s.key, s.original);
				}
				g.factor = 0.0f;
				g.logged = 1.0f;
				REX::INFO("{} follows the zoom: {}", g.label, list);
			}
			if (on && std::abs(factor - g.factor) > 0.002f) {
				g.factor = factor;
				for (auto& s : g.list) {
					s.setting->SetValue<float>(s.original * factor);
				}
				if (std::abs(factor - g.logged) > 0.05f && Clock::now() >= g.nextLog) {
					g.logged = factor;
					g.nextLog = Clock::now() + 2s;
					std::string list;
					for (auto& s : g.list) {
						list += std::format("{}{} {:.4g}", list.empty() ? "" : ", ", s.key, s.setting->GetValue<float>(0.0f));
					}
					REX::INFO("{} x{:.2f} at zoom x{:.2f}: {}", g.label, factor, a_zoom, list);
				}
			} else if (!on && g.active) {
				for (auto& s : g.list) {
					s.setting->SetValue<float>(s.original);
				}
				g.active = false;
				g.factor = 1.0f;
				REX::INFO("{} back to the game's", g.label);
			}
		}

		// ---- on-screen messages (0.2.5, bShowMessages): what the mod is doing ----
		// The game's own notification, once the zoom has settled after a change of view, combat or
		// settings, and only when it says something new.
		void ShowMessage(const std::string& a_text)
		{
			if (auto* source = RE::ShowHUDMessageEvent::GetEventSource()) {
				RE::ShowHUDMessageEvent event{ RE::BSFixedString{ a_text.c_str() }, RE::BSFixedString{ "" }, false, false };
				source->Notify(event);
			}
		}

		// A setting's short name for the messages.
		std::string ShortName(const std::string& a_key)
		{
			static const std::pair<std::string_view, std::string_view> names[] = {
				{ "fSpaceshipMaxAngularVelocityScale", "max turn rate" },
				{ "fMaxDesiredRotationDeltaDeg:Spaceship", "turn step" },
				{ "fMouseHeadingSensitivity:Controls", "mouse" },
				{ "fGamepadHeadingSensitivity:Controls", "controller" },
				{ "fShipReticleMovementSensitivity:Controls", "reticle" },
				{ "fLookSpeedYaw:Controls", "look yaw" },
				{ "fLookSpeedPitch:Controls", "look pitch" },
			};
			for (const auto& [key, name] : names) {
				if (a_key == key) {
					return std::string{ name };
				}
			}
			std::string name = a_key.substr(0, a_key.find(':'));
			return name.size() > 1 && name[0] == 'f' ? name.substr(1) : name;
		}

		// "x0.25 - mouse 0.00488 [0.0195], controller 0.178 [0.711]" (in use [the game's]) or "the game's".
		std::string FollowText(const FollowGroup& g)
		{
			if (!g.active) {
				return "the game's";
			}
			std::string text = std::format("x{:.2f} -", g.factor);
			bool        first = true;
			for (const auto& s : g.list) {
				text += std::format("{} {} {:.3g} [{:.3g}]", first ? "" : ",", ShortName(s.key), s.setting->GetValue<float>(0.0f), s.original);
				first = false;
			}
			return text;
		}

		void UpdateMessage(bool a_show, bool a_stay, bool a_lensView, int a_view, bool a_combat, bool a_cruise, float a_targetZoom)
		{
			static std::string       shown;
			static Clock::time_point settledSince{};
			static bool              settling = false;
			static Clock::time_point lastShown{};
			if (!a_show || !a_lensView) {
				settling = false;
				Hud::SetStatus({});
				return;
			}
			const float zoom = g_zoomNow.load(std::memory_order_relaxed);
			const float planets = g_distanceNow.load(std::memory_order_relaxed);
			const auto  now = Clock::now();
			const char* view = a_view == static_cast<int>(View::kFarTravel) ? "far travel" : "flight";
			const char* mode = a_combat ? " in combat" : a_cruise ? " in cruise mode" : "";
			std::string text;
			if (zoom < 1.01f && planets < 1.01f) {
				text = std::format("Planets, not Balls: {}{} - the game's camera", view, mode);
			} else {
				text = std::format("Planets, not Balls: {}{} - zoom x{:.1f}, planets x{:.1f}", view, mode, zoom, planets);
			}
			// 0.2.5: each setting's value in use and [the game's own].
			const std::string turning = std::format("Turning: {}", FollowText(g_turning));
			const std::string sensitivity = std::format("Sensitivity: {}", FollowText(g_sensitivity));
			// Kept on screen (bMessagesStay): live, as the values ease.
			const bool stay = a_stay && Hud::CanShow();
			std::vector<std::string> lines{ text, turning, sensitivity };
			if (Settings::Get().approach.enabled && a_view == static_cast<int>(View::kFlight) && !a_combat) {
				std::scoped_lock lock(g_approachTextMutex);
				if (!g_approachText.empty()) {
					lines.push_back("Approach: " + g_approachText);
				}
				if (const auto look = Look::Status(); !look.empty()) {
					lines.push_back("Planet look: " + look);
				}
			}
			Hud::SetStatus(stay ? lines : std::vector<std::string>{});

			// The log, and the notifications: once the zoom has settled, when something changed.
			if (std::abs(zoom - a_targetZoom) > 0.02f * a_targetZoom) {
				settling = false;
				return;
			}
			if (!settling) {
				settling = true;
				settledSince = now;
			}
			if (now - settledSince < 500ms || now - lastShown < 3s) {
				return;
			}
			// 0.2.6: compared by the view and the two multipliers, not the live values (0.2.5 sent the
			// three notifications again every 3 s as the values wobbled in the last digit).
			const std::string key = std::format("{}|{}|{}", text, g_turning.active ? std::format("{:.2f}", g_turning.factor) : "-",
				g_sensitivity.active ? std::format("{:.2f}", g_sensitivity.factor) : "-");
			if (key != shown) {
				shown = key;
				lastShown = now;
				for (const std::string* line : std::array<const std::string*, 3>{ &text, &turning, &sensitivity }) {
					REX::INFO("On screen: {}", *line);
					if (!stay) {
						ShowMessage(*line);
					}
				}
				// The first notification teaches the status its look (then it stays on screen).
				if (!stay && a_stay) {
					Hud::Probe(text);
				}
			}
		}

		// 0.2.6: SFSE runs the per-frame task on whichever thread drains its queue: sometimes the
		// main thread, often a job thread (0.2.5's log: "On screen" from many threads). The game's
		// UI (menus, notifications, Scaleform) is only touched on ticks on the main thread; the
		// 0.2.5 test crashed in the renderer after notifications were sent from job threads.
		DWORD g_mainThreadId = 0;
		bool  OnMainThread() { return g_mainThreadId != 0 && ::GetCurrentThreadId() == g_mainThreadId; }
		std::atomic_bool g_menuOpen{ false };  // last seen on the main thread

		bool SettingsMenuOpen()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				return false;
			}
			static const RE::BSFixedString names[] = { "PauseMenu", "SettingsMenu", "MainMenu" };
			for (const auto& name : names) {
				if (ui->IsMenuOpen(name)) {
					return true;
				}
			}
			return false;
		}

		// ---- the lens, through the game's own third-person ship lens (0.2.1) ----
		// 0.2.0 narrowed the render camera's frustum after the flight camera's update, but the game
		// sets it again later in the frame: the 0.2.0 clip showed no zoom at all. The game's ship
		// lens is a Prefs setting (fTPShipFOV:Camera, 90 by default, 70-110 on the settings page);
		// while you fly in third person it's set to the narrower lens, its INI floor
		// (fTPShipFOVMin:Display) lowered to allow it, and both are put back as you leave.
		struct Lens
		{
			RE::Setting* fov{ nullptr };
			RE::Setting* floor{ nullptr };
			bool         active{ false };
			float        original{ 90.0f };
			float        originalFloor{ 70.0f };
			float        written{ 0.0f };
			bool         missingLogged{ false };
		};
		Lens g_lens;

		float NarrowerLens(float a_degrees, float a_zoom)
		{
			constexpr float kDeg = std::numbers::pi_v<float> / 180.0f;
			return 2.0f * std::atan(std::tan(a_degrees * 0.5f * kDeg) / std::max(a_zoom, 0.01f)) / kDeg;
		}

		void ApplyLens(bool a_active, float a_zoom)
		{
			if (!g_lens.fov) {
				if (auto* prefs = RE::INIPrefSettingCollection::GetSingleton()) {
					g_lens.fov = prefs->GetSetting("fTPShipFOV:Camera");
				}
				if (auto* ini = RE::INISettingCollection::GetSingleton()) {
					g_lens.floor = ini->GetSetting("fTPShipFOVMin:Display");
				}
				if (!g_lens.fov) {
					if (!g_lens.missingLogged && a_active) {
						g_lens.missingLogged = true;
						REX::WARN("The game's ship lens setting (fTPShipFOV:Camera) wasn't found: no zoom");
					}
					return;
				}
			}
			if (a_active && !g_lens.active) {
				g_lens.active = true;
				g_lens.original = g_lens.fov->GetValue<float>(90.0f);
				g_lens.originalFloor = g_lens.floor ? g_lens.floor->GetValue<float>(70.0f) : 70.0f;
				if (g_lens.floor) {
					g_lens.floor->SetValue<float>(1.0f);
				}
				g_lens.written = 0.0f;
				REX::INFO("Zoom: the game's ship lens {:.1f} degrees, narrowed to {:.1f} at x{:.2f} (eased in)", g_lens.original,
					NarrowerLens(g_lens.original, a_zoom), a_zoom);
			}
			if (g_lens.active && a_active) {
				const float lens = NarrowerLens(g_lens.original, a_zoom);
				if (std::abs(lens - g_lens.written) > 0.05f) {
					g_lens.fov->SetValue<float>(lens);
					g_lens.written = lens;
				}
			} else if (g_lens.active && !a_active) {
				g_lens.fov->SetValue<float>(g_lens.original);
				if (g_lens.floor) {
					g_lens.floor->SetValue<float>(g_lens.originalFloor);
				}
				g_lens.active = false;
				REX::INFO("Zoom off: the game's ship lens back to {:.1f} degrees", g_lens.original);
			}
		}
	}

	void InstallSetFovHooks()
	{
		const auto setFov = REL::ID(113443).address();
		const auto hook = [&]<int I>() {
			auto&      c = g_setFov[I];
			const auto site = REL::ID(c.id).address() + c.offset;
			if (ReadByte(site) != 0xE8) {
				REX::WARN("Experimental zoom: {} isn't a call here (another game version or mod?); left alone", c.name);
				return;
			}
			const auto current = site + 5 + *reinterpret_cast<const std::int32_t*>(site + 1);
			c.original = REL::GetTrampoline().write_call<5>(site, &SetFovThunk<I>);
			REX::INFO("Experimental zoom: hooked {} (it called {})", c.name, current == setFov ? "the game's set-FOV" : "another mod's hook, kept in the chain");
		};
		hook.template operator()<0>();
		hook.template operator()<1>();
		hook.template operator()<2>();
	}

	bool Install()
	{
		int installed = 0;
		const auto enable = [&](auto& a_hook, const char* a_what) {
			if (a_hook.Enable()) {
				++installed;
				REX::INFO("Hooked the {} camera", a_what);
			} else {
				REX::WARN("Could not hook the {} camera", a_what);
			}
		};
		enable(UpdateHook<View::kFlight>::Hook, "flight");
		enable(UpdateHook<View::kAction>::Hook, "ship cinematic");
		enable(UpdateHook<View::kFarTravel>::Hook, "far travel");
		return installed > 0;
	}

	void SetMainThread()
	{
		g_mainThreadId = ::GetCurrentThreadId();
	}

	void MainThreadFrame()
	{
		// The INI is read again when it changes (the settings page writes the _user.ini). Overrides
		// of the game's settings are put back, then applied again from the new list.
		static auto nextCheck = Clock::now();
		if (Clock::now() >= nextCheck) {
			nextCheck = Clock::now() + 500ms;
			if (Settings::Get().ReloadIfChanged()) {
				ApplyOverrides(false);  // from what was applied (kept apart from the settings); again below from the new list
			}
		}
		const auto& s = Settings::Get();
		auto*       player = RE::PlayerCharacter::GetSingleton();
		auto*       camera = RE::PlayerCamera::GetSingleton();
		auto*       root = camera ? camera->cameraRoot.get() : nullptr;

		const auto now = Clock::now();
		const auto lastTicks = g_lastFrame.load(std::memory_order_relaxed);
		const auto last = Clock::time_point(Clock::duration(lastTicks));
		// 0.2.7: a ship view has ended when it missed several of these per-frame ticks, not after
		// 150 ms alone: a hitch (a cruise arrival, a load) stops both, and 0.2.6 gave the camera
		// back during one and then eased the zoom in again from x1 (a visible pop).
		static std::int64_t seenTicks = 0;
		static int          missed = 0;
		missed = lastTicks != seenTicks ? 0 : missed + 1;
		seenTicks = lastTicks;
		const bool shipViewRunning = missed < 4 || now - last < 150ms;
		// 0.2.15: the camera is given back only after the ship views have been gone for a while
		// (0.2.14's test: leaving cruise mode, the game's ship view stopped for a moment, the lens
		// went back to 90 degrees and the zoom eased in again from x1: a jump, then a swing back).
		static auto lastRunning = now;
		if (shipViewRunning) {
			lastRunning = now;
		}
		const bool shipViewRecent = shipViewRunning || now - lastRunning < std::chrono::duration<float>(s.viewGraceSeconds);

		// Your ship and the camera, measured for the camera hooks.
		RE::NiAVObject* shipRoot = nullptr;
		if (player && root && shipViewRunning) {
			auto* ship = player->GetSpaceship();
			shipRoot = Root3D(ship);
			auto* you = Root3D(player);
			const bool cockpit = you && Length(Sub(you->world.translate, root->world.translate)) < s.cockpitRadius;
			g_inCockpit.store(cockpit, std::memory_order_relaxed);
			if (shipRoot) {
				// The ship's own origin (0.2.1: its world bound came out as 0 m, or 2,119 m during a boost,
				// with a centre to match; the origin is steady).
				const auto& bound = shipRoot->worldBound;
				const auto  toShip = Sub(shipRoot->world.translate, root->world.translate);
				const float distance = Length(toShip);
				if (std::isfinite(distance)) {
					g_shipDistance.store(distance, std::memory_order_relaxed);
					g_shipRadius.store(bound.radius, std::memory_order_relaxed);
				}
				// Which way the camera root's "forward" row points: towards the ship, in third-person
				// flight only (0.2.1: in the cockpit the ship's origin is behind you, which flipped it,
				// and back in third person the picture was pushed forward until it flipped back).
				const bool thirdPersonFlight = !cockpit && g_activeView.load(std::memory_order_relaxed) == static_cast<int>(View::kFlight);
				// Your usual distance: down at once, up over about a minute and a half (0.2.5: was
				// 10 s; after a Seamless Grav Jumps jump the game's camera stayed at 148 m for 10 s
				// and more, and the usual distance had followed it to 142 m: a tiny ship). Third-person
				// flight only (0.2.5: a landing cinematic's camera at 11 m had pulled it down to 11 m).
				// 0.2.7: the usual distance is set once the game's camera has settled (half a second
				// at 20-300 m), then follows only samples near it (0.6-1.6x), over a few seconds, so a
				// boost, a grav jump or a cinematic doesn't move it. 0.2.5's "down at once, up over
				// 90 s" started low as the camera eased in after loading (24 m against 61 m) and
				// crept up for a minute and a half. Far from it for 20 s (another ship): set again.
				const float usual = g_normalDistance.load(std::memory_order_relaxed);
				static int   settling = 0;
				static float outside = 0.0f;
				bool         nearUsual = false;
				if (thirdPersonFlight && std::isfinite(distance)) {
					if (usual <= 0.0f) {
						settling = distance > 20.0f && distance < 300.0f ? settling + 1 : 0;
						if (settling >= 30) {
							g_normalDistance.store(distance, std::memory_order_relaxed);
							REX::INFO("Your usual camera distance: {:.1f} m", distance);
						}
					} else if (distance > usual * 0.6f && distance < usual * 1.6f) {
						nearUsual = true;
						outside = 0.0f;
						g_normalDistance.store(usual + (distance - usual) * 0.005f, std::memory_order_relaxed);
					} else if (distance > 20.0f && distance < 300.0f) {
						outside += 1.0f / 60.0f;
						if (outside > 20.0f) {
							outside = 0.0f;
							g_normalDistance.store(distance, std::memory_order_relaxed);
							REX::INFO("Your usual camera distance: {:.1f} m (was {:.1f} m for 20 s and more)", distance, usual);
						}
					}
				}
				// The forward row's sign: voted only at the usual distance (0.2.7: a camera 474 m off
				// after a cruise arrival flipped it, and the picture was pushed forward), 60 frames.
				if (thirdPersonFlight && nearUsual) {
					const float d = Dot(Forward(root->world.rotate), toShip) / distance;
					const float sign = g_forwardSign.load(std::memory_order_relaxed);
					if (d * sign < -0.5f) {
						if (++g_signVotes >= 60) {
							g_forwardSign.store(-sign, std::memory_order_relaxed);
							g_signVotes = 0;
							REX::INFO("The flight camera looks along its root's {}row 1; pulling back that way", sign > 0.0f ? "-" : "+");
						}
					} else {
						g_signVotes = 0;
					}
				}
			}
		}

		// Approach (0.2.8): a few times a second while you fly in third person.
		{
			static int tick = 0;
			const bool flyingNow = shipRoot && root && !g_inCockpit.load(std::memory_order_relaxed) &&
			                       g_activeView.load(std::memory_order_relaxed) == static_cast<int>(View::kFlight);
			if (!flyingNow) {
				ScanApproach(nullptr, nullptr, nullptr, false);
			} else if (OnMainThread() && ++tick >= 3) {  // main thread only: the cell's list can change under other threads
				tick = 0;
				ScanApproach(player->GetSpaceship(), shipRoot, root, s.enabled);
			}
		}

		// 0.4.0, experimental: the planet look (a photo mode filter) follows the planet approach.
		{
			static auto lastLook = now;
			const float seconds = std::clamp(std::chrono::duration<float>(now - lastLook).count(), 0.0f, 0.25f);
			lastLook = now;
			const bool planet = shipViewRunning && !g_inCombat.load(std::memory_order_relaxed) && !g_inHail.load(std::memory_order_relaxed) &&
			                    g_approachKind.load(std::memory_order_relaxed) == static_cast<int>(ApproachKind::kPlanet);
			Look::Frame(planet ? g_approachT.load(std::memory_order_relaxed) : 0.0f, seconds);
		}

		// In combat: the game's own check (Actor::IsInCombat is vtable +0xB58 in 1.16.244, not where
		// CommonLibSF puts it; found for Cinematic Conversation Camera SF).
		if (player && shipViewRunning) {
			const auto* vtable = *reinterpret_cast<const std::uintptr_t* const*>(player);
			const bool  combat = reinterpret_cast<bool (*)(RE::Actor*)>(vtable[0xB58 / sizeof(std::uintptr_t)])(player);
			if (combat != g_inCombat.exchange(combat, std::memory_order_relaxed)) {
				REX::INFO("You're {} combat", combat ? "in" : "out of");
			}
			const auto* flag = CruiseFlag();
			const bool  cruise = flag && *flag != 0;
			if (cruise != g_inCruise.exchange(cruise, std::memory_order_relaxed)) {
				REX::INFO("Cruise mode {}", cruise ? "on" : "off");
			}
		}

		// A ship view that ended: the camera goes back to the game before the next view draws.
		if (!shipViewRecent) {
			std::lock_guard lock(g_mutex);
			if (g_own.owned) {
				RestoreLocked("left the ship views");
			}
		}

		const bool flyingThirdPerson = shipViewRunning && g_activeView.load(std::memory_order_relaxed) == static_cast<int>(View::kFlight) &&
		                               !g_inCockpit.load(std::memory_order_relaxed);
		ScaleShip(shipRoot, s.enabled && flyingThirdPerson && std::abs(s.shipModelScale - 1.0f) > 0.001f, s.shipModelScale);

		// The zoom, in third-person flight and far travel.
		const int  activeView = g_activeView.load(std::memory_order_relaxed);
		const bool lensView = shipViewRecent && !g_inCockpit.load(std::memory_order_relaxed) &&
		                      (activeView == static_cast<int>(View::kFlight) || activeView == static_cast<int>(View::kFarTravel));
		const float zoom = g_zoomNow.load(std::memory_order_relaxed);
		const bool  zooming = s.enabled && lensView && zoom > 1.001f;
		ApplyLens(zooming && !s.zoomThroughSetFov, zoom);
		g_setFovZoom.store(zooming && s.zoomThroughSetFov ? zoom * s.setFovExtra : 1.0f, std::memory_order_relaxed);
		// Some of these are the player's own settings (StarfieldPrefs.ini). The game writes them when
		// a settings page closes, so they are put back whenever the pause or main menu is open.
		const bool mainThread = OnMainThread();
		if (mainThread) {
			g_menuOpen.store(SettingsMenuOpen(), std::memory_order_relaxed);
			// 0.3.0: a hail is a conversation (the dialogue menu) while you're in a ship view.
			static const RE::BSFixedString kDialogue{ "DialogueMenu" };
			auto*      ui = RE::UI::GetSingleton();
			const bool hail = ui && ui->IsMenuOpen(kDialogue) && g_activeView.load(std::memory_order_relaxed) >= 0 && !g_inCockpit.load(std::memory_order_relaxed);
			if (hail != g_inHail.exchange(hail, std::memory_order_relaxed)) {
				REX::INFO("Hail: a conversation {} in a ship view{}", hail ? "opened" : "closed",
					hail ? (Settings::Get().hailsLeaveToGame ? " - the game's own framing until it ends" : " - your flight camera stays") : "");
			}
		}
		const bool menu = g_menuOpen.load(std::memory_order_relaxed);
		ApplyFollow(g_sensitivity, zooming && !menu, zoom, s.sensitivityFollowsZoom, s.sensitivitySettings);
		// Turning: never in combat (combat turning and its perks stay the game's).
		ApplyFollow(g_turning, zooming && !menu && !g_inCombat.load(std::memory_order_relaxed), zoom, s.turningFollowsZoom, s.turningSettings);

		{
			const bool combat = g_inCombat.load(std::memory_order_relaxed) && s.combat.enabled;
			const bool cruise = !combat && g_inCruise.load(std::memory_order_relaxed) && s.cruise.enabled && activeView == static_cast<int>(View::kFlight);
			const auto& vs = s.views[std::clamp(activeView, 0, 2)];
			const float targetZoom = !s.enabled || !vs.enabled ? 1.0f : g_targetZoom.load(std::memory_order_relaxed);
			// Only while you fly: third-person flight (not the cockpit, far travel, cinematics or menus).
			const bool flying = lensView && activeView == static_cast<int>(View::kFlight);
			if (mainThread) {
				UpdateMessage(s.showMessages && !menu, s.messagesStay, flying, activeView, combat, g_inCruise.load(std::memory_order_relaxed), targetZoom);
				static auto lastHud = Clock::now();
				const auto  nowHud = Clock::now();
				Hud::Update(std::clamp(std::chrono::duration<float>(nowHud - lastHud).count(), 0.0f, 0.1f));
				if (flying && s.logShipHud) {
					Hud::LogShipHudTexts();
				}
				lastHud = nowHud;
			}
		}

		// The experimental route's report, every 5 seconds while it's zooming: which of the three
		// calls ran, and the lens asked and given.
		static auto nextReport = Clock::now();
		if (zooming && s.zoomThroughSetFov && Clock::now() >= nextReport) {
			nextReport = Clock::now() + 5s;
			std::string report;
			for (auto& c : g_setFov) {
				const auto n = c.calls.exchange(0, std::memory_order_relaxed);
				report += std::format("{}{}: {}", report.empty() ? "" : "; ", c.name, c.original ? std::format("{} calls", n) : std::string{ "not hooked" });
				if (n > 0) {
					report += std::format(" ({:.1f} -> {:.1f} degrees)", c.asked.load(std::memory_order_relaxed), c.given.load(std::memory_order_relaxed));
				}
			}
			REX::INFO("Experimental zoom x{:.2f}, the last 5 s: {}", zoom, report);
		}
		ApplyOverrides(s.enabled && shipViewRunning && !s.gameIni.empty());
	}

	void LogGameSettings()
	{
		static constexpr std::array kWords{ "flight", "ship", "space", "fov", "planet", "celestial", "orbit", "sun", "star", "dock", "land", "takeoff",
			"sensitiv", "heading", "look", "pitch", "yaw", "gamepad", "mouse", "thumbstick", "freecam" };
		const auto matches = [](std::string_view a_key) {
			std::string lower(a_key);
			std::ranges::transform(lower, lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
			return std::ranges::any_of(kWords, [&](const char* w) { return lower.find(w) != std::string::npos; });
		};
		const auto dump = [&](RE::INISettingCollection* a_collection, const char* a_name) {
			if (!a_collection) {
				REX::WARN("{}: not available", a_name);
				return;
			}
			int n = 0;
			for (const auto* setting : a_collection->settings) {
				if (setting && matches(setting->GetKey())) {
					REX::INFO("  {} {} = {}", a_name, setting->GetKey(), ValueText(*setting));
					++n;
				}
			}
			REX::INFO("{}: {} matching setting(s)", a_name, n);
		};
		REX::INFO("Game settings about ships, flight, space and the lens (for [GameIniWhileFlying]):");
		dump(RE::INISettingCollection::GetSingleton(), "INI");
		dump(RE::INIPrefSettingCollection::GetSingleton(), "Prefs");
	}
}
