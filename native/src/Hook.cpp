#include "PCH.h"

#include "Hook.h"

#include <unordered_set>

#include "Settings.h"
#include "Store.h"
#include "Text.h"
#include "Worker.h"

namespace mcmat::hook
{
	namespace
	{
		constexpr auto kPanelPath = "_root.ConfigPanelFader.configPanel";
		constexpr auto kMarker = "_mcmatOn";

		enum class Kind
		{
			kModNames,   // remember, never translate (unless the player chose to translate the mod list)
			kPageNames,  // the mod gets the name back to pick the page: only the label changes
			kTexts,      // every string argument is text
			kInfo,       // the help line: text, or our progress note when the mod has none
			kValues,     // same, but never learned from the screen (names of things, typed text)
			kCursor,     // the mod wrote option values one by one; the list is about to redraw
		};

		struct Wrapped
		{
			const char* name;
			const char* saved;  // where the panel's own function is kept
			Kind        kind;
		};

		constexpr Wrapped kWrapped[] = {
			{ "setModNames", "_mcmatO_setModNames", Kind::kModNames },
			{ "setPageNames", "_mcmatO_setPageNames", Kind::kPageNames },
			{ "setOptionTextBuffer", "_mcmatO_setOptionTextBuffer", Kind::kTexts },
			{ "setOptionStrValueBuffer", "_mcmatO_setOptionStrValueBuffer", Kind::kValues },
			{ "setInfoText", "_mcmatO_setInfoText", Kind::kInfo },
			{ "setTitleText", "_mcmatO_setTitleText", Kind::kTexts },
			{ "setMenuDialogOptions", "_mcmatO_setMenuDialogOptions", Kind::kTexts },
			{ "showMessageDialog", "_mcmatO_showMessageDialog", Kind::kTexts },
			{ "invalidateOptionData", "_mcmatO_invalidateOptionData", Kind::kCursor },
		};

		std::atomic_bool          g_journalOpen = false;
		std::atomic_bool          g_installed = false;
		std::atomic_bool          g_attemptQueued = false;
		std::atomic_uint32_t      g_generation = 0;

		// Splits "$KEY{nested}" into the key and what goes in the braces.
		struct KeyParts
		{
			std::string key;
			std::string nested;
			bool        hasNested = false;
		};

		KeyParts SplitKey(std::string_view a_text)
		{
			KeyParts   parts;
			const auto open = a_text.find('{');
			if (open == std::string_view::npos || a_text.back() != '}') {
				parts.key = std::string(a_text);
				return parts;
			}
			parts.key = std::string(a_text.substr(0, open));
			parts.nested = std::string(a_text.substr(open + 1, a_text.size() - open - 2));
			parts.hasNested = true;
			return parts;
		}

