#include "PCH.h"

#include "Store.h"

#include "Settings.h"

#include <deque>
#include <fstream>
#include <shared_mutex>
#include <unordered_set>

namespace mcmat::store
{
	namespace
	{
		constexpr std::size_t kMaxEntries = 200'000;
		constexpr std::size_t kMaxPending = 50'000;

		using Map = std::unordered_map<std::string, std::string>;

		struct State
		{
			text::Lang            lang = text::Lang::kPortugueseBR;
			std::filesystem::path userDir;
			std::filesystem::path modDir;

			std::shared_mutex               mapLock;
			Map                             cache;        // source -> translation ("" = leave as is)
			Map                             corrections;  // source -> translation, the player's word
			Map                             fallbackKeys;
			std::unordered_set<std::string> excluded;
			std::vector<std::string>        protectedNames;  // mod names: a sentence keeps them as they are
			std::unordered_set<std::string> outputs;  // every translation: never a source again
			std::string                     fingerprint;
			bool                            dirty = false;
			std::atomic_bool                loaded = false;

			std::mutex                      queueLock;
			std::deque<Job>                 queue;
			std::unordered_map<std::string, Job> inFlight;  // taken, not yet answered
			std::unordered_set<std::string> queued;
			Map                             held;  // pending MCM texts set aside while the player has them off: written back, not translated
			std::function<void()>           onQueued;
		};

		State& S()
		{
			static State state;
			return state;
		}

		std::string_view Code(text::Lang a_lang)
		{
			switch (a_lang) {
			case text::Lang::kRussian:
				return "ru"sv;
			case text::Lang::kJapanese:
				return "ja"sv;
			case text::Lang::kChinese:
				return "zh"sv;
			case text::Lang::kEnglish:
				return "en"sv;
			case text::Lang::kSpanish:
				return "es"sv;
			case text::Lang::kKorean:
				return "ko"sv;
			case text::Lang::kItalian:
				return "it"sv;
			case text::Lang::kGerman:
				return "de"sv;
			case text::Lang::kFrench:
				return "fr"sv;
			case text::Lang::kPolish:
				return "pl"sv;
			case text::Lang::kArabic:
				return "ar"sv;
			case text::Lang::kUrdu:
				return "ur"sv;
			case text::Lang::kMarathi:
				return "mr"sv;
			case text::Lang::kChineseTraditional:
				return "zh_hant"sv;
			case text::Lang::kVietnamese:
				return "vi"sv;
			case text::Lang::kIcelandic:
				return "is"sv;
			case text::Lang::kIndonesian:
				return "id"sv;
			case text::Lang::kHindi:
				return "hi"sv;
			case text::Lang::kBengali:
				return "bn"sv;
			default:
				return "ptbr"sv;
			}
		}

		std::string Escape(std::string_view a_text)
		{
			std::string out;
			out.reserve(a_text.size() + 8);
			for (const char c : a_text) {
				switch (c) {
				case '\\':
					out += "\\\\";
					break;
				case '\t':
					out += "\\t";
					break;
				case '\n':
					out += "\\n";
					break;
				case '\r':
					out += "\\r";
					break;
				default:
					out += c;
				}
			}
			return out;
		}

		std::string Unescape(std::string_view a_text)
		{
			std::string out;
			out.reserve(a_text.size());
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				if (a_text[i] == '\\' && i + 1 < a_text.size()) {
					switch (a_text[++i]) {
					case 't':
						out += '\t';
						break;
					case 'n':
						out += '\n';
						break;
					case 'r':
						out += '\r';
						break;
					default:
						out += a_text[i];
					}
				} else {
					out += a_text[i];
				}
			}
			return out;
		}

		// Reads "source<TAB>translation" lines. '#' lines are comments; the header
		// comment may carry "fingerprint=<hex>".
		void ReadFile(const std::filesystem::path& a_path, Map& a_out, std::string* a_fingerprint)
		{
			std::ifstream in(a_path, std::ios::binary);
			if (!in) {
				return;
			}
			std::string line;
			bool        first = true;
			while (std::getline(in, line)) {
				if (!line.empty() && line.back() == '\r') {
					line.pop_back();
				}
				if (first) {
					first = false;
					if (line.starts_with("\xEF\xBB\xBF")) {
						line.erase(0, 3);
					}
				}
				if (line.empty()) {
					continue;
				}
				// A comment has no tab; a menu text that starts with '#' does.
				if (line[0] == '#' && line.find('\t') == std::string::npos) {
					if (a_fingerprint) {
						if (const auto at = line.find("fingerprint="); at != std::string::npos) {
							*a_fingerprint = line.substr(at + 12);
						}
					}
					continue;
				}
				const auto tab = line.find('\t');
				if (tab == std::string::npos) {
					continue;
				}
				std::string source = Unescape(std::string_view(line).substr(0, tab));
				std::string target = Unescape(std::string_view(line).substr(tab + 1));
				if (source.empty() || !text::ValidUtf8(source) || !text::ValidUtf8(target)) {
					continue;
				}
				a_out.insert_or_assign(std::move(source), std::move(target));
			}
		}

