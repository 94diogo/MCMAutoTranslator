#include "PCH.h"

#include "Worker.h"

#include "Engine.h"
#include "Hook.h"
#include "Pipeline.h"
#include "Scan.h"
#include "Settings.h"
#include "Store.h"
#include "Text.h"

#include <future>
#include <map>
#include <unordered_set>

namespace mcmat::worker
{
	namespace
	{
		constexpr std::size_t kBatch = 48;  // about a quarter of a second: a call cannot be interrupted

		std::atomic_bool g_mainMenu = false;
		std::atomic_bool g_loading = false;
		std::atomic_int  g_noticeMods = 0;  // mods translated, waiting to be announced
		std::atomic<std::size_t> g_doneTexts = 0;  // translated in this round of work
		std::atomic<std::int64_t> g_lastProgress = 0;  // when the last progress notice was shown, ms
		std::atomic_bool g_scanning = true;     // until the first reading of the mods ends
		std::atomic_bool g_startShown = false;  // the "translating" notice, once per session

		std::mutex              g_wakeLock;
		std::condition_variable g_wake;

		std::filesystem::path g_dataDir;
		std::string           g_gameLanguage;

		// Main menu, or the game paused by a menu (but never a loading screen).
		bool Allowed()
		{
			if (g_loading) {
				return false;
			}
			if (g_mainMenu) {
				return true;
			}
			const auto* ui = RE::UI::GetSingleton();
			return ui && ui->numPausesGame > 0;
		}

		// a_unload: this thread owns the engine, so a long wait gives its memory back.
		void WaitAllowed(bool a_unload = false)
		{
			int waited = 0;
			while (!Allowed()) {
				std::this_thread::sleep_for(150ms);
				if (a_unload && ++waited == 400) {  // a minute of play
					engine::Unload();
				}
			}
		}

		std::string_view NoticeFormat(text::Lang a_lang)
		{
			switch (a_lang) {
			case text::Lang::kRussian:
				return "Перевод MCM завершён: {}"sv;
			case text::Lang::kJapanese:
				return "MCMの翻訳が完了しました: {}"sv;
			case text::Lang::kChinese:
				return "MCM 翻译完成: {}"sv;
			case text::Lang::kEnglish:
				return "MCM translation done: {} mods"sv;
			case text::Lang::kSpanish:
				return "Traducción de los MCM terminada: {} mods"sv;
			case text::Lang::kKorean:
				return "MCM 번역 완료: {}개 모드"sv;
			case text::Lang::kItalian:
				return "Traduzione degli MCM completata: {} mod"sv;
			case text::Lang::kGerman:
				return "Übersetzung der MCMs abgeschlossen: {} Mods"sv;
			case text::Lang::kPolish:
				return "Tłumaczenie MCM zakończone: {}"sv;
			case text::Lang::kArabic:
				return "اكتملت ترجمة قوائم MCM: {} مود"sv;
			case text::Lang::kUrdu:
				return "MCM کا ترجمہ مکمل: {} موڈز"sv;
			case text::Lang::kMarathi:
				return "MCM चे भाषांतर पूर्ण: {} मोड"sv;
			case text::Lang::kVietnamese:
				return "Đã dịch xong MCM: {} mod"sv;
			case text::Lang::kIcelandic:
				return "Þýðingu MCM lokið: {} mods"sv;
			case text::Lang::kIndonesian:
				return "Terjemahan MCM selesai: {} mod"sv;
			case text::Lang::kHindi:
				return "MCM का अनुवाद पूरा: {} मोड"sv;
			case text::Lang::kBengali:
				return "MCM অনুবাদ সম্পন্ন: {} মড"sv;
			case text::Lang::kChineseTraditional:
				return "MCM 翻譯完成: {} 個模組"sv;
			case text::Lang::kFrench:
				return "Traduction des MCM terminée : {} mods"sv;
			default:
				return "Tradução dos MCMs concluída: {} mods"sv;
			}
		}

