#pragma once

#include "Text.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <unordered_map>

// The translations: what is known, what is waiting, and the files they live in.
// Every function is safe to call from any thread.
namespace mcmat::store
{
	struct Job
	{
		std::string text;    // source text, trimmed
		std::string model;   // "en-pt", ...
		std::string origin;  // script or file it came from; empty when seen on screen
	};

	// a_userDir: where the cache is written (next to the SKSE logs, outside Data).
	// a_modDir: Data/SKSE/Plugins/MCMAutoTranslator (shipped corrections).
	void Init(text::Lang a_lang, std::filesystem::path a_userDir, std::filesystem::path a_modDir);
	void Load();
	void Save();  // no-op when nothing changed

	[[nodiscard]] text::Lang Language();

	// True once Load() has read the cache (Lookup and QueueScanned do nothing before).
	[[nodiscard]] bool IsLoaded();

	// Called when the first job enters an empty queue.
	void OnQueued(std::function<void()> a_callback);

	// Texts shown together on screen. Returns the translation of each one that
	// has it; a text never seen before is queued when it looks like source text.
	// a_fixedList: the texts are a fixed list (mod names), so one with a number is still learned.
	[[nodiscard]] std::vector<std::optional<std::string>> Lookup(std::span<const std::string> a_texts, bool a_learn = true, bool a_fixedList = false);

	// Texts found by the scan, grouped by origin (the group is the context).
	void QueueScanned(std::span<const Job> a_sameOrigin);

	// Never translate this text wherever it shows up (mod names).
	void Exclude(std::string_view a_text);

	// Mod names as the mod list shows them. A translated sentence must keep each one
	// it contains (text::NamesKept). Called from the UI thread when the list is filled.
	void                                   SetProtectedNames(const std::vector<std::string>& a_names);
	[[nodiscard]] std::vector<std::string> ProtectedNames();

	[[nodiscard]] std::vector<Job> Take(std::size_t a_max);
	[[nodiscard]] std::size_t      Pending();
	void                           Put(const std::string& a_source, std::string a_translation);  // empty: leave as is

	[[nodiscard]] std::string ScanFingerprint();
	void                      SetScanFingerprint(std::string a_fingerprint);

	void                                     SetFallbackKeys(std::unordered_map<std::string, std::string> a_keys);
	[[nodiscard]] std::optional<std::string> FallbackKey(const std::string& a_key);
}
