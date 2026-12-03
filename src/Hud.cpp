#include "Hud.h"

namespace PNB::Hud
{
	namespace
	{
		using Value = RE::Scaleform::GFx::Value;
		using MovieRoot = RE::Scaleform::GFx::ASMovieRootBase;
		using Clock = std::chrono::steady_clock;

		constexpr const char* kMenu = "HUDMessagesMenu";
		constexpr const char* kFieldName = "pnbStatus";

		// ---- Address Library check ----
		// CommonLibSF's Scaleform value functions are looked up by Address Library ID on first use,
		// and a missing ID ends the game with an error box. Check them first.
		struct IddbPeek : REL::IDDB
		{
			static bool Has(std::uint64_t a_id)
			{
				const auto* db = static_cast<const IddbPeek*>(REL::IDDB::GetSingleton());
				if (!db) {
					return false;
				}
				const auto v5 = db->get_id2offset<std::uint32_t>();
				if (!v5.empty()) {
					return a_id < v5.size() && v5[a_id] != 0;
				}
				const auto v0 = db->get_id2offset<REL::IDDB::MAPPING>();
				const auto it = std::lower_bound(v0.begin(), v0.end(), a_id, [](const REL::IDDB::MAPPING& a_m, std::uint64_t a_v) { return a_m.id < a_v; });
				return it != v0.end() && it->id == a_id && it->offset != 0;
			}
		};

		int  g_ready = 0;  // 0 unchecked, 1 yes, -1 no
		bool g_broken = false;
		bool g_fault = false;
		const char* g_faultWhat = "";
		int  g_faults = 0;

		bool CheckReady()
		{
			if (g_ready != 0) {
				return g_ready > 0;
			}
			// ObjectAddRef, ObjectRelease, HasMember, GetMember, SetMember, Invoke; the movie and
			// AS3 movie root vtables, to recognise the objects before using them.
			constexpr std::array<std::uint64_t, 8> ids{ 169745, 169746, 169747, 169748, 169749, 169750, 303817, 305584 };
			for (const auto id : ids) {
				if (!IddbPeek::Has(id)) {
					REX::WARN("HUD: Address Library has no entry {}; the status stays in notifications", id);
					g_ready = -1;
					return false;
				}
			}
			g_ready = 1;
			return true;
		}

		// ---- Fault-guarded Scaleform calls (no objects with destructors in these) ----
		bool SafeGetVariable(MovieRoot* a_root, Value* a_out, const char* a_path)
		{
			if (g_fault) {
				return false;
			}
			__try {
				return a_root->GetVariable(a_out, a_path);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				g_fault = true;
				g_faultWhat = "GetVariable";
				return false;
			}
		}

		bool SafeCreateObject(MovieRoot* a_root, Value* a_out, const char* a_class, const Value* a_args, std::uint32_t a_count)
		{
			if (g_fault) {
				return false;
			}
			__try {
				a_root->CreateObject(a_out, a_class, a_args, a_count);
				return a_out->IsObject();
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				g_fault = true;
				g_faultWhat = "CreateObject";
				return false;
			}
		}

		bool SafeGet(const Value* a_obj, const char* a_name, Value* a_out)
		{
			if (g_fault) {
				return false;
			}
			__try {
				return a_obj->IsObject() && a_obj->GetMember(a_name, a_out);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				g_fault = true;
				g_faultWhat = "GetMember";
				return false;
			}
		}

		bool SafeSet(Value* a_obj, const char* a_name, const Value* a_value)
		{
			if (g_fault) {
				return false;
			}
			__try {
				return a_obj->IsObject() && a_obj->SetMember(a_name, *a_value);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				g_fault = true;
				g_faultWhat = "SetMember";
				return false;
			}
		}

		bool SafeInvoke(Value* a_obj, const char* a_name, Value* a_result, const Value* a_args, std::size_t a_count)
		{
			if (g_fault) {
				return false;
			}
			__try {
				return a_obj->IsObject() && a_obj->Invoke(a_name, a_result, a_args, a_count);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				g_fault = true;
				g_faultWhat = "Invoke";
				return false;
			}
		}