		std::string_view ProgressFormat(text::Lang a_lang)
		{
			switch (a_lang) {
			case text::Lang::kRussian:
				return "Перевод MCM: {} из {}"sv;
			case text::Lang::kJapanese:
				return "MCMを翻訳中: {} / {}"sv;
			case text::Lang::kChinese:
				return "正在翻译MCM: {} / {}"sv;
			case text::Lang::kEnglish:
				return "Translating MCMs: {} of {} texts"sv;
			case text::Lang::kSpanish:
				return "Traduciendo MCM: {} de {} textos"sv;
			case text::Lang::kKorean:
				return "MCM 번역 중: {} / {}"sv;
			case text::Lang::kItalian:
				return "Traduzione MCM: {} su {} testi"sv;
			case text::Lang::kGerman:
				return "MCMs werden übersetzt: {} von {} Texten"sv;
			case text::Lang::kPolish:
				return "Tłumaczenie MCM: {} z {} tekstów"sv;
			case text::Lang::kArabic:
				return "ترجمة MCM: {} من {} نصًا"sv;
			case text::Lang::kUrdu:
				return "MCM کا ترجمہ: {} از {} متن"sv;
			case text::Lang::kMarathi:
				return "MCM चे भाषांतर: {} / {} मजकूर"sv;
			case text::Lang::kVietnamese:
				return "Đang dịch MCM: {} / {}"sv;
			case text::Lang::kIcelandic:
				return "Þýði MCM: {} af {} textum"sv;
			case text::Lang::kIndonesian:
				return "Menerjemahkan MCM: {} dari {} teks"sv;
			case text::Lang::kHindi:
				return "MCM का अनुवाद: {} / {} टेक्स्ट"sv;
			case text::Lang::kBengali:
				return "MCM অনুবাদ চলছে: {} / {}"sv;
			case text::Lang::kChineseTraditional:
				return "正在翻譯MCM: {} / {}"sv;
			case text::Lang::kFrench:
				return "Traduction des MCM : {} sur {} textes"sv;
			default:
				return "Traduzindo MCMs: {} de {} textos"sv;
			}
		}

		std::string_view StartNotice(text::Lang a_lang)
		{
			switch (a_lang) {
			case text::Lang::kRussian:
				return "Перевод MCM идёт, пока игра на паузе."sv;
			case text::Lang::kJapanese:
				return "MCMを翻訳中。ポーズ中に進みます。"sv;
			case text::Lang::kChinese:
				return "正在翻译MCM,游戏暂停时继续。"sv;
			case text::Lang::kEnglish:
				return "Translating MCMs. Continues while paused."sv;
			case text::Lang::kSpanish:
				return "Traduciendo MCM. Sigue con el juego en pausa."sv;
			case text::Lang::kKorean:
				return "MCM 번역 중. 일시 정지 중에 진행됩니다."sv;
			case text::Lang::kItalian:
				return "Traduzione degli MCM in corso. Continua anche a gioco in pausa."sv;
			case text::Lang::kGerman:
				return "MCMs werden übersetzt. Läuft bei pausiertem Spiel weiter."sv;
			case text::Lang::kFrench:
				return "Traduction des MCM en cours. Elle continue quand le jeu est en pause."sv;
			case text::Lang::kPolish:
				return "Tłumaczenie MCM trwa. Działa przy wstrzymanej grze."sv;
			case text::Lang::kArabic:
				return "ترجمة قوائم MCM جارية. تستمر عندما تكون اللعبة متوقفة."sv;
			case text::Lang::kUrdu:
				return "MCM کا ترجمہ جاری ہے۔ کھیل روکنے پر بھی جاری رہتا ہے۔"sv;
			case text::Lang::kMarathi:
				return "MCM चे भाषांतर सुरू आहे. खेळ थांबलेला असतानाही सुरू राहते."sv;
			case text::Lang::kVietnamese:
				return "Đang dịch MCM. Tiếp tục khi game tạm dừng."sv;
			case text::Lang::kIcelandic:
				return "Þýði MCM. Heldur áfram meðan leikurinn er í hléi."sv;
			case text::Lang::kIndonesian:
				return "Menerjemahkan MCM. Berlanjut saat game dijeda."sv;
			case text::Lang::kHindi:
				return "MCM का अनुवाद जारी है। गेम रुका होने पर भी चलता है।"sv;
			case text::Lang::kBengali:
				return "MCM অনুবাদ চলছে। গেম বিরতিতে থাকলেও চলবে।"sv;
			case text::Lang::kChineseTraditional:
				return "正在翻譯MCM,遊戲暫停時繼續。"sv;
			default:
				return "Traduzindo MCMs. Continua com o jogo pausado."sv;
			}
		}

		// Asks the game thread what each "$KEY" resolves to. Empty on timeout.
		std::vector<std::string> ResolveKeys(std::vector<std::string> a_keys)
		{
			struct Shared
			{
				std::vector<std::string>              keys;
				std::promise<std::vector<std::string>> done;
			};
			auto shared = std::make_shared<Shared>();
			shared->keys = std::move(a_keys);
			auto future = shared->done.get_future();

			WaitAllowed();  // not into a loading screen: the game would answer too late
			SKSE::GetTaskInterface()->AddTask([shared]() {
				// Nothing may leave a task: an exception here would take the game down.
				try {
					std::vector<std::string> values(shared->keys.size());
					for (std::size_t i = 0; i < shared->keys.size(); ++i) {
						if (auto value = hook::ResolveKey(shared->keys[i])) {
							values[i] = std::move(*value);
						}
					}
					shared->done.set_value(std::move(values));
				} catch (...) {
					try {
						shared->done.set_value({});
					} catch (...) {
					}
				}
			});

			if (future.wait_for(120s) != std::future_status::ready) {
				spdlog::warn("scan: the game did not answer the key lookup");
				return {};
			}
			return future.get();
		}

