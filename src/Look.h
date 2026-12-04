#pragma once

// 0.4.0, experimental: a planet look. One of the game's photo mode filters (each is an image-space
// modifier, IMAD) is applied while you near a planet or moon, its strength following the planet
// approach, so it fades in as you close in and out as you turn or fly away.
//
// The game's own functions, behind the Papyrus ImageSpaceModifier script (Starfield.exe 1.16.244):
//   Apply(strength) -> ID 62480 (imad, strength, target 0, 0, 0.0, 0.0, 0): returns the running
//     instance; Papyrus then sets its flag 0x200 at +0x30 (it stays until removed)
//   Remove() -> ID 62482 (imad)
// The instance keeps its strength at +0x10 (its constructor, ID 62475, stores it there), so the
// strength can change while it runs.
namespace PNB::Look
{
	// After the game's data has loaded: the photo mode filters, listed in the log by number.
	void Collect();

	// Every frame, on the main thread. a_planet: the planet approach, 0 (none) to 1 (full close-up).
	void Frame(float a_planet, float a_seconds);

	// For the on-screen status: the filter's name and its strength now, or empty when off.
	std::string Status();
}
