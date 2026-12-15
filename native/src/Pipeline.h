#pragma once

#include "Store.h"

#include <unordered_set>

// One batch through the engine: split, translate, put back together, check.
// No game access. Worker thread only.
namespace mcmat::pipeline
{
	// Jobs must share one model. Each job ends in the store, with its translation
	// or marked "leave as is"; when the engine cannot be used nothing is stored.
	// a_origins collects where the translated texts came from; a_done counts them.
	void TranslateBatch(std::vector<store::Job>& a_jobs, std::unordered_set<std::string>& a_origins, std::size_t& a_done);
}
