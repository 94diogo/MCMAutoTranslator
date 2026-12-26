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

int wmain(int argc, wchar_t** argv)
{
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
			{ "ar", text::Lang::kArabic }, { "ur", text::Lang::kUrdu }, { "mr", text::Lang::kMarathi }, { "zh_hant", text::Lang::kChineseTraditional } };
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

	std::filesystem::create_directories(userDir);
	store::Init(lang, userDir, modDir);
	store::Load();
	engine::Init(modDir);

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
