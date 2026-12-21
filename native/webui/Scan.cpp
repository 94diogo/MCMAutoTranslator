#include "PCH.h"

#include "Bridge.h"
#include "Frameworks.h"

#include <fstream>

// Before the pages are opened: the texts written in their files are queued, so most of them are
// translated before the player sees them. Loose files only (the page engines read loose files).
//   Data/SKSE/Plugins/PrismaMCMRedux/Configs/*.json  menu labels (PRiSMA Redux MCM, Nexus 175023)
//   Data/PrismaUI/views/**/*.html                     Prisma UI pages
//   Data/Magelight/**/*.html                          Magelight UI pages
// Texts built by a page's own script are learned on screen instead.
namespace mcmat::webui::scan
{
	namespace
	{
		namespace fs = std::filesystem;

		constexpr std::uintmax_t kMaxFile = 2u << 20;
		constexpr std::size_t    kMaxFiles = 4000;

		std::optional<std::string> ReadFile(const fs::path& a_path)
		{
			std::error_code ec;
			const auto size = fs::file_size(a_path, ec);
			if (ec || size > kMaxFile) {
				return std::nullopt;
			}
			std::ifstream in(a_path, std::ios::binary);
			if (!in) {
				return std::nullopt;
			}
			std::string data(static_cast<std::size_t>(size), '\0');
			in.read(data.data(), static_cast<std::streamsize>(size));
			data.resize(static_cast<std::size_t>(in.gcount()));
			if (data.starts_with("\xEF\xBB\xBF")) {
				data.erase(0, 3);
			}
			return data;
		}

		void AppendUtf8(std::string& a_out, std::uint32_t a_cp)
		{
			if (a_cp < 0x80) {
				a_out += static_cast<char>(a_cp);
			} else if (a_cp < 0x800) {
				a_out += static_cast<char>(0xC0 | (a_cp >> 6));
				a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
			} else if (a_cp < 0x10000) {
				a_out += static_cast<char>(0xE0 | (a_cp >> 12));
				a_out += static_cast<char>(0x80 | ((a_cp >> 6) & 0x3F));
				a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
			} else if (a_cp < 0x110000) {
				a_out += static_cast<char>(0xF0 | (a_cp >> 18));
				a_out += static_cast<char>(0x80 | ((a_cp >> 12) & 0x3F));
				a_out += static_cast<char>(0x80 | ((a_cp >> 6) & 0x3F));
				a_out += static_cast<char>(0x80 | (a_cp & 0x3F));
			}
		}

		bool HasLetter(std::string_view a_text)
		{
			for (const auto c : a_text) {
				const auto u = static_cast<unsigned char>(c);
				if ((u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || u >= 0xC0) {
					return true;
				}
			}
			return false;
		}

		// Bytes of a non-ASCII space at a_i that JS \s also matches (NBSP, U+1680, U+2000-200A, U+2028/9, U+202F,
		// U+205F, U+3000, U+FEFF), so the keys here match the page's; 0 if none.
		std::size_t WideSpace(std::string_view a_t, std::size_t a_i)
		{
			const auto b = [&](std::size_t k) { return a_i + k < a_t.size() ? static_cast<unsigned char>(a_t[a_i + k]) : 0u; };
			if (b(0) == 0xC2 && b(1) == 0xA0) {
				return 2;
			}
			if (b(0) == 0xE1 && b(1) == 0x9A && b(2) == 0x80) {
				return 3;
			}
			if (b(0) == 0xE2 && b(1) == 0x80 && ((b(2) >= 0x80 && b(2) <= 0x8A) || b(2) == 0xA8 || b(2) == 0xA9 || b(2) == 0xAF)) {
				return 3;
			}
			if ((b(0) == 0xE2 && b(1) == 0x81 && b(2) == 0x9F) || (b(0) == 0xE3 && b(1) == 0x80 && b(2) == 0x80) ||
				(b(0) == 0xEF && b(1) == 0xBB && b(2) == 0xBF)) {
				return 3;
			}
			return 0;
		}

		std::string Collapse(std::string_view a_text)
		{
			std::string out;
			bool        space = false;
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				const char c = a_text[i];
				const std::size_t wide = WideSpace(a_text, i);
				if (c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f' || c == '\v' || wide) {
					space = !out.empty();
					i += wide ? wide - 1 : 0;
					continue;
				}
				if (space) {
					out += ' ';
					space = false;
				}
				out += c;
			}
			return out;
		}

		void Keep(std::vector<std::string>& a_out, std::string a_text)
		{
			a_text = Collapse(a_text);
			if (a_text.size() > 1 && a_text.size() <= 600 && HasLetter(a_text) && !a_text.starts_with('$') &&
				a_text.find("://") == std::string::npos) {
				a_out.push_back(std::move(a_text));
			}
		}