		// Translations for texts shown together. An entry stays empty when the
		// text must go to the screen exactly as the mod sent it.
		std::vector<std::optional<std::string>> TranslateShown(const std::vector<std::string>& a_texts, bool a_learn = true, bool a_keepBraces = false, bool a_fixedList = false)
		{
			// "$KEY" entries are looked up by the text the game resolves them to.
			std::vector<std::string> plain(a_texts.size());
			std::vector<KeyParts>    keys(a_texts.size());
			// "<font color='#FFCC66'>Text</font>": the tags around a text are
			// set aside and put back around its translation.
			std::vector<std::string> inner(a_texts.size());
			std::vector<std::string> before(a_texts.size());
			std::vector<std::string> after(a_texts.size());
			for (std::size_t i = 0; i < a_texts.size(); ++i) {
				const auto parts = text::PeelTags(a_texts[i]);
				before[i] = std::string(parts.before);
				inner[i] = std::string(parts.inner);
				after[i] = std::string(parts.after);
			}
			for (std::size_t i = 0; i < a_texts.size(); ++i) {
				const auto& t = inner[i];
				if (t.size() > 1 && t[0] == '$') {
					keys[i] = SplitKey(t);
					if (auto value = ResolveKey(keys[i].key)) {
						// The file's text can carry its own tags: same split as the scan.
						const auto parts = text::PeelTags(*value);
						before[i] += parts.before;
						after[i] = std::string(parts.after) + after[i];
						plain[i] = std::string(parts.inner);
					}
				} else {
					plain[i] = t;
				}
			}

			auto found = store::Lookup(plain, a_learn, a_fixedList);
			// Values are not learned from the screen (they change all the time),
			// except a format with a slot ("{0} Points"), which is fixed text.
			if (!a_learn && a_keepBraces) {
				std::vector<std::string> formats;
				for (std::size_t i = 0; i < plain.size(); ++i) {
					if (!found[i] && plain[i].find('{') != std::string::npos) {
						formats.push_back(plain[i]);
					}
				}
				if (!formats.empty()) {
					(void)store::Lookup(formats, true);
				}
			}

			// For the log: what went to the screen as the mod wrote it, once each.
			{
				static std::unordered_set<std::string> told;
				for (std::size_t i = 0; i < a_texts.size(); ++i) {
					if (!found[i] && !a_texts[i].empty() && told.size() < 3000 && told.insert(a_texts[i]).second) {
						spdlog::info("as is: [{}] {}", a_texts[i].substr(0, 80), plain[i] == a_texts[i] ? std::string() : plain[i].substr(0, 80));
					}
				}
			}

			for (std::size_t i = 0; i < a_texts.size(); ++i) {
				if (!found[i] || keys[i].key.empty() || !keys[i].hasNested) {
					continue;
				}
				// "$KEY{value}": the value goes where the translation has "{}".
				const auto slot = found[i]->find("{}");
				if (slot == std::string::npos) {
					found[i].reset();
					continue;
				}
				std::string nested = keys[i].nested;
				if (nested.size() > 1 && nested[0] == '$') {
					if (auto value = ResolveKey(nested)) {
						nested = std::move(*value);
					} else {
						found[i].reset();
						continue;
					}
				}
				found[i]->replace(slot, 2, nested);
			}
			// Where the panel fills braces in (titles, help text) it strips them
			// from plain text: a text that still has them is safer left as the
			// mod sent it. Option values are stored raw ("{0} seconds") and keep theirs.
			for (auto& f : found) {
				if (!a_keepBraces && f && f->find('{') != std::string::npos) {
					f.reset();
				}
			}
			for (std::size_t i = 0; i < found.size(); ++i) {
				if (found[i] && (!before[i].empty() || !after[i].empty())) {
					found[i] = before[i] + *found[i] + after[i];
				}
			}
			return found;
		}

		// Calls a_fn for each entry of one of the panel's lists (_modList, _subList, _optionsList).
		template <class F>
		void ForEachEntry(RE::GFxValue& a_panel, const char* a_list, RE::GFxValue* a_listOut, F&& a_fn)
		{
			RE::GFxValue list;
			RE::GFxValue entries;
			if (!a_panel.GetMember(a_list, &list) || !list.IsObject()) {
				return;
			}
			if (!list.GetMember("entryList", &entries) || !entries.IsArray()) {
				return;
			}
			const auto count = std::min<std::uint32_t>(entries.GetArraySize(), 2048);
			for (std::uint32_t i = 0; i < count; ++i) {
				RE::GFxValue entry;
				if (entries.GetElement(i, &entry) && entry.IsObject()) {
					a_fn(entry);
				}
			}
			if (a_listOut) {
				*a_listOut = list;
			}
		}

		std::string MemberText(RE::GFxValue& a_entry, const char* a_name)
		{
			RE::GFxValue value;
			if (a_entry.GetMember(a_name, &value) && value.IsString()) {
				if (const char* str = value.GetString()) {
					return str;
				}
			}
			return {};
		}