		bool WriteFile(const std::filesystem::path& a_path, std::string_view a_header, const Map& a_map)
		{
			auto temp = a_path;
			temp += L".tmp";
			{
				std::ofstream out(temp, std::ios::binary | std::ios::trunc);
				if (!out) {
					return false;
				}
				out << a_header << '\n';
				for (const auto& [source, target] : a_map) {
					out << Escape(source) << '\t' << Escape(target) << '\n';
				}
				out.flush();
				if (!out) {
					return false;
				}
			}
			// Replace in one step: a crash mid-write never leaves half a cache.
			return ::MoveFileExW(temp.c_str(), a_path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
		}

		std::filesystem::path CachePath()
		{
			return S().userDir / std::format("cache_{}.tsv", Code(S().lang));
		}

		std::filesystem::path KeysPath()
		{
			return S().userDir / std::format("keys_{}.tsv", Code(S().lang));
		}

		std::filesystem::path UserCorrectionsPath()
		{
			return S().userDir / std::format("corrections_{}.txt", Code(S().lang));
		}

		std::filesystem::path PendingPath()
		{
			return S().userDir / std::format("pending_{}.tsv", Code(S().lang));
		}

		// The game finds "$Enabled" and "$ENABLED" alike: keys are kept in lower case.
		Map LowerKeys(Map a_keys)
		{
			Map out;
			out.reserve(a_keys.size());
			for (auto& [key, value] : a_keys) {
				out.emplace(text::LowerAscii(key), std::move(value));
			}
			return out;
		}

		bool HasDigit(std::string_view a_text)
		{
			// A number inside braces is a slot ("{0} Points"), not a value.
			bool inBrace = false;
			for (const char c : a_text) {
				if (c == '{') {
					inBrace = true;
				} else if (c == '}') {
					inBrace = false;
				} else if (!inBrace && c >= '0' && c <= '9') {
					return true;
				}
			}
			return false;
		}

		// Caller holds queueLock. Texts found by the scan are never refused for
		// lack of room: the scan would count as done and they would be lost.
		bool Enqueue(State& a_state, Job a_job, bool a_scanned = false)
		{
			if ((!a_scanned && a_state.queue.size() >= kMaxPending) || !a_state.queued.insert(a_job.text).second) {
				return false;
			}
			a_state.queue.push_back(std::move(a_job));
			return true;
		}
	}

	void Init(text::Lang a_lang, std::filesystem::path a_userDir, std::filesystem::path a_modDir)
	{
		auto& s = S();
		s.lang = a_lang;
		s.userDir = std::move(a_userDir);
		s.modDir = std::move(a_modDir);
	}

	text::Lang Language()
	{
		return S().lang;
	}

	void Load()
	{
		auto&           s = S();
		std::error_code ec;
		std::filesystem::create_directories(s.userDir, ec);

		Map         cache, corrections, keys;
		std::string fingerprint;
		ReadFile(CachePath(), cache, &fingerprint);
		ReadFile(KeysPath(), keys, nullptr);
		ReadFile(s.modDir / "corrections.txt", corrections, nullptr);
		ReadFile(UserCorrectionsPath(), corrections, nullptr);  // the player's file wins

		if (!std::filesystem::exists(UserCorrectionsPath(), ec)) {
			std::ofstream out(UserCorrectionsPath(), std::ios::binary);
			out << "# MCM Auto Translator - your own corrections.\n"
				   "# One per line: original text, a TAB, your translation.\n"
				   "# A line with nothing after the TAB keeps the original text.\n"
				   "# Use \\n for a line break. Restart the game after editing.\n";
		}

		spdlog::info("cache: {} texts, {} corrections, {} keys", cache.size(), corrections.size(), keys.size());

		// Work the last session did not finish: "text<TAB>model|origin".
		Map pending;
		ReadFile(PendingPath(), pending, nullptr);
		{
			std::scoped_lock lock(s.queueLock);
			for (auto& [source, rest] : pending) {
				if (cache.contains(source) || corrections.contains(source)) {
					continue;
				}
				const auto bar = rest.find('|');
				if (bar == std::string::npos || bar == 0) {
					continue;
				}
				// MCM texts turned off: the work waits in the file for the day they are on again
				// (the scan fingerprint has not changed, so the scan would not find them again).
				// Mod names are learned from the screen anew.
				if (!settings::translateMCM) {
					s.held.emplace(source, rest);
					continue;
				}
				Enqueue(s, { source, rest.substr(0, bar), rest.substr(bar + 1) }, true);  // already accepted once: never dropped
			}
		}

		{
			std::unique_lock lock(s.mapLock);
			s.outputs.clear();
			for (const auto* map : { &cache, &corrections }) {
				for (const auto& [source, target] : *map) {
					if (!target.empty()) {
						s.outputs.insert(target);
					}
				}
			}
			s.cache = std::move(cache);
			s.corrections = std::move(corrections);
			s.fallbackKeys = LowerKeys(std::move(keys));
			s.fingerprint = std::move(fingerprint);
			s.dirty = false;
		}
		s.loaded = true;
	}

