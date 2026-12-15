// MCM Auto Translator - Data folder scanner (scripts, MCM Helper configs, translation files).
// Standard library + lz4 + Win32 only.
#include "Scan.h"

#ifndef NOMINMAX
#	define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#	define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

#include <lz4frame.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <exception>
#include <memory>
#include <optional>
#include <set>
#include <unordered_set>

namespace mcmat::scan
{
	namespace fs = std::filesystem;

	// ------------------------------------------------------------------
	// Debug hook (only the test exe touches it; plain pointer, no destructor)
	// ------------------------------------------------------------------
	namespace detail
	{
		struct DebugStats
		{
			std::size_t pexTotal = 0;           // every pex examined in full (also non-MCM and overridden archive copies)
			std::size_t pexFailed = 0;
			std::vector<std::string> failures;  // "name: reason"
			std::size_t invalidUtf8 = 0;        // script literals dropped for invalid UTF-8
			struct Dropped
			{
				std::string text, origin, reason;
			};
			std::vector<Dropped> dropped;                   // dropped script literals (capped)
			std::vector<std::string> mcmNames;              // "object <- parent [source]"
			std::vector<std::string> overriddenChecks;      // loose vs archive comparison results
		};
		DebugStats* g_debug = nullptr;
	}

	namespace
	{
		using Bytes = std::vector<std::uint8_t>;

		// ------------------------------------------------------------------
		// small helpers
		// ------------------------------------------------------------------
		std::string ToLower(std::string_view a_s)
		{
			std::string r(a_s);
			for (auto& c : r) {
				if (c >= 'A' && c <= 'Z')
					c = static_cast<char>(c - 'A' + 'a');
			}
			return r;
		}

		std::string ToUtf8(const std::wstring& a_w)
		{
			if (a_w.empty())
				return {};
			const int n = WideCharToMultiByte(CP_UTF8, 0, a_w.data(), static_cast<int>(a_w.size()), nullptr, 0, nullptr, nullptr);
			if (n <= 0)
				return {};
			std::string r(static_cast<std::size_t>(n), '\0');
			WideCharToMultiByte(CP_UTF8, 0, a_w.data(), static_cast<int>(a_w.size()), r.data(), n, nullptr, nullptr);
			return r;
		}

		std::wstring ToLowerW(std::wstring a_s)
		{
			for (auto& c : a_s) {
				if (c >= L'A' && c <= L'Z')
					c = static_cast<wchar_t>(c - L'A' + L'a');
			}
			return a_s;
		}

		bool EndsWith(std::string_view a_s, std::string_view a_suffix)
		{
			return a_s.size() >= a_suffix.size() && a_s.substr(a_s.size() - a_suffix.size()) == a_suffix;
		}

		bool StartsWith(std::string_view a_s, std::string_view a_prefix)
		{
			return a_s.size() >= a_prefix.size() && a_s.substr(0, a_prefix.size()) == a_prefix;
		}

		// ------------------------------------------------------------------
		// Win32 file access (share read/write/delete, no mapping)
		// ------------------------------------------------------------------
		class File
		{
		public:
			File() = default;
			File(const File&) = delete;
			File& operator=(const File&) = delete;
			~File() { Close(); }

			bool Open(const fs::path& a_path)
			{
				Close();
				m_h = CreateFileW(a_path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
				if (m_h == INVALID_HANDLE_VALUE)
					return false;
				LARGE_INTEGER sz{};
				if (!GetFileSizeEx(m_h, &sz)) {
					Close();
					return false;
				}
				m_size = static_cast<std::uint64_t>(sz.QuadPart);
				return true;
			}

			void Close()
			{
				if (m_h != INVALID_HANDLE_VALUE) {
					CloseHandle(m_h);
					m_h = INVALID_HANDLE_VALUE;
				}
				m_size = 0;
			}

			bool IsOpen() const { return m_h != INVALID_HANDLE_VALUE; }
			std::uint64_t Size() const { return m_size; }

			bool ReadAt(std::uint64_t a_off, void* a_buf, std::size_t a_n) const
			{
				if (a_off > m_size || a_n > m_size - a_off)
					return false;
				auto* dst = static_cast<std::uint8_t*>(a_buf);
				while (a_n > 0) {
					const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(a_n, 1u << 26));
					OVERLAPPED ov{};
					ov.Offset = static_cast<DWORD>(a_off & 0xFFFFFFFFu);
					ov.OffsetHigh = static_cast<DWORD>(a_off >> 32);
					DWORD got = 0;
					if (!ReadFile(m_h, dst, chunk, &got, &ov) || got == 0)
						return false;
					dst += got;
					a_off += got;
					a_n -= got;
				}
				return true;
			}

		private:
			HANDLE        m_h = INVALID_HANDLE_VALUE;
			std::uint64_t m_size = 0;
		};

		bool ReadWholeFile(const fs::path& a_path, Bytes& a_out, std::size_t a_max)
		{
			File f;
			if (!f.Open(a_path))
				return false;
			if (f.Size() > a_max)
				return false;
			a_out.resize(static_cast<std::size_t>(f.Size()));
			return a_out.empty() || f.ReadAt(0, a_out.data(), a_out.size());
		}

		// Directory listing via FindFirstFileExW (names, sizes, write times without opening files).
		struct DirEntry
		{
			std::wstring  name;
			bool          isDir = false;
			std::uint64_t size = 0;
			std::uint64_t time = 0;
		};

		std::vector<DirEntry> ListDir(const fs::path& a_dir)
		{
			std::vector<DirEntry> out;
			std::wstring pattern = a_dir.wstring();
			if (!pattern.empty() && pattern.back() != L'\\' && pattern.back() != L'/')
				pattern.push_back(L'\\');
			pattern.push_back(L'*');
			WIN32_FIND_DATAW fd{};
			HANDLE h = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &fd, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
			if (h == INVALID_HANDLE_VALUE)
				return out;
			do {
				if (fd.cFileName[0] == L'.' && (fd.cFileName[1] == 0 || (fd.cFileName[1] == L'.' && fd.cFileName[2] == 0)))
					continue;
				DirEntry e;
				e.name = fd.cFileName;
				e.isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
				e.size = (static_cast<std::uint64_t>(fd.nFileSizeHigh) << 32) | fd.nFileSizeLow;
				e.time = (static_cast<std::uint64_t>(fd.ftLastWriteTime.dwHighDateTime) << 32) | fd.ftLastWriteTime.dwLowDateTime;
				out.push_back(std::move(e));
			} while (FindNextFileW(h, &fd));
			FindClose(h);
			std::sort(out.begin(), out.end(), [](const DirEntry& a, const DirEntry& b) { return ToLowerW(a.name) < ToLowerW(b.name); });
			return out;
		}

		bool HasExtW(const std::wstring& a_name, std::wstring_view a_ext)  // a_ext lowercase with dot
		{
			if (a_name.size() < a_ext.size())
				return false;
			for (std::size_t i = 0; i < a_ext.size(); ++i) {
				wchar_t c = a_name[a_name.size() - a_ext.size() + i];
				if (c >= L'A' && c <= L'Z')
					c = static_cast<wchar_t>(c - L'A' + L'a');
				if (c != a_ext[i])
					return false;
			}
			return true;
		}

