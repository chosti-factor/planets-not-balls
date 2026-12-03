#pragma once

// The mod's status kept on screen while flying (0.2.5, bMessagesStay), in the look of the game's
// own notifications: a text field added to the HUD messages menu's Scaleform movie. The
// Scaleform side follows Cinematic Conversation Camera SF's testing messages (same author).
namespace PNB::Hud
{
	// The lines to keep on screen; empty: fade out. Main thread.
	void SetStatus(const std::vector<std::string>& a_lines);

	// Whether the status can go on screen: the notifications' look is known. Until then the
	// mod sends notifications, and the first one is used to learn the look (Probe).
	[[nodiscard]] bool CanShow();

	// a_text is being sent as a game notification: find it on screen and take its look.
	// Returns false once the look is known (or can't be learned). Main thread.
	bool Probe(const std::string& a_text);

	// Main thread, every frame.
	void Update(float a_delta);

	// 0.2.10, research: the ship HUD's text on screen (target name, distances, scan markers) written
	// to the log when it changes, to find the fields the approach camera could read. Main thread.
	void LogShipHudTexts();

	// 0.2.17: the ship HUD's on-screen target icons ("OnScreenIcon: <name>" under
	// root.Menu_mc.Reticle_mc) with the distance they show ("5614 KM", "0.3 LS", "1.2 AU") in
	// metres, and where they sit: x, y from the reticle's origin, as a share of half the stage's
	// height (so 1.0 is the top edge of the screen when the reticle is centred). Main thread.
	struct TargetIcon
	{
		std::string name;
		float       metres{ -1.0f };
		float       x{ 0.0f };
		float       y{ 0.0f };
		std::string text;  // the distance as shown, for the log
	};
	bool ReadTargetIcons(std::vector<TargetIcon>& a_out);
}