	void Save()
	{
		auto& s = S();
		Map   cache, keys;
		std::string fingerprint;
		{
			std::unique_lock lock(s.mapLock);
			if (!s.dirty) {
				return;
			}
			s.dirty = false;
		}
		{
			// The copy is the slow part: readers (the menu) are not held up by it.
			std::shared_lock lock(s.mapLock);
			cache = s.cache;
			keys = s.fallbackKeys;
			fingerprint = s.fingerprint;
		}
		Map pending;
		{
			std::scoped_lock lock(s.queueLock);
			for (const auto& job : s.queue) {
				pending.emplace(job.text, job.model + "|" + job.origin);
			}
			for (const auto& [source, job] : s.inFlight) {
				pending.emplace(source, job.model + "|" + job.origin);
			}
			for (const auto& [source, rest] : s.held) {
				pending.emplace(source, rest);
			}
		}
		// The cache goes last: its fingerprint says "the scan is safely on disk".
		const bool ok = WriteFile(PendingPath(), "#MCMAT1 pending", pending) &&
		                WriteFile(KeysPath(), "#MCMAT1 keys", keys) &&
		                WriteFile(CachePath(), std::format("#MCMAT1 fingerprint={}", fingerprint), cache);
		if (!ok) {
			spdlog::warn("cache not written ({})", text::Narrow(CachePath().wstring()));
			std::unique_lock lock(s.mapLock);
			s.dirty = true;
		}
	}

	void OnQueued(std::function<void()> a_callback)
	{
		std::scoped_lock lock(S().queueLock);
		S().onQueued = std::move(a_callback);
	}

	std::vector<std::optional<std::string>> Lookup(std::span<const std::string> a_texts, bool a_learn, bool a_fixedList)
	{
		auto&                                   s = S();
		std::vector<std::optional<std::string>> out(a_texts.size());
		std::vector<std::size_t>                unknown;
		if (!s.loaded) {
			return out;  // the cache is still being read: answer nothing, learn nothing
		}

		{
			std::shared_lock lock(s.mapLock);
			for (std::size_t i = 0; i < a_texts.size(); ++i) {
				const std::string_view full = a_texts[i];
				const std::string_view core = text::Trim(full);
				if (core.empty() || core.size() > 1500) {
					continue;
				}
				const std::string key(core);
				if (s.excluded.contains(key)) {
					continue;
				}
				const std::string* found = nullptr;
				if (const auto it = s.corrections.find(key); it != s.corrections.end()) {
					found = &it->second;
				} else if (const auto it2 = s.cache.find(key); it2 != s.cache.end()) {
					found = &it2->second;
				}
				if (!found) {
					// Our own output coming back (a value we wrote, read again by
					// the panel) is not new text.
					if (!s.outputs.contains(key)) {
						unknown.push_back(i);
					}
					continue;
				}
				const std::string& translation = *found;
				if (translation.empty() || translation == core) {
					continue;
				}
				const auto start = static_cast<std::size_t>(core.data() - full.data());
				std::string result(full.substr(0, start));
				result += translation;
				result += full.substr(start + core.size());
				out[i] = std::move(result);
			}
		}

		if (unknown.empty() || !a_learn) {
			return out;
		}

		// The page as a whole tells short labels apart from a human translation.
		text::Tally context;
		for (const auto& t : a_texts) {
			context += text::Count(t);
		}

		bool                  wake = false;
		std::function<void()> callback;
		{
			std::scoped_lock lock(s.queueLock);
			for (const auto i : unknown) {
				const std::string_view core = text::Trim(a_texts[i]);
				// A text with a number in it is usually built at runtime
				// ("Gold: 1532"): learning each one would never end.
				if (!a_fixedList && HasDigit(core)) {
					continue;
				}
				const auto model = text::PickModel(core, s.lang, context);
				if (model.empty()) {
					continue;
				}
				const bool wasEmpty = s.queue.empty();
				if (Enqueue(s, { std::string(core), std::string(model), {} }) && wasEmpty) {
					wake = true;
				}
			}
			if (wake) {
				callback = s.onQueued;
			}
		}
		if (callback) {
			callback();
		}
		return out;
	}

