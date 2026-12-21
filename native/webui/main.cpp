#include "PCH.h"

#include "Bridge.h"
#include "Frameworks.h"

#include <spdlog/sinks/basic_file_sink.h>

// MCM Auto Translator - Web UI: optional file. Translates the visible text of pages built with
// Prisma UI and Magelight UI (and PRiSMA Redux menus) with the main plugin's language, models and cache.
namespace
{
	constexpr auto kVersion = "1.6.0"sv;

	bool g_active = false;

	std::filesystem::path DataDir()
	{
		wchar_t     buffer[MAX_PATH * 4]{};
		const DWORD length = ::GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(std::size(buffer)));
		return std::filesystem::path(std::wstring(buffer, length)).parent_path() / L"Data";
	}

	// MCMAutoTranslator_WebUI.ini, [General]: PrismaUI, MagelightUI, ScanFiles (1 = on, the default).
	// A way out for the player if one framework's pages misbehave with the translation.
	bool Setting(const wchar_t* a_key)
	{
		const auto ini = DataDir() / L"SKSE" / L"Plugins" / L"MCMAutoTranslator_WebUI.ini";
		return ::GetPrivateProfileIntW(L"General", a_key, 1, ini.c_str()) != 0;
	}

	void InitLog()
	{
		auto path = SKSE::log::log_directory();
		if (!path) {
			return;
		}
		*path /= "MCMAutoTranslator_WebUI.log";
		try {
			auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
			auto logger = std::make_shared<spdlog::logger>("mcmat-web", std::move(sink));
			logger->set_level(spdlog::level::info);
			logger->flush_on(spdlog::level::info);
			logger->set_pattern("[%H:%M:%S.%e] %v");
			spdlog::set_default_logger(std::move(logger));
		} catch (...) {
		}
	}

	void OnSKSEMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg) {
			return;
		}
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kPostLoad:
			g_active = mcmat::webui::bridge::Init();
			if (g_active && Setting(L"PrismaUI")) {
				mcmat::webui::prisma::Install();
			}
			break;
		case SKSE::MessagingInterface::kDataLoaded:
			if (g_active) {
				if (Setting(L"MagelightUI")) {
					mcmat::webui::magelight::Start();
				}
				if (Setting(L"ScanFiles")) {
					mcmat::webui::scan::Run(DataDir());
				}
			}
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	InitLog();
	SKSE::InitInfo info{};
	info.log = false;
	SKSE::Init(a_skse, info);
	spdlog::info("MCM Auto Translator - Web UI {} game {}", kVersion, a_skse->RuntimeVersion().string());
	if (auto* messaging = SKSE::GetMessagingInterface()) {
		messaging->RegisterListener(OnSKSEMessage);
	}
	return true;
}
