#include "PCH.h"

#include "Pipeline.h"

#include "Engine.h"
#include "Text.h"

namespace mcmat::pipeline
{
	namespace
	{
		// Translates one source text given the engine's answers for its pieces.
		std::string Assemble(const std::vector<text::Piece>& a_pieces, const std::vector<std::string>& a_answers, std::size_t& a_next)
		{
			std::string out;
			bool        failed = false;
			for (const auto& piece : a_pieces) {
				if (!piece.translate) {
					out += piece.text;
					continue;
				}
				const std::string_view core = text::Trim(piece.text);
				const auto             start = static_cast<std::size_t>(core.data() - piece.text.data());
				const auto&            answer = a_answers[a_next++];
				if (text::Trim(answer).empty()) {
					failed = true;  // keep going: the answers of the next texts come after ours
					continue;
				}
				out.append(piece.text, 0, start);
				out += text::Trim(answer);
				out.append(piece.text, start + core.size(), std::string::npos);
			}
			return failed ? std::string{} : out;
		}
	}

	namespace
	{
	// Returns what the engine said for this group of texts.
	engine::Result TranslateGroup(std::span<store::Job> a_jobs, std::unordered_set<std::string>& a_origins, std::size_t& a_done)
	{
		std::vector<std::vector<text::Piece>> pieces(a_jobs.size());
		std::vector<std::string>              inputs;
		for (std::size_t i = 0; i < a_jobs.size(); ++i) {
			pieces[i] = text::Split(a_jobs[i].text);
			for (const auto& piece : pieces[i]) {
				if (piece.translate) {
					inputs.emplace_back(text::Trim(piece.text));
				}
			}
		}

		std::vector<std::string> answers;
		std::vector<std::string> englishAnswers;  // the first step of a route, for the PT game terms
		const auto [first, second] = text::SplitRoute(a_jobs.front().model);
		auto                     state = engine::Translate(first, inputs, answers);
		if (state == engine::Result::kOk && answers.size() != inputs.size()) {
			state = engine::Result::kFailed;
		}
		// The models new in 1.3 that go straight to English: an answer still in a
		// script that is not English is an echo (1.2's ru/zh/ko-en are left as they were).
		if (state == engine::Result::kOk && second.empty() &&
			(first == "ja-en" || first == "es-en" || first == "pt-en" || first == "it-en" || first == "de-en" || first == "fr-en")) {
			for (auto& answer : answers) {
				const auto echo = text::Count(answer);
				if (echo.cyrillic + echo.kanaOnly + echo.cjk + echo.hangul + echo.arabic + echo.devanagari + echo.bengali > 0) {
					answer.clear();
				}
			}
		}
		// Another language than English goes through English: the English answers
		// are translated again. An empty answer stays empty (that text is left as is).
		if (state == engine::Result::kOk && !second.empty()) {
			std::vector<std::string> english;
			std::vector<std::size_t> at;
			for (std::size_t i = 0; i < answers.size(); ++i) {
				// An answer still in the source's script is an echo, not English.
				const auto echo = text::Count(answers[i]);
				if (echo.cyrillic + echo.kanaOnly + echo.cjk + echo.hangul + echo.arabic + echo.devanagari + echo.bengali > 0) {
					answers[i].clear();
				}
				if (!text::Trim(answers[i]).empty()) {
					english.emplace_back(text::Trim(answers[i]));
					at.push_back(i);
				}
			}
			std::vector<std::string> targetAnswers;
			state = engine::Translate(second, english, targetAnswers);
			if (state == engine::Result::kOk && targetAnswers.size() != english.size()) {
				state = engine::Result::kFailed;
			}
			if (state == engine::Result::kOk) {
				englishAnswers = answers;
				for (auto& answer : answers) {
					answer.clear();
				}
				for (std::size_t k = 0; k < at.size(); ++k) {
					answers[at[k]] = std::move(targetAnswers[k]);
				}
			}
		}
		const bool ok = state == engine::Result::kOk;

		std::size_t next = 0;
		const auto  names = store::ProtectedNames();
		for (std::size_t i = 0; i < a_jobs.size(); ++i) {
			const auto& source = a_jobs[i].text;
			std::string result;
			if (ok) {
				const std::size_t start = next;
				result = text::StripModelNoise(source, Assemble(pieces[i], answers, next), store::Language());
				// One word alone: the model sometimes answers "Category: X" or a
				// sentence. Only a short answer is taken, with the capital kept.
				bool        oneWordBad = false;
				const auto  sourceTally = text::Count(source);
				const bool  latinSource = sourceTally.cyrillic + sourceTally.kana + sourceTally.cjk + sourceTally.hangul == 0;
				// Russian and CJK words are not counted: one word there is no space, and
				// for CJK at most four characters.
				const bool  oneWord = latinSource ? sourceTally.words < 2 :
				                                    text::Trim(source).find(' ') == std::string_view::npos &&
				                                        (sourceTally.cyrillic > 0 || sourceTally.kana + sourceTally.cjk + sourceTally.hangul <= 4);
				if (!result.empty() && store::Language() != text::Lang::kEnglish && oneWord &&
					source.find(':') == std::string::npos && source.find('<') == std::string::npos) {
					if (const auto colon = result.find(": "); colon != std::string::npos) {
						result.erase(0, colon + 2);
					}
					oneWordBad = result.empty() || std::ranges::count(result, ' ') > 3 || result.find(':') != std::string::npos;
					if (!oneWordBad && source[0] >= 'A' && source[0] <= 'Z' && result[0] >= 'a' && result[0] <= 'z') {
						result[0] = static_cast<char>(result[0] - 32);
					}
				}
				// A label without a full stop gets none from the second step either.
				if (!second.empty() && !result.empty()) {
					const auto src = text::Trim(source);
					const bool srcStop = src.ends_with('.') || src.ends_with("\xE3\x80\x82");
					if (!srcStop && result.ends_with('.') && !result.ends_with("..")) {
						result.pop_back();
					} else if (!srcStop && result.ends_with("\xE3\x80\x82")) {
						result.resize(result.size() - 3);
					}
					result = std::string(text::Trim(result));
				}
				// Only punctuation left ("ㅋㅋㅋ" -> ". . ."): no translation.
				if (const auto kept = text::Count(result); !result.empty() &&
					kept.asciiLetters + kept.latinExtended + kept.cyrillic + kept.kana + kept.cjk + kept.hangul + kept.arabic + kept.devanagari + kept.bengali == 0 &&
					sourceTally.asciiLetters + sourceTally.latinExtended + sourceTally.cyrillic + sourceTally.kana + sourceTally.cjk + sourceTally.hangul + sourceTally.arabic + sourceTally.devanagari + sourceTally.bengali > 0) {
					result.clear();
				}
				// Judged on the text that will be kept.
				const bool sane = !result.empty() && text::ValidUtf8(result) && result.size() <= source.size() * 4 + 40 &&
				                  text::TokensKept(source, result) && text::NamesKept(source, result, names);
				// The source with something stuck to its end is not a translation.
				const bool echoed = result.size() > source.size() && result.starts_with(source);
				if (!sane || echoed || oneWordBad) {
					result.clear();
				} else if (store::Language() == text::Lang::kPortugueseBR) {
					// Through English: the English step tells which game term it was.
					std::size_t at = start;
					const auto  english = englishAnswers.empty() ? std::string{} : Assemble(pieces[i], englishAnswers, at);
					result = text::GameTermsPt(english.empty() ? std::string_view(source) : std::string_view(english), text::ToBrazilian(std::move(result)));
				}
			}
			if (!ok) {
				continue;  // decided by the caller
			}
			if (!result.empty()) {
				++a_done;
				if (!a_jobs[i].origin.empty()) {
					a_origins.insert(a_jobs[i].origin);
				}
			}
			store::Put(source, std::move(result));
		}
		return state;
	}
	}

