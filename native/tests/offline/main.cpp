// Offline run of everything but the game: scan a Data folder, queue, translate, save.
// Usage: mcmat_offline <Data> <modDir> <userDir> <PTBR|RUSSIAN|JAPANESE|CHINESE|ENGLISH|SPANISH|KOREAN|ITALIAN|GERMAN|FRENCH> [maxTexts]
//   modDir  = a staged SKSE/Plugins/MCMAutoTranslator (engine DLL, models, corrections.txt)
//   userDir = where the cache files are written (an empty folder)
#include "PCH.h"

#include <cstdlib>
#include <fstream>

#include "Engine.h"
#include "Pipeline.h"
#include "Scan.h"
#include "Store.h"
#include "Text.h"

#include <iostream>
#include <map>

using namespace mcmat;

// MCMAT_SELFTEST=1: checks the token and mod-name rules a translation must pass. No files needed.
static int SelfTest()
{
	const std::vector<std::string> names{ "Follower Auto Equip" };
	int                            failed = 0;
	auto check = [&failed](const char* what, bool got, bool want) {
		std::cout << (got == want ? "ok   " : "FAIL ") << what << "\n";
		if (got != want) {
			++failed;
		}
	};
	check("$Accept kept", text::TokensKept("Press $Accept to confirm.", "Nh\xE1\xBA\xA5n $Accept \xC4\x91\xE1\xBB\x83 x\xC3\xA1""c nh\xE1\xBA\xAD\x6E."), true);
	check("$Accept changed to a word", text::TokensKept("Press $Accept to confirm.", "\xC3\x9D""ttu \xC3\xA1 $ Sam\xC3\xBE\x6Bykkja"), false);
	check("%s and {0} kept", text::TokensKept("%s and {0} $", "%s v\xC3\xA0 {0} $"), true);
	check("name kept in sentence", text::NamesKept("Follower Auto Equip: changed", "Thi\xE1\xBA\xBFt b\xE1\xBB\x8B Follower Auto Equip: x", names), true);
	check("name changed in sentence", text::NamesKept("Follower Auto Equip: changed", "Fylgjandi Auto Equip: breytt", names), false);
	check("name alone is left to the setting", text::NamesKept("Follower Auto Equip", "Fylgjandi Auto Equip", names), true);
	check("text without the name", text::NamesKept("Cancel", "Hætta við", names), true);
	std::cout << (failed == 0 ? "SELFTEST OK\n" : "SELFTEST FAILED\n");
	return failed == 0 ? 0 : 1;
}

// MCMAT_GATE=<file>: one "source<TAB>translation" per line; prints what the pipeline's checks decide.
// Names come from MCMAT_GATE_NAMES (";"-separated), as the mod list would give them.
static int GateCheck(const char* a_file)
{
	std::ifstream in(a_file, std::ios::binary);
	std::vector<std::string> names;
	if (const char* list = std::getenv("MCMAT_GATE_NAMES")) {
		std::string all = list;
		for (std::size_t from = 0, at; from <= all.size(); from = at + 1) {
			at = all.find(';', from);
			names.push_back(all.substr(from, at == std::string::npos ? std::string::npos : at - from));
			if (at == std::string::npos) break;
		}
	}
	int bad = 0;
	for (std::string line; std::getline(in, line);) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		const auto tab = line.find('\t');
		if (tab == std::string::npos) continue;
		const std::string source = line.substr(0, tab), result = line.substr(tab + 1);
		const bool tokens = text::TokensKept(source, result);
		const bool named = text::NamesKept(source, result, names);
		const bool kept = tokens && named;
		if (!kept) ++bad;
		std::cout << (kept ? "keep  " : "REJECT") << " tokens=" << tokens << " names=" << named << " | " << source << " => " << result << "\n";
	}
	std::cout << "rejected: " << bad << "\n";
	return 0;
}

