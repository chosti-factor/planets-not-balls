#pragma once

// 0.3.3: the game's records of one type. TESDataHandler's per-type lists (CommonLibSF's
// formArrays) came back empty in 1.16.244 (0.3.2's log: 0 atmospheres, 0 photo mode filters),
// so the records are found by their form IDs instead, once, after the game's data has loaded.
namespace PNB::Forms
{
	// Every loaded record of these types (looked up once; later calls reuse the list).
	const std::vector<RE::TESForm*>& OfType(RE::FormType a_type);
}