		bool VtableIs(const void* a_object, std::uint64_t a_id)
		{
			std::uintptr_t vtable = 0;
			__try {
				vtable = *static_cast<const std::uintptr_t*>(a_object);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
			return vtable == REL::ID(a_id).address();
		}

		double Number(const Value& a_v, double a_default)
		{
			switch (a_v.GetType()) {
			case Value::ValueType::kNumber:
				return a_v.GetNumber();
			case Value::ValueType::kInt:
				return a_v.GetInt();
			case Value::ValueType::kUInt:
				return a_v.GetUInt();
			default:
				return a_default;
			}
		}

		double Member(const Value& a_obj, const char* a_name, double a_default)
		{
			Value v;
			return SafeGet(&a_obj, a_name, &v) ? Number(v, a_default) : a_default;
		}

		std::string StringMember(const Value& a_obj, const char* a_name)
		{
			Value v;
			if (!SafeGet(&a_obj, a_name, &v) || !v.IsString()) {
				return {};
			}
			const char* s = v.GetString();
			return s ? std::string{ s } : std::string{};
		}

		// ---- The menu's movie, once it has been the same movie for half a second ----
		// (a new movie may still be built on another thread; calling into it then broke
		// Scaleform's state in CCC SF's tests).
		const void*       g_movieSeen = nullptr;
		Clock::time_point g_movieSince{};

		struct MovieRef
		{
			RE::Scaleform::Ptr<RE::Scaleform::GFx::Movie> movie;
			MovieRoot*                                    root{ nullptr };
		};

		std::optional<MovieRef> OpenMovie(const char* a_menu)
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				return std::nullopt;
			}
			const RE::BSFixedString name{ a_menu };
			if (!ui->IsMenuOpen(name)) {
				if (std::strcmp(a_menu, kMenu) == 0) {
					g_movieSeen = nullptr;
				}
				return std::nullopt;
			}
			MovieRef ref;
			ref.movie = ui->GetMenuMovie(name);
			auto* movie = ref.movie.get();
			if (std::strcmp(a_menu, kMenu) == 0) {
				const auto now = Clock::now();
				if (movie != g_movieSeen) {
					g_movieSeen = movie;
					g_movieSince = now;
				}
				if (!movie || now - g_movieSince < 500ms) {
					return std::nullopt;
				}
			}
			if (!movie || !VtableIs(movie, 303817)) {
				return std::nullopt;
			}
			ref.root = movie->asMovieRoot.get();
			if (!ref.root || !VtableIs(ref.root, 305584)) {
				return std::nullopt;
			}
			return ref;
		}

		bool RootObject(MovieRoot* a_root, Value& a_out)
		{
			static std::string chosen;
			if (!chosen.empty()) {
				return SafeGetVariable(a_root, &a_out, chosen.c_str()) && a_out.IsDisplayObject();
			}
			for (const char* path : { "root", "root1", "_root", "stage.getChildAt(0)" }) {
				Value v;
				if (SafeGetVariable(a_root, &v, path) && v.IsDisplayObject()) {
					chosen = path;
					a_out = v;
					return true;
				}
			}
			return false;
		}

		std::string Lower(std::string a_text)
		{
			for (auto& c : a_text) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return a_text;
		}

		// A text field under a_obj whose text contains a_needle (lower case).
		bool FindTextField(const Value& a_obj, const std::string& a_needle, const std::string& a_path, int a_depth, int& a_visited, Value& a_out, std::string& a_found)
		{
			if (++a_visited > 800 || a_depth > 12) {
				return false;
			}
			const std::string text = StringMember(a_obj, "text");
			if (!text.empty() && Lower(text).find(a_needle) != std::string::npos) {
				Value probe;
				if (SafeGet(&a_obj, "textWidth", &probe)) {
					a_out = a_obj;
					a_found = a_path;
					return true;
				}
			}
			const int children = static_cast<int>(Member(a_obj, "numChildren", 0.0));
			for (int i = 0; i < children; ++i) {
				Value index{ static_cast<std::int32_t>(i) };
				Value child;
				if (!SafeInvoke(const_cast<Value*>(&a_obj), "getChildAt", &child, &index, 1) || !child.IsDisplayObject()) {
					continue;
				}
				const std::string name = StringMember(child, "name");
				if (FindTextField(child, a_needle, a_path + "." + (name.empty() ? std::format("[{}]", i) : name), a_depth + 1, a_visited, a_out, a_found)) {
					return true;
				}
			}
			return false;
		}

