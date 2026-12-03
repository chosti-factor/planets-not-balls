#pragma once

// 0.2.17, experimental: the planets' Atmosphere forms (ATMO). The Creation Kit's documentation
// describes their Edge Effect Exponent (how soft the glow around a planet's edge fades: higher is
// softer) and Edge Effect Coefficient (how strong it is), and the Scattering Scale. Their places in
// the form come from the game's own field list (BGSAtmosphere: Settings at +0x38;
// ScatteringSettings: ScatteringScale +0x54, EdgeEffectExponent +0x58, EdgeEffectCoefficient +0x5C).
namespace PNB::Atmosphere
{
	// After the game's data has loaded: log the values, and scale them by the [Experimental]
	// multipliers when those aren't 1.
	void Tune();
}
