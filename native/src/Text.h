#pragma once

#include <string>
#include <string_view>
#include <vector>

// Pure text helpers: no game access, safe on any thread.
namespace mcmat::text
{
	enum class Lang
	{
		kPortugueseBR,
		kRussian,
		kJapanese,
		kChinese,
		kEnglish,
		kSpanish,
		kKorean,
		kItalian,
	};

	// What a piece of text looks like, counted over its letters and words.
	struct Tally
	{
		int asciiLetters = 0;
		int latinExtended = 0;  // accented Latin letters
		int cyrillic = 0;
		int kana = 0;
		int cjk = 0;
		int hangul = 0;
		int words = 0;
		int englishHits = 0;     // words from the English list
		int portugueseHits = 0;  // words from the Portuguese list
		int spanishHits = 0;     // words from the Spanish list
		int latinHits = 0;       // words from either list, once each (not "tempo", "valor")
		int italianHits = 0;     // words only the Italian list has (Italian players)

		Tally& operator+=(const Tally& a_rhs);
	};

	[[nodiscard]] bool  ValidUtf8(std::string_view a_text);
	[[nodiscard]] Tally Count(std::string_view a_text);

	// Model folder ("en-pt", "ru-en", ...) that should translate a_text into
	// a_target, or empty when the text must be left alone. a_context is the tally
	// of the texts shown together with it (same page, same script): it settles
	// short texts that carry no evidence of their own. When in doubt: empty.
	[[nodiscard]] std::string_view PickModel(std::string_view a_text, Lang a_target, const Tally& a_context);

	// Text between tags and line breaks, to translate piece by piece.
	struct Piece
	{
		std::string text;
		bool        translate = false;  // false: tag, line break or blank, copied as is
	};
	[[nodiscard]] std::vector<Piece> Split(std::string_view a_text);

	// True when every {..}, %x and $ token of a_source survives in a_output.
	[[nodiscard]] bool TokensKept(std::string_view a_source, std::string_view a_output);

	// European Portuguese words the model prefers, swapped for the Brazilian ones.
	[[nodiscard]] std::string ToBrazilian(std::string a_text);
	// Portuguese: the game's own words for its stats, where the source names them.
	[[nodiscard]] std::string GameTermsPt(std::string_view a_source, std::string a_text);
	// Cuts the "translation" / "in English" the model sticks to a label it cannot read.
	[[nodiscard]] std::string StripModelNoise(std::string_view a_source, std::string a_text, Lang a_target);

	[[nodiscard]] std::string  Narrow(std::wstring_view a_wide);
	[[nodiscard]] std::wstring Widen(std::string_view a_utf8);
	[[nodiscard]] std::string_view Trim(std::string_view a_text);
	[[nodiscard]] std::string      LowerAscii(std::string_view a_text);

	// "<font color='#FFCC66'>Text</font>" -> the tags before, the text, the tags after.
	struct Peeled
	{
		std::string_view before;
		std::string_view inner;
		std::string_view after;
	};
	[[nodiscard]] Peeled PeelTags(std::string_view a_text);
}