		struct State
		{
			enum class Look
			{
				kUnknown,
				kProbing,
				kKnown,
				kNone
			} look{ Look::kUnknown };
			std::string probe;
			float       probeAge{ 0.0f };
			float       sinceSearch{ 1.0f };
			std::string font;
			double      size{ 20.0 };
			std::uint32_t color{ 0xFFFFFF };
			bool        bold{ false };
			double      spacing{ 0.0 };
			bool        embed{ true };
			Value       filters;
			bool        haveFilters{ false };

			std::string wanted;  // lines joined
			std::string shown;
			float       alpha{ 0.0f };
		} g;

		bool ReadLook(Value& a_field)
		{
			Value format;
			if (!SafeInvoke(&a_field, "getTextFormat", &format, nullptr, 0) || !format.IsObject()) {
				return false;
			}
			const auto font = StringMember(format, "font");
			if (font.empty()) {
				return false;
			}
			g.font = font;
			g.size = Member(format, "size", g.size);
			g.color = static_cast<std::uint32_t>(Member(format, "color", 0xFFFFFF));
			g.spacing = Member(format, "letterSpacing", 0.0);
			Value bold, embed;
			g.bold = SafeGet(&format, "bold", &bold) && bold.IsBoolean() && bold.GetBoolean();
			g.embed = SafeGet(&a_field, "embedFonts", &embed) && embed.IsBoolean() ? embed.GetBoolean() : true;
			Value filters;
			if (SafeGet(&a_field, "filters", &filters) && filters.IsArray()) {
				g.filters = filters;
				g.haveFilters = true;
			}
			g.look = State::Look::kKnown;
			REX::INFO("HUD: the status on screen takes the notifications' look: font '{}', size {:.0f}, colour {:06X}{}", g.font, g.size, g.color, g.bold ? ", bold" : "");
			return true;
		}

		void Learn(MovieRoot* a_root, Value& a_top, float a_delta)
		{
			g.probeAge += a_delta;
			g.sinceSearch += a_delta;
			if (g.sinceSearch < 0.1f && g.probeAge <= 3.0f) {
				return;
			}
			g.sinceSearch = 0.0f;
			Value       field;
			int         visited = 0;
			std::string path;
			const auto  needle = Lower(g.probe.substr(0, 24));
			bool        found = FindTextField(a_top, needle, kMenu, 0, visited, field, path);
			if (!found) {
				if (const auto hud = OpenMovie("HUDMenu")) {
					Value hudTop;
					int   more = 0;
					found = RootObject(hud->root, hudTop) && FindTextField(hudTop, needle, "HUDMenu", 0, more, field, path);
					visited += more;
				}
			}
			if (found) {
				REX::INFO("HUD: the game's notification is {}", path);
				if (!ReadLook(field)) {
					g.look = State::Look::kNone;
					REX::WARN("HUD: couldn't read the notification's font; the status stays in notifications");
				}
			} else if (g.probeAge > 3.0f) {
				g.look = State::Look::kNone;
				REX::WARN("HUD: couldn't find the notification '{}' ({} elements searched); the status stays in notifications", g.probe.substr(0, 40), visited);
			}
		}

