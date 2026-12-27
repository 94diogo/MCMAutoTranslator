#include "PCH.h"

#include "Engine.h"
#include "Hook.h"
#include "Settings.h"
#include "Store.h"
#include "Text.h"
#include "Worker.h"

namespace mcmat::api
{
	void SetReady();
}

#include <spdlog/sinks/basic_file_sink.h>

namespace
{
	constexpr auto kVersion = "1.9.0"sv;

	void InitLog()
	{
		auto path = SKSE::log::log_directory();
		if (!path) {
			return;
		}
		*path /= "MCMAutoTranslator.log";
		try {
			// string() throws when the user folder has letters outside the system code page.
			auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
			auto logger = std::make_shared<spdlog::logger>("mcmat", std::move(sink));
			logger->set_level(spdlog::level::info);
			logger->flush_on(spdlog::level::info);
			logger->set_pattern("[%H:%M:%S.%e] %v");
			spdlog::set_default_logger(std::move(logger));
		} catch (...) {
			// No log file: the plugin still works.
		}
	}

	std::filesystem::path GameDir()
	{
		wchar_t     buffer[MAX_PATH * 4]{};
		const DWORD length = ::GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
		return std::filesystem::path(std::wstring(buffer, length)).parent_path();
	}

	// The file the player downloaded says which language it is for.
	std::optional<mcmat::text::Lang> ReadLanguage(const std::filesystem::path& a_ini)
	{
		wchar_t value[64]{};
		::GetPrivateProfileStringW(L"General", L"Language", L"", value, static_cast<DWORD>(std::size(value)), a_ini.c_str());
		std::wstring language(value);
		for (auto& c : language) {
			c = static_cast<wchar_t>(::towupper(c));
		}
		using mcmat::text::Lang;
		if (language == L"PTBR" || language == L"PORTUGUESE") {
			return Lang::kPortugueseBR;
		}
		if (language == L"RUSSIAN") {
			return Lang::kRussian;
		}
		if (language == L"JAPANESE") {
			return Lang::kJapanese;
		}
		if (language == L"CHINESE") {
			return Lang::kChinese;
		}
		if (language == L"ENGLISH") {
			return Lang::kEnglish;
		}
		if (language == L"SPANISH") {
			return Lang::kSpanish;
		}
		if (language == L"KOREAN") {
			return Lang::kKorean;
		}
		if (language == L"ITALIAN") {
			return Lang::kItalian;
		}
		if (language == L"GERMAN") {
			return Lang::kGerman;
		}
		if (language == L"POLISH") {
			return Lang::kPolish;
		}
		if (language == L"FRENCH") {
			return Lang::kFrench;
		}
		if (language == L"ARABIC") {
			return Lang::kArabic;
		}
		if (language == L"URDU") {
			return Lang::kUrdu;
		}
		if (language == L"MARATHI") {
			return Lang::kMarathi;
		}
		if (language == L"CHINESE_TRADITIONAL") {
			return Lang::kChineseTraditional;
		}
		if (language == L"VIETNAMESE") {
			return Lang::kVietnamese;
		}
		if (language == L"ICELANDIC") {
			return Lang::kIcelandic;
		}
		if (language == L"INDONESIAN") {
			return Lang::kIndonesian;
		}
		if (language == L"HINDI") {
			return Lang::kHindi;
		}
		if (language == L"BENGALI") {
			return Lang::kBengali;
		}
		return std::nullopt;
	}

	// "1" or "0" in [General]; missing or anything else ("true", "yes") keeps the default.
	bool ReadSwitch(const std::filesystem::path& a_ini, const wchar_t* a_key, bool a_default)
	{
		wchar_t value[16]{};
		::GetPrivateProfileStringW(L"General", a_key, L"", value, static_cast<DWORD>(std::size(value)), a_ini.c_str());
		const std::wstring_view text(value);
		if (text == L"1") {
			return true;
		}
		if (text == L"0") {
			return false;
		}
		if (!text.empty()) {
			spdlog::warn("MCMAutoTranslator.ini: {} is not 0 or 1, using {}", mcmat::text::Narrow(a_key), a_default ? 1 : 0);
		}
		return a_default;
	}

	void OnDataLoaded()
	{
		const auto gameDir = GameDir();
		const auto dataDir = gameDir / L"Data";
		const auto pluginsDir = dataDir / L"SKSE" / L"Plugins";
		const auto modDir = pluginsDir / L"MCMAutoTranslator";

		const auto language = ReadLanguage(pluginsDir / L"MCMAutoTranslator.ini");
		if (!language) {
			spdlog::error("MCMAutoTranslator.ini has no valid Language: nothing will be translated");
			return;
		}

		mcmat::settings::translateMCM = ReadSwitch(pluginsDir / L"MCMAutoTranslator.ini", L"TranslateMCM", true);
		mcmat::settings::translateModNames = ReadSwitch(pluginsDir / L"MCMAutoTranslator.ini", L"TranslateModNames", false);
		spdlog::info("translate MCM texts: {}, mod names: {}", mcmat::settings::translateMCM, mcmat::settings::translateModNames);
		if (!mcmat::settings::translateMCM && !mcmat::settings::translateModNames) {
			spdlog::warn("MCMAutoTranslator.ini: TranslateMCM and TranslateModNames are both 0: no MCM text will be translated");
		}

		auto userDir = SKSE::log::log_directory();
		if (!userDir) {
			spdlog::error("no SKSE folder in Documents: nothing will be translated");
			return;
		}
		*userDir /= "MCMAutoTranslator";

		std::string gameLanguage = "ENGLISH";
		if (const auto* setting = RE::GetINISetting("sLanguage:General"); setting && setting->GetString()) {
			gameLanguage = setting->GetString();
		}
		spdlog::info("language {}, game language {}", static_cast<int>(*language), gameLanguage);

		mcmat::store::Init(*language, *userDir, modDir);
		mcmat::api::SetReady();
		mcmat::engine::Init(modDir);
		mcmat::hook::Install();
		mcmat::worker::Start(dataDir, std::move(gameLanguage));
	}

	void OnSKSEMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (a_msg && a_msg->type == SKSE::MessagingInterface::kDataLoaded) {
			OnDataLoaded();
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	InitLog();
	SKSE::InitInfo info{};
	info.log = false;  // own logger above; the default would truncate and replace it
	SKSE::Init(a_skse, info);

	spdlog::info("MCM Auto Translator {} game {}", kVersion, a_skse->RuntimeVersion().string());

	if (auto* messaging = SKSE::GetMessagingInterface()) {
		messaging->RegisterListener(OnSKSEMessage);
	}
	return true;
}
