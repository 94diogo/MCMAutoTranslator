#pragma once

#include <optional>
#include <string>

// The screen side: wraps the SkyUI configuration panel's own functions so the
// text handed to them can be swapped. No engine hook, no patched game code.
namespace mcmat::hook
{
	// Game thread, once the game data is loaded.
	void Install();

	// Game thread only. The text the game shows for a "$KEY", if any.
	[[nodiscard]] std::optional<std::string> ResolveKey(const std::string& a_key);

	// Any thread. A line of text at the top left of the main menu, where the HUD
	// notices do not exist. Does nothing when that menu is not open.
	void MenuNotice(std::string a_text);
}
