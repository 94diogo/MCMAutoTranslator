#include "PCH.h"

#include "Store.h"

#include "../include/MCMAutoTranslatorAPI.h"

// The functions the optional files call (the web page add-on). Store is safe from any thread.
namespace
{
	std::atomic_bool g_ready = false;

	bool IsReady()
	{
		return g_ready.load() && mcmat::store::IsLoaded();
	}

	void Lookup(const char* const* a_texts, std::uint32_t a_count, MCMAT_API::LookupResultFn a_out, void* a_user)
	{
		if (!IsReady() || !a_texts || !a_out || a_count == 0) {
			return;
		}
		try {
			std::vector<std::string> texts;
			texts.reserve(a_count);
			for (std::uint32_t i = 0; i < a_count; ++i) {
				texts.emplace_back(a_texts[i] ? a_texts[i] : "");
			}
			const auto found = mcmat::store::Lookup(texts, true);
			for (std::uint32_t i = 0; i < a_count && i < found.size(); ++i) {
				a_out(a_user, i, found[i] ? found[i]->c_str() : nullptr);
			}
		} catch (...) {
			spdlog::error("api: lookup failed");
		}
	}

	void Queue(const char* const* a_texts, std::uint32_t a_count, const char* a_origin)
	{
		if (!IsReady() || !a_texts || a_count == 0) {
			return;
		}
		try {
			std::vector<mcmat::store::Job> jobs;
			jobs.reserve(a_count);
			const std::string origin = a_origin ? a_origin : "";
			for (std::uint32_t i = 0; i < a_count; ++i) {
				if (a_texts[i] && *a_texts[i]) {
					jobs.push_back({ a_texts[i], {}, origin });
				}
			}
			mcmat::store::QueueScanned(jobs);
		} catch (...) {
			spdlog::error("api: queue failed");
		}
	}

	constexpr MCMAT_API::Api1 kApi1{ MCMAT_API::kVersion1, IsReady, Lookup, Queue };
}

namespace mcmat::api
{
	void SetReady()
	{
		g_ready = true;
	}
}

extern "C" __declspec(dllexport) const void* MCMAT_GetApi(std::uint32_t a_version)
{
	return a_version == MCMAT_API::kVersion1 ? &kApi1 : nullptr;
}
