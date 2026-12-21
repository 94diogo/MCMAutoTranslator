#include "PCH.h"

#include "Bridge.h"
#include "Frameworks.h"
#include "PageScript.h"

#define MAGELIGHT_API_NO_LOADER
#include "extern/MagelightUI_API.h"

// Magelight UI (Nexus 193303, MIT). Its views are numbered from 1 and any plugin may run script and add
// a listener in any view (docs/CPP.md, "Trust model"). Many views come from manifest files and are
// created by the host itself, so instead of wrapping a creation call a thread of ours looks for new
// ids every two seconds and asks each page, one question at a time, whether our script is there.
namespace mcmat::webui::magelight
{
	namespace
	{
		using namespace MAGELIGHT_API;

		const MagelightApi4* g_api = nullptr;

		constexpr auto kListener = "matAutoTranslate";
		constexpr auto kSend = "function(s){var m=window.magelight;if(m&&typeof m.send==='function'){m.send('matAutoTranslate',s);return true;}return false;}";
		constexpr ViewId kLookAhead = 24;  // ids past the highest seen, every round

		struct Seen
		{
			bool listener = false;
			std::atomic_bool asking = false;  // one question in flight per view: a sleeping page keeps one, not a pile
			std::atomic_bool send = false;    // the answer said the script is missing: our thread sends it
			std::atomic_int  yes = 0;         // answers "script is there" in a row: asked less often
			int              wait = 0;        // rounds to skip before the next question
			int              blind = 0;       // rounds left before the next send without a question
			int              blindGap = 8;    // doubles after each one, up to 256 rounds (a page never loaded keeps one copy per send)
		};

		std::mutex                                       g_lock;
		std::unordered_map<ViewId, std::shared_ptr<Seen>> g_views;  // shared: a late answer keeps its entry alive
		ViewId                                           g_highest = 0;  // Round's thread only

		void OnListener(ViewId a_view, const char* a_argument, void*)
		{
			if (a_argument) {
				bridge::OnMessage(1, a_argument, a_view);
			}
		}

		// The v1 listener carries no view: the page puts its own id in the message.
		void OnListenerOld(const char* a_argument)
		{
			if (a_argument) {
				bridge::OnMessage(1, a_argument);
			}
		}

		void Send(ViewId a_view)
		{
			if (bridge::IsOff(1, a_view)) {
				return;  // the script turned itself off on this page: never again this session
			}
			try {
				const auto script = PageScript(std::to_string(a_view), kSend);
				g_api->InvokeJS(a_view, script.c_str());
			} catch (...) {
			}
		}

		void OnAnswer(ViewId a_view, const char* a_result, const char*, void*)
		{
			std::shared_ptr<Seen> seen;
			{
				std::scoped_lock lock(g_lock);
				if (const auto it = g_views.find(a_view); it != g_views.end()) {
					seen = it->second;
				}
			}
			if (!seen) {
				return;
			}
			// Kept short: this runs on the owner mod's event thread.
			if (!a_result || std::string_view(a_result) != "1") {
				seen->yes = 0;
				seen->send = true;  // new or reloaded page: sent from our thread, never from the owner's event thread
			} else {
				++seen->yes;
			}
			seen->asking = false;
		}

		void Round()
		{
			const ViewId highest = g_highest;
			for (ViewId id = 1; id <= highest + kLookAhead; ++id) {
				const bool valid = g_api->IsViewValid(id);
				if (valid && id > g_highest) {
					g_highest = id;  // never goes down: a gap of closed views is not the end
				}
				std::shared_ptr<Seen> seen;
				{
					std::scoped_lock lock(g_lock);
					auto it = g_views.find(id);
					if (!valid) {
						if (it != g_views.end() && !it->second->asking) {
							g_views.erase(it);  // gone (ids are never reused)
						}
						continue;
					}
					if (it == g_views.end()) {
						it = g_views.emplace(id, std::make_shared<Seen>()).first;
					}
					seen = it->second;
				}
				if (!seen->listener) {
					if (g_api->RegisterJSListenerEx(id, kListener, OnListener, nullptr) != Result::Ok) {
						g_api->RegisterJSListener(id, kListener, OnListenerOld);  // view made through the v1-v3 API
					}
					seen->listener = true;
					spdlog::info("magelight: page {}", id);
				}
				if (bridge::IsOff(1, id)) {
					continue;  // the script turned itself off here: nothing more to check this session
				}
				if (seen->send.exchange(false)) {
					Send(id);  // the script guards itself: a second copy does nothing
				}
				if (seen->wait > 0) {
					--seen->wait;
					continue;
				}
				if (seen->asking.exchange(true)) {
					// Unanswered: a page that has not loaded yet keeps it until it does. Never ask again before the
					// answer, or a page that is never opened would pile copies in its queue (shared with its owner).
					continue;
				}
				if (g_api->EvalJS(id, "window.__matOk===1?'1':'0'", OnAnswer, nullptr) == Result::Ok) {
					seen->wait = std::min(seen->yes.load(), 4);  // 2 s, then up to every 10 s while the script stays
					continue;
				}
				// No answer possible (a view without a v4 owner): send the script now and then; it guards itself.
				seen->asking = false;
				if (seen->blind-- <= 0) {
					seen->blind = seen->blindGap;
					seen->blindGap = std::min(seen->blindGap * 2, 256);
					Send(id);
				}
			}
		}
	}

	void Start()
	{
		const auto module = ::GetModuleHandleW(L"Magelight.dll");
		if (!module) {
			return;
		}
		using RequestFn = const void* (*)(std::uint32_t);
		const auto request = reinterpret_cast<RequestFn>(::GetProcAddress(module, "Magelight_RequestApi"));
		g_api = request ? static_cast<const MagelightApi4*>(request(kApiVersion4)) : nullptr;
		if (!g_api || g_api->apiVersion != kApiVersion4 || g_api->hostVersionNumber < 1400) {
			spdlog::warn("magelight: host too old (needs 0.14.0 or newer), pages will not be translated");
			g_api = nullptr;
			return;
		}
		bridge::SetSender(1, [](std::uint64_t a_view, const std::string& a_script) {
			g_api->InvokeJS(a_view, a_script.c_str());
		});
		std::thread([]() {
			::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
			for (;;) {
				try {
					Round();
				} catch (...) {
					spdlog::error("magelight: a round failed");
				}
				std::this_thread::sleep_for(2s);
			}
		}).detach();
		spdlog::info("magelight: found (host {}), pages will be translated", g_api->hostVersion ? g_api->hostVersion : "?");
	}
}
