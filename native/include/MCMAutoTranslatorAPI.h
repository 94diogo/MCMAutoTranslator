#pragma once

// MCM Auto Translator: the functions it lends to its optional files.
//
//   auto get = reinterpret_cast<MCMAT_API::GetApiFn>(::GetProcAddress(::GetModuleHandleW(L"MCMAutoTranslator.dll"), "MCMAT_GetApi"));
//   const auto* api = get ? get(MCMAT_API::kVersion1) : nullptr;
//
// Every function may be called from any thread. Strings are UTF-8.
#include <cstdint>

namespace MCMAT_API
{
	inline constexpr std::uint32_t kVersion1 = 1;

	// One answer per text, in the order asked. translation is nullptr when the text has none yet.
	using LookupResultFn = void (*)(void* user, std::uint32_t index, const char* translation);

	struct Api1
	{
		std::uint32_t version;  // = kVersion1

		// False until the main plugin has read its language and cache (some seconds after the game data loads).
		// Lookup and Queue do nothing before: wait for it.
		bool (*IsReady)();

		// Texts shown together on screen (one page, one menu). Answers the known ones; a text never
		// seen before is queued for translation when it looks like text in another language. The
		// queue is translated at the main menu or while the game is paused, like the MCM texts.
		void (*Lookup)(const char* const* texts, std::uint32_t count, LookupResultFn out, void* user);

		// Texts found in files before they are shown (one group per file: the group is the context).
		void (*Queue)(const char* const* texts, std::uint32_t count, const char* origin);
	};

	using GetApiFn = const void* (*)(std::uint32_t version);
}