		// ------------------------------------------------------------------
		// UTF-8
		// ------------------------------------------------------------------
		// returns number of code points, or -1 if invalid. Rejects overlongs, surrogates, > U+10FFFF and control chars (except \t \n \r).
		int Utf8Validate(std::string_view s)
		{
			int cps = 0;
			std::size_t i = 0;
			while (i < s.size()) {
				const auto c = static_cast<unsigned char>(s[i]);
				if (c < 0x80) {
					if (c < 0x20 && c != '\t' && c != '\n' && c != '\r')
						return -1;
					++i;
				} else {
					int len;
					std::uint32_t cp;
					if ((c & 0xE0) == 0xC0) {
						len = 2;
						cp = c & 0x1F;
					} else if ((c & 0xF0) == 0xE0) {
						len = 3;
						cp = c & 0x0F;
					} else if ((c & 0xF8) == 0xF0) {
						len = 4;
						cp = c & 0x07;
					} else
						return -1;
					if (i + static_cast<std::size_t>(len) > s.size())
						return -1;
					for (int k = 1; k < len; ++k) {
						const auto cc = static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]);
						if ((cc & 0xC0) != 0x80)
							return -1;
						cp = (cp << 6) | (cc & 0x3F);
					}
					if ((len == 2 && cp < 0x80) || (len == 3 && cp < 0x800) || (len == 4 && cp < 0x10000) || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
						return -1;
					i += static_cast<std::size_t>(len);
				}
				++cps;
			}
			return cps;
		}