		// ---------- JSON: the string values of the keys a menu shows ----------

		bool Shown(std::string_view a_key)
		{
			static constexpr std::array kKeys{ "label"sv, "text"sv, "title"sv, "description"sv, "tooltip"sv, "help"sv, "info"sv,
				"header"sv, "pages"sv, "options"sv, "displayName"sv, "hint"sv, "category"sv };
			return std::ranges::find(kKeys, a_key) != kKeys.end();
		}

		std::optional<std::string> JsonString(std::string_view a_data, std::size_t& a_pos)
		{
			std::string out;
			for (++a_pos; a_pos < a_data.size(); ++a_pos) {
				const char c = a_data[a_pos];
				if (c == '"') {
					++a_pos;
					return out;
				}
				if (c != '\\') {
					out += c;
					continue;
				}
				if (++a_pos >= a_data.size()) {
					break;
				}
				switch (a_data[a_pos]) {
				case 'n':
					out += '\n';
					break;
				case 't':
					out += '\t';
					break;
				case 'r':
				case 'b':
				case 'f':
					break;
				case 'u':
					{
						if (a_pos + 4 >= a_data.size()) {
							return std::nullopt;
						}
						std::uint32_t cp = 0;
						if (std::from_chars(a_data.data() + a_pos + 1, a_data.data() + a_pos + 5, cp, 16).ec != std::errc{}) {
							return std::nullopt;
						}
						a_pos += 4;
						if (cp >= 0xD800 && cp < 0xDC00 && a_pos + 6 < a_data.size() && a_data[a_pos + 1] == '\\' && a_data[a_pos + 2] == 'u') {
							std::uint32_t low = 0;
							if (std::from_chars(a_data.data() + a_pos + 3, a_data.data() + a_pos + 7, low, 16).ec == std::errc{} && low >= 0xDC00 && low < 0xE000) {
								cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
								a_pos += 6;
							}
						}
						AppendUtf8(out, cp);
						break;
					}
				default:
					out += a_data[a_pos];
				}
			}
			return std::nullopt;
		}

		void FromJson(std::string_view a_data, std::vector<std::string>& a_out)
		{
			// Containers: true = array whose strings are shown (under a shown key).
			std::vector<bool> shownArray;
			std::string       key;
			bool              expectValue = false;
			for (std::size_t pos = 0; pos < a_data.size();) {
				const char c = a_data[pos];
				if (c == '"') {
					auto s = JsonString(a_data, pos);
					if (!s) {
						return;
					}
					std::size_t next = pos;
					while (next < a_data.size() && (a_data[next] == ' ' || a_data[next] == '\n' || a_data[next] == '\r' || a_data[next] == '\t')) {
						++next;
					}
					if (next < a_data.size() && a_data[next] == ':') {
						key = std::move(*s);
						expectValue = true;
						pos = next + 1;
						continue;
					}
					if (expectValue ? Shown(key) : (!shownArray.empty() && shownArray.back())) {
						Keep(a_out, std::move(*s));
					}
					expectValue = false;
					continue;
				}
				if (c == '[') {
					shownArray.push_back(expectValue && Shown(key));
					expectValue = false;
				} else if (c == '{') {
					shownArray.push_back(false);
					expectValue = false;
				} else if (c == ']' || c == '}') {
					if (!shownArray.empty()) {
						shownArray.pop_back();
					}
					expectValue = false;
				} else if (c == ',') {
					expectValue = false;
				} else if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
					expectValue = false;  // number, true, false, null
				}
				++pos;
			}
		}

		// ---------- HTML: text between tags and a few attributes ----------

		// The named entities pages use most, besides the five of XML.
		std::uint32_t Named(std::string_view a_name)
		{
			static constexpr std::pair<std::string_view, std::uint32_t> kNames[] = { { "rsquo", 0x2019 }, { "lsquo", 0x2018 },
				{ "rdquo", 0x201D }, { "ldquo", 0x201C }, { "mdash", 0x2014 }, { "ndash", 0x2013 }, { "hellip", 0x2026 },
				{ "copy", 0xA9 }, { "reg", 0xAE }, { "trade", 0x2122 }, { "laquo", 0xAB }, { "raquo", 0xBB }, { "middot", 0xB7 },
				{ "bull", 0x2022 }, { "deg", 0xB0 }, { "times", 0xD7 }, { "rarr", 0x2192 }, { "larr", 0x2190 }, { "eacute", 0xE9 },
				{ "egrave", 0xE8 }, { "aacute", 0xE1 }, { "agrave", 0xE0 }, { "ccedil", 0xE7 }, { "ouml", 0xF6 }, { "uuml", 0xFC },
				{ "auml", 0xE4 }, { "szlig", 0xDF }, { "ntilde", 0xF1 } };
			for (const auto& [n, cp] : kNames) {
				if (n == a_name) {
					return cp;
				}
			}
			return 0;
		}