		// Reads a_from of every entry, writes the translation to a_to. True if anything changed.
		bool TranslateEntries(RE::GFxValue& a_panel, const char* a_list, const char* a_from, const char* a_to, bool a_learn, bool a_keepBraces, RE::GFxValue* a_listOut = nullptr, bool a_fixedList = false)
		{
			std::vector<RE::GFxValue> entries;
			std::vector<std::string>  texts;
			ForEachEntry(a_panel, a_list, a_listOut, [&](RE::GFxValue& a_entry) {
				auto text = MemberText(a_entry, a_from);
				if (!text.empty()) {
					entries.push_back(a_entry);
					texts.push_back(std::move(text));
				}
			});
			if (texts.empty()) {
				return false;
			}
			const auto found = TranslateShown(texts, a_learn, a_keepBraces, a_fixedList);
			bool       changed = false;
			for (std::size_t i = 0; i < found.size(); ++i) {
				if (found[i]) {
					RE::GFxValue value;
					value.SetString(found[i]->c_str());  // copied by the player when stored
					entries[i].SetMember(a_to, value);
					changed = true;
				}
			}
			return changed;
		}

		void ExcludeModNames(RE::GFxValue& a_panel)
		{
			ForEachEntry(a_panel, "_modList", nullptr, [](RE::GFxValue& a_entry) {
				const auto name = MemberText(a_entry, "modName");
				if (!name.empty()) {
					store::Exclude(name);
					// A name given as "$KEY" reaches the title as the text it stands for.
					if (name[0] == '$') {
						if (const auto shown = ResolveKey(SplitKey(name).key)) {
							store::Exclude(*shown);
						}
					}
				}
			});
		}

		// The mod names of the list as it was last filled (UI thread only): with the
		// MCM texts off, the title is still translated when it is one of them.
		std::unordered_set<std::string> g_modNames;

		// The mod list was just filled. By default the names are remembered so they
		// stay as they are everywhere. When the player chose to translate them, only
		// the label changes (the panel picks the mod by modIndex) and the list is
		// sorted again by what it now shows, the same sort the panel itself uses.
		void OnModNames(RE::GFxValue& a_panel)
		{
			// Kept whatever TranslateModNames says: a mod name inside a sentence is never changed.
			std::vector<std::string> names;
			ForEachEntry(a_panel, "_modList", nullptr, [&names](RE::GFxValue& a_entry) {
				if (auto name = MemberText(a_entry, "modName"); !name.empty()) {
					names.push_back(std::move(name));
				}
			});
			store::SetProtectedNames(names);
			if (!settings::translateModNames) {
				ExcludeModNames(a_panel);
				return;
			}
			g_modNames.clear();
			g_modNames.insert(names.begin(), names.end());
			RE::GFxValue list;
			if (!TranslateEntries(a_panel, "_modList", "modName", "text", true, false, &list, true)) {
				return;
			}
			RE::GFxValue entries;
			if (list.GetMember("entryList", &entries) && entries.IsArray()) {
				std::array<RE::GFxValue, 2> args;
				args[0].SetString("text");
				args[1].SetNumber(1.0);  // Array.CASEINSENSITIVE
				entries.Invoke("sortOn", nullptr, args.data(), args.size());
			}
			list.Invoke("InvalidateData");
		}

