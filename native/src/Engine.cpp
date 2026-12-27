#include "PCH.h"

#include "Engine.h"
#include "TranslationCore.h"

#include <bcrypt.h>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Two engines, one interface (Translate / Unload):
//  - the Auto Translation Core (TranslationCore.dll in Data\SKSE\Plugins\TranslationCore), API v1. Preferred.
//  - the mod's own engine (mcmat_translator.dll in Data\SKSE\Plugins\MCMAutoTranslator, models in its
//    models\ folder), used only when the core is not there. This is the bridge for the packages published
//    before the core existed (docs/DECISOES-MIGRACAO.md, D1). It goes away with the migration.
namespace mcmat::engine
{
	namespace
	{
		enum class Backend
		{
			kCore,
			kLegacy,
			kNone,
		};

		// Old engine ABI (mcmat_translator.dll, before the core).
		struct LegacyModel;
		using LegacyLoadFn = LegacyModel* (*)(const char*, const char*, const char*, const char*, char*, int);
		using LegacyTranslateFn = int (*)(LegacyModel*, const char* const*, int, char**, char*, int);
		using LegacyFreeFn = void (*)(char*);
		using LegacyUnloadFn = void (*)(LegacyModel*);

		struct State
		{
			std::filesystem::path                    modDir;
			std::filesystem::path                    coreDir;  // Data\SKSE\Plugins\TranslationCore
			bool                                     announcedLegacy = false;

			// Core.
			HMODULE                                  dll = nullptr;
			bool                                     dllFailed = false;
			const TcApi1*                            api = nullptr;
			std::unordered_map<std::string, TcModel*> models;

			// Legacy engine.
			HMODULE                                  legacyDll = nullptr;
			bool                                     legacyFailed = false;
			LegacyLoadFn                             legacyLoad = nullptr;
			LegacyTranslateFn                        legacyTranslate = nullptr;
			LegacyFreeFn                             legacyFree = nullptr;
			LegacyUnloadFn                           legacyUnload = nullptr;
			std::unordered_map<std::string, LegacyModel*> legacyModels;
			std::unordered_map<std::string, std::uint64_t> legacyLastUse;

			// Shared by both engines.
			std::unordered_set<std::string>          broken;  // do not retry this session
			std::unordered_map<std::string, int>     failures;  // failed calls in a row, per model
			std::unordered_map<std::string, std::uint64_t> lastUse;  // for the memory cap
			std::uint64_t                            uses = 0;
		};

		State& S()
		{
			static State state;
			return state;
		}

		std::string Utf8(const std::filesystem::path& a_path)
		{
			const auto u8 = a_path.u8string();
			return { reinterpret_cast<const char*>(u8.data()), u8.size() };
		}

		bool LoadCore()
		{
			auto& s = S();
			if (s.api) {
				return true;
			}
			if (s.dllFailed) {
				return false;
			}
			const auto path = s.coreDir / L"TranslationCore.dll";
			s.dll = ::LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
			if (!s.dll) {
				s.dllFailed = true;
				spdlog::error("engine: cannot load {} (error {})", Utf8(path), ::GetLastError());
				return false;
			}
			using GetApiFn = const TcApi1* (*)(int);
			const auto getApi = reinterpret_cast<GetApiFn>(::GetProcAddress(s.dll, "TC_GetApi"));
			s.api = getApi ? getApi(TC_API_VERSION_1) : nullptr;
			if (!s.api || !s.api->Version || !s.api->GetModel || !s.api->ReleaseModel || !s.api->Translate || !s.api->Free) {
				s.dllFailed = true;
				s.api = nullptr;
				spdlog::error("engine: {} is not the expected library", Utf8(path));
				return false;
			}
			char version[128]{};
			s.api->Version(version, sizeof(version));
			spdlog::info("engine: core loaded ({})", version);
			return true;
		}