		std::vector<std::uint32_t> Utf8Decode(std::string_view s)  // assumes valid
		{
			std::vector<std::uint32_t> r;
			r.reserve(s.size());
			std::size_t i = 0;
			while (i < s.size()) {
				const auto c = static_cast<unsigned char>(s[i]);
				if (c < 0x80) {
					r.push_back(c);
					++i;
					continue;
				}
				int len = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : 4;
				std::uint32_t cp = len == 2 ? (c & 0x1F) : len == 3 ? (c & 0x0F) : (c & 0x07);
				for (int k = 1; k < len && i + static_cast<std::size_t>(k) < s.size(); ++k)
					cp = (cp << 6) | (static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]) & 0x3F);
				r.push_back(cp);
				i += static_cast<std::size_t>(len);
			}
			return r;
		}

		void AppendUtf8(std::string& a_out, std::uint32_t cp)
		{
			if (cp < 0x80)
				a_out.push_back(static_cast<char>(cp));
			else if (cp < 0x800) {
				a_out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
				a_out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
			} else if (cp < 0x10000) {
				a_out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
				a_out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
				a_out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
			} else {
				a_out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
				a_out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
				a_out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
				a_out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
			}
		}

		bool IsLetterCp(std::uint32_t cp)
		{
			if (cp < 0x80)
				return (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z');
			if (cp < 0xC0)
				return false;  // Latin-1 punctuation/symbols
			if (cp == 0xD7 || cp == 0xF7)
				return false;
			if (cp >= 0x2000 && cp <= 0x2BFF)
				return false;  // general punctuation, symbols, arrows, box drawing, dingbats
			if (cp >= 0x3000 && cp <= 0x303F)
				return false;  // CJK punctuation
			if (cp >= 0xFE30 && cp <= 0xFE4F)
				return false;
			if (cp >= 0xFF00 && cp <= 0xFF0F)
				return false;
			if (cp >= 0xE000 && cp <= 0xF8FF)
				return false;  // private use
			if (cp >= 0x1F000)
				return false;  // emoji & symbols
			return true;
		}

		// ------------------------------------------------------------------
		// Text filter
		// ------------------------------------------------------------------
		enum class Mode
		{
			Script,
			Display
		};

		struct Classified
		{
			enum Kind
			{
				Drop,
				Literal,
				Key
			} kind = Drop;
			std::string text;    // for Key: the cut key
			const char* reason = "";
		};

		bool LooksLikePath(const std::string& s)
		{
			if (s.find('\\') != std::string::npos)
				return true;
			static constexpr std::array<std::string_view, 12> exts{ ".esp", ".esm", ".esl", ".pex", ".dds", ".swf", ".json", ".ini", ".txt", ".nif", ".wav", ".xwm" };
			const auto lower = ToLower(s);
			// extension check on the last whitespace-delimited token
			const auto sp = lower.find_last_of(" \t\n");
			const std::string_view lastTok = sp == std::string::npos ? std::string_view(lower) : std::string_view(lower).substr(sp + 1);
			for (auto e : exts) {
				if (EndsWith(lastTok, e))
					return true;
			}
			if (lower.find('/') != std::string::npos) {
				// a token that contains '/' and ends with ".ext"
				const auto dot = lastTok.find_last_of('.');
				if (dot != std::string_view::npos && lastTok.find('/') != std::string_view::npos) {
					const auto extLen = lastTok.size() - dot - 1;
					if (extLen >= 1 && extLen <= 5 && lastTok.find('/', dot) == std::string_view::npos)
						return true;
				}
			}
			return false;
		}

		// strip {...} placeholder groups (for the "has letters" test)
		std::string StripBraces(const std::string& s)
		{
			std::string r;
			int depth = 0;
			for (char c : s) {
				if (c == '{')
					++depth;
				else if (c == '}') {
					if (depth > 0)
						--depth;
				} else if (depth == 0)
					r.push_back(c);
			}
			return r;
		}

		Classified Classify(const std::string& a_s, Mode a_mode)
		{
			Classified r;
			if (a_s.empty()) {
				r.reason = "empty";
				return r;
			}
			if (a_s.size() > 2000) {
				r.reason = "too long";
				return r;
			}
			const int cpCount = Utf8Validate(a_s);
			if (cpCount < 0) {
				r.reason = "invalid utf8";
				return r;
			}

			// keys
			if (a_s[0] == '$') {
				auto cut = a_s.substr(0, a_s.find('{'));
				if (cut.size() < 2 || cut.find_first_of("\t\r\n") != std::string::npos) {
					r.reason = "bad key";
					return r;
				}
				r.kind = Classified::Key;
				r.text = std::move(cut);
				return r;
			}

			// letters (outside {..} placeholders)
			// also drop <...> markup (an unterminated tag runs to the end)
			std::string stripped = StripBraces(a_s);
			{
				std::string t;
				bool inTag = false;
				for (char ch : stripped) {
					if (ch == '<')
						inTag = true;
					else if (ch == '>' && inTag)
						inTag = false;
					else if (!inTag)
						t.push_back(ch);
				}
				stripped = std::move(t);
			}
			const auto cps = Utf8Decode(stripped);
			std::size_t letters = 0, nonAsciiLetters = 0;
			for (auto cp : cps) {
				if (IsLetterCp(cp)) {
					++letters;
					if (cp >= 0x80)
						++nonAsciiLetters;
				}
			}
			if (letters == 0) {
				r.reason = "no letters";
				return r;
			}
			if (LooksLikePath(a_s)) {
				r.reason = "path/file";
				return r;
			}

			if (a_mode == Mode::Display) {
				r.kind = Classified::Literal;
				r.text = a_s;
				return r;
			}

			// ---- script literal heuristics ----
			if (a_s.find("::") != std::string::npos) {
				r.reason = "contains ::";
				return r;
			}

			// log-style fragments such as ": Updating to script version 4"
			if (a_s[0] == ':') {
				r.reason = "log fragment starting with ':'";
				return r;
			}

			// words
			std::vector<std::string_view> words;
			{
				std::size_t i = 0;
				std::string_view sv(a_s);
				while (i < sv.size()) {
					while (i < sv.size() && (sv[i] == ' ' || sv[i] == '\t' || sv[i] == '\n' || sv[i] == '\r'))
						++i;
					const auto st = i;
					while (i < sv.size() && !(sv[i] == ' ' || sv[i] == '\t' || sv[i] == '\n' || sv[i] == '\r'))
						++i;
					if (i > st)
						words.push_back(sv.substr(st, i - st));
				}
			}
			if (words.empty()) {
				r.reason = "blank";
				return r;
			}

			if (words.size() >= 2) {
				if (letters < 3) {
					r.reason = "multi-word, too few letters";
					return r;
				}
				// internal scaffolding such as "a = b" or code-ish "x.y.z w"
				r.kind = Classified::Literal;
				r.text = a_s;
				return r;
			}

			// single token
			const std::string_view tok = words[0];
			if (tok.size() >= 2 && tok.front() == '[' && tok.back() == ']') {
				r.reason = "ini section name";
				return r;
			}
			if (nonAsciiLetters > 0) {
				if (cpCount >= 2 && tok.find('_') == std::string_view::npos) {
					r.kind = Classified::Literal;
					r.text = a_s;
					return r;
				}
				r.reason = "single non-ascii identifier";
				return r;
			}
			if (tok.find('_') != std::string_view::npos || tok.find('.') != std::string_view::npos) {
				r.reason = "single token with _ or .";
				return r;
			}
			// trim trailing punctuation allowed on display words
			std::string_view core = tok;
			while (!core.empty() && (core.back() == ':' || core.back() == '!' || core.back() == '?' || core.back() == ',' || core.back() == ';'))
				core.remove_suffix(1);
			while (!core.empty() && (core.front() == '(' || core.front() == '[' || core.front() == '"' || core.front() == '\''))
				core.remove_prefix(1);
			while (!core.empty() && (core.back() == ')' || core.back() == ']' || core.back() == '"' || core.back() == '\''))
				core.remove_suffix(1);
			if (core.empty()) {
				r.reason = "single token empty core";
				return r;
			}
			std::size_t coreLetters = 0, upper = 0, lower = 0;
			bool bad = false;
			for (std::size_t i = 0; i < core.size(); ++i) {
				const char c = core[i];
				if (c >= 'A' && c <= 'Z') {
					++coreLetters;
					++upper;
				} else if (c >= 'a' && c <= 'z') {
					++coreLetters;
					++lower;
				} else if ((c == '\'' || c == '-') && i > 0 && i + 1 < core.size()) {
					// ok inside word
				} else {
					bad = true;  // digits glued to letters, other symbols
				}
			}
			if (bad) {
				r.reason = "single token, digits/symbols";
				return r;
			}
			if (coreLetters < 3) {
				r.reason = "single token, < 3 letters";
				return r;
			}
			if (lower == 0) {
				// ALL-CAPS
				r.kind = Classified::Literal;
				r.text = a_s;
				return r;
			}
			if (!(core[0] >= 'A' && core[0] <= 'Z')) {
				r.reason = "single token, not capitalized (camel/lowercase)";
				return r;
			}
			// Capitalized: only the first letter may be uppercase (inner capitals -> PascalCase identifier)
			if (upper != 1) {
				r.reason = "single token, inner capitals";
				return r;
			}
			r.kind = Classified::Literal;
			r.text = a_s;
			return r;
		}

		// ------------------------------------------------------------------
		// PEX parser (Skyrim, big-endian)
		// ------------------------------------------------------------------
		struct PexError
		{
			std::string msg;
		};

		class Reader
		{
		public:
			Reader(const std::uint8_t* a_p, std::size_t a_n) :
				m_p(a_p), m_n(a_n) {}

			std::size_t Pos() const { return m_pos; }
			std::size_t Remaining() const { return m_n - m_pos; }

			void Skip(std::size_t n)
			{
				Need(n);
				m_pos += n;
			}
			std::uint8_t U8()
			{
				Need(1);
				return m_p[m_pos++];
			}
			std::uint16_t U16()
			{
				Need(2);
				const auto v = static_cast<std::uint16_t>((m_p[m_pos] << 8) | m_p[m_pos + 1]);
				m_pos += 2;
				return v;
			}
			std::uint32_t U32()
			{
				Need(4);
				const std::uint32_t v = (static_cast<std::uint32_t>(m_p[m_pos]) << 24) | (static_cast<std::uint32_t>(m_p[m_pos + 1]) << 16) | (static_cast<std::uint32_t>(m_p[m_pos + 2]) << 8) | m_p[m_pos + 3];
				m_pos += 4;
				return v;
			}
			std::string Str16()
			{
				const auto len = U16();
				Need(len);
				std::string s(reinterpret_cast<const char*>(m_p + m_pos), len);
				m_pos += len;
				return s;
			}
			// guard: a count of items that each need at least a_min bytes cannot exceed the remaining data
			void CheckCount(std::size_t a_count, std::size_t a_min, const char* a_what)
			{
				if (a_min != 0 && a_count > Remaining() / a_min)
					throw PexError{ std::string("implausible count: ") + a_what };
			}

		private:
			void Need(std::size_t n) const
			{
				if (n > m_n - m_pos)
					throw PexError{ "truncated" };
			}
			const std::uint8_t* m_p;
			std::size_t         m_n;
			std::size_t         m_pos = 0;
		};

		struct PexInfo
		{
			std::string              objectName;
			std::string              parentName;
			std::vector<std::string> literals;
			bool                     headerOnly = false;
		};

		// fixed argument counts of opcodes 0..35 (Skyrim); -1 = unknown
		constexpr std::array<int, 36> kOpArgs{
			0, 3, 3, 3, 3, 3, 3, 3, 3, 3,  // 0..9
			2, 2, 2, 2, 2, 3, 3, 3, 3, 3,  // 10..19
			1, 2, 2, 3, 2, 3, 1, 3, 3, 3,  // 20..29  (23 callmethod, 24 callparent, 25 callstatic, 26 return, 27 strcat, 28 propget, 29 propset)
			2, 2, 3, 3, 4, 4               // 30..35
		};

		// a_full == false: stop after reading the object header (name, parent).
		void ParsePex(const std::uint8_t* a_data, std::size_t a_size, PexInfo& a_out, bool a_full)
		{
			Reader r(a_data, a_size);
			if (r.U32() != 0xFA57C0DEu)
				throw PexError{ "bad magic (not a big-endian Skyrim pex)" };
			r.Skip(2);  // major, minor
			r.Skip(2);  // game id
			r.Skip(8);  // compilation time
			(void)r.Str16();
			(void)r.Str16();
			(void)r.Str16();

			const std::size_t strCount = r.U16();
			r.CheckCount(strCount, 2, "string table");
			std::vector<std::string> strings;
			strings.reserve(strCount);
			for (std::size_t i = 0; i < strCount; ++i)
				strings.push_back(r.Str16());
			auto str = [&](std::uint16_t idx) -> const std::string& {
				if (idx >= strings.size())
					throw PexError{ "string index out of range" };
				return strings[idx];
			};

			if (r.U8() != 0) {  // debug info
				r.Skip(8);
				const std::size_t fnCount = r.U16();
				r.CheckCount(fnCount, 9, "debug functions");
				for (std::size_t i = 0; i < fnCount; ++i) {
					r.Skip(2 + 2 + 2 + 1);
					const std::size_t instrCount = r.U16();
					r.Skip(instrCount * 2);
				}
			}

			const std::size_t flagCount = r.U16();
			r.CheckCount(flagCount, 3, "user flags");
			r.Skip(flagCount * 3);

			const std::size_t objCount = r.U16();
			r.CheckCount(objCount, 4, "objects");
			for (std::size_t o = 0; o < objCount; ++o) {
				const auto objName = r.U16();
				const std::size_t objStart = r.Pos();
				const auto objSize = r.U32();
				const auto parent = r.U16();
				if (o == 0) {
					a_out.objectName = str(objName);
					a_out.parentName = str(parent);
					if (!a_full) {
						a_out.headerOnly = true;
						return;
					}
				}
				r.Skip(2 + 4 + 2);  // doc string, user flags, auto state

				auto readVarData = [&]() {
					const auto type = r.U8();
					switch (type) {
					case 0:
						break;
					case 1:
						(void)str(r.U16());
						break;
					case 2:
						{
							const auto idx = r.U16();
							a_out.literals.push_back(str(idx));
						}
						break;
					case 3:
					case 4:
						r.Skip(4);
						break;
					case 5:
						r.Skip(1);
						break;
					default:
						throw PexError{ "unknown variable data type " + std::to_string(type) };
					}
					return type;
				};

				auto readFunction = [&](bool a_named) {
					if (a_named)
						r.Skip(2);  // function name
					r.Skip(2 + 2 + 4);  // return type, doc string, user flags
					r.Skip(1);          // flags
					const std::size_t pc = r.U16();
					r.CheckCount(pc, 4, "params");
					r.Skip(pc * 4);
					const std::size_t lc = r.U16();
					r.CheckCount(lc, 4, "locals");
					r.Skip(lc * 4);
					const std::size_t ic = r.U16();
					r.CheckCount(ic, 1, "instructions");
					for (std::size_t i = 0; i < ic; ++i) {
						const auto op = r.U8();
						if (op >= kOpArgs.size())
							throw PexError{ "unknown opcode " + std::to_string(op) };
						for (int a = 0; a < kOpArgs[op]; ++a)
							(void)readVarData();
						if (op == 23 || op == 24 || op == 25) {
							// first vararg is an integer holding the count
							const auto t = r.U8();
							if (t != 3)
								throw PexError{ "call vararg count is not an integer" };
							const auto n = static_cast<std::int32_t>(r.U32());
							if (n < 0 || static_cast<std::size_t>(n) > r.Remaining())
								throw PexError{ "bad vararg count" };
							for (std::int32_t k = 0; k < n; ++k)
								(void)readVarData();
						}
					}
				};

				const std::size_t varCount = r.U16();
				r.CheckCount(varCount, 9, "variables");
				for (std::size_t i = 0; i < varCount; ++i) {
					r.Skip(2 + 2 + 4);  // name, type, user flags
					(void)readVarData();
				}

				const std::size_t propCount = r.U16();
				r.CheckCount(propCount, 11, "properties");
				for (std::size_t i = 0; i < propCount; ++i) {
					r.Skip(2 + 2 + 2 + 4);  // name, type, doc, flags
					const auto pf = r.U8();
					if (pf & 4) {
						r.Skip(2);  // auto var name
					} else {
						if (pf & 1)
							readFunction(false);
						if (pf & 2)
							readFunction(false);
					}
				}

				const std::size_t stateCount = r.U16();
				r.CheckCount(stateCount, 4, "states");
				for (std::size_t i = 0; i < stateCount; ++i) {
					r.Skip(2);  // state name
					const std::size_t fc = r.U16();
					r.CheckCount(fc, 12, "functions");
					for (std::size_t k = 0; k < fc; ++k)
						readFunction(true);
				}

				// Note: the stored object size is not trusted (Caprica-built scripts such as QuickLootIE disagree with it);
				// the structural parse plus the trailing-bytes check below is the integrity test.
				(void)objStart;
				(void)objSize;
			}
			if (r.Remaining() != 0)
				throw PexError{ "trailing bytes" };
		}

		// ------------------------------------------------------------------
		// BSA v105
		// ------------------------------------------------------------------
		struct ArchiveRef
		{
			fs::path      path;
			std::string   name;  // utf-8 file name for warnings
		};

		struct ArchiveEntry
		{
			std::uint32_t archive = 0;
			std::uint32_t offset = 0;
			std::uint32_t size = 0;    // masked
			bool          compressed = false;
			bool          embedName = false;
		};

		struct LooseRef
		{
			fs::path path;
		};

		struct Source
		{
			bool         loose = false;
			fs::path     path;     // loose
			ArchiveEntry arch;     // archive
		};

		std::uint32_t RdU32(const std::uint8_t* p)
		{
			std::uint32_t v;
			std::memcpy(&v, p, 4);
			return v;
		}
		std::uint64_t RdU64(const std::uint8_t* p)
		{
			std::uint64_t v;
			std::memcpy(&v, p, 8);
			return v;
		}

		constexpr std::size_t kMaxPex = 32u << 20;
		constexpr std::size_t kMaxText = 32u << 20;

		// Reads the tables of one archive and reports wanted entries (folder lower, name lower, entry).
		// Returns false with a_err set on failure.
		template <class Fn>
		bool ReadArchiveTables(const fs::path& a_path, std::uint32_t a_index, Fn&& a_each, const std::function<bool()>& a_yield, std::string& a_err, bool& a_cancelled)
		{
			File f;
			if (!f.Open(a_path)) {
				a_err = "cannot open";
				return false;
			}
			std::array<std::uint8_t, 36> h{};
			if (!f.ReadAt(0, h.data(), h.size())) {
				a_err = "short header";
				return false;
			}
			if (std::memcmp(h.data(), "BSA\0", 4) != 0) {
				a_err = "not a BSA";
				return false;
			}
			const auto version = RdU32(&h[4]);
			if (version != 105) {
				a_err = "version " + std::to_string(version) + " not supported";
				return false;
			}
			const auto folderOffset = RdU32(&h[8]);
			const auto flags = RdU32(&h[12]);
			const auto folderCount = RdU32(&h[16]);
			const auto fileCount = RdU32(&h[20]);
			const auto totalFolderNames = RdU32(&h[24]);
			const auto totalFileNames = RdU32(&h[28]);
			const bool compressedDefault = (flags & 0x4) != 0;
			const bool embed = (flags & 0x100) != 0;
			if (!(flags & 0x1) || !(flags & 0x2)) {
				a_err = "archive has no folder/file names";
				return false;
			}
			if (folderOffset != 36) {
				a_err = "unexpected folder offset";
				return false;
			}
			const std::uint64_t tableSize = static_cast<std::uint64_t>(folderCount) * 24 + totalFolderNames + folderCount + static_cast<std::uint64_t>(fileCount) * 16 + totalFileNames;
			if (tableSize > f.Size() || tableSize > (512u << 20)) {
				a_err = "implausible table size";
				return false;
			}
			Bytes t(static_cast<std::size_t>(tableSize));
			if (!f.ReadAt(36, t.data(), t.size())) {
				a_err = "short tables";
				return false;
			}
			const std::size_t fileNamesStart = t.size() - totalFileNames;
			// split file names
			std::vector<std::pair<std::uint32_t, std::uint32_t>> names;  // offset,len into t
			names.reserve(fileCount);
			{
				std::size_t pos = fileNamesStart;
				while (pos < t.size() && names.size() < fileCount) {
					const auto st = pos;
					while (pos < t.size() && t[pos] != 0)
						++pos;
					if (pos >= t.size()) {
						a_err = "unterminated file name";
						return false;
					}
					names.emplace_back(static_cast<std::uint32_t>(st), static_cast<std::uint32_t>(pos - st));
					++pos;
				}
				if (names.size() != fileCount) {
					a_err = "file name count mismatch";
					return false;
				}
			}

			std::size_t nameIdx = 0;
			for (std::uint32_t fi = 0; fi < folderCount; ++fi) {
				const std::size_t rec = static_cast<std::size_t>(fi) * 24;
				const auto count = RdU32(&t[rec + 8]);
				const auto offRaw = RdU64(&t[rec + 16]);
				if (offRaw < totalFileNames || offRaw - totalFileNames < 36) {
					a_err = "bad folder offset";
					return false;
				}
				const std::uint64_t blockPos = offRaw - totalFileNames - 36;
				if (blockPos >= fileNamesStart) {
					a_err = "folder block out of range";
					return false;
				}
				std::size_t p = static_cast<std::size_t>(blockPos);
				if (p >= fileNamesStart) {
					a_err = "folder block out of range";
					return false;
				}
				const std::size_t nlen = t[p++];
				if (nlen == 0 || p + nlen > fileNamesStart) {
					a_err = "bad folder name";
					return false;
				}
				std::string folder(reinterpret_cast<const char*>(&t[p]), nlen - 1);  // drop the null
				p += nlen;
				for (auto& c : folder) {
					if (c >= 'A' && c <= 'Z')
						c = static_cast<char>(c - 'A' + 'a');
					if (c == '/')
						c = '\\';
				}
				if (count > fileCount || p + static_cast<std::size_t>(count) * 16 > fileNamesStart) {
					a_err = "file block out of range";
					return false;
				}
				const bool wantFolder = folder == "scripts" || folder == "interface\\translations";
				for (std::uint32_t k = 0; k < count; ++k) {
					if (nameIdx >= names.size()) {
						a_err = "too many files";
						return false;
					}
					if (a_yield && !a_yield()) {
						a_cancelled = true;
						return true;
					}
					const auto* fr = &t[p + static_cast<std::size_t>(k) * 16];
					const auto [no, nl] = names[nameIdx++];
					if (!wantFolder)
						continue;
					const auto sizeRaw = RdU32(fr + 8);
					ArchiveEntry e;
					e.archive = a_index;
					e.offset = RdU32(fr + 12);
					e.size = sizeRaw & 0x3FFFFFFFu;
					e.compressed = compressedDefault != ((sizeRaw & 0x40000000u) != 0);
					e.embedName = embed;
					std::string name(reinterpret_cast<const char*>(&t[no]), nl);
					for (auto& c : name) {
						if (c >= 'A' && c <= 'Z')
							c = static_cast<char>(c - 'A' + 'a');
					}
					a_each(folder, name, e);
				}
			}
			return true;
		}

		// Reads and (if needed) decompresses an archive entry.
		bool ReadArchiveEntry(const File& a_file, const ArchiveEntry& a_e, Bytes& a_out, std::size_t a_max, std::string& a_err)
		{
			if (a_e.size == 0 || static_cast<std::uint64_t>(a_e.offset) + a_e.size > a_file.Size()) {
				a_err = "entry out of range";
				return false;
			}
			if (a_e.size > (a_max + 4096)) {
				a_err = "entry too large";
				return false;
			}
			Bytes raw(a_e.size);
			if (!a_file.ReadAt(a_e.offset, raw.data(), raw.size())) {
				a_err = "read failed";
				return false;
			}
			std::size_t pos = 0;
			if (a_e.embedName) {
				const std::size_t n = raw[0];
				pos = 1 + n;
				if (pos > raw.size()) {
					a_err = "bad embedded name";
					return false;
				}
			}
			if (!a_e.compressed) {
				a_out.assign(raw.begin() + static_cast<std::ptrdiff_t>(pos), raw.end());
				return true;
			}
			if (pos + 4 > raw.size()) {
				a_err = "short compressed block";
				return false;
			}
			const std::uint32_t orig = RdU32(&raw[pos]);
			pos += 4;
			if (orig > a_max) {
				a_err = "original size too large";
				return false;
			}
			a_out.resize(orig);
			LZ4F_dctx* ctx = nullptr;
			if (LZ4F_isError(LZ4F_createDecompressionContext(&ctx, LZ4F_VERSION))) {
				a_err = "lz4 init failed";
				return false;
			}
			std::size_t srcPos = pos, dstPos = 0;
			bool ok = true;
			while (true) {
				std::size_t srcSize = raw.size() - srcPos;
				std::size_t dstSize = a_out.size() - dstPos;
				std::uint8_t dummy = 0;
				const auto ret = LZ4F_decompress(ctx, dstSize ? a_out.data() + dstPos : &dummy, &dstSize, raw.data() + srcPos, &srcSize, nullptr);
				if (LZ4F_isError(ret)) {
					a_err = std::string("lz4: ") + LZ4F_getErrorName(ret);
					ok = false;
					break;
				}
				srcPos += srcSize;
				dstPos += dstSize;
				if (ret == 0)
					break;
				if (srcSize == 0 && dstSize == 0) {
					a_err = "lz4 stalled/truncated";
					ok = false;
					break;
				}
			}
			LZ4F_freeDecompressionContext(ctx);
			if (ok && dstPos != orig) {
				a_err = "lz4 size mismatch";
				return false;
			}
			return ok;
		}

		// ------------------------------------------------------------------
		// JSON (tolerant, minimal)
		// ------------------------------------------------------------------
		class JsonScan
		{
		public:
			JsonScan(const char* a_p, const char* a_e) :
				m_p(a_p), m_e(a_e) {}

			std::vector<std::string> strings;
			bool                     failed = false;

			void Run()
			{
				if (m_e - m_p >= 3 && static_cast<unsigned char>(m_p[0]) == 0xEF && static_cast<unsigned char>(m_p[1]) == 0xBB && static_cast<unsigned char>(m_p[2]) == 0xBF)
					m_p += 3;
				try {
					SkipWs();
					Value("", false, 0);
				} catch (...) {
					failed = true;
				}
			}

		private:
			struct Bad
			{};

			void SkipWs()
			{
				while (m_p < m_e) {
					const char c = *m_p;
					if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f') {
						++m_p;
					} else if (c == '/' && m_p + 1 < m_e && m_p[1] == '/') {
						while (m_p < m_e && *m_p != '\n')
							++m_p;
					} else if (c == '/' && m_p + 1 < m_e && m_p[1] == '*') {
						m_p += 2;
						while (m_p + 1 < m_e && !(m_p[0] == '*' && m_p[1] == '/'))
							++m_p;
						m_p = (m_p + 1 < m_e) ? m_p + 2 : m_e;
					} else
						break;
				}
			}

			static bool TextKey(const std::string& k)
			{
				return k == "displayname" || k == "pagedisplayname" || k == "text" || k == "help" || k == "formatstring" || k == "modname";
			}
			static bool ListKey(const std::string& k) { return k == "options" || k == "shortnames"; }

			static int Hex(char c)
			{
				if (c >= '0' && c <= '9')
					return c - '0';
				if (c >= 'a' && c <= 'f')
					return c - 'a' + 10;
				if (c >= 'A' && c <= 'F')
					return c - 'A' + 10;
				return -1;
			}

			std::uint32_t Hex4()
			{
				std::uint32_t v = 0;
				for (int i = 0; i < 4; ++i) {
					if (m_p >= m_e)
						throw Bad{};
					const int h = Hex(*m_p++);
					if (h < 0)
						throw Bad{};
					v = (v << 4) | static_cast<std::uint32_t>(h);
				}
				return v;
			}

			std::string String()
			{
				// at opening quote
				++m_p;
				std::string out;
				while (true) {
					if (m_p >= m_e)
						throw Bad{};
					char c = *m_p++;
					if (c == '"')
						break;
					if (c != '\\') {
						out.push_back(c);
						continue;
					}
					if (m_p >= m_e)
						throw Bad{};
					c = *m_p++;
					switch (c) {
					case 'n': out.push_back('\n'); break;
					case 't': out.push_back('\t'); break;
					case 'r': out.push_back('\r'); break;
					case 'b': out.push_back('\b'); break;
					case 'f': out.push_back('\f'); break;
					case 'u':
						{
							std::uint32_t cp = Hex4();
							if (cp >= 0xD800 && cp <= 0xDBFF && m_p + 1 < m_e && m_p[0] == '\\' && m_p[1] == 'u') {
								m_p += 2;
								const auto lo = Hex4();
								if (lo >= 0xDC00 && lo <= 0xDFFF)
									cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
								else
									cp = 0xFFFD;
							} else if (cp >= 0xD800 && cp <= 0xDFFF)
								cp = 0xFFFD;
							AppendUtf8(out, cp);
						}
						break;
					default: out.push_back(c); break;  // \" \\ \/ and unknown
					}
				}
				return out;
			}

			void Value(const std::string& a_key, bool a_inArray, int a_depth)
			{
				if (a_depth > 64)
					throw Bad{};
				SkipWs();
				if (m_p >= m_e)
					throw Bad{};
				const char c = *m_p;
				if (c == '{') {
					++m_p;
					while (true) {
						SkipWs();
						if (m_p >= m_e)
							throw Bad{};
						if (*m_p == '}') {
							++m_p;
							return;
						}
						if (*m_p == ',') {
							++m_p;
							continue;
						}
						std::string key;
						if (*m_p == '"')
							key = String();
						else {
							while (m_p < m_e && *m_p != ':' && *m_p != ',' && *m_p != '}' && *m_p != ' ' && *m_p != '\n')
								key.push_back(*m_p++);
							if (key.empty())
								throw Bad{};
						}
						SkipWs();
						if (m_p >= m_e || *m_p != ':')
							throw Bad{};
						++m_p;
						std::string lk = ToLower(key);
						Value(lk, false, a_depth + 1);
					}
				} else if (c == '[') {
					++m_p;
					while (true) {
						SkipWs();
						if (m_p >= m_e)
							throw Bad{};
						if (*m_p == ']') {
							++m_p;
							return;
						}
						if (*m_p == ',') {
							++m_p;
							continue;
						}
						Value(a_key, true, a_depth + 1);
					}
				} else if (c == '"') {
					auto s = String();
					if (TextKey(a_key) || (a_inArray && ListKey(a_key)))
						strings.push_back(std::move(s));
				} else {
					const char* const start = m_p;
					while (m_p < m_e && *m_p != ',' && *m_p != '}' && *m_p != ']' && *m_p != ' ' && *m_p != '\n' && *m_p != '\r' && *m_p != '\t' && *m_p != '/')
						++m_p;
					if (m_p == start)
						throw Bad{};  // not a value: stop instead of looping on it
				}
			}

			const char* m_p;
			const char* m_e;
		};

		// ------------------------------------------------------------------
		// Translation files
		// ------------------------------------------------------------------
		bool DecodeTranslation(const Bytes& a_in, std::string& a_out)
		{
			a_out.clear();
			if (a_in.size() >= 2 && a_in[0] == 0xFF && a_in[1] == 0xFE) {
				const std::size_t n = (a_in.size() - 2) / 2;
				std::wstring w(n, L'\0');
				std::memcpy(w.data(), a_in.data() + 2, n * 2);
				a_out = ToUtf8(w);
				return true;
			}
			if (a_in.size() >= 3 && a_in[0] == 0xEF && a_in[1] == 0xBB && a_in[2] == 0xBF) {
				a_out.assign(reinterpret_cast<const char*>(a_in.data()) + 3, a_in.size() - 3);
				return Utf8Validate(a_out) >= 0;
			}
			if (a_in.size() >= 2 && a_in[0] == '$' && a_in[1] == 0) {  // UTF-16 LE without BOM
				const std::size_t n = a_in.size() / 2;
				std::wstring w(n, L'\0');
				std::memcpy(w.data(), a_in.data(), n * 2);
				a_out = ToUtf8(w);
				return true;
			}
			a_out.assign(reinterpret_cast<const char*>(a_in.data()), a_in.size());
			return Utf8Validate(a_out) >= 0;
		}

		void ParseTranslation(const std::string& a_text, std::unordered_map<std::string, std::string>& a_out)
		{
			std::size_t i = 0;
			while (i < a_text.size()) {
				auto e = a_text.find('\n', i);
				if (e == std::string::npos)
					e = a_text.size();
				std::string_view line(a_text.data() + i, e - i);
				i = e + 1;
				while (!line.empty() && (line.back() == '\r' || line.back() == '\n'))
					line.remove_suffix(1);
				if (line.size() < 3 || line[0] != '$')
					continue;
				const auto tab = line.find('\t');
				if (tab == std::string_view::npos || tab < 2)
					continue;
				std::string_view val = line.substr(tab + 1);
				if (val.empty())
					continue;
				a_out.emplace(std::string(line.substr(0, tab)), std::string(val));
			}
		}

		// ------------------------------------------------------------------
		// Fingerprint hashing
		// ------------------------------------------------------------------
		struct Hasher
		{
			std::uint64_t a = 0xcbf29ce484222325ull;
			std::uint64_t b = 0x84222325cbf29ce4ull;
			void Byte(std::uint8_t x)
			{
				a = (a ^ x) * 0x100000001b3ull;
				b = (b ^ (x + 0x9Eu)) * 0x100000001b3ull;
			}
			void U64(std::uint64_t v)
			{
				for (int i = 0; i < 8; ++i)
					Byte(static_cast<std::uint8_t>(v >> (i * 8)));
			}
			void Str(const std::wstring& s)
			{
				for (auto c : s) {
					Byte(static_cast<std::uint8_t>(c & 0xFF));
					Byte(static_cast<std::uint8_t>(c >> 8));
				}
				Byte(0);
			}
			std::string Hex() const
			{
				static constexpr char d[] = "0123456789abcdef";
				std::string r;
				for (auto v : { a, b }) {
					for (int i = 15; i >= 0; --i)
						r.push_back(d[(v >> (i * 4)) & 0xF]);
				}
				return r;
			}
		};

		struct ScriptInfo
		{
			std::string name;    // script file name lower (no ext)
			std::string object;  // object name lower
			std::string parent;  // parent lower
			Source      src;
		};

		struct Runner
		{
			const fs::path&               dataDir;
			std::string                   lang;
			const std::function<bool()>&  yield;
			Result                        res;
			bool                          cancelled = false;
			std::vector<ArchiveRef>       archives;

			bool Y()
			{
				if (cancelled)
					return false;
				if (yield && !yield()) {
					cancelled = true;
					res.warnings.emplace_back("cancelled");
					return false;
				}
				return true;
			}

			void Warn(std::string w)
			{
				if (res.warnings.size() < 200)
					res.warnings.push_back(std::move(w));
				else if (res.warnings.size() == 200)
					res.warnings.emplace_back("further warnings suppressed");
			}

			// load bytes of a source
			bool Load(const Source& s, Bytes& out, std::size_t a_max, File& a_archiveCache, std::uint32_t& a_cacheIdx, std::string& err)
			{
				if (s.loose) {
					if (!ReadWholeFile(s.path, out, a_max)) {
						err = "cannot read loose file";
						return false;
					}
					return true;
				}
				if (a_cacheIdx != s.arch.archive || !a_archiveCache.IsOpen()) {
					if (!a_archiveCache.Open(archives[s.arch.archive].path)) {
						err = "cannot open archive " + archives[s.arch.archive].name;
						a_cacheIdx = UINT32_MAX;
						return false;
					}
					a_cacheIdx = s.arch.archive;
				}
				return ReadArchiveEntry(a_archiveCache, s.arch, out, a_max, err);
			}
		};

		struct SeenSets
		{
			std::unordered_set<std::string> lit, key;
		};

		void AddText(Result& r, SeenSets& seen, const std::string& a_raw, Mode a_mode, const std::string& a_origin)
		{
			// "<font color='#FFCC66'>$KEY</font>": the game translates the embedded key; report the key, not the markup
			if (!a_raw.empty() && a_raw[0] == '<' && a_raw.find('$') != std::string::npos) {
				bool any = false;
				for (std::size_t p = a_raw.find('>'); p != std::string::npos && p + 1 < a_raw.size(); p = a_raw.find('>', p + 1)) {
					if (a_raw[p + 1] != '$')
						continue;
					const auto end = a_raw.find_first_of("<{\r\n", p + 1);
					const auto key = a_raw.substr(p + 1, end == std::string::npos ? std::string::npos : end - p - 1);
					if (key.size() >= 2 && Utf8Validate(key) >= 0) {
						any = true;
						if (seen.key.insert(key).second)
							r.keys.push_back({ key, a_origin });
					}
				}
				if (any)
					return;
			}
			auto c = Classify(a_raw, a_mode);
			if (c.kind == Classified::Key) {
				if (seen.key.insert(c.text).second)
					r.keys.push_back({ c.text, a_origin });
			} else if (c.kind == Classified::Literal) {
				if (seen.lit.insert(c.text).second)
					r.literals.push_back({ std::move(c.text), a_origin });
			} else if (detail::g_debug && a_mode == Mode::Script) {
				if (std::string_view(c.reason) == "invalid utf8")
					++detail::g_debug->invalidUtf8;
				if (detail::g_debug->dropped.size() < 400000)
					detail::g_debug->dropped.push_back({ a_raw, a_origin, c.reason });
			}
		}

		void DoRun(Runner& R, SeenSets& seen)
		{
			const fs::path scriptsDir = R.dataDir / L"Scripts";
			const std::string lang = R.lang;

			// ---------- sources ----------
			std::unordered_map<std::string, Source> scripts;       // lower name (no ext) -> source
			std::unordered_map<std::string, Source> translations;  // lower file name (with ext) -> source
			std::unordered_map<std::string, Source> overriddenArch;  // debug: archive copies hidden by loose
			const bool debug = detail::g_debug != nullptr;

			// archives
			for (const auto& e : ListDir(R.dataDir)) {
				if (e.isDir || !HasExtW(e.name, L".bsa"))
					continue;
				R.archives.push_back({ R.dataDir / e.name, ToUtf8(e.name) });
			}
			for (std::uint32_t ai = 0; ai < R.archives.size(); ++ai) {
				if (!R.Y())
					return;
				std::string err;
				bool cancelled = false;
				std::vector<std::tuple<std::string, std::string, ArchiveEntry>> found;
				const bool ok = ReadArchiveTables(
					R.archives[ai].path, ai,
					[&](const std::string& folder, const std::string& name, const ArchiveEntry& e) { found.emplace_back(folder, name, e); },
					R.yield, err, cancelled);
				if (cancelled) {
					R.cancelled = true;
					R.res.warnings.emplace_back("cancelled");
					return;
				}
				if (!ok) {
					R.Warn("archive " + R.archives[ai].name + ": " + err);
					continue;
				}
				++R.res.archivesRead;
				for (auto& [folder, name, e] : found) {
					Source s;
					s.arch = e;
					if (folder == "scripts" && EndsWith(name, ".pex")) {
						scripts[name.substr(0, name.size() - 4)] = s;  // later archive overrides earlier
					} else if (folder == "interface\\translations" && EndsWith(name, ".txt")) {
						translations[name] = s;
					}
				}
			}

			// loose scripts / translations override archives
			for (const auto& e : ListDir(scriptsDir)) {
				if (e.isDir || !HasExtW(e.name, L".pex"))
					continue;
				if (!R.Y())
					return;
				Source s;
				s.loose = true;
				s.path = scriptsDir / e.name;
				auto key = ToLower(ToUtf8(e.name));
				key.resize(key.size() - 4);
				if (debug) {
					auto it = scripts.find(key);
					if (it != scripts.end())
						overriddenArch[key] = it->second;
				}
				scripts[key] = std::move(s);
			}
			const fs::path transDir = R.dataDir / L"Interface" / L"Translations";
			for (const auto& e : ListDir(transDir)) {
				if (e.isDir || !HasExtW(e.name, L".txt"))
					continue;
				if (!R.Y())
					return;
				Source s;
				s.loose = true;
				s.path = transDir / e.name;
				translations[ToLower(ToUtf8(e.name))] = std::move(s);
			}

			// ---------- pass 1: names & parents ----------
			std::vector<std::pair<std::string, const Source*>> order;
			order.reserve(scripts.size());
			for (const auto& [k, v] : scripts)
				order.emplace_back(k, &v);
			// sort by (loose first group irrelevant) archive then offset for disk locality; names for determinism afterwards
			std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) {
				const auto& x = *a.second;
				const auto& y = *b.second;
				if (x.loose != y.loose)
					return x.loose < y.loose;
				if (!x.loose) {
					if (x.arch.archive != y.arch.archive)
						return x.arch.archive < y.arch.archive;
					return x.arch.offset < y.arch.offset;
				}
				return a.first < b.first;
			});

			std::vector<ScriptInfo> infos;
			infos.reserve(order.size());
			{
				File cache;
				std::uint32_t cacheIdx = UINT32_MAX;
				Bytes buf;
				for (const auto& [name, src] : order) {
					if (!R.Y())
						return;
					++R.res.scriptsSeen;
					std::string err;
					PexInfo info;
					bool ok = R.Load(*src, buf, kMaxPex, cache, cacheIdx, err);
					if (ok) {
						try {
							ParsePex(buf.data(), buf.size(), info, debug);
						} catch (const PexError& pe) {
							ok = false;
							err = pe.msg;
						}
					}
					if (debug) {
						++detail::g_debug->pexTotal;
						if (!ok) {
							++detail::g_debug->pexFailed;
							detail::g_debug->failures.push_back(name + ": " + err);
						}
					}
					if (!ok) {
						if (!debug && R.res.warnings.size() < 200)
							R.Warn("pex " + name + ": " + err);
						continue;
					}
					ScriptInfo si;
					si.name = name;
					si.object = ToLower(info.objectName);
					si.parent = ToLower(info.parentName);
					si.src = *src;
					infos.push_back(std::move(si));
				}
			}

			// debug: check overridden archive copies against loose
			if (debug) {
				File cache;
				std::uint32_t cacheIdx = UINT32_MAX;
				Bytes a, b;
				for (const auto& [name, asrc] : overriddenArch) {
					std::string err;
					const auto& loose = scripts[name];
					const bool okA = R.Load(asrc, a, kMaxPex, cache, cacheIdx, err);
					std::string line = name + ": archive " + R.archives[asrc.arch.archive].name + " size " + std::to_string(okA ? a.size() : 0);
					if (!okA) {
						line += " LOAD-FAIL " + err;
					} else {
						PexInfo pi;
						try {
							ParsePex(a.data(), a.size(), pi, true);
							line += " parsed-ok";
						} catch (const PexError& pe) {
							line += " PARSE-FAIL " + pe.msg;
						}
						++detail::g_debug->pexTotal;
						if (ReadWholeFile(loose.path, b, kMaxPex))
							line += (a == b) ? " identical-to-loose" : " DIFFERS-from-loose(" + std::to_string(b.size()) + ")";
					}
					detail::g_debug->overriddenChecks.push_back(std::move(line));
				}
			}

			// ---------- MCM set ----------
			std::unordered_map<std::string, std::string> parentOf;  // object lower -> parent lower
			for (const auto& si : infos) {
				parentOf.emplace(si.object, si.parent);
				if (si.name != si.object)
					parentOf.emplace(si.name, si.parent);
			}
			auto isMcm = [&](const std::string& obj) {
				std::string cur = obj;
				for (int depth = 0; depth < 128; ++depth) {
					auto it = parentOf.find(cur);
					if (it == parentOf.end() || it->second.empty())
						return false;
					if (it->second == "ski_configbase")
						return true;
					cur = it->second;
				}
				return false;
			};
			std::vector<const ScriptInfo*> mcm;
			for (const auto& si : infos) {
				if (si.object == "ski_configbase" || si.object == "mcm_configbase")
					continue;
				if (isMcm(si.object))
					mcm.push_back(&si);
			}
			std::sort(mcm.begin(), mcm.end(), [](const ScriptInfo* a, const ScriptInfo* b) { return a->name < b->name; });
			R.res.mcmScripts = mcm.size();
			if (debug) {
				for (const auto* s : mcm)
					detail::g_debug->mcmNames.push_back(s->object + " <- " + s->parent + " [" + (s->src.loose ? "loose" : R.archives[s->src.arch.archive].name) + "]");
			}

			// ---------- pass 2: literals ----------
			{
				// read in disk order, but add results in name order: collect first
				std::vector<std::pair<const ScriptInfo*, std::vector<std::string>>> results;
				results.reserve(mcm.size());
				std::vector<const ScriptInfo*> byDisk = mcm;
				std::sort(byDisk.begin(), byDisk.end(), [](const ScriptInfo* a, const ScriptInfo* b) {
					if (a->src.loose != b->src.loose)
						return a->src.loose < b->src.loose;
					if (!a->src.loose) {
						if (a->src.arch.archive != b->src.arch.archive)
							return a->src.arch.archive < b->src.arch.archive;
						return a->src.arch.offset < b->src.arch.offset;
					}
					return a->name < b->name;
				});
				std::unordered_map<const ScriptInfo*, std::vector<std::string>> lits;
				File cache;
				std::uint32_t cacheIdx = UINT32_MAX;
				Bytes buf;
				for (const auto* si : byDisk) {
					if (!R.Y())
						return;
					std::string err;
					PexInfo info;
					bool ok = R.Load(si->src, buf, kMaxPex, cache, cacheIdx, err);
					if (ok) {
						try {
							ParsePex(buf.data(), buf.size(), info, true);
						} catch (const PexError& pe) {
							ok = false;
							err = pe.msg;
						}
					}
					if (!ok) {
						R.Warn("pex " + si->name + ": " + err);
						continue;
					}
					lits[si] = std::move(info.literals);
				}
				for (const auto* si : mcm) {
					auto it = lits.find(si);
					if (it == lits.end())
						continue;
					for (const auto& s : it->second)
						AddText(R.res, seen, s, Mode::Script, si->name);
				}
			}

			// ---------- MCM Helper configs ----------
			{
				const fs::path cfgDir = R.dataDir / L"MCM" / L"Config";
				for (const auto& d : ListDir(cfgDir)) {
					if (!d.isDir)
						continue;
					if (!R.Y())
						return;
					const fs::path cfg = cfgDir / d.name / L"config.json";
					Bytes b;
					if (!ReadWholeFile(cfg, b, 16u << 20)) {
						if (GetFileAttributesW(cfg.c_str()) != INVALID_FILE_ATTRIBUTES)
							R.Warn("config " + ToUtf8(d.name) + ": unreadable or too large");
						continue;
					}
					JsonScan js(reinterpret_cast<const char*>(b.data()), reinterpret_cast<const char*>(b.data()) + b.size());
					js.Run();
					if (js.failed)
						R.Warn("config " + ToUtf8(d.name) + ": json parse stopped early");
					const std::string origin = ToUtf8(d.name) + "/config.json";
					for (const auto& s : js.strings)
						AddText(R.res, seen, s, Mode::Display, origin);
				}
			}

			// ---------- translation keys, as the files give them ----------
			// The file of the game language when the mod has one, else the English
			// one. Read here so the texts do not depend on asking the running game.
			if (!lang.empty()) {
				struct ModFiles
				{
					const Source* english = nullptr;
					const Source* own = nullptr;
				};
				std::unordered_map<std::string, ModFiles> mods;
				const std::string langSuffix = "_" + lang + ".txt";
				for (const auto& [fname, src] : translations) {
					if (EndsWith(fname, "_english.txt")) {
						mods[fname.substr(0, fname.size() - 12)].english = &src;
					} else if (EndsWith(fname, langSuffix)) {
						mods[fname.substr(0, fname.size() - langSuffix.size())].own = &src;
					}
				}
				std::vector<std::pair<std::string, const Source*>> todo;
				for (const auto& [m, f] : mods) {
					if (f.own || f.english)
						todo.emplace_back(m, f.own ? f.own : f.english);
				}
				std::sort(todo.begin(), todo.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
				File cache;
				std::uint32_t cacheIdx = UINT32_MAX;
				Bytes buf;
				for (const auto& [m, src] : todo) {
					if (!R.Y())
						return;
					std::string err;
					if (!R.Load(*src, buf, kMaxText, cache, cacheIdx, err)) {
						R.Warn("translation " + m + ": " + err);
						continue;
					}
					std::string text;
					if (!DecodeTranslation(buf, text)) {
						R.Warn("translation " + m + ": undecodable");
						continue;
					}
					ParseTranslation(text, R.res.fallbackKeys);
				}
			}
		}
	}  // namespace

	std::string Fingerprint(const fs::path& a_dataDir)
	{
		try {
			Hasher h;
			auto feed = [&](const char* tag, const std::wstring& rel, const DirEntry& e) {
				h.Str(std::wstring(tag, tag + std::strlen(tag)));
				h.Str(ToLowerW(rel));
				h.U64(e.size);
				h.U64(e.time);
			};
			for (const auto& e : ListDir(a_dataDir)) {
				if (!e.isDir && HasExtW(e.name, L".bsa"))
					feed("bsa", e.name, e);
			}
			for (const auto& e : ListDir(a_dataDir / L"Scripts")) {
				if (!e.isDir && HasExtW(e.name, L".pex"))
					feed("pex", e.name, e);
			}
			for (const auto& e : ListDir(a_dataDir / L"Interface" / L"Translations")) {
				if (!e.isDir && HasExtW(e.name, L".txt"))
					feed("txt", e.name, e);
			}
			const fs::path cfg = a_dataDir / L"MCM" / L"Config";
			for (const auto& d : ListDir(cfg)) {
				if (!d.isDir)
					continue;
				for (const auto& e : ListDir(cfg / d.name)) {
					if (!e.isDir && ToLowerW(e.name) == L"config.json")
						feed("cfg", d.name + L"\\" + e.name, e);
				}
			}
			return h.Hex();
		} catch (...) {
			return "error";
		}
	}

	Result Run(const fs::path& a_dataDir, std::string_view a_gameLanguage, const std::function<bool()>& a_yield)
	{
		Result empty;
		try {
			Runner R{ a_dataDir, ToLower(a_gameLanguage), a_yield, {}, false, {} };
			SeenSets seen;
			try {
				DoRun(R, seen);
			} catch (const std::exception& e) {
				R.Warn(std::string("scan aborted: ") + e.what());
			} catch (...) {
				R.Warn("scan aborted: unknown error");
			}
			return std::move(R.res);
		} catch (...) {
			empty.warnings.emplace_back("scan failed: out of memory or internal error");
			return empty;
		}
	}
}
