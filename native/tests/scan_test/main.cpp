// scan_test <DataDir> [LANGUAGE] [--debug]
#include "Scan.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <random>

namespace mcmat::scan::detail
{
	struct DebugStats
	{
		std::size_t pexTotal = 0;
		std::size_t pexFailed = 0;
		std::vector<std::string> failures;
		std::size_t invalidUtf8 = 0;
		struct Dropped
		{
			std::string text, origin, reason;
		};
		std::vector<Dropped> dropped;
		std::vector<std::string> mcmNames;
		std::vector<std::string> overriddenChecks;
	};
	extern DebugStats* g_debug;
}

namespace
{
	std::string Esc(const std::string& s)
	{
		std::string r;
		for (char c : s) {
			if (c == '\n')
				r += "\\n";
			else if (c == '\t')
				r += "\\t";
			else if (c == '\r')
				r += "\\r";
			else
				r += c;
		}
		return r;
	}

	template <class F>
	double Time(F&& f)
	{
		const auto t0 = std::chrono::steady_clock::now();
		f();
		return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
	}
}

int main(int argc, char** argv)
{
	if (argc < 2) {
		std::puts("usage: scan_test <DataDir> [LANGUAGE] [--debug]");
		return 2;
	}
	std::string lang = "ENGLISH";
	bool debug = false;
	for (int i = 2; i < argc; ++i) {
		if (std::string(argv[i]) == "--debug")
			debug = true;
		else
			lang = argv[i];
	}
	const std::filesystem::path data = std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(argv[1])));

	std::string fp, fp2;
	const double tf = Time([&] { fp = mcmat::scan::Fingerprint(data); });
	fp2 = mcmat::scan::Fingerprint(data);
	std::printf("fingerprint %s  (%.3fs)  stable=%s\n", fp.c_str(), tf, fp == fp2 ? "yes" : "NO");

	mcmat::scan::detail::DebugStats stats;
	if (debug)
		mcmat::scan::detail::g_debug = &stats;

	std::size_t yields = 0;
	mcmat::scan::Result res;
	const double tr = Time([&] { res = mcmat::scan::Run(data, lang, [&] { ++yields; return true; }); });
	std::printf("Run(%s)  %.2fs  yields=%zu\n", lang.c_str(), tr, yields);
	std::printf("scriptsSeen=%zu mcmScripts=%zu archivesRead=%zu literals=%zu keys=%zu fallbackKeys=%zu warnings=%zu\n",
		res.scriptsSeen, res.mcmScripts, res.archivesRead, res.literals.size(), res.keys.size(), res.fallbackKeys.size(), res.warnings.size());
	for (std::size_t i = 0; i < res.warnings.size() && i < 40; ++i)
		std::printf("  warn: %s\n", res.warnings[i].c_str());

	{
		std::ofstream a("literals.tsv", std::ios::binary), b("keys.tsv", std::ios::binary), c("fallback.tsv", std::ios::binary);
		for (auto& i : res.literals)
			a << Esc(i.text) << '\t' << i.origin << '\n';
		for (auto& i : res.keys)
			b << Esc(i.text) << '\t' << i.origin << '\n';
		std::vector<std::pair<std::string, std::string>> fb(res.fallbackKeys.begin(), res.fallbackKeys.end());
		std::sort(fb.begin(), fb.end());
		for (auto& i : fb)
			c << i.first << '\t' << Esc(i.second) << '\n';
	}

	// cancellation test
	{
		std::size_t n = 0;
		auto r = mcmat::scan::Run(data, lang, [&] { return ++n < 500; });
		bool has = false;
		for (auto& w : r.warnings)
			has |= (w == "cancelled");
		std::printf("cancel test: stopped after %zu yields, warning present=%s, partial scripts=%zu\n", n, has ? "yes" : "NO", r.scriptsSeen);
	}

	if (debug) {
		std::printf("DEBUG pex fully parsed=%zu failed=%zu invalidUtf8Literals=%zu\n", stats.pexTotal, stats.pexFailed, stats.invalidUtf8);
		for (std::size_t i = 0; i < stats.failures.size() && i < 30; ++i)
			std::printf("  FAIL %s\n", stats.failures[i].c_str());
		{
			std::ofstream m("mcm_scripts.txt"), o("overridden.txt"), f("failures.txt"), d("dropped.tsv", std::ios::binary);
			for (auto& s : stats.mcmNames)
				m << s << '\n';
			for (auto& s : stats.overriddenChecks)
				o << s << '\n';
			for (auto& s : stats.failures)
				f << s << '\n';
			for (auto& s : stats.dropped)
				d << Esc(s.text) << '\t' << s.origin << '\t' << s.reason << '\n';
		}
		std::printf("overridden archive/loose pairs checked: %zu\n", stats.overriddenChecks.size());
		for (std::size_t i = 0; i < stats.overriddenChecks.size() && i < 6; ++i)
			std::printf("  %s\n", stats.overriddenChecks[i].c_str());

		std::mt19937 rng(12345);
		std::printf("--- 40 random kept literals ---\n");
		for (int i = 0; i < 40 && !res.literals.empty(); ++i) {
			auto& it = res.literals[rng() % res.literals.size()];
			std::printf("  [%s] %s\n", it.origin.c_str(), Esc(it.text).c_str());
		}
		std::printf("--- 40 random dropped literals ---\n");
		for (int i = 0; i < 40 && !stats.dropped.empty(); ++i) {
			auto& it = stats.dropped[rng() % stats.dropped.size()];
			std::printf("  [%s] (%s) %s\n", it.origin.c_str(), it.reason.c_str(), Esc(it.text).c_str());
		}
	}
	return 0;
}
