#include "Atmosphere.h"

#include "Forms.h"
#include "Settings.h"

namespace PNB::Atmosphere
{
	namespace
	{
		// BGSAtmosphere::AtmosphereSettings at +0x38: pParent (+0x00, 8 bytes), then ScatteringSettings
		// (+0x08, 0x60 bytes). 0.3.6: every field below was 8 bytes too early before (confirmed by 0.3.5's
		// raw dump: +0x08 = 120000, the height; +0x10 = 2.545e25, molecules per unit volume), so the
		// "edge" multipliers changed the aerosol phase function and the scattering scale instead.
		constexpr std::ptrdiff_t kSettings = 0x38;
		constexpr std::ptrdiff_t kScattering = kSettings + 0x08;
		constexpr std::ptrdiff_t kHeight = kScattering + 0x00;           // UInt32, metres
		constexpr std::ptrdiff_t kAerosolDensity = kScattering + 0x38;   // Mie +0x00
		constexpr std::ptrdiff_t kMieCoef = kScattering + 0x38 + 0x08;   // Mie +0x08, XMFLOAT4
		constexpr std::ptrdiff_t kScatteringScale = kScattering + 0x54;
		constexpr std::ptrdiff_t kEdgeExponent = kScattering + 0x58;
		constexpr std::ptrdiff_t kEdgeCoefficient = kScattering + 0x5C;

		bool Read(const void* a_at, float& a_out)
		{
			__try {
				std::memcpy(&a_out, a_at, sizeof(float));
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		bool Read(const void* a_at, std::uint32_t& a_out)
		{
			__try {
				std::memcpy(&a_out, a_at, sizeof(a_out));
				return true;
			} __except (EXCEPTION_EXECUTE_HANDLER) {
				return false;
			}
		}

		bool Write(void* a_at, std::uint32_t a_value)
		{
			__try {
				std::memcpy(a_at, &a_value, sizeof(a_value));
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
		const auto& array = Forms::OfType(RE::FormType::kATMO);
		const bool change = s.atmoEdgeCoefficient != 1.0f || s.atmoEdgeExponent != 1.0f || s.atmoScatteringScale != 1.0f;
		const bool changeHaze = s.atmoHeight != 1.0f || s.atmoHaze != 1.0f;
		int        hazeChanged = 0;
		int   total = 0, plausible = 0, changed = 0, logged = 0;
		for (auto* form : array) {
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
			std::uint32_t height = 0;
			float         aerosol = 0.0f;
			float mie[3]{};
			const bool hazeOk = Read(base + kHeight, height) && Read(base + kAerosolDensity, aerosol) && Read(base + kMieCoef, mie[0]) &&
			                    Read(base + kMieCoef + 4, mie[1]) && Read(base + kMieCoef + 8, mie[2]) && height >= 1000 && height <= 10000000 &&
			                    Plausible(aerosol) && Plausible(mie[0]) && Plausible(mie[1]) && Plausible(mie[2]);
			if (logged == 0) {
				// 0.3.4: the settings block raw, to place Height and Mie (0.3.3 read them as "?")
				std::string raw;
				for (std::ptrdiff_t o = 0; o < 0x70; o += 4) {
					std::uint32_t u = 0;
					float         f = 0.0f;
					Read(base + kSettings + o, f);
					std::memcpy(&u, &f, 4);
					raw += std::format(" +{:02X}={:08X}({:g})", o, u, f);
				}
				REX::INFO("Atmosphere {:08X} settings raw:{}", form->GetFormID(), raw);
			}
			if (logged < 12) {
				++logged;
				REX::INFO("Atmosphere {:08X} '{}': scattering scale {:g}, edge exponent {:g}, edge coefficient {:g}; height {}, haze (Mie) {}", form->GetFormID(),
					id ? id : "", scale, exponent, coefficient, hazeOk ? std::format("{} m", height) : "?",
					hazeOk ? std::format("aerosol density {:g}, Mie {:g} {:g} {:g}", aerosol, mie[0], mie[1], mie[2]) : "?");
			}
			if (changeHaze && hazeOk) {
				Write(base + kHeight, static_cast<std::uint32_t>(std::lround(static_cast<double>(height) * s.atmoHeight)));
				Write(base + kAerosolDensity, aerosol * s.atmoHaze);
				for (int i = 0; i < 3; ++i) {
					Write(base + kMieCoef + 4 * i, mie[i] * s.atmoHaze);
				}
				++hazeChanged;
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
		if (changeHaze) {
			REX::INFO("Atmospheres: {} with height x{:g} and haze x{:g} (aerosol density and Mie)", hazeChanged, s.atmoHeight, s.atmoHaze);
		}
	}
}