		void Scan()
		{
			// The suffix changes when the reading itself changes, so an update reads the mods again
			// (1.3: every language reads the other seven too; 1.4: German; 1.5: French).
			const auto fingerprint = scan::Fingerprint(g_dataDir) + "-r8";
			if (fingerprint == store::ScanFingerprint()) {
				spdlog::info("scan: nothing changed since the last one");
				return;
			}

			const auto started = std::chrono::steady_clock::now();
			const auto result = scan::Run(g_dataDir, g_gameLanguage, []() {
				WaitAllowed();
				return true;
			});
			for (const auto& warning : result.warnings) {
				spdlog::warn("scan: {}", warning);
			}

			// One group per script or file: the group is the context that tells
			// English labels from a translation already made by a person.
			std::map<std::string, std::vector<store::Job>> groups;
			for (const auto& item : result.literals) {
				groups[item.origin].push_back({ std::string(text::PeelTags(item.text).inner), {}, item.origin });
			}

			std::vector<std::string> keys;
			keys.reserve(result.keys.size());
			for (const auto& item : result.keys) {
				keys.push_back(item.text);
			}
			// First, so a key with no file in the game language resolves to its English text.
			store::SetFallbackKeys(result.fallbackKeys);
			const auto values = ResolveKeys(keys);
			spdlog::info("scan: {} of {} keys have a text ({} from the files)",
				std::ranges::count_if(values, [](const std::string& a_v) { return !a_v.empty(); }), keys.size(), result.fallbackKeys.size());
			for (std::size_t i = 0; i < values.size() && i < result.keys.size(); ++i) {
				if (!values[i].empty()) {
					groups[result.keys[i].origin].push_back({ std::string(text::PeelTags(values[i]).inner), {}, result.keys[i].origin });
				}
			}

			for (const auto& [origin, jobs] : groups) {
				store::QueueScanned(jobs);
			}
			// No answer for the keys: leave the fingerprint alone so the next
			// session scans again (texts already known are skipped then).
			const bool complete = std::ranges::none_of(result.warnings, [](const std::string& a_w) {
				return a_w.starts_with("cancelled") || a_w.starts_with("scan aborted") || a_w.starts_with("scan failed");
			});
			if (complete && (keys.empty() || !values.empty())) {
				store::SetScanFingerprint(fingerprint);
			}
			store::Save();

			const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
			spdlog::info("scan: {} scripts, {} with a menu, {} archives, {} texts, {} keys, {} to translate ({:.1f} s)",
				result.scriptsSeen, result.mcmScripts, result.archivesRead, result.literals.size(), result.keys.size(), store::Pending(), seconds);
		}

		// Sinal para o SKSE Menu Auto Translator (SMAT): evento com nome, manual-reset, sinalizado enquanto há lote em
		// andamento ou fila pendente. O SMAT espera por ele antes de traduzir (regra de convivência).
		HANDLE g_busy = nullptr;

		void SetBusy(bool a_busy)
		{
			if (g_busy) {
				if (a_busy) {
					::SetEvent(g_busy);
				} else {
					::ResetEvent(g_busy);
				}
			}
		}