		bool LoadLegacy()
		{
			auto& s = S();
			if (s.legacyLoad) {
				return true;
			}
			if (s.legacyFailed) {
				return false;
			}
			const auto path = s.modDir / L"mcmat_translator.dll";
			s.legacyDll = ::LoadLibraryExW(path.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
			if (!s.legacyDll) {
				s.legacyFailed = true;
				spdlog::error("engine: cannot load {} (error {})", Utf8(path), ::GetLastError());
				return false;
			}
			s.legacyLoad = reinterpret_cast<LegacyLoadFn>(::GetProcAddress(s.legacyDll, "mcmat_load"));
			s.legacyTranslate = reinterpret_cast<LegacyTranslateFn>(::GetProcAddress(s.legacyDll, "mcmat_translate"));
			s.legacyFree = reinterpret_cast<LegacyFreeFn>(::GetProcAddress(s.legacyDll, "mcmat_free"));
			s.legacyUnload = reinterpret_cast<LegacyUnloadFn>(::GetProcAddress(s.legacyDll, "mcmat_unload"));
			using VersionFn = const char* (*)();
			const auto version = reinterpret_cast<VersionFn>(::GetProcAddress(s.legacyDll, "mcmat_version"));
			if (!s.legacyLoad || !s.legacyTranslate || !s.legacyFree || !s.legacyUnload) {
				s.legacyFailed = true;
				s.legacyLoad = nullptr;
				spdlog::error("engine: {} is not the expected library", Utf8(path));
				return false;
			}
			spdlog::info("engine: legacy engine loaded ({})", version ? version() : "?");
			return true;
		}

		// Core first, for the pair asked. A core folder that does not have this pair (for example the
		// Arabic core next to an older pt-BR package) does not stop the pair: the mod's own engine answers.
		Backend ChooseBackend(const std::string& a_name)
		{
			auto& s = S();
			std::error_code ec;
			if (std::filesystem::exists(s.coreDir / L"models" / Utf8(a_name) / L"model.bin", ec) && LoadCore()) {
				return Backend::kCore;
			}
			if (LoadLegacy()) {
				if (!s.announcedLegacy) {
					s.announcedLegacy = true;
					spdlog::info("engine: {} answered by the mod's own engine (no core for this pair)", a_name);
				}
				return Backend::kLegacy;
			}
			return Backend::kNone;
		}

		std::uintmax_t ExpectedSize(std::string_view a_name);

		// Hex SHA-256 of a file, or empty on any error.
		std::string Sha256Hex(const std::filesystem::path& a_file)
		{
			BCRYPT_ALG_HANDLE alg = nullptr;
			BCRYPT_HASH_HANDLE hash = nullptr;
			std::string        out;
			if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
				return out;
			}
			DWORD objLen = 0;
			DWORD got = 0;
			if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objLen), sizeof(objLen), &got, 0) == 0) {
				std::vector<UCHAR> obj(objLen);
				if (BCryptCreateHash(alg, &hash, obj.data(), objLen, nullptr, 0, 0) == 0) {
					std::ifstream in(a_file, std::ios::binary);
					std::vector<char> buf(1 << 20);
					bool ok = static_cast<bool>(in);
					while (ok && in) {
						in.read(buf.data(), static_cast<std::streamsize>(buf.size()));
						const auto n = in.gcount();
						if (n > 0 && BCryptHashData(hash, reinterpret_cast<PUCHAR>(buf.data()), static_cast<ULONG>(n), 0) != 0) {
							ok = false;
						}
					}
					DWORD digestLen = 0;
					if (ok && BCryptGetProperty(alg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&digestLen), sizeof(digestLen), &got, 0) == 0) {
						std::vector<UCHAR> digest(digestLen);
						if (BCryptFinishHash(hash, digest.data(), digestLen, 0) == 0) {
							static constexpr char hex[] = "0123456789abcdef";
							for (const auto b : digest) {
								out.push_back(hex[b >> 4]);
								out.push_back(hex[b & 15]);
							}
						}
					}
					BCryptDestroyHash(hash);
				}
			}
			BCryptCloseAlgorithmProvider(alg, 0);
			return out;
		}

		// The "bytes" and "sha256" of one file in the pair's manifest.json (written by the core).
		bool ManifestEntry(const std::string& a_json, std::string_view a_file, std::uintmax_t& a_bytes, std::string& a_sha)
		{
			const auto key = "\"" + std::string(a_file) + "\"";
			const auto at = a_json.find(key);
			if (at == std::string::npos) {
				return false;
			}
			const auto end = a_json.find('}', at);
			const auto block = a_json.substr(at, end == std::string::npos ? std::string::npos : end - at);
			const auto b = block.find("\"bytes\"");
			const auto s = block.find("\"sha256\"");
			if (b == std::string::npos || s == std::string::npos) {
				return false;
			}
			auto colon = block.find(':', b);
			if (colon == std::string::npos) {
				return false;
			}
			a_bytes = std::strtoull(block.c_str() + colon + 1, nullptr, 10);
			const auto q1 = block.find('"', block.find(':', s) + 1);
			const auto q2 = q1 == std::string::npos ? std::string::npos : block.find('"', q1 + 1);
			if (q2 == std::string::npos) {
				return false;
			}
			a_sha = block.substr(q1 + 1, q2 - q1 - 1);
			return a_bytes > 0 && a_sha.size() == 64;
		}

		// Size and SHA-256 of the three files against the pair's manifest.json. A pair without a
		// manifest (the models of the first packages) keeps the size table below.
		bool VerifyModel(const std::filesystem::path& a_dir, std::string_view a_name)
		{
			std::error_code ec;
			const auto      manifest = a_dir / L"manifest.json";
			if (!std::filesystem::exists(manifest, ec)) {
				return std::filesystem::file_size(a_dir / L"model.bin", ec) == ExpectedSize(a_name);
			}
			std::ifstream in(manifest, std::ios::binary);
			if (!in) {
				return false;
			}
			std::string json((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
			for (const char* name : { "model.bin", "vocab.src.spm", "vocab.trg.spm" }) {
				std::uintmax_t bytes = 0;
				std::string    sha;
				if (!ManifestEntry(json, name, bytes, sha)) {
					return false;
				}
				const auto file = a_dir / std::filesystem::path(name, std::filesystem::path::format::generic_format);
				if (std::filesystem::file_size(file, ec) != bytes || ec) {
					return false;
				}
				if (Sha256Hex(file) != sha) {
					return false;
				}
			}
			return true;
		}

		// The exact size of each model this plugin ships with. A damaged or
		// swapped file must never reach the engine.
		std::uintmax_t ExpectedSize(std::string_view a_name)
		{
			static constexpr std::pair<std::string_view, std::uintmax_t> sizes[] = {
				{ "en-pt", 31561787 }, { "en-ru", 42992955 }, { "en-ja", 43849787 },
				{ "en-zh", 43849787 }, { "ru-en", 31561787 }, { "zh-en", 59504955 },
				{ "en-es", 31561787 }, { "en-ko", 59504955 }, { "ko-en", 59504955 },
				{ "en-it", 31561787 }, { "ja-en", 59504955 }, { "es-en", 31561787 }, { "pt-en", 31561787 },
				{ "it-en", 31561787 }, { "en-de", 31561787 }, { "de-en", 31561787 },
				{ "en-fr", 31561787 }, { "fr-en", 31561787 }, { "en-pl", 31561787 },
				// Pairs of the Auto Translation Core packages have a manifest.json: see VerifyModel.
			};
			for (const auto& [name, size] : sizes) {
				if (name == a_name) {
					return size;
				}
			}
			return 0;
		}

		TcModel* GetModel(const std::string& a_name)
		{
			auto& s = S();
			if (const auto it = s.models.find(a_name); it != s.models.end()) {
				return it->second;
			}
			if (s.broken.contains(a_name)) {
				return nullptr;
			}
			const auto      dir = s.coreDir / L"models" / a_name;
			const auto      model = dir / L"model.bin";
			const auto      vocabSrc = dir / L"vocab.src.spm";
			const auto      vocabTrg = dir / L"vocab.trg.spm";
			std::error_code ec;
			if (!std::filesystem::exists(model, ec) || !std::filesystem::exists(vocabSrc, ec) || !std::filesystem::exists(vocabTrg, ec)) {
				s.broken.insert(a_name);
				spdlog::warn("engine: model {} is not installed", a_name);
				return nullptr;
			}
			if (!VerifyModel(dir, a_name)) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} is damaged (reinstall the mod)", a_name);
				return nullptr;
			}
			// Two models per route at most are in use at a time: past three loaded,
			// the one unused the longest goes.
			while (s.models.size() >= 3) {
				auto oldest = s.models.begin();
				for (auto it = s.models.begin(); it != s.models.end(); ++it) {
					if (s.lastUse[it->first] < s.lastUse[oldest->first]) {
						oldest = it;
					}
				}
				s.api->ReleaseModel(oldest->second);
				spdlog::info("engine: model {} released", oldest->first);
				s.models.erase(oldest);
			}

			TcModel* loaded = nullptr;
			char     error[512]{};
			const int rc = s.api->GetModel(Utf8(dir).c_str(), &loaded, error, sizeof(error));
			if (rc != 0 || !loaded) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} failed to load ({}): {}", a_name, rc, error);
				return nullptr;
			}
			spdlog::info("engine: model {} ready", a_name);
			s.models.emplace(a_name, loaded);
			return loaded;
		}

		// Legacy engine: models in <mod>\models\<pair>, the same ones shipped before 1.9.0.
		LegacyModel* GetLegacyModel(const std::string& a_name)
		{
			auto& s = S();
			if (const auto it = s.legacyModels.find(a_name); it != s.legacyModels.end()) {
				return it->second;
			}
			if (s.broken.contains(a_name)) {
				return nullptr;
			}
			const auto      dir = s.modDir / L"models" / a_name;
			const auto      model = dir / L"model.bin";
			const auto      vocabSrc = dir / L"vocab.src.spm";
			const auto      vocabTrg = dir / L"vocab.trg.spm";
			std::error_code ec;
			if (!std::filesystem::exists(model, ec) || !std::filesystem::exists(vocabSrc, ec) || !std::filesystem::exists(vocabTrg, ec)) {
				s.broken.insert(a_name);
				spdlog::warn("engine: model {} is not installed", a_name);
				return nullptr;
			}
			if (const auto size = std::filesystem::file_size(model, ec); ec || size != ExpectedSize(a_name)) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} is damaged (reinstall the mod)", a_name);
				return nullptr;
			}
			while (s.legacyModels.size() >= 3) {
				auto oldest = s.legacyModels.begin();
				for (auto it = s.legacyModels.begin(); it != s.legacyModels.end(); ++it) {
					if (s.legacyLastUse[it->first] < s.legacyLastUse[oldest->first]) {
						oldest = it;
					}
				}
				s.legacyUnload(oldest->second);
				spdlog::info("engine: model {} released", oldest->first);
				s.legacyModels.erase(oldest);
			}
			const auto modelPath = Utf8(model), srcPath = Utf8(vocabSrc), trgPath = Utf8(vocabTrg);

			char  error[512]{};
			auto* loaded = s.legacyLoad(modelPath.c_str(), srcPath.c_str(), trgPath.c_str(), nullptr /* no word shortlist: results must not depend on the batch */, error, sizeof(error));
			if (!loaded) {
				s.broken.insert(a_name);
				spdlog::error("engine: model {} failed to load: {}", a_name, error);
				return nullptr;
			}
			spdlog::info("engine: model {} ready", a_name);
			s.legacyModels.emplace(a_name, loaded);
			return loaded;
		}

		Result TranslateCore(const std::string& a_name, std::span<const std::string> a_in, std::vector<std::string>& a_out)
		{
			auto* model = GetModel(a_name);
			if (!model) {
				return Result::kUnavailable;
			}
			S().lastUse[a_name] = ++S().uses;

			std::vector<const char*> inputs;
			inputs.reserve(a_in.size());
			for (const auto& text : a_in) {
				inputs.push_back(text.c_str());
			}
			std::vector<char*> outputs(a_in.size(), nullptr);
			char               error[512]{};
			auto&              s = S();
			const int          rc = s.api->Translate(model, inputs.data(), static_cast<int>(inputs.size()), outputs.data(), error, sizeof(error));
			if (rc != 0) {
				spdlog::error("engine: {} failed ({}): {}", a_name, rc, error);
				// A model that failed is not used again: it is loaded fresh on the next
				// call. Several failures in a row and it is left alone for the session.
				s.api->ReleaseModel(model);
				s.models.erase(a_name);
				if (++s.failures[a_name] >= 6) {
					s.broken.insert(a_name);
					spdlog::error("engine: giving up on {} for this session", a_name);
					return Result::kUnavailable;
				}
				return Result::kFailed;
			}
			s.failures[a_name] = 0;
			a_out.reserve(outputs.size());
			for (auto* out : outputs) {
				a_out.emplace_back(out ? out : "");
				if (out) {
					s.api->Free(out);
				}
			}
			return Result::kOk;
		}

		Result TranslateLegacy(const std::string& a_name, std::span<const std::string> a_in, std::vector<std::string>& a_out)
		{
			auto* model = GetLegacyModel(a_name);
			if (!model) {
				return Result::kUnavailable;
			}
			S().legacyLastUse[a_name] = ++S().uses;

			std::vector<const char*> inputs;
			inputs.reserve(a_in.size());
			for (const auto& text : a_in) {
				inputs.push_back(text.c_str());
			}
			std::vector<char*> outputs(a_in.size(), nullptr);
			char               error[512]{};
			auto&              s = S();
			const int          rc = s.legacyTranslate(model, inputs.data(), static_cast<int>(inputs.size()), outputs.data(), error, sizeof(error));
			if (rc != 0) {
				spdlog::error("engine: {} failed ({}): {}", a_name, rc, error);
				s.legacyUnload(model);
				s.legacyModels.erase(a_name);
				if (++s.failures[a_name] >= 6) {
					s.broken.insert(a_name);
					spdlog::error("engine: giving up on {} for this session", a_name);
					return Result::kUnavailable;
				}
				return Result::kFailed;
			}
			s.failures[a_name] = 0;
			a_out.reserve(outputs.size());
			for (auto* out : outputs) {
				a_out.emplace_back(out ? out : "");
				if (out) {
					s.legacyFree(out);
				}
			}
			return Result::kOk;
		}
	}

	void Init(std::filesystem::path a_modDir)
	{
		auto& s = S();
		s.modDir = std::move(a_modDir);
		s.coreDir = s.modDir.parent_path() / L"TranslationCore";
	}

	Result Translate(std::string_view a_model, std::span<const std::string> a_in, std::vector<std::string>& a_out)
	{
		a_out.clear();
		if (a_in.empty()) {
			return Result::kOk;
		}
		const std::string name(a_model);
		switch (ChooseBackend(name)) {
		case Backend::kCore:
			return TranslateCore(name, a_in, a_out);
		case Backend::kLegacy:
			return TranslateLegacy(name, a_in, a_out);
		default:
			spdlog::error("engine: no engine has the pair {} (core or the mod's own); translation is off for it", name);
			return Result::kUnavailable;
		}
	}

	void Unload()
	{
		auto& s = S();
		if (s.api) {
			for (auto& [name, model] : s.models) {
				s.api->ReleaseModel(model);
			}
		}
		if (s.legacyUnload) {
			for (auto& [name, model] : s.legacyModels) {
				s.legacyUnload(model);
			}
		}
		if (!s.models.empty() || !s.legacyModels.empty()) {
			spdlog::info("engine: models released");
		}
		s.models.clear();
		s.legacyModels.clear();
	}
}