		class Handler : public RE::GFxFunctionHandler
		{
		public:
			void Call(Params& a_params) override
			{
				const auto index = static_cast<std::size_t>(reinterpret_cast<std::uintptr_t>(a_params.userData));
				if (index >= std::size(kWrapped) || !a_params.thisPtr || !a_params.thisPtr->IsObject()) {
					return;
				}
				const auto& wrapped = kWrapped[index];
				auto&       panel = *a_params.thisPtr;

				std::vector<RE::GFxValue> args;
				std::vector<std::string>  replaced;  // keeps the new strings alive through the call
				// The player turned the MCM texts off: only the mod list is touched, and
				// the title when it is the name of the mod picked in that list.
				const bool texts = settings::translateMCM || wrapped.kind == Kind::kModNames;
				try {
					if (!texts) {
						if (settings::translateModNames && std::string_view(wrapped.name) == "setTitleText" && a_params.argCount >= 1 &&
							a_params.args[0].IsString() && a_params.args[0].GetString() && g_modNames.contains(a_params.args[0].GetString())) {
							Prepare(a_params, true, args, replaced);
						}
					} else if (wrapped.kind == Kind::kTexts || wrapped.kind == Kind::kValues || wrapped.kind == Kind::kInfo) {
						Prepare(a_params, wrapped.kind != Kind::kValues, args, replaced);
						if (wrapped.kind == Kind::kInfo && args.empty()) {
							Progress(a_params, args, replaced);
						}
					} else if (wrapped.kind == Kind::kCursor) {
						TranslateEntries(panel, "_optionsList", "strValue", "strValue", false, true);
					}
				} catch (...) {
					args.clear();  // anything wrong: the mod's own text goes through untouched
				}

				if (args.size() == a_params.argCount && !args.empty()) {
					panel.Invoke(wrapped.saved, a_params.retVal, args.data(), args.size());
				} else {
					panel.Invoke(wrapped.saved, a_params.retVal, a_params.args, a_params.argCount);
				}

				try {
					if (wrapped.kind == Kind::kModNames) {
						OnModNames(panel);
					} else if (wrapped.kind == Kind::kPageNames && texts) {
						RE::GFxValue list;
						if (TranslateEntries(panel, "_subList", "pageName", "text", true, false, &list)) {
							list.Invoke("InvalidateData");
						}
					}
				} catch (...) {
				}
			}

		private:
			// An option with no help text, while texts are still waiting: the
			// empty line says so, or the player takes the English for a fault.
			static void Progress(Params& a_params, std::vector<RE::GFxValue>& a_args, std::vector<std::string>& a_replaced)
			{
				if (a_params.argCount < 1 || !a_params.args[0].IsString()) {
					return;
				}
				if (const char* str = a_params.args[0].GetString(); str && *str) {
					return;
				}
				const auto left = store::Pending();
				if (left == 0) {
					return;
				}
				std::string_view format;
				switch (store::Language()) {
				case text::Lang::kRussian:
					format = "MCM Auto Translator: осталось перевести {}. Откройте страницу снова, чтобы увидеть перевод."sv;
					break;
				case text::Lang::kJapanese:
					format = "MCM Auto Translator: 翻訳中(残り {})。ページを開き直すと反映されます。"sv;
					break;
				case text::Lang::kChinese:
					format = "MCM Auto Translator: 正在翻译(剩余 {})。重新打开页面即可看到。"sv;
					break;
				case text::Lang::kEnglish:
					format = "MCM Auto Translator: {} texts left to translate. Open the page again to see them."sv;
					break;
				case text::Lang::kSpanish:
					format = "MCM Auto Translator: faltan {} textos. Vuelve a abrir la página para ver la traducción."sv;
					break;
				case text::Lang::kKorean:
					format = "MCM Auto Translator: 번역 중(남은 항목 {}). 페이지를 다시 열면 반영됩니다."sv;
					break;
				case text::Lang::kItalian:
					format = "MCM Auto Translator: mancano {} testi. Riapri la pagina per vedere la traduzione."sv;
					break;
				case text::Lang::kGerman:
					format = "MCM Auto Translator: noch {} Texte. Öffne die Seite erneut, um die Übersetzung zu sehen."sv;
					break;
				case text::Lang::kFrench:
					format = "MCM Auto Translator : encore {} textes. Rouvrez la page pour voir la traduction."sv;
					break;
				case text::Lang::kPolish:
					format = "MCM Auto Translator: zostało {} tekstów. Otwórz stronę ponownie, aby zobaczyć tłumaczenie."sv;
					break;
				case text::Lang::kArabic:
					format = "MCM Auto Translator: تبقى {} نصوص. أعد فتح الصفحة لرؤية الترجمة."sv;
					break;
				case text::Lang::kUrdu:
					format = "MCM Auto Translator: {} متن باقی ہیں۔ ترجمہ دیکھنے کے لیے صفحہ دوبارہ کھولیں۔"sv;
					break;
				case text::Lang::kMarathi:
					format = "MCM Auto Translator: {} मजकूर बाकी आहेत. भाषांतर पाहण्यासाठी पृष्ठ पुन्हा उघडा."sv;
					break;
				case text::Lang::kVietnamese:
					format = "MCM Auto Translator: còn {} văn bản. Mở lại trang để xem bản dịch."sv;
					break;
				case text::Lang::kIcelandic:
					format = "MCM Auto Translator: {} textar eftir. Opnaðu síðuna aftur til að sjá þýðinguna."sv;
					break;
				case text::Lang::kIndonesian:
					format = "MCM Auto Translator: sisa {} teks. Buka kembali halaman untuk melihat terjemahannya."sv;
					break;
				case text::Lang::kHindi:
					format = "MCM Auto Translator: {} टेक्स्ट बाकी हैं। अनुवाद देखने के लिए पेज फिर से खोलें।"sv;
					break;
				case text::Lang::kBengali:
					format = "MCM Auto Translator: {}টি লেখা বাকি। অনুবাদ দেখতে পাতাটি আবার খুলুন।"sv;
					break;
				case text::Lang::kChineseTraditional:
					format = "MCM Auto Translator: 還剩 {} 段文字。重新打開頁面即可看到翻譯。"sv;
					break;
				default:
					format = "MCM Auto Translator: faltam {} textos. Reabra a página para ver a tradução."sv;
					break;
				}
				a_args.assign(a_params.args, a_params.args + a_params.argCount);
				a_replaced.push_back(std::vformat(format, std::make_format_args(left)));
				a_args[0].SetString(a_replaced.back().c_str());
			}

