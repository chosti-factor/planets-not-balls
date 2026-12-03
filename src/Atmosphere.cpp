#include "Atmosphere.h"

#include "Settings.h"

namespace PNB::Atmosphere
{
	namespace
	{
		constexpr std::ptrdiff_t kSettings = 0x38;
		constexpr std::ptrdiff_t kScatteringScale = kSettings + 0x54;
		constexpr std::ptrdiff_t kEdgeExponent = kSettings + 0x58;
		constexpr std::ptrdiff_t kEdgeCoefficient = kSettings + 0x5C;

		bool Read(const void* a_at, float& a_out)
		{
			__try {
				std::memcpy(&a_out, a_at, sizeof(float));
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		bool Write(void* a_at, float a_value)
		{
			__try {
				std::memcpy(a_at, &a_value, sizeof(float));
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		bool Plausible(float a_v) { return std::isfinite(a_v) && a_v >= 0.0f && a_v < 100000.0f; }
	}

	void Tune()
	{
		const auto& s = Settings::Get();
		auto*       data = RE::TESDataHandler::GetSingleton();
		if (!data) {
			REX::WARN("Atmospheres: no data handler");
			return;
		}
		auto& array = data->formArrays[std::to_underlying(RE::FormType::kATMO)].formArray;
		const bool change = s.atmoEdgeCoefficient != 1.0f || s.atmoEdgeExponent != 1.0f || s.atmoScatteringScale != 1.0f;
		int   total = 0, plausible = 0, changed = 0, logged = 0;
		for (auto& ptr : array) {
			auto* form = ptr.get();
			if (!form) {
				continue;
			}
			++total;
			auto* base = reinterpret_cast<std::uint8_t*>(form);
			float scale = 0.0f, exponent = 0.0f, coefficient = 0.0f;
			if (!Read(base + kScatteringScale, scale) || !Read(base + kEdgeExponent, exponent) || !Read(base + kEdgeCoefficient, coefficient) ||
				!Plausible(scale) || !Plausible(exponent) || !Plausible(coefficient)) {
				continue;
			}
			++plausible;
			const char* id = form->GetFormEditorID();
			if (logged < 12) {
				++logged;
				REX::INFO("Atmosphere {:08X} '{}': scattering scale {:g}, edge exponent {:g}, edge coefficient {:g}", form->GetFormID(), id ? id : "", scale,
					exponent, coefficient);
			}
			if (change) {
				Write(base + kScatteringScale, scale * s.atmoScatteringScale);
				Write(base + kEdgeExponent, exponent * s.atmoEdgeExponent);
				Write(base + kEdgeCoefficient, coefficient * s.atmoEdgeCoefficient);
				++changed;
			}
		}
		REX::INFO("Atmospheres: {} form(s), {} with readable values{}", total, plausible,
			change ? std::format("; {} changed: scattering scale x{:g}, edge exponent x{:g}, edge coefficient x{:g}", changed, s.atmoScatteringScale,
						 s.atmoEdgeExponent, s.atmoEdgeCoefficient) :
					 "; left as they are ([Experimental] fAtmosphere... at 1)");
	}
}
