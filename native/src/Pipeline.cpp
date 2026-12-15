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
		auto                     state = engine::Translate(a_jobs.front().model, inputs, answers);
		if (state == engine::Result::kOk && answers.size() != inputs.size()) {
			state = engine::Result::kFailed;
		}
		const bool ok = state == engine::Result::kOk;

		std::size_t next = 0;
		for (std::size_t i = 0; i < a_jobs.size(); ++i) {
			const auto& source = a_jobs[i].text;
			std::string result;
			if (ok) {
				result = text::StripModelNoise(source, Assemble(pieces[i], answers, next), store::Language());
				// One word alone: the model sometimes answers "Category: X" or a
				// sentence. Only a short answer is taken, with the capital kept.
				// (Same texts as the one-word rule of PickModel; not Chinese or
				// Russian sources, which have no spaces to count.)
				bool oneWordBad = false;
				if (!result.empty() && store::Language() != text::Lang::kEnglish && text::Count(source).words < 2 &&
					source.find(':') == std::string::npos && source.find('<') == std::string::npos) {
					if (const auto colon = result.find(": "); colon != std::string::npos) {
						result.erase(0, colon + 2);
					}
					oneWordBad = result.empty() || std::ranges::count(result, ' ') > 3 || result.find(':') != std::string::npos;
					if (!oneWordBad && source[0] >= 'A' && source[0] <= 'Z' && result[0] >= 'a' && result[0] <= 'z') {
						result[0] = static_cast<char>(result[0] - 32);
					}
				}
				// Judged on the text that will be kept.
				const bool sane = !result.empty() && text::ValidUtf8(result) && result.size() <= source.size() * 4 + 40 &&
				                  text::TokensKept(source, result);
				// The source with something stuck to its end is not a translation.
				const bool echoed = result.size() > source.size() && result.starts_with(source);
				if (!sane || echoed || oneWordBad) {
					result.clear();
				} else if (store::Language() == text::Lang::kPortugueseBR) {
					result = text::GameTermsPt(source, text::ToBrazilian(std::move(result)));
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