			static void Prepare(Params& a_params, bool a_learn, std::vector<RE::GFxValue>& a_args, std::vector<std::string>& a_replaced)
			{
				std::vector<std::string> texts;
				std::vector<std::size_t> where;
				for (std::uint32_t i = 0; i < a_params.argCount; ++i) {
					const auto& arg = a_params.args[i];
					if (arg.IsString()) {
						if (const char* str = arg.GetString(); str && *str) {
							texts.emplace_back(str);
							where.push_back(i);
						}
					}
				}
				if (texts.empty()) {
					return;
				}
				auto found = TranslateShown(texts, a_learn, !a_learn);
				if (std::ranges::none_of(found, [](const auto& a_f) { return a_f.has_value(); })) {
					return;
				}
				a_args.assign(a_params.args, a_params.args + a_params.argCount);
				a_replaced.reserve(found.size());  // no reallocation: the values point into it
				for (std::size_t i = 0; i < found.size(); ++i) {
					if (found[i]) {
						a_replaced.push_back(std::move(*found[i]));
						a_args[where[i]].SetString(a_replaced.back().c_str());
					}
				}
			}
		};

		// Never freed: at exit the player's memory is gone before static destructors run.
		Handler* TheHandler()
		{
			static Handler* handler = new Handler;  // starts with one reference, ours
			return handler;
		}

		// UI thread. True when there is nothing left to do for this menu.
		bool TryInstall()
		{
			auto* ui = RE::UI::GetSingleton();
			if (!ui) {
				return true;
			}
			const auto menu = ui->GetMenu(RE::JournalMenu::MENU_NAME);
			if (!menu || !menu->uiMovie) {
				return false;  // not there yet; the attempts stop by themselves when the journal closes
			}
			auto* movie = menu->uiMovie.get();

			RE::GFxValue panel;
			if (!movie->GetVariable(&panel, kPanelPath) || !panel.IsObject()) {
				return false;  // SkyUI has not built the panel yet
			}
			if (panel.HasMember(kMarker)) {
				return true;
			}
			// All or nothing: a panel still loading has none of its functions yet.
			std::vector<RE::GFxValue> originals(std::size(kWrapped));
			for (std::size_t i = 0; i < std::size(kWrapped); ++i) {
				if (!panel.GetMember(kWrapped[i].name, &originals[i]) || !originals[i].IsObject()) {
					return false;
				}
			}

			auto* handler = TheHandler();
			for (std::size_t i = 0; i < std::size(kWrapped); ++i) {
				RE::GFxValue function;
				movie->CreateFunction(&function, handler, reinterpret_cast<void*>(static_cast<std::uintptr_t>(i)));
				panel.SetMember(kWrapped[i].saved, originals[i]);
				panel.SetMember(kWrapped[i].name, function);
			}
			panel.SetMember(kMarker, RE::GFxValue(true));
			OnModNames(panel);  // the list may have been filled before the wrap was in place
			spdlog::info("panel: wrapped");
			return true;
		}