		std::string Decode(std::string_view a_text)
		{
			std::string out;
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				if (a_text[i] != '&') {
					out += a_text[i];
					continue;
				}
				const auto end = a_text.find(';', i);
				if (end == std::string_view::npos || end - i > 10) {
					out += '&';
					continue;
				}
				const auto name = a_text.substr(i + 1, end - i - 1);
				std::uint32_t cp = 0;
				if (name == "amp") {
					cp = '&';
				} else if (name == "lt") {
					cp = '<';
				} else if (name == "gt") {
					cp = '>';
				} else if (name == "quot") {
					cp = '"';
				} else if (name == "apos") {
					cp = '\'';
				} else if (name == "nbsp") {
					cp = ' ';
				} else if (const auto named = Named(name); named != 0) {
					cp = named;
				} else if (name.starts_with('#')) {
					const bool hex = name.size() > 1 && (name[1] == 'x' || name[1] == 'X');
					const auto digits = name.substr(hex ? 2 : 1);
					if (std::from_chars(digits.data(), digits.data() + digits.size(), cp, hex ? 16 : 10).ec != std::errc{}) {
						cp = 0;
					}
				}
				if (cp == 0) {
					out += '&';
					continue;
				}
				AppendUtf8(out, cp);
				i = end;
			}
			return out;
		}

		std::string Lower(std::string_view a_text)
		{
			std::string out(a_text);
			for (auto& c : out) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return out;
		}

		// Case-insensitive search for an ASCII needle, without copying the haystack.
		std::size_t FindCI(std::string_view a_hay, std::string_view a_needle, std::size_t a_from)
		{
			if (a_needle.empty() || a_hay.size() < a_needle.size()) {
				return std::string_view::npos;
			}
			for (std::size_t i = a_from; i + a_needle.size() <= a_hay.size(); ++i) {
				std::size_t j = 0;
				while (j < a_needle.size() && std::tolower(static_cast<unsigned char>(a_hay[i + j])) == a_needle[j]) {
					++j;
				}
				if (j == a_needle.size()) {
					return i;
				}
			}
			return std::string_view::npos;
		}

		// The '>' that ends a tag, past any quoted attribute value.
		std::size_t TagEnd(std::string_view a_data, std::size_t a_from)
		{
			char quote = 0;
			for (std::size_t i = a_from; i < a_data.size(); ++i) {
				const char c = a_data[i];
				if (quote) {
					quote = c == quote ? 0 : quote;
				} else if (c == '"' || c == '\'') {
					quote = c;
				} else if (c == '>') {
					return i;
				}
			}
			return std::string_view::npos;
		}

		void AttributesOf(std::string_view a_tag, std::vector<std::string>& a_out)
		{
			static constexpr std::array kAttrs{ "placeholder"sv, "title"sv };
			const auto lower = Lower(a_tag);
			for (const auto attr : kAttrs) {
				for (std::size_t at = lower.find(attr); at != std::string::npos; at = lower.find(attr, at + 1)) {
					if (at > 0 && lower[at - 1] != ' ' && lower[at - 1] != '\t' && lower[at - 1] != '\n') {
						continue;
					}
					auto p = at + attr.size();
					while (p < lower.size() && lower[p] == ' ') {
						++p;
					}
					if (p >= lower.size() || lower[p] != '=') {
						continue;
					}
					++p;
					while (p < lower.size() && lower[p] == ' ') {
						++p;
					}
					if (p >= lower.size() || (lower[p] != '"' && lower[p] != '\'')) {
						continue;
					}
					const char q = lower[p];
					const auto end = a_tag.find(q, p + 1);
					if (end != std::string_view::npos) {
						Keep(a_out, Decode(a_tag.substr(p + 1, end - p - 1)));
					}
				}
			}
		}

		void FromHtml(std::string_view a_data, std::vector<std::string>& a_out)
		{
			std::size_t pos = 0;
			std::string text;
			auto        flush = [&]() {
                if (!text.empty()) {
                    Keep(a_out, Decode(text));
                    text.clear();
                }
			};
			while (pos < a_data.size()) {
				// "<" starts a tag only before a letter, "/" or "!" ("5 < 6" is text).
				const bool tagStart = a_data[pos] == '<' && pos + 1 < a_data.size() &&
				                      (std::isalpha(static_cast<unsigned char>(a_data[pos + 1])) || a_data[pos + 1] == '/' || a_data[pos + 1] == '!');
				if (!tagStart) {
					text += a_data[pos++];
					continue;
				}
				if (a_data.substr(pos, 4) == "<!--") {
					const auto end = a_data.find("-->", pos + 4);
					pos = end == std::string_view::npos ? a_data.size() : end + 3;
					continue;
				}
				const auto end = TagEnd(a_data, pos + 1);
				if (end == std::string_view::npos) {
					break;
				}
				const auto tag = a_data.substr(pos + 1, end - pos - 1);
				const auto lower = Lower(tag.substr(0, std::min<std::size_t>(tag.size(), 10)));
				// Every tag ends a piece, like the text nodes the page script sends ("Press ", "E", " to open").
				flush();
				AttributesOf(tag, a_out);
				pos = end + 1;
				for (const auto raw : { "script"sv, "style"sv, "code"sv, "pre"sv, "textarea"sv, "template"sv, "title"sv, "noscript"sv, "kbd"sv, "samp"sv }) {
					if (lower.starts_with(raw) && (lower.size() == raw.size() ||
					                                (!std::isalnum(static_cast<unsigned char>(lower[raw.size()])) && lower[raw.size()] != '-'))) {
						const auto close = FindCI(a_data, "</" + std::string(raw), pos);
						pos = close == std::string_view::npos ? a_data.size() : close;
						break;
					}
				}
			}
			flush();
		}

		void Send(std::vector<std::string>& a_texts, const std::string& a_origin, std::size_t& a_total)
		{
			std::ranges::sort(a_texts);
			a_texts.erase(std::unique(a_texts.begin(), a_texts.end()), a_texts.end());
			if (!a_texts.empty()) {
				a_total += a_texts.size();
				bridge::Queue(a_texts, a_origin);
			}
		}

		void Folder(const fs::path& a_root, std::wstring_view a_ext, bool a_json, std::size_t& a_files, std::size_t& a_total)
		{
			std::error_code ec;
			if (!fs::is_directory(a_root, ec)) {
				return;
			}
			for (fs::recursive_directory_iterator it(a_root, fs::directory_options::skip_permission_denied, ec), end; it != end && a_files < kMaxFiles; it.increment(ec)) {
				if (ec) {
					break;
				}
				if (!it->is_regular_file(ec)) {
					continue;
				}
				auto ext = it->path().extension().wstring();
				for (auto& ch : ext) {
					ch = static_cast<wchar_t>(::towlower(ch));
				}
				if (ext != a_ext) {
					continue;
				}
				const auto data = ReadFile(it->path());
				if (!data) {
					continue;
				}
				++a_files;
				std::vector<std::string> texts;
				if (a_json) {
					FromJson(*data, texts);
				} else {
					FromHtml(*data, texts);
				}
				// The folder under the framework's root is the mod: one context per mod.
				const auto rel = fs::relative(it->path(), a_root, ec);
				const auto originPath = ec || rel.empty() ? it->path().filename() : *rel.begin();
				const auto u8 = originPath.u8string();
				std::string origin(reinterpret_cast<const char*>(u8.data()), u8.size());
				Send(texts, origin, a_total);
			}
		}
	}

	void Run(const std::filesystem::path& a_dataDir)
	{
		std::thread([a_dataDir]() {
			::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_LOWEST);
			try {
				bridge::WaitReady();  // texts queued before the cache is read would be dropped
				const auto started = std::chrono::steady_clock::now();
				std::size_t files = 0;
				std::size_t texts = 0;
				Folder(a_dataDir / L"SKSE" / L"Plugins" / L"PrismaMCMRedux" / L"Configs", L".json", true, files, texts);
				Folder(a_dataDir / L"PrismaUI" / L"views", L".html", false, files, texts);
				Folder(a_dataDir / L"PrismaUI" / L"views", L".htm", false, files, texts);
				Folder(a_dataDir / L"Magelight", L".html", false, files, texts);
				Folder(a_dataDir / L"Magelight", L".htm", false, files, texts);
				// Magelight's own pages (launcher, on-screen keyboard): one context, "views".
				Folder(a_dataDir / L"SKSE" / L"Plugins" / L"Magelight" / L"views", L".html", false, files, texts);
				const auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
				spdlog::info("scan: {} files, {} texts handed over ({:.1f} s)", files, texts, seconds);
			} catch (...) {
				spdlog::error("scan failed");
			}
		}).detach();
	}

	// For the offline tester.
	std::vector<std::string> TextsOfJson(std::string_view a_data)
	{
		std::vector<std::string> out;
		FromJson(a_data, out);
		return out;
	}

	std::vector<std::string> TextsOfHtml(std::string_view a_data)
	{
		std::vector<std::string> out;
		FromHtml(a_data, out);
		return out;
	}
}
