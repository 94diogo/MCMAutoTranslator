#pragma once

#include <filesystem>
#include <string>

// The background thread: reads the cache, scans the mods, translates, saves.
// It only works while the game is at the main menu or paused.
namespace mcmat::worker
{
	void Start(std::filesystem::path a_dataDir, std::string a_gameLanguage);

	// Game thread, from the menu events.
	void SetMainMenu(bool a_open);
	void SetLoading(bool a_open);
	void ShowNotice();  // shows the "translated" notice if one is waiting and the HUD can show it
}