		// The panel is built some frames after the journal opens, so a helper
		// thread paces the attempts. Each attempt is one task on the UI thread;
		// the task never queues itself again.
		void StartInstalling()
		{
			const auto generation = ++g_generation;
			g_installed = false;
			try {
			std::thread([generation]() {
				// No limit: the journal can stay open a long time before the MCM is entered.
				for (int attempt = 0;; attempt = std::min(attempt + 1, 50)) {
					if (g_generation != generation || !g_journalOpen || g_installed) {
						return;
					}
					// One attempt in the queue at a time: a game that is not drawing does not pile them up.
					if (!g_attemptQueued.exchange(true)) {
						SKSE::GetTaskInterface()->AddUITask([generation]() {
							g_attemptQueued = false;
							try {
								if (g_generation == generation && g_journalOpen && !g_installed && TryInstall()) {
									g_installed = true;
								}
							} catch (...) {
								g_installed = true;  // not again for this opening
							}
						});
					}
					std::this_thread::sleep_for(attempt < 50 ? 20ms : 100ms);
				}
			}).detach();
			} catch (...) {
				// No thread to spare: this opening of the journal goes untranslated.
			}
		}

		class MenuSink : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
		{
		public:
			RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
			{
				if (!a_event) {
					return RE::BSEventNotifyControl::kContinue;
				}
				const std::string_view name = a_event->menuName.c_str() ? a_event->menuName.c_str() : "";
				if (name == RE::MainMenu::MENU_NAME) {
					worker::SetMainMenu(a_event->opening);
				} else if (name == RE::LoadingMenu::MENU_NAME) {
					worker::SetLoading(a_event->opening);
				} else if (name == RE::JournalMenu::MENU_NAME) {
					g_journalOpen = a_event->opening;
					if (a_event->opening) {
						StartInstalling();
					} else {
						++g_generation;
					}
				}
				if (!a_event->opening) {
					worker::ShowNotice();
				}
				return RE::BSEventNotifyControl::kContinue;
			}
		};
	}

