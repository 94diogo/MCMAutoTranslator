#include "PCH.h"

#include "Bridge.h"

#include <unordered_set>

#include "../include/MCMAutoTranslatorAPI.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

namespace mcmat::webui::bridge
{
	namespace
	{
		struct Message
		{
			int           framework;
			std::uint64_t view;
			std::vector<std::string> texts;
		};

		const MCMAT_API::Api1*  g_api = nullptr;
		std::mutex              g_lock;
		std::unordered_set<std::uint64_t> g_off;  // pages whose script turned itself off

		std::uint64_t Key(int a_framework, std::uint64_t a_view)
		{
			return (static_cast<std::uint64_t>(a_framework) << 62) ^ a_view;
		}
		std::condition_variable g_wake;
		std::deque<Message>     g_queue;
		SendFn                  g_send[2];
		bool                    g_started = false;

		constexpr std::size_t kMaxQueue = 64;  // pages ask again later: dropping is safe

		std::vector<std::string> Split(std::string_view a_text, char a_sep)
		{
			std::vector<std::string> out;
			std::size_t start = 0;
			while (start <= a_text.size()) {
				const auto end = a_text.find(a_sep, start);
				const auto piece = a_text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
				if (!piece.empty()) {
					out.emplace_back(piece);
				}
				if (end == std::string_view::npos) {
					break;
				}
				start = end + 1;
			}
			return out;
		}

		void Handle(Message& a_msg)
		{
			WaitReady();
			std::vector<const char*> ptrs;
			ptrs.reserve(a_msg.texts.size());
			for (const auto& t : a_msg.texts) {
				ptrs.push_back(t.c_str());
			}
			struct Answers
			{
				std::vector<std::string>* texts;
				std::string               pairs;
				std::size_t               count = 0;
			} answers{ &a_msg.texts, {}, 0 };
			g_api->Lookup(ptrs.data(), static_cast<std::uint32_t>(ptrs.size()),
				[](void* a_user, std::uint32_t a_index, const char* a_translation) {
					auto* a = static_cast<Answers*>(a_user);
					if (!a_translation || a_index >= a->texts->size() || (*a->texts)[a_index] == a_translation) {
						return;
					}
					a->pairs += a->count++ ? "," : "";
					a->pairs += Quote((*a->texts)[a_index]);
					a->pairs += ',';
					a->pairs += Quote(a_translation);
				},
				&answers);
			if (answers.count == 0) {
				return;
			}
			SendFn send;
			{
				std::scoped_lock lock(g_lock);
				send = g_send[a_msg.framework];
			}
			if (send) {
				send(a_msg.view, "window.__matApply&&window.__matApply([" + answers.pairs + "]);");
			}
		}

		void Run()
		{
			for (;;) {
				Message msg;
				{
					std::unique_lock lock(g_lock);
					g_wake.wait(lock, []() { return !g_queue.empty(); });
					msg = std::move(g_queue.front());
					g_queue.pop_front();
				}
				try {
					Handle(msg);
				} catch (...) {
					spdlog::error("bridge: a message failed");
				}
			}
		}
	}

	bool Init()
	{
		const auto module = ::GetModuleHandleW(L"MCMAutoTranslator.dll");
		const auto get = module ? reinterpret_cast<MCMAT_API::GetApiFn>(::GetProcAddress(module, "MCMAT_GetApi")) : nullptr;
		g_api = get ? static_cast<const MCMAT_API::Api1*>(get(MCMAT_API::kVersion1)) : nullptr;
		if (!g_api) {
			spdlog::error("MCM Auto Translator 1.6.0 or newer not found: web pages will not be translated");
			return false;
		}
		std::scoped_lock lock(g_lock);
		if (!g_started) {
			g_started = true;
			std::thread([]() {
				::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
				Run();
			}).detach();
		}
		return true;
	}

	void WaitReady()
	{
		while (g_api && !g_api->IsReady()) {
			std::this_thread::sleep_for(500ms);
		}
	}

	void SetSender(int a_framework, SendFn a_send)
	{
		std::scoped_lock lock(g_lock);
		g_send[a_framework] = std::move(a_send);
	}

	void OnMessage(int a_framework, std::string_view a_message, std::uint64_t a_viewHint)
	{
		if (!g_api || a_framework < 0 || a_framework > 1) {
			return;
		}
		const auto sep = a_message.find('\x1e');
		if (sep == std::string_view::npos) {
			return;
		}
		std::uint64_t view = a_viewHint;
		if (view == 0) {
			const auto head = a_message.substr(0, sep);
			if (std::from_chars(head.data(), head.data() + head.size(), view).ec != std::errc{} || view == 0) {
				return;
			}
		}
		if (a_message.substr(sep + 1) == "\x1doff") {
			std::scoped_lock lock(g_lock);
			if (g_off.insert(Key(a_framework, view)).second) {
				spdlog::warn("{} page {}: errors right after the translation, original texts put back; left alone this session",
					a_framework == 0 ? "prisma" : "magelight", view);
			}
			return;
		}
		auto texts = Split(a_message.substr(sep + 1), '\x1f');
		if (texts.empty()) {
			return;
		}
		{
			std::scoped_lock lock(g_lock);
			if (g_queue.size() >= kMaxQueue) {
				return;
			}
			g_queue.push_back({ a_framework, view, std::move(texts) });
		}
		g_wake.notify_one();
	}

	bool IsOff(int a_framework, std::uint64_t a_view)
	{
		std::scoped_lock lock(g_lock);
		return g_off.contains(Key(a_framework, a_view));
	}

	void Queue(const std::vector<std::string>& a_texts, const std::string& a_origin)
	{
		if (!g_api || a_texts.empty()) {
			return;
		}
		std::vector<const char*> ptrs;
		ptrs.reserve(a_texts.size());
		for (const auto& t : a_texts) {
			ptrs.push_back(t.c_str());
		}
		g_api->Queue(ptrs.data(), static_cast<std::uint32_t>(ptrs.size()), a_origin.c_str());
	}

	std::string Quote(std::string_view a_text)
	{
		std::string out;
		out.reserve(a_text.size() + 2);
		out += '"';
		for (std::size_t i = 0; i < a_text.size(); ++i) {
			const auto c = static_cast<unsigned char>(a_text[i]);
			switch (c) {
			case '"':
				out += "\\\"";
				break;
			case '\\':
				out += "\\\\";
				break;
			case '\n':
				out += "\\n";
				break;
			case '\r':
				out += "\\r";
				break;
			case '\t':
				out += "\\t";
				break;
			default:
				if (c < 0x20) {
					out += std::format("\\u{:04x}", c);
				} else if (c == 0xE2 && i + 2 < a_text.size() && static_cast<unsigned char>(a_text[i + 1]) == 0x80 &&
						   (static_cast<unsigned char>(a_text[i + 2]) == 0xA8 || static_cast<unsigned char>(a_text[i + 2]) == 0xA9)) {
					// U+2028 / U+2029 end a line inside a JS string literal.
					out += static_cast<unsigned char>(a_text[i + 2]) == 0xA8 ? "\\u2028" : "\\u2029";
					i += 2;
				} else {
					out += static_cast<char>(c);
				}
			}
		}
		out += '"';
		return out;
	}
}