	bool IsLoaded()
	{
		return S().loaded;
	}

	void QueueScanned(std::span<const Job> a_sameOrigin)
	{
		auto& s = S();
		if (!s.loaded) {
			return;  // before the cache: every known text would be queued again
		}
		text::Tally context;
		for (const auto& job : a_sameOrigin) {
			context += text::Count(job.text);
		}

		std::vector<Job> fresh;
		{
			std::shared_lock lock(s.mapLock);
			for (const auto& job : a_sameOrigin) {
				const std::string core(text::Trim(job.text));
				if (core.empty() || s.cache.contains(core) || s.corrections.contains(core) || s.outputs.contains(core)) {
					continue;
				}
				const auto model = text::PickModel(core, s.lang, context);
				if (model.empty()) {
					continue;
				}
				fresh.push_back({ core, std::string(model), job.origin });
			}
		}

		bool                  wake = false;
		std::function<void()> callback;
		{
			std::scoped_lock lock(s.queueLock);
			for (auto& job : fresh) {
				const bool wasEmpty = s.queue.empty();
				if (Enqueue(s, std::move(job), true) && wasEmpty) {
					wake = true;
				}
			}
			if (wake) {
				callback = s.onQueued;
			}
		}
		if (callback) {
			callback();
		}
	}

	void Exclude(std::string_view a_text)
	{
		const std::string core(text::Trim(a_text));
		if (core.empty()) {
			return;
		}
		{
			// Asked for every mod name each time the list is filled: nearly always known already.
			std::shared_lock lock(S().mapLock);
			if (S().excluded.contains(core)) {
				return;
			}
		}
		std::unique_lock lock(S().mapLock);
		S().excluded.insert(core);
	}

	void SetProtectedNames(const std::vector<std::string>& a_names)
	{
		std::vector<std::string> names;
		for (const auto& name : a_names) {
			const std::string core(text::Trim(name));
			if (core.size() >= 4) {  // shorter names are too common to hold a sentence to them
				names.push_back(core);
			}
		}
		std::unique_lock lock(S().mapLock);
		S().protectedNames = std::move(names);
	}

	std::vector<std::string> ProtectedNames()
	{
		std::shared_lock lock(S().mapLock);
		return S().protectedNames;
	}

	std::vector<Job> Take(std::size_t a_max)
	{
		auto&            s = S();
		std::vector<Job> jobs;
		std::scoped_lock lock(s.queueLock);
		// One model per batch: the caller loads one model at a time. Since 1.3 the
		// texts of other models (routes) sit between them; they are skipped, not a
		// stop, so the batches stay as full as before (the model's wording depends
		// on its batch).
		for (auto it = s.queue.begin(); it != s.queue.end() && jobs.size() < a_max;) {
			if (!jobs.empty() && it->model != jobs.front().model) {
				++it;
				continue;
			}
			s.inFlight.insert_or_assign(it->text, *it);
			jobs.push_back(std::move(*it));
			it = s.queue.erase(it);
		}
		return jobs;
	}

	std::size_t Pending()
	{
		std::scoped_lock lock(S().queueLock);
		return S().queue.size();
	}

	void Put(const std::string& a_source, std::string a_translation)
	{
		auto& s = S();
		bool  stored = false;
		{
			std::unique_lock lock(s.mapLock);
			if (s.cache.size() < kMaxEntries || s.cache.contains(a_source)) {
				if (!a_translation.empty()) {
					s.outputs.insert(a_translation);
				}
				s.cache.insert_or_assign(a_source, std::move(a_translation));
				s.dirty = true;
				stored = true;
			}
		}
		std::scoped_lock lock(s.queueLock);
		if (stored) {
			s.queued.erase(a_source);  // a full cache keeps it marked, so it is not asked for again
		}
		s.inFlight.erase(a_source);
	}

	std::string ScanFingerprint()
	{
		std::shared_lock lock(S().mapLock);
		return S().fingerprint;
	}

	void SetScanFingerprint(std::string a_fingerprint)
	{
		std::unique_lock lock(S().mapLock);
		S().fingerprint = std::move(a_fingerprint);
		S().dirty = true;
	}

	void SetFallbackKeys(std::unordered_map<std::string, std::string> a_keys)
	{
		auto             lowered = LowerKeys(std::move(a_keys));
		std::unique_lock lock(S().mapLock);
		S().fallbackKeys = std::move(lowered);
		S().dirty = true;
	}

	std::optional<std::string> FallbackKey(const std::string& a_key)
	{
		std::shared_lock lock(S().mapLock);
		if (const auto it = S().fallbackKeys.find(text::LowerAscii(a_key)); it != S().fallbackKeys.end()) {
			return it->second;
		}
		return std::nullopt;
	}
}
