#pragma once

// The in-game settings page (F1), through SFSE Menu Framework (QTR-Modding; optional), styled as
// Cinematic Conversation Camera SF's. A mirror of the INI: each setting shows its current value
// (your _user.ini's if you've changed it, the main INI's otherwise), and a change is written to
// the _user.ini, which the mod reads again within half a second. Without the framework installed
// nothing happens and the INI works as before.
namespace PNB::Menu
{
	void Register();  // at SFSE's kPostLoad
}