		void Run()
		{
			// Just under normal, not idle: an idle thread holding a lock can stall the menu that waits for it.
			::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
			store::Load();
			store::OnQueued([]() {
				{
					std::scoped_lock lock(g_wakeLock);  // so the wake cannot fall between the check and the wait
				}
				g_wake.notify_all();
			});

			WaitAllowed();
			try {
				// Only the mod list chosen: the MCM texts are not read ahead. The names are
				// learned from the screen. The fingerprint stays, so turning the texts on scans.
				if (settings::translateMCM) {
					Scan();
				} else {
					spdlog::info("scan: skipped, MCM texts turned off in MCMAutoTranslator.ini");
				}
			} catch (const std::exception& e) {
				spdlog::error("scan: {}", e.what());
			} catch (...) {
				spdlog::error("scan: unknown error");
			}
			g_scanning = false;

			std::unordered_set<std::string> origins;
			std::size_t                     done = 0;
			auto                            lastSave = std::chrono::steady_clock::now();

			bool busyOn = false;  // set when this worker signals the event, cleared when it resets it

			for (;;) {
				if (store::Pending() == 0) {
					if (busyOn) {
							SetBusy(false);  // only when this worker set it: a test or the SMAT side may own the event
							busyOn = false;
						}
					if (done > 0) {
						// Nothing here may end the worker: the work itself is done.
						try {
							store::Save();
							spdlog::info("translated {} texts from {} mods", done, origins.size());
							if (g_mainMenu && !origins.empty()) {
								const int mods = static_cast<int>(origins.size());
								hook::MenuNotice("MCM Auto Translator - " + std::vformat(NoticeFormat(store::Language()), std::make_format_args(mods)));
							}
							if (!origins.empty()) {
								g_noticeMods += static_cast<int>(origins.size());
								SKSE::GetTaskInterface()->AddTask([]() { ShowNotice(); });
							}
						} catch (...) {
							spdlog::error("worker: the end of a round failed");
						}
						origins.clear();
						done = 0;
						g_doneTexts = 0;
					}
					std::unique_lock lock(g_wakeLock);
					if (!g_wake.wait_for(lock, 60s, []() { return store::Pending() > 0; })) {
						lock.unlock();
						engine::Unload();  // a minute with nothing to do: give the memory back
						continue;
					}
				}

				SetBusy(true);
					busyOn = true;
				WaitAllowed(true);
				auto jobs = store::Take(kBatch);
				if (jobs.empty()) {
					continue;
				}
				// A batch that fails (model not installed, engine error) is left out
				// for this session; the others go on.
				try {
					pipeline::TranslateBatch(jobs, origins, done);
					g_doneTexts = done;
					// At the main menu there is no HUD: the count goes on the menu itself.
					if (g_mainMenu) {
						const std::size_t total = done + store::Pending();
						hook::MenuNotice("MCM Auto Translator - " + std::vformat(ProgressFormat(store::Language()), std::make_format_args(done, total)));
					}
				} catch (const std::exception& e) {
					spdlog::error("translate: {}", e.what());
					std::this_thread::sleep_for(5s);
				} catch (...) {
					spdlog::error("translate: unknown error");
					std::this_thread::sleep_for(5s);
				}

				if (std::chrono::steady_clock::now() - lastSave > 20s) {
					store::Save();
					lastSave = std::chrono::steady_clock::now();
				}
			}
		}
	}

	void Start(std::filesystem::path a_dataDir, std::string a_gameLanguage)
	{
		g_dataDir = std::move(a_dataDir);
		g_gameLanguage = std::move(a_gameLanguage);
		g_busy = ::CreateEventW(nullptr, TRUE, FALSE, L"MCMAutoTranslator.Busy");
		std::thread([]() {
			try {
				Run();
			} catch (...) {
				spdlog::error("worker stopped");
			}
		}).detach();
	}

	void SetMainMenu(bool a_open)
	{
		g_mainMenu = a_open;
	}

	void SetLoading(bool a_open)
	{
		g_loading = a_open;
	}

	void ShowNotice()
	{
		if (g_mainMenu || g_loading) {
			return;
		}
		auto* ui = RE::UI::GetSingleton();
		if (!ui || !ui->IsMenuOpen(RE::HUDMenu::MENU_NAME)) {
			return;  // no HUD yet: the next menu that closes tries again
		}
		// In the game with work left: say it is on its way, and when it moves.
		if (g_noticeMods <= 0 && (g_scanning || store::Pending() > 0) && !g_startShown.exchange(true)) {
			try {
				RE::SendHUDMessage::ShowHUDMessage(std::string(StartNotice(store::Language())).c_str());
			} catch (...) {
			}
			return;
		}
		if (g_noticeMods <= 0) {
			// Still working: the count so far, at most every 20 seconds.
			const std::size_t left = store::Pending();
			const std::size_t done = g_doneTexts;
			const auto        now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
			if (left > 0 && done > 0 && now - g_lastProgress.load() >= 20000) {
				g_lastProgress = now;
				try {
					const std::size_t total = done + left;
					RE::SendHUDMessage::ShowHUDMessage(std::vformat(ProgressFormat(store::Language()), std::make_format_args(done, total)).c_str());
				} catch (...) {
				}
			}
			return;
		}
		const int mods = g_noticeMods.exchange(0);
		if (mods <= 0) {
			return;
		}
		try {
			const auto message = std::vformat(NoticeFormat(store::Language()), std::make_format_args(mods));
			RE::SendHUDMessage::ShowHUDMessage(message.c_str());
		} catch (...) {
		}
	}
}
