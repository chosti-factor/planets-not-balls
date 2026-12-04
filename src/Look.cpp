#include "Look.h"

#include "Forms.h"
#include "Settings.h"

namespace PNB::Look
{
	namespace
	{
		struct Filter
		{
			RE::TESForm* imad{ nullptr };
			std::string  name;
		};
		std::vector<Filter> g_filters;

		using Trigger_t = void* (*)(RE::TESForm*, float, void*, void*, float, float, std::int32_t);
		using Stop_t = void (*)(RE::TESForm*);

		constexpr std::ptrdiff_t kPmftImageSpace = 0x50;  // BGSPhotoModeFeature: TESImageSpaceModifier*
		constexpr std::ptrdiff_t kPmftType = 0x68;        // its feature's type: 2 = filter
		constexpr std::ptrdiff_t kInstanceStrength = 0x10;
		constexpr std::ptrdiff_t kInstanceFlags = 0x30;

		// The running effect.
		RE::TESForm*   g_applied{ nullptr };
		void*          g_instance{ nullptr };
		std::uintptr_t g_instanceVtable{ 0 };
		float          g_strength{ 0.0f };  // eased
		std::mutex     g_statusMutex;
		std::string    g_status;

		bool Read(const void* a_at, void* a_out, std::size_t a_size)
		{
			__try {
				std::memcpy(a_out, a_at, a_size);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		bool Write(void* a_at, const void* a_in, std::size_t a_size)
		{
			__try {
				std::memcpy(a_at, a_in, a_size);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		// Is this still our instance? (The game may have ended it: a load, a cell change.)
		bool InstanceAlive()
		{
			std::uintptr_t vt = 0;
			return g_instance && Read(g_instance, &vt, sizeof(vt)) && vt == g_instanceVtable;
		}

		void Stop()
		{
			if (g_applied) {
				REL::Relocation<Stop_t> stop{ REL::ID(62482) };
				stop(g_applied);
				REX::INFO("Planet look: off");
			}
			g_applied = nullptr;
			g_instance = nullptr;
			g_instanceVtable = 0;
		}

		bool Start(const Filter& a_filter, float a_strength)
		{
			REL::Relocation<Trigger_t> trigger{ REL::ID(62480) };
			void* instance = trigger(a_filter.imad, a_strength, nullptr, nullptr, 0.0f, 0.0f, 0);
			if (!instance) {
				REX::WARN("Planet look: the game didn't start '{}'", a_filter.name);
				return false;
			}
			std::uint32_t flags = 0;
			if (Read(static_cast<std::uint8_t*>(instance) + kInstanceFlags, &flags, sizeof(flags))) {
				flags |= 0x200;  // as the game's Apply() does: it stays until removed
				Write(static_cast<std::uint8_t*>(instance) + kInstanceFlags, &flags, sizeof(flags));
			}
			g_applied = a_filter.imad;
			g_instance = instance;
			Read(instance, &g_instanceVtable, sizeof(g_instanceVtable));
			REX::INFO("Planet look: '{}' ({:08X}) on", a_filter.name, a_filter.imad->GetFormID());
			return true;
		}
	}

	namespace
	{
		// [PlanetLook] sModifiers: "0012AB34, SomeEditorID, ..." -> image-space modifiers
		void AddChosen()
		{
			const std::string list = Settings::Get().lookModifiers;
			std::size_t       at = 0;
			while (at <= list.size()) {
				auto end = list.find(',', at);
				if (end == std::string::npos) {
					end = list.size();
				}
				std::string item = list.substr(at, end - at);
				at = end + 1;
				item.erase(0, item.find_first_not_of(" \t"));
				item.erase(item.find_last_not_of(" \t") + 1);
				if (item.empty()) {
					continue;
				}
				RE::TESForm* form = nullptr;
				char*        stop = nullptr;
				const auto   id = std::strtoul(item.c_str(), &stop, 16);
				if (stop && *stop == '\0' && item.size() <= 8) {
					form = RE::TESForm::LookupByID(static_cast<std::uint32_t>(id));
				}
				if (!form) {
					form = RE::TESForm::LookupByEditorID(RE::BSFixedString(item.c_str()));
				}
				if (!form || form->GetFormType() != RE::FormType::kIMAD) {
					REX::WARN("Planet look: '{}' in sModifiers is not an image-space modifier (IMAD); left out", item);
					continue;
				}
				g_filters.push_back({ form, item });
				REX::INFO("Planet look filter {}: '{}' ({:08X}, from sModifiers)", g_filters.size(), item, form->GetFormID());
			}
		}
	}

	void Collect()
	{
		g_filters.clear();
		AddChosen();
		const auto& features = Forms::OfType(RE::FormType::kPMFT);
		REX::INFO("Planet look: {} photo mode feature record(s)", features.size());
		int dumped = 0;
		for (auto* form : features) {
			if (!form) {
				continue;
			}
			if (dumped < 6) {
				// 0.3.4: the record raw, to place its image-space modifier (0.3.3 found none at +0x50)
				++dumped;
				std::string raw;
				for (std::ptrdiff_t o = 0x30; o < 0x90; o += 8) {
					std::uint64_t q = 0;
					Read(reinterpret_cast<std::uint8_t*>(form) + o, &q, sizeof(q));
					auto* f = q > 0x10000 && q < 0x7FFFFFFFFFFF && (q & 7) == 0 ? reinterpret_cast<std::uint8_t*>(q) : nullptr;
					std::uint32_t id = 0;
					std::uint8_t  type = 0;
					const bool    isForm = f && Read(f + 0x28, &id, 4) && Read(f + 0x2E, &type, 1) && RE::TESForm::LookupByID(id) == reinterpret_cast<RE::TESForm*>(f);
					raw += isForm ? std::format(" +{:02X}=form {:08X} type {}", o, id, type) : std::format(" +{:02X}={:016X}", o, q);
				}
				const char* eid = form->GetFormEditorID();
				REX::INFO("Photo mode feature {:08X} '{}':{}", form->GetFormID(), eid ? eid : "", raw);
			}
			auto*          base = reinterpret_cast<std::uint8_t*>(form);
			std::uintptr_t imadPtr = 0;
			std::uint8_t   type = 0xFF;
			if (!Read(base + kPmftImageSpace, &imadPtr, sizeof(imadPtr)) || !Read(base + kPmftType, &type, 1) || !imadPtr) {
				continue;
			}
			// Only a real, registered image-space modifier (its form ID at +0x28, type at +0x2E).
			auto*         imad = reinterpret_cast<RE::TESForm*>(imadPtr);
			std::uint32_t id = 0;
			std::uint8_t  formType = 0;
			if ((imadPtr & 7) != 0 || !Read(reinterpret_cast<std::uint8_t*>(imadPtr) + 0x28, &id, sizeof(id)) ||
				!Read(reinterpret_cast<std::uint8_t*>(imadPtr) + 0x2E, &formType, 1)) {
				continue;
			}
			if (formType != std::to_underlying(RE::FormType::kIMAD) || RE::TESForm::LookupByID(id) != imad) {
				continue;
			}
			std::string name;
			if (const char* full = static_cast<RE::BGSPhotoModeFeature*>(form)->fullName.c_str()) {
				name = full;
			}
			const char* eid = form->GetFormEditorID();
			if (name.empty()) {
				name = eid ? eid : std::format("{:08X}", form->GetFormID());
			}
			g_filters.push_back({ imad, name });
			const char* imadId = imad->GetFormEditorID();
			REX::INFO("Planet look filter {}: '{}' (type {}, modifier {:08X} '{}')", g_filters.size(), name, type, id, imadId ? imadId : "");
		}
		REX::INFO("Planet look: {} photo mode filter(s); [PlanetLook] fFilter picks one by its number", g_filters.size());
	}

	void Frame(float a_planet, float a_seconds)
	{
		const auto& s = Settings::Get();
		const bool  on = s.lookEnabled && !g_filters.empty();
		const auto  index = std::clamp<std::size_t>(static_cast<std::size_t>(std::lround(s.lookFilter)), 1, (std::max<std::size_t>)(g_filters.size(), 1)) - 1;
		const Filter* filter = on ? &g_filters[index] : nullptr;

		// Ease toward the target, so it fades in and out over fFadeSeconds.
		const float want = filter ? std::clamp(a_planet, 0.0f, 1.0f) * s.lookStrength : 0.0f;
		const float step = s.lookFadeSeconds > 0.01f ? a_seconds * (std::max)(s.lookStrength, 0.05f) / s.lookFadeSeconds : 1.0f;
		g_strength += std::clamp(want - g_strength, -step, step);

		// Another filter chosen, or turned off: stop the running one.
		if (g_applied && (!filter || filter->imad != g_applied)) {
			Stop();
			g_strength = filter ? 0.0f : g_strength;
		}
		if (!filter || g_strength < 0.005f) {
			if (g_applied) {
				Stop();
			}
			g_strength = filter ? g_strength : 0.0f;
		} else {
			if (g_applied && !InstanceAlive()) {
				REX::INFO("Planet look: the game ended '{}'; starting it again", filter->name);
				g_applied = nullptr;
				g_instance = nullptr;
			}
			if (!g_applied) {
				Start(*filter, g_strength);
			} else {
				Write(static_cast<std::uint8_t*>(g_instance) + kInstanceStrength, &g_strength, sizeof(g_strength));
			}
		}

		std::scoped_lock lock(g_statusMutex);
		g_status = filter ? std::format("{} ({}) {:.0f}%", filter->name, index + 1, g_strength * 100.0f) : "";
	}

	std::string Status()
	{
		std::scoped_lock lock(g_statusMutex);
		return g_status;
	}
}