	void Install()
	{
		static MenuSink sink;
		if (auto* ui = RE::UI::GetSingleton()) {
			ui->AddEventSink<RE::MenuOpenCloseEvent>(&sink);
			worker::SetMainMenu(ui->IsMenuOpen(RE::MainMenu::MENU_NAME));
			worker::SetLoading(ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME));
		}
	}

	void MenuNotice(std::string a_text)
	{
		static constexpr double kMaxDepth = 1048575.0;  // highest depth ActionScript 2 accepts
		SKSE::GetTaskInterface()->AddUITask([text = std::move(a_text)]() {
			try {
				auto* ui = RE::UI::GetSingleton();
				auto  menu = ui ? ui->GetMenu(RE::MainMenu::MENU_NAME) : nullptr;
				auto* movie = menu ? menu->uiMovie.get() : nullptr;
				if (!movie) {
					return;
				}
				RE::GFxValue root;
				if (!movie->GetVariable(&root, "_root") || !root.IsObject()) {
					return;
				}
				// A clip of our own holds the text: a text field cannot change depth, a clip can.
				RE::GFxValue clip;
				if (!root.GetMember("mcmatNoticeClip", &clip) || !clip.IsDisplayObject()) {
					// The next free depth: never on top of something another menu mod put there.
					RE::GFxValue depth;
					root.Invoke("getNextHighestDepth", &depth);
					if (!depth.IsNumber() || depth.GetNumber() > kMaxDepth) {
						return;  // the menu is full up to the top depth: no room to add anything
					}
					std::array<RE::GFxValue, 2> clipArgs;
					clipArgs[0].SetString("mcmatNoticeClip");
					clipArgs[1].SetNumber(depth.GetNumber());
					root.Invoke("createEmptyMovieClip", nullptr, clipArgs.data(), clipArgs.size());
					if (!root.GetMember("mcmatNoticeClip", &clip) || !clip.IsDisplayObject()) {
						static bool told = false;
						if (!std::exchange(told, true)) {
							spdlog::warn("menu notice: the clip could not be made");
						}
						return;
					}
				}
				RE::GFxValue field;
				if (!clip.GetMember("notice", &field) || !field.IsDisplayObject()) {
					// The visible area, in the menu's own units: top left corner.
					const auto                  rect = movie->GetVisibleFrameRect();
					std::array<RE::GFxValue, 6> args;
					args[0].SetString("notice");
					args[1].SetNumber(1.0);
					args[2].SetNumber(rect.left + 40.0);
					args[3].SetNumber(rect.top + 30.0);
					args[4].SetNumber(900.0);
					args[5].SetNumber(30.0);
					clip.Invoke("createTextField", nullptr, args.data(), args.size());
					if (!clip.GetMember("notice", &field) || !field.IsDisplayObject()) {
						static bool told = false;
						if (!std::exchange(told, true)) {
							spdlog::warn("menu notice: the text field could not be made");
						}
						return;
					}
					RE::GFxValue format;
					movie->CreateObject(&format, "TextFormat");
					if (format.IsObject()) {
						format.SetMember("font", "$EverywhereMediumFont");
						format.SetMember("size", 20.0);
						format.SetMember("color", 0xE8E4D8);
						field.SetMember("embedFonts", true);
						field.Invoke("setNewTextFormat", nullptr, &format, 1);
					}
					field.SetMember("selectable", false);
					field.SetMember("autoSize", "left");  // a long line grows instead of being cut
					spdlog::info("menu notice: shown");
				}
				// Kept on top: a menu mod that adds its own clips later does not hide it.
				RE::GFxValue depth;
				RE::GFxValue ownDepth;
				root.Invoke("getNextHighestDepth", &depth);
				clip.Invoke("getDepth", &ownDepth);
				if (depth.IsNumber() && ownDepth.IsNumber() && depth.GetNumber() - 1.0 > ownDepth.GetNumber() && depth.GetNumber() <= kMaxDepth) {
					RE::GFxValue arg(depth.GetNumber());
					clip.Invoke("swapDepths", nullptr, &arg, 1);
				}
				field.SetText(text.c_str());
			} catch (...) {
			}
		});
	}

	std::optional<std::string> ResolveKey(const std::string& a_key)
	{
		if (a_key.size() < 2 || a_key[0] != '$') {
			return std::nullopt;
		}
		// The game's own table for the language it runs in. It lives as long as
		// the game does, so the reference taken here is kept.
		static RE::BSScaleformTranslator* table = nullptr;
		if (!table) {
			auto* manager = RE::BSScaleformManager::GetSingleton();
			auto* loader = manager ? manager->loader : nullptr;
			auto* translator = loader ? loader->GetStateAddRef<RE::GFxTranslator>(RE::GFxState::StateType::kTranslator) : nullptr;
			table = translator ? skyrim_cast<RE::BSScaleformTranslator*>(translator) : nullptr;
			static bool told = false;
			if (!std::exchange(told, true)) {
				spdlog::info("keys: game table {}", table ? "found" : "not found, using the files");
			}
		}
		if (table) {
			const auto&              map = table->translator.translationMap;
			const RE::BSFixedStringW key(text::Widen(a_key).c_str());
			if (const auto it = map.find(key); it != map.end()) {
				if (const wchar_t* value = it->second.c_str(); value && *value) {
					static bool hit = false;
					if (!std::exchange(hit, true)) {
						spdlog::info("keys: game table answers");
					}
					return text::Narrow(value);
				}
			}
		}
		// No file for that language: the mod's English file, read by the scan.
		if (auto value = store::FallbackKey(a_key)) {
			return value;
		}
		// A key that takes a value is written "$KEY{}" in the files.
		if (!a_key.ends_with("{}")) {
			return ResolveKey(a_key + "{}");
		}
		return std::nullopt;
	}
}
