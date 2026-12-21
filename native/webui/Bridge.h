#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

// Between the pages and the main plugin. A page sends "<view>\x1e<text>\x1f<text>..."; a thread of
// our own asks the main plugin (never on the frameworks' render threads) and sends back
// window.__matApply([original, translation, ...]) through the framework that owns the page.
namespace mcmat::webui::bridge
{
	using SendFn = std::function<void(std::uint64_t a_view, const std::string& a_script)>;

	// Main plugin present and its API read. False: nothing in this file does anything.
	bool Init();

	// Blocks until the main plugin has read its cache.
	void WaitReady();

	// a_framework: 0 = Prisma UI, 1 = Magelight UI.
	void SetSender(int a_framework, SendFn a_send);

	// Any thread; returns at once.
	void OnMessage(int a_framework, std::string_view a_message, std::uint64_t a_viewHint = 0);

	// The page script turned itself off on this view (errors after our changes): never put it back this session.
	bool IsOff(int a_framework, std::uint64_t a_view);

	// Texts found in page files before they are shown.
	void Queue(const std::vector<std::string>& a_texts, const std::string& a_origin);

	// JSON string literal, quotes included.
	std::string Quote(std::string_view a_text);
}