		void Draw(MovieRoot* a_root, Value& a_top, float a_delta)
		{
			Value      field;
			const Value fieldName{ kFieldName };
			const bool have = SafeInvoke(&a_top, "getChildByName", &field, &fieldName, 1) && field.IsDisplayObject();
			if (!have) {
				if (g.wanted.empty()) {
					return;
				}
				if (!SafeCreateObject(a_root, &field, "flash.text.TextField", nullptr, 0)) {
					return;
				}
				const Value no{ false };
				const Value yes{ true };
				const Value embed{ g.embed };
				const Value autoSize{ "left" };
				SafeSet(&field, "name", &fieldName);
				SafeSet(&field, "selectable", &no);
				SafeSet(&field, "mouseEnabled", &no);
				SafeSet(&field, "multiline", &yes);
				SafeSet(&field, "wordWrap", &no);
				SafeSet(&field, "embedFonts", &embed);
				SafeSet(&field, "autoSize", &autoSize);
				if (g.haveFilters) {
					SafeSet(&field, "filters", &g.filters);
				}
				if (!SafeInvoke(&a_top, "addChild", nullptr, &field, 1)) {
					return;
				}
				g.shown.clear();
			}
			double width = 1920.0;
			Value  stage;
			if (SafeGet(&a_top, "stage", &stage) && stage.IsObject()) {
				width = Member(stage, "stageWidth", width);
			}
			if (!g.wanted.empty() && g.wanted != g.shown) {
				g.shown = g.wanted;
				// The notifications' size, a little smaller: lines in a corner (0.2.15: 20% larger than 0.2.14's 0.8).
				const Value args[4]{ Value{ g.font.c_str() }, Value{ (std::max)(12.0, g.size * 0.96) }, Value{ g.color }, Value{ g.bold } };
				Value       format;
				if (SafeCreateObject(a_root, &format, "flash.text.TextFormat", args, 4)) {
					if (g.spacing != 0.0) {
						const Value spacing{ g.spacing };
						SafeSet(&format, "letterSpacing", &spacing);
					}
					const Value right{ "right" };
					SafeSet(&format, "align", &right);
					SafeSet(&field, "defaultTextFormat", &format);
					const Value text{ g.shown.c_str() };
					SafeSet(&field, "text", &text);
					SafeInvoke(&field, "setTextFormat", nullptr, &format, 1);
				}
			}
			const float target = g.wanted.empty() ? 0.0f : 1.0f;
			const float step = a_delta / (target > g.alpha ? 0.2f : 0.5f);
			g.alpha = g.alpha < target ? (std::min)(target, g.alpha + step) : (std::max)(target, g.alpha - step);
			// Top right, in screen pixels turned into the movie's own coordinates.
			const double textWidth = Member(field, "width", 600.0);
			double       x = width - 60.0 - textWidth, y = 24.0;
			{
				const Value args[2]{ Value{ x }, Value{ y } };
				Value       point, local;
				if (SafeCreateObject(a_root, &point, "flash.geom.Point", args, 2) && SafeInvoke(&a_top, "globalToLocal", &local, &point, 1) && local.IsObject()) {
					x = Member(local, "x", x);
					y = Member(local, "y", y);
				}
			}
			const Value vx{ x }, vy{ y }, va{ static_cast<double>(g.alpha) }, vv{ g.alpha > 0.001f };
			SafeSet(&field, "x", &vx);
			SafeSet(&field, "y", &vy);
			SafeSet(&field, "alpha", &va);
			SafeSet(&field, "visible", &vv);
		}
	}

	void SetStatus(const std::vector<std::string>& a_lines)
	{
		std::string text;
		for (const auto& line : a_lines) {
			if (!line.empty()) {
				text += (text.empty() ? "" : "\n") + line;
			}
		}
		g.wanted = std::move(text);
	}

	bool CanShow()
	{
		return g.look == State::Look::kKnown && !g_broken && g_ready > 0;
	}

	bool Probe(const std::string& a_text)
	{
		if (g_broken || g.look == State::Look::kKnown || g.look == State::Look::kNone || !CheckReady()) {
			return false;
		}
		if (g.look == State::Look::kUnknown) {
			g.look = State::Look::kProbing;
			g.probe = a_text;
			g.probeAge = 0.0f;
			g.sinceSearch = 1.0f;
		}
		return true;
	}

	void Update(float a_delta)
	{
		if (g_broken || g_ready <= 0) {
			return;
		}
		const bool probing = g.look == State::Look::kProbing;
		if (!probing && !(g.look == State::Look::kKnown && (!g.wanted.empty() || g.alpha > 0.0f))) {
			return;
		}
		bool reached = false;
		if (const auto ref = OpenMovie(kMenu)) {
			Value top;
			if (RootObject(ref->root, top)) {
				reached = true;
				if (probing) {
					Learn(ref->root, top, a_delta);
				} else {
					Draw(ref->root, top, a_delta);
				}
			}
		}
		// 0.2.6: the 0.2.5 test logged nothing while learning the look; say why after 5 s.
		if (probing && !reached) {
			g.probeAge += a_delta;
			if (g.probeAge > 5.0f) {
				g.look = State::Look::kNone;
				auto*      ui = RE::UI::GetSingleton();
				const bool open = ui && ui->IsMenuOpen(RE::BSFixedString{ kMenu });
				REX::WARN("HUD: couldn't reach {} ({}); the status stays in notifications", kMenu, open ? "open, but its movie or top object isn't usable" : "not open");
			}
		}
		if (g_fault) {
			g_fault = false;
			g_movieSeen = nullptr;
			++g_faults;
			REX::WARN("HUD: a Scaleform call ({}) failed ({} of 3){}", g_faultWhat, g_faults, g_faults >= 3 ? "; the status stays in notifications for this session" : "");
			if (g_faults >= 3) {
				g_broken = true;
			}
		}
	}

	namespace
	{
		void CollectTexts(const Value& a_obj, const std::string& a_path, int a_depth, int& a_visited, std::vector<std::pair<std::string, std::string>>& a_out)
		{
			if (++a_visited > 1500 || a_depth > 14 || g_fault) {
				return;
			}
			Value visible;
			if (SafeGet(&a_obj, "visible", &visible) && visible.IsBoolean() && !visible.GetBoolean()) {
				return;  // hidden: not on screen
			}
			const std::string text = StringMember(a_obj, "text");
			if (!text.empty()) {
				a_out.emplace_back(a_path, text);
			}
			const int children = static_cast<int>(Member(a_obj, "numChildren", 0.0));
			for (int i = 0; i < children && i < 200; ++i) {
				Value index{ static_cast<std::int32_t>(i) };
				Value child;
				if (!SafeInvoke(const_cast<Value*>(&a_obj), "getChildAt", &child, &index, 1) || !child.IsDisplayObject()) {
					continue;
				}
				const std::string name = StringMember(child, "name");
				CollectTexts(child, a_path + "." + (name.empty() ? std::format("[{}]", i) : name), a_depth + 1, a_visited, a_out);
			}
		}
	}

	void LogShipHudTexts()
	{
		static auto next = Clock::now();
		static std::vector<std::pair<std::string, std::string>> last;
		static bool announced = false;
		const auto now = Clock::now();
		static bool stopped = false;
		if (now < next || !CheckReady() || g_broken || stopped || g_fault) {
			return;
		}
		next = now + 2s;
		auto ref = OpenMovie("SpaceshipHudMenu");
		if (!ref) {
			return;
		}
		// The same movie for a few seconds first (a new movie may still be being built).
		static const void* seen = nullptr;
		static auto        since = now;
		if (ref->movie.get() != seen) {
			seen = ref->movie.get();
			since = now;
		}
		if (now - since < 3s) {
			return;
		}
		Value top;
		if (!RootObject(ref->root, top)) {
			return;
		}
		std::vector<std::pair<std::string, std::string>> texts;
		int visited = 0;
		CollectTexts(top, "root", 0, visited, texts);
		if (g_fault) {
			REX::WARN("HUD: reading the ship HUD's text faulted in {}; stopped", g_faultWhat);
			stopped = true;
			g_fault = false;  // the status keeps working
			return;
		}
		if (!announced) {
			announced = true;
			REX::INFO("Ship HUD research: {} text field(s) on screen ({} object(s) looked at); changes are logged every 2 s", texts.size(), visited);
		}
		int logged = 0;
		for (const auto& [path, text] : texts) {
			const auto it = std::ranges::find_if(last, [&](const auto& l) { return l.first == path; });
			if ((it == last.end() || it->second != text) && logged < 40) {
				std::string flat = text;
				std::ranges::replace(flat, '\n', ' ');
				std::ranges::replace(flat, '\r', ' ');
				REX::INFO("Ship HUD: {} = \"{}\"", path, flat.substr(0, 120));
				++logged;
			}
		}
		last = std::move(texts);
	}

	namespace
	{
		// "5614 KM", "0.3 LS", "1.2 AU", "850 M" -> metres; -1 if it isn't a distance.
		float ParseDistance(std::string_view a_text)
		{
			std::string t{ a_text };
			std::erase(t, ',');
			char*        end = nullptr;
			const double v = std::strtod(t.c_str(), &end);
			if (end == t.c_str()) {
				return -1.0f;
			}
			std::string unit{ end };
			std::erase_if(unit, [](char c) { return c == ' '; });
			std::ranges::transform(unit, unit.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
			if (unit == "KM") {
				return static_cast<float>(v * 1000.0);
			}
			if (unit == "M") {
				return static_cast<float>(v);
			}
			if (unit == "LS") {
				return static_cast<float>(v * 299792458.0);
			}
			if (unit == "AU") {
				return static_cast<float>(v * 149597870700.0);
			}
			return -1.0f;
		}
	}

	bool ReadTargetIcons(std::vector<TargetIcon>& a_out)
	{
		a_out.clear();
		if (!CheckReady() || g_broken || g_fault) {
			return false;
		}
		static bool stopped = false;
		if (stopped) {
			return false;
		}
		auto ref = OpenMovie("SpaceshipHudMenu");
		if (!ref) {
			return false;
		}
		Value top, menu, reticle;
		if (!RootObject(ref->root, top) || !SafeGet(&top, "Menu_mc", &menu) || !menu.IsDisplayObject() ||
			!SafeGet(&menu, "Reticle_mc", &reticle) || !reticle.IsDisplayObject()) {
			return false;
		}
		// Half the stage's height in the reticle's units (the movie is laid out at 1080 high).
		double halfH = 540.0;
		Value  stage;
		if (SafeGet(&top, "stage", &stage) && stage.IsObject()) {
			const double h = Member(stage, "stageHeight", 0.0);
			if (h > 100.0) {
				halfH = h * 0.5;
			}
		}
		const double scale = std::max(0.01, Member(reticle, "scaleY", 1.0));
		const int children = static_cast<int>(Member(reticle, "numChildren", 0.0));
		for (int i = 0; i < children && i < 300; ++i) {
			Value index{ static_cast<std::int32_t>(i) };
			Value child;
			if (!SafeInvoke(&reticle, "getChildAt", &child, &index, 1) || !child.IsDisplayObject()) {
				continue;
			}
			const std::string name = StringMember(child, "name");
			constexpr std::string_view prefix = "OnScreenIcon: ";
			if (!name.starts_with(prefix)) {
				continue;
			}
			Value visible;
			if (SafeGet(&child, "visible", &visible) && visible.IsBoolean() && !visible.GetBoolean()) {
				continue;
			}
			Value internal, dist, field;
			if (!SafeGet(&child, "Internal_mc", &internal) || !internal.IsDisplayObject() || !SafeGet(&internal, "Distance_mc", &dist) ||
				!dist.IsDisplayObject() || !SafeGet(&dist, "Text_tf", &field) || !field.IsDisplayObject()) {
				continue;
			}
			TargetIcon icon;
			icon.name = name.substr(prefix.size());
			icon.text = StringMember(field, "text");
			icon.metres = ParseDistance(icon.text);
			icon.x = static_cast<float>(Member(child, "x", 0.0) * scale / halfH);
			icon.y = static_cast<float>(Member(child, "y", 0.0) * scale / halfH);
			a_out.push_back(std::move(icon));
		}
		if (g_fault) {
			REX::WARN("HUD: reading the ship HUD's target icons faulted in {}; stopped", g_faultWhat);
			stopped = true;
			g_fault = false;
			a_out.clear();
			return false;
		}
		return true;
	}
}