// MCMAT_ENGINE_PROBE=<modDir>: translates one text with the pair en-pt through the engine
// (core first, then the mod's own engine) and prints which backend answered. No scan, no store.
static int EngineProbe(const std::filesystem::path& a_modDir)
{
	engine::Init(a_modDir);
	const std::vector<std::string> in{ "Follower Auto Equip" };
	std::vector<std::string>       out;
	// MCMAT_PROBE_PAIRS=a,b,a: several pairs in one process (a language change in the same session).
	if (const char* list = std::getenv("MCMAT_PROBE_PAIRS")) {
		std::string all = list;
		int         failed = 0;
		for (std::size_t from = 0; from <= all.size();) {
			const auto at = all.find(',', from);
			const std::string pair = all.substr(from, at == std::string::npos ? std::string::npos : at - from);
			std::vector<std::string> in{ "Follower Auto Equip" }, out;
			const auto r = engine::Translate(pair, in, out);
			std::cout << "pair=" << pair << " result=" << static_cast<int>(r) << " out=" << (out.empty() ? "" : out[0]) << "\n";
			if (r != engine::Result::kOk) ++failed;
			if (at == std::string::npos) break;
			from = at + 1;
		}
		return failed;
	}
	const char*                    pairEnv = std::getenv("MCMAT_PROBE_PAIR");
	const std::string              pair = pairEnv ? pairEnv : "en-pt";
	// MCMAT_GOLDEN_IN=<file>: translate every line of the file in one call; the output file gets one line per input.
	if (const char* goldenIn = std::getenv("MCMAT_GOLDEN_IN")) {
		std::ifstream                in(goldenIn, std::ios::binary);
		std::vector<std::string>     lines;
		for (std::string line; std::getline(in, line);) {
			if (!line.empty() && line.back() == '\r') line.pop_back();
			lines.push_back(line);
		}
		if (!lines.empty() && lines[0].rfind("\xEF\xBB\xBF", 0) == 0) lines[0].erase(0, 3);
		const auto r = engine::Translate(pair, lines, out);
		std::ofstream golden(std::getenv("MCMAT_GOLDEN_OUT"), std::ios::binary);
		for (const auto& text : out) golden << text << "\n";
		std::cout << "golden pair=" << pair << " inputs=" << lines.size() << " outputs=" << out.size() << " result=" << static_cast<int>(r) << "\n";
		return r == engine::Result::kOk ? 0 : 1;
	}
	const auto                     result = engine::Translate(pair, in, out);
	std::cout << "pair=" << pair << "\n";
	std::cout << "result=" << static_cast<int>(result) << " (0 ok, 1 unavailable, 2 failed)\n";
	for (const auto& text : out) {
		std::cout << "out=" << text << "\n";
	}
	return 0;
}