	void TranslateBatch(std::vector<store::Job>& a_jobs, std::unordered_set<std::string>& a_origins, std::size_t& a_done)
	{
		if (a_jobs.size() < 2 || TranslateGroup(a_jobs, a_origins, a_done) != engine::Result::kFailed) {
			if (a_jobs.size() == 1) {
				// Alone there is no telling a bad text from an engine in trouble: a
				// failure leaves it waiting for the next session.
				TranslateGroup(a_jobs, a_origins, a_done);
			}
			return;
		}
		// One text broke the call, so each goes alone. A text is marked "leave as
		// is" only when others went through in the same pass: that shows the fault
		// is the text and not the engine, and it will not stop the queue again.
		std::vector<const store::Job*> failed;
		bool                           anyOk = false;
		for (auto& job : a_jobs) {
			const auto state = TranslateGroup(std::span(&job, 1), a_origins, a_done);
			if (state == engine::Result::kUnavailable) {
				return;
			}
			if (state == engine::Result::kOk) {
				anyOk = true;
			} else {
				failed.push_back(&job);
			}
		}
		if (anyOk) {
			for (const auto* job : failed) {
				spdlog::warn("translate: left as is after an engine error: {}", job->text.substr(0, 60));
				store::Put(job->text, {});
			}
		}
	}
}
