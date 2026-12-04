#include "Forms.h"

namespace PNB::Forms
{
	namespace
	{
		std::unordered_map<std::uint8_t, std::vector<RE::TESForm*>> g_byType;
		bool                                                       g_scanned = false;

		RE::TESForm* Lookup(std::uint32_t a_id)
		{
			__try {
				return RE::TESForm::LookupByID(a_id);
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return nullptr;
			}
		}

		bool TypeOf(const RE::TESForm* a_form, std::uint8_t& a_type)
		{
			__try {
				a_type = *(reinterpret_cast<const std::uint8_t*>(a_form) + 0x2E);
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		void Scan()
		{
			g_scanned = true;
			const auto start = std::chrono::steady_clock::now();
			std::size_t found = 0;
			// The masters: Starfield.esm (00) up to 0x7FFFFF, the next fifteen up to 0x0FFFFF.
			for (std::uint32_t file = 0; file < 0x10; ++file) {
				const std::uint32_t last = file == 0 ? 0x7FFFFF : 0x0FFFFF;
				for (std::uint32_t local = 1; local <= last; ++local) {
					auto* form = Lookup((file << 24) | local);
					std::uint8_t type = 0;
					if (form && TypeOf(form, type)) {
						g_byType[type].push_back(form);
						++found;
					}
				}
			}
			const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
			REX::INFO("Records: {} found by form ID in {} ms (TESDataHandler's per-type lists read empty in 1.16.244)", found, ms);
		}
	}

	const std::vector<RE::TESForm*>& OfType(RE::FormType a_type)
	{
		static const std::vector<RE::TESForm*> none;
		const auto t = static_cast<std::uint8_t>(std::to_underlying(a_type));
		if (!g_scanned) {
			Scan();
		}
		auto it = g_byType.find(t);
		return it == g_byType.end() ? none : it->second;
	}
}