int wmain(int argc, wchar_t** argv)
{
	if (const char* probe = std::getenv("MCMAT_ENGINE_PROBE")) {
		return EngineProbe(probe);
	}
	if (std::getenv("MCMAT_SELFTEST")) {
		return SelfTest();
	}
	if (const char* gate = std::getenv("MCMAT_GATE")) {
		return GateCheck(gate);
	}
	if (argc < 5) {
		std::cerr << "usage: mcmat_offline <Data> <modDir> <userDir> <LANG> [maxTexts]\n"
		          "env MCMAT_DUMP=1: print the queue; MCMAT_PICK=<file>: print the model per text\n";
		return 2;
	}
	const std::filesystem::path dataDir = argv[1], modDir = argv[2], userDir = argv[3];
	// MCMAT_PICK=<file>: one text per line; prints the model each package picks, with the
	// whole file as the page around it. Nothing is scanned or translated.
	if (const char* pick = std::getenv("MCMAT_PICK")) {
		std::ifstream            in(pick, std::ios::binary);
		std::vector<std::string> lines;
		text::Tally              page;
		for (std::string line; std::getline(in, line);) {
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			if (!line.empty()) {
				page += text::Count(line);
				lines.push_back(line);
			}
		}
		const std::pair<const char*, text::Lang> all[] = { { "pt", text::Lang::kPortugueseBR }, { "ru", text::Lang::kRussian },
			{ "ja", text::Lang::kJapanese }, { "zh", text::Lang::kChinese }, { "en", text::Lang::kEnglish }, { "es", text::Lang::kSpanish },
			{ "ko", text::Lang::kKorean }, { "it", text::Lang::kItalian }, { "de", text::Lang::kGerman }, { "fr", text::Lang::kFrench }, { "pl", text::Lang::kPolish },
			{ "ar", text::Lang::kArabic }, { "ur", text::Lang::kUrdu }, { "mr", text::Lang::kMarathi }, { "zh_hant", text::Lang::kChineseTraditional }, { "vi", text::Lang::kVietnamese }, { "is", text::Lang::kIcelandic }, { "id", text::Lang::kIndonesian }, { "hi", text::Lang::kHindi }, { "bn", text::Lang::kBengali } };
		for (const auto& line : lines) {
			std::cout << line << "\n";
			for (const auto& [code, lang] : all) {
				const auto model = text::PickModel(line, lang, page);
				std::cout << "  " << code << ": " << (model.empty() ? "-" : std::string(model)) << "\n";
			}
		}
		return 0;
	}
	const std::wstring          language = argv[4];
	const std::size_t           maxTexts = argc > 5 ? std::stoul(argv[5]) : SIZE_MAX;

	text::Lang lang = text::Lang::kPortugueseBR;
	if (language == L"RUSSIAN") lang = text::Lang::kRussian;
	else if (language == L"JAPANESE") lang = text::Lang::kJapanese;
	else if (language == L"CHINESE") lang = text::Lang::kChinese;
	else if (language == L"ENGLISH") lang = text::Lang::kEnglish;
	else if (language == L"SPANISH") lang = text::Lang::kSpanish;
	else if (language == L"KOREAN") lang = text::Lang::kKorean;
	else if (language == L"ITALIAN") lang = text::Lang::kItalian;
	else if (language == L"GERMAN") lang = text::Lang::kGerman;
	else if (language == L"FRENCH") lang = text::Lang::kFrench;
	else if (language == L"POLISH") lang = text::Lang::kPolish;
	else if (language == L"ARABIC") lang = text::Lang::kArabic;
	else if (language == L"URDU") lang = text::Lang::kUrdu;
	else if (language == L"MARATHI") lang = text::Lang::kMarathi;
	else if (language == L"CHINESE_TRADITIONAL") lang = text::Lang::kChineseTraditional;
	else if (language == L"VIETNAMESE") lang = text::Lang::kVietnamese;
	else if (language == L"ICELANDIC") lang = text::Lang::kIcelandic;
	else if (language == L"INDONESIAN") lang = text::Lang::kIndonesian;
	else if (language == L"HINDI") lang = text::Lang::kHindi;
	else if (language == L"BENGALI") lang = text::Lang::kBengali;

	std::filesystem::create_directories(userDir);
	store::Init(lang, userDir, modDir);
	store::Load();
	engine::Init(modDir);

	// MCMAT_LOOKUP_IN=<file> (W3): queues the lines, translates them, then calls Store::Lookup, the call the Web UI
	// makes. Each answer goes to MCMAT_LOOKUP_OUT, one line per input (<none> when there is no translation).
	if (const char* lookupIn = std::getenv("MCMAT_LOOKUP_IN")) {
		std::ifstream            in(lookupIn, std::ios::binary);
		std::vector<std::string> lines;
		std::vector<store::Job>  jobs;
		for (std::string line; std::getline(in, line);) {
			if (!line.empty() && line.back() == '\r') {
				line.pop_back();
			}
			if (!line.empty()) {
				lines.push_back(line);
				jobs.push_back({ line, {}, "webui-lookup" });
			}
		}
		store::QueueScanned(jobs);
		std::unordered_set<std::string> origins;
		std::size_t                     done = 0;
		while (store::Pending() > 0) {
			auto batch = store::Take(10);
			if (batch.empty()) {
				break;
			}
			pipeline::TranslateBatch(batch, origins, done);
		}
		store::Save();
		const auto found = store::Lookup(lines, true);
		std::ofstream out(std::getenv("MCMAT_LOOKUP_OUT"), std::ios::binary);
		std::size_t   answered = 0;
		for (std::size_t i = 0; i < lines.size(); ++i) {
			if (i < found.size() && found[i]) {
				++answered;
				out << *found[i] << "\n";
			} else {
				out << "<none>\n";
			}
		}
		std::cout << "lookup: " << lines.size() << " texts, translated " << done << ", answered " << answered << "\n";
		engine::Unload();
		return 0;
	}

	// A language no mod ships: every "$KEY" then comes back with its English text.
	const auto t0 = std::chrono::steady_clock::now();
	const auto result = scan::Run(dataDir, "ENGLISH", []() { return true; });
	for (const auto& w : result.warnings) {
		std::cout << "warning: " << w << "\n";
	}
	std::map<std::string, std::vector<store::Job>> groups;
	for (const auto& item : result.literals) {
		groups[item.origin].push_back({ item.text, {}, item.origin });
	}
	std::size_t keysWithText = 0;
	// Same as the plugin: keys are matched without regard to case.
	std::unordered_map<std::string, std::string> lowered;
	for (const auto& [key, value] : result.fallbackKeys) {
		lowered.emplace(text::LowerAscii(key), value);
	}
	for (const auto& item : result.keys) {
		auto it = lowered.find(text::LowerAscii(item.text));
		if (it == lowered.end()) {
			it = lowered.find(text::LowerAscii(item.text) + "{}");  // keys that take a value
		}
		if (it != lowered.end() && !it->second.empty()) {
			groups[item.origin].push_back({ it->second, {}, item.origin });
			++keysWithText;
		}
	}
	for (const auto& [origin, jobs] : groups) {
		store::QueueScanned(jobs);
	}
	const auto t1 = std::chrono::steady_clock::now();
	std::cout << "scan: " << result.mcmScripts << " menus, " << result.literals.size() << " texts, " << result.keys.size()
			  << " keys (" << keysWithText << " with English text), queued " << store::Pending() << " in "
			  << std::chrono::duration<double>(t1 - t0).count() << " s\n";

	// MCMAT_DUMP=1: print the model chosen for every queued text, translate nothing.
	if (std::getenv("MCMAT_DUMP")) {
		for (auto jobs = store::Take(48); !jobs.empty(); jobs = store::Take(48)) {
			for (const auto& job : jobs) {
				std::cout << "JOB\t" << job.model << "\t" << job.text << "\n";
			}
		}
		return 0;
	}
	std::unordered_set<std::string> origins;
	std::size_t                     done = 0, taken = 0;
	while (store::Pending() > 0 && taken < maxTexts) {
		auto jobs = store::Take(48);
		if (jobs.empty()) {
			break;
		}
		taken += jobs.size();
		pipeline::TranslateBatch(jobs, origins, done);
	}
	store::Save();
	const auto t2 = std::chrono::steady_clock::now();
	std::cout << "translated " << done << " of " << taken << " from " << origins.size() << " mods in "
			  << std::chrono::duration<double>(t2 - t1).count() << " s; left in queue " << store::Pending() << "\n";
	engine::Unload();
	return 0;
}
