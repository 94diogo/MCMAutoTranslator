#pragma once
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace mcmat::scan
{
	struct Item
	{
		std::string text;    // UTF-8, validated
		std::string origin;  // script name (no extension) or config/translation file name it came from
	};

	struct Result
	{
		std::vector<Item> literals;  // candidate on-screen texts found as string literals in MCM scripts and MCM Helper configs (deduplicated by text; first origin wins)
		std::vector<Item> keys;      // "$KEY" translation keys referenced by MCM scripts / MCM Helper configs (text includes the leading '$', and stops before any '{')
		std::unordered_map<std::string, std::string> fallbackKeys;  // "$KEY" -> value, read from <Mod>_ENGLISH.txt, ONLY for mods that have no <Mod>_<gameLanguage>.txt (empty when gameLanguage is "ENGLISH")
		std::size_t scriptsSeen = 0;   // .pex files examined
		std::size_t mcmScripts = 0;    // scripts that descend from SKI_ConfigBase
		std::size_t archivesRead = 0;
		std::vector<std::string> warnings;  // non-fatal problems (unreadable archive etc.), short
	};

	// Cheap fingerprint of everything Run() would read: names + sizes + last-write times of Data\*.bsa, Data\Scripts\*.pex, Data\Interface\Translations\*.txt, Data\MCM\Config\*\config.json. Must not open file contents. Returns a hex string; identical inputs -> identical string.
	std::string Fingerprint(const std::filesystem::path& a_dataDir);

	// Full scan. a_yield is called often (at least once per archive file entry / loose file); when it returns false the scan must stop promptly and return what it has with a warning "cancelled". a_yield may block (the caller uses it to pause the scan while the game is running), so call it at safe points with no file handle assumptions other than "ok to wait".
	Result Run(const std::filesystem::path& a_dataDir, std::string_view a_gameLanguage, const std::function<bool()>& a_yield);
}
