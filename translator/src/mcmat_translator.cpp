// MCM Auto Translator - translation engine DLL.
//
// C API (mcmat_translator.h) over Mozilla's Firefox Translations inference engine
// (bergamot-translator + Marian, https://github.com/mozilla/translations).
//
// Design rules (the host is a game process):
//  * nothing escapes: every entry point catches all C++ exceptions, and Marian's ABORT() is
//    switched to "throw" mode (marian::setThrowExceptionOnAbort) so it never calls std::abort();
//  * no logging: the Marian loggers are registered with a null sink, level off;
//  * no threads: translation runs on the calling thread; one global lock serialises the API;
//  * no narrow-path file access: files are read here with CreateFileW and handed to the engine
//    as memory buffers (bergamot MemoryBundle).
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.

#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <intrin.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "common/logging.h"
#include "spdlog/sinks/null_sink.h"
#include "translator/byte_array_util.h"
#include "translator/definitions.h"
#include "translator/parser.h"
#include "translator/response.h"
#include "translator/response_options.h"
#include "translator/translation_model.h"

#include "mcmat_translator.h"

#ifndef MCMAT_VERSION_STRING
#define MCMAT_VERSION_STRING "mcmat_translator dev"
#endif

namespace mb = marian::bergamot;

// Internal SentencePiece switch (src/common.h); 3 = only fatal messages reach std::cerr.
namespace sentencepiece {
namespace logging {
void SetMinLogLevel(int v);
}
}  // namespace sentencepiece

struct mcmat_model {
  std::shared_ptr<mb::TranslationModel> model;
  std::optional<mb::TranslationCache> cache;  // always empty: caching is the host's job
  size_t nextRequestId = 0;
  bool failed = false;  // set when a translation threw: internal queues may hold stale work
};

namespace {

// One lock for the whole API: Marian keeps process-wide state (logger registry, model counter)
// and this also guarantees that the DLL never computes on more than one core at a time.
std::mutex& apiMutex() {
  static std::mutex m;
  return m;
}

void setErr(char* err, int errlen, const std::string& msg) {
  if(!err || errlen <= 0)
    return;
  size_t n = msg.size();
  if(n > (size_t)errlen - 1)
    n = (size_t)errlen - 1;
  // do not cut a UTF-8 sequence in half
  while(n > 0 && n < msg.size() && ((unsigned char)msg[n] & 0xC0) == 0x80)
    --n;
  std::memcpy(err, msg.data(), n);
  err[n] = '\0';
}

void initEngineOnce() {
  static std::once_flag once;
  std::call_once(once, [] {
    // ABORT()/ABORT_IF() throw marian::MarianRuntimeException instead of calling std::abort().
    marian::setThrowExceptionOnAbort(true);
    sentencepiece::logging::SetMinLogLevel(3);
    // Silent loggers. Without a registered "general" logger, ABORT() would create a stderr one.
    for(const char* name : {"general", "valid"}) {
      if(!spdlog::get(name)) {
        auto logger = std::make_shared<spdlog::logger>(name, std::make_shared<spdlog::sinks::null_sink_mt>());
        logger->set_level(spdlog::level::off);
        spdlog::register_logger(logger);
      }
    }
  });
}

// intgemm's 8-bit kernels need SSSE3 (it picks AVX2 / AVX512 by itself when present); Marian's
// float code uses SSE4.1. Checked up front so that an old CPU gets an error, not a crash.
bool cpuSupported() {
  int r[4] = {0, 0, 0, 0};
  __cpuid(r, 0);
  if(r[0] < 1)
    return false;
  __cpuid(r, 1);
  const bool ssse3 = (r[2] & (1 << 9)) != 0, sse41 = (r[2] & (1 << 19)) != 0;
  return ssse3 && sse41;
}

bool utf8ToWide(const char* s, std::wstring& out) {
  out.clear();
  int len = (int)std::strlen(s);
  if(len == 0)
    return true;
  int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, len, nullptr, 0);
  if(n <= 0)
    return false;
  out.resize((size_t)n);
  return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s, len, out.data(), n) == n;
}

// Reads a whole file into aligned memory. Returns false and fills `why` on any failure.
bool readFile(const char* utf8Path, size_t alignment, size_t maxBytes, mb::AlignedMemory& out, std::string& why) {
  std::wstring wide;
  if(!utf8Path || !*utf8Path) {
    why = "empty path";
    return false;
  }
  if(!utf8ToWide(utf8Path, wide)) {
    why = "path is not valid UTF-8";
    return false;
  }
  // \\?\ prefix lifts the MAX_PATH limit for absolute drive paths (mod managers nest deeply)
  if(wide.size() >= 240 && wide.size() > 2 && wide[1] == L':' && wide.compare(0, 4, L"\\\\?\\") != 0) {
    for(auto& c : wide)
      if(c == L'/')
        c = L'\\';
    wide = L"\\\\?\\" + wide;
  }
  HANDLE h = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                         FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if(h == INVALID_HANDLE_VALUE) {
    why = "cannot open file (Windows error " + std::to_string(GetLastError()) + ")";
    return false;
  }
  LARGE_INTEGER size{};
  bool ok = false;
  if(!GetFileSizeEx(h, &size)) {
    why = "cannot get file size";
  } else if(size.QuadPart <= 0) {
    why = "file is empty";
  } else if((unsigned long long)size.QuadPart > maxBytes) {
    why = "file is too large";
  } else {
    mb::AlignedMemory mem((size_t)size.QuadPart, alignment);  // throws std::bad_alloc
    size_t done = 0, total = (size_t)size.QuadPart;
    ok = true;
    while(done < total) {
      DWORD chunk = (DWORD)std::min<size_t>(total - done, 16u << 20), got = 0;
      if(!ReadFile(h, mem.begin() + done, chunk, &got, nullptr) || got == 0) {
        why = "read error (Windows error " + std::to_string(GetLastError()) + ")";
        ok = false;
        break;
      }
      done += got;
    }
    if(ok)
      out = std::move(mem);
  }
  CloseHandle(h);
  return ok;
}

// Marian binary model header: looks for the "..._QuantMultA" parameters that the
// "intgemm.alphas" Firefox models carry (precomputed quantisation multipliers).
// Bounds-checked; the caller has already run validateBinaryModel().
bool modelHasAlphas(const mb::AlignedMemory& model) {
  struct Header {
    uint64_t nameLength, type, shapeLength, dataLength;
  };
  const char* p = model.begin();
  const char* end = model.end();
  if((size_t)(end - p) < 16)
    return false;
  uint64_t numHeaders;
  std::memcpy(&numHeaders, p + 8, 8);
  p += 16;
  if(numHeaders > (size_t)(end - p) / sizeof(Header))
    return false;
  const char* headers = p;
  p += numHeaders * sizeof(Header);
  static const char needle[] = "QuantMultA";
  for(uint64_t i = 0; i < numHeaders; ++i) {
    Header h;
    std::memcpy(&h, headers + i * sizeof(Header), sizeof(Header));
    if(h.nameLength > (size_t)(end - p))
      return false;
    std::string_view name(p, (size_t)h.nameLength);
    if(name.find(needle) != std::string_view::npos)
      return true;
    p += h.nameLength;
  }
  return false;
}

// Structural check of a Marian binary lexical shortlist, so that a damaged file fails at load
// instead of making the decoder read out of bounds later.
bool validateShortlist(const mb::AlignedMemory& blob, std::string& why) {
  struct Header {
    uint64_t magic, checksum, firstNum, bestNum, wordToOffsetSize, shortListsSize;
  };
  if(blob.size() < sizeof(Header)) {
    why = "file too short";
    return false;
  }
  Header h;
  std::memcpy(&h, blob.begin(), sizeof(Header));
  const uint64_t rest = blob.size() - sizeof(Header);
  if(h.wordToOffsetSize == 0 || h.wordToOffsetSize > rest / sizeof(uint64_t)
     || h.shortListsSize != (rest - h.wordToOffsetSize * sizeof(uint64_t)) / sizeof(uint32_t)
     || (rest - h.wordToOffsetSize * sizeof(uint64_t)) % sizeof(uint32_t) != 0) {
    why = "sizes in the header do not match the file (truncated or wrong file)";
    return false;
  }
  const char* offsets = blob.begin() + sizeof(Header);
  uint64_t prev = 0;
  for(uint64_t i = 0; i < h.wordToOffsetSize; ++i) {
    uint64_t off;
    std::memcpy(&off, offsets + i * sizeof(uint64_t), sizeof(uint64_t));
    if(off < prev || off > h.shortListsSize) {
      why = "offset table is damaged";
      return false;
    }
    prev = off;
  }
  return true;
}

std::string buildConfig(bool alphas) {
  // Same decoding settings Firefox uses for these models (translations-engine.worker.js),
  // minus alignment (only needed for HTML mode) and quality estimation.
  std::string c;
  c += "beam-size: 1\n";
  c += "normalize: 1.0\n";
  c += "word-penalty: 0\n";
  c += "max-length-break: 128\n";
  c += "mini-batch-words: 1024\n";
  c += "max-length-factor: 2.0\n";
  c += "skip-cost: true\n";
  c += "cpu-threads: 0\n";
  c += "quiet: true\n";
  c += "quiet-translation: true\n";
  c += "ssplit-mode: paragraph\n";
  // Names only, never opened (the bytes come from the MemoryBundle); Marian's embedding layer
  // indexes this list, so it must have one entry per vocabulary.
  c += "vocabs: [vocab.src.spm, vocab.trg.spm]\n";
  // check-bytearray stays off: its shortlist checksum is std::hash-based, i.e. only reproducible
  // with the standard library that wrote the file (libstdc++), never with MSVC's. The model and
  // the shortlist are validated in mcmat_load instead.
  c += std::string("gemm-precision: ") + (alphas ? "int8shiftAlphaAll" : "int8shiftAll") + "\n";
  return c;
}

// Strict UTF-8 check (no overlongs, no surrogates, max U+10FFFF).
bool isValidUtf8(const char* str) {
  const unsigned char* s = (const unsigned char*)str;
  while(*s) {
    if(s[0] < 0x80) {
      s += 1;
    } else if(s[0] >= 0xC2 && s[0] <= 0xDF) {
      if((s[1] & 0xC0) != 0x80)
        return false;
      s += 2;
    } else if(s[0] >= 0xE0 && s[0] <= 0xEF) {
      if((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80)
        return false;
      if((s[0] == 0xE0 && s[1] < 0xA0) || (s[0] == 0xED && s[1] > 0x9F))
        return false;
      s += 3;
    } else if(s[0] >= 0xF0 && s[0] <= 0xF4) {
      if((s[1] & 0xC0) != 0x80 || (s[2] & 0xC0) != 0x80 || (s[3] & 0xC0) != 0x80)
        return false;
      if((s[0] == 0xF0 && s[1] < 0x90) || (s[0] == 0xF4 && s[1] > 0x8F))
        return false;
      s += 4;
    } else {
      return false;
    }
  }
  return true;
}

// Translates on the calling thread. Throws on engine failure.
std::vector<std::string> translateTexts(mcmat_model& m, std::vector<std::string>&& sources) {
  auto responses = std::make_shared<std::vector<mb::Response>>(sources.size());
  mb::ResponseOptions options;  // plain text, no alignments, no quality scores

  for(size_t i = 0; i < sources.size(); ++i) {
    auto callback = [i, responses](mb::Response&& r) { (*responses)[i] = std::move(r); };
    auto request = m.model->makeRequest(m.nextRequestId++, std::move(sources[i]), callback, options, m.cache);
    m.model->enqueueRequest(request);
  }

  mb::Batch batch;
  while(m.model->generateBatch(batch) > 0)
    m.model->translateBatch(/*deviceId=*/0, batch);

  std::vector<std::string> out;
  out.reserve(responses->size());
  for(auto& r : *responses)
    out.push_back(std::move(r.target.text));
  return out;
}

char* dupString(const std::string& s) {
  char* p = (char*)std::malloc(s.size() + 1);
  if(p) {
    std::memcpy(p, s.data(), s.size());
    p[s.size()] = '\0';
  }
  return p;
}

}  // namespace

extern "C" {

MCMAT_API mcmat_model* mcmat_load(const char* model_path, const char* vocab_src_path, const char* vocab_trg_path,
                                  const char* shortlist_path, char* err, int errlen) {
  if(err && errlen > 0)
    err[0] = '\0';
  try {
    if(!model_path || !vocab_src_path || !vocab_trg_path) {
      setErr(err, errlen, "mcmat_load: model_path, vocab_src_path and vocab_trg_path are required");
      return nullptr;
    }
    if(!cpuSupported()) {
      setErr(err, errlen, "mcmat_load: this CPU is not supported (needs SSSE3 and SSE4.1)");
      return nullptr;
    }
    std::lock_guard<std::mutex> lock(apiMutex());
    initEngineOnce();

    const size_t kMaxModel = (size_t)1 << 31, kMaxVocab = (size_t)64 << 20, kMaxShortlist = (size_t)512 << 20;
    std::string why;
    mb::MemoryBundle bundle;

    mb::AlignedMemory model;
    if(!readFile(model_path, 256, kMaxModel, model, why)) {
      setErr(err, errlen, "model: " + why);
      return nullptr;
    }
    if(!mb::validateBinaryModel(model, model.size())) {
      setErr(err, errlen, "model: not a complete Marian binary model (truncated or wrong file)");
      return nullptr;
    }
    const bool alphas = modelHasAlphas(model);
    bundle.models.push_back(std::move(model));

    auto vocabSrc = std::make_shared<mb::AlignedMemory>();
    if(!readFile(vocab_src_path, 64, kMaxVocab, *vocabSrc, why)) {
      setErr(err, errlen, "source vocab: " + why);
      return nullptr;
    }
    std::shared_ptr<mb::AlignedMemory> vocabTrg = vocabSrc;
    if(std::strcmp(vocab_src_path, vocab_trg_path) != 0) {
      vocabTrg = std::make_shared<mb::AlignedMemory>();
      if(!readFile(vocab_trg_path, 64, kMaxVocab, *vocabTrg, why)) {
        setErr(err, errlen, "target vocab: " + why);
        return nullptr;
      }
      // Same bytes under two file names (models\<pair>\vocab.src.spm / vocab.trg.spm of a
      // shared-vocabulary pair): load it once so the engine treats it as one shared vocabulary.
      if(vocabTrg->size() == vocabSrc->size()
         && std::memcmp(vocabTrg->begin(), vocabSrc->begin(), vocabSrc->size()) == 0)
        vocabTrg = vocabSrc;
    }
    bundle.vocabs.push_back(vocabSrc);
    bundle.vocabs.push_back(vocabTrg);

    if(shortlist_path && *shortlist_path) {
      if(!readFile(shortlist_path, 64, kMaxShortlist, bundle.shortlist, why)) {
        setErr(err, errlen, "shortlist: " + why);
        return nullptr;
      }
      if(!validateShortlist(bundle.shortlist, why)) {
        setErr(err, errlen, "shortlist: " + why);
        return nullptr;
      }
    }

    auto options = mb::parseOptionsFromString(buildConfig(alphas), /*validate=*/false);

    auto holder = std::make_unique<mcmat_model>();
    holder->model = std::make_shared<mb::TranslationModel>(options, std::move(bundle), /*replicas=*/1);

    // The network itself is only built on the first batch. Do it now so that a broken model
    // fails here, and so that the first real mcmat_translate call is not slower than the rest.
    std::vector<std::string> warmup;
    warmup.emplace_back("Hello.");
    (void)translateTexts(*holder, std::move(warmup));

    return holder.release();
  } catch(const std::exception& e) {
    setErr(err, errlen, std::string("mcmat_load: ") + e.what());
  } catch(...) {
    setErr(err, errlen, "mcmat_load: unknown error");
  }
  return nullptr;
}

MCMAT_API int mcmat_translate(mcmat_model* m, const char* const* inputs, int count, char** outputs, char* err,
                              int errlen) {
  if(err && errlen > 0)
    err[0] = '\0';
  try {
    if(!m || !m->model) {
      setErr(err, errlen, "mcmat_translate: model is NULL");
      return 1;
    }
    if(count < 0 || (count > 0 && (!inputs || !outputs))) {
      setErr(err, errlen, "mcmat_translate: bad arguments");
      return 1;
    }
    if(count == 0)
      return 0;
    for(int i = 0; i < count; ++i) {
      if(!inputs[i]) {
        setErr(err, errlen, "mcmat_translate: inputs[" + std::to_string(i) + "] is NULL");
        return 1;
      }
    }

    std::lock_guard<std::mutex> lock(apiMutex());
    if(m->failed) {
      setErr(err, errlen, "mcmat_translate: model is in a failed state after an earlier error; unload and reload it");
      return 2;
    }

    // Texts that are not valid UTF-8 (e.g. a file in a legacy code page) are not sent to the
    // engine, which would drop them: they come back unchanged.
    std::vector<std::string> sources;
    std::vector<int> sourceIndex;
    sources.reserve((size_t)count);
    sourceIndex.reserve((size_t)count);
    for(int i = 0; i < count; ++i) {
      if(isValidUtf8(inputs[i])) {
        sources.emplace_back(inputs[i]);
        sourceIndex.push_back(i);
      }
    }
    const size_t sent = sources.size();

    std::vector<std::string> results;
    try {
      results = translateTexts(*m, std::move(sources));
    } catch(...) {
      m->failed = true;
      throw;
    }
    if(results.size() != sent) {
      setErr(err, errlen, "mcmat_translate: internal error (result count mismatch)");
      return 3;
    }

    // Allocate everything first so that outputs is only touched on full success.
    std::vector<char*> copies((size_t)count, nullptr);
    for(size_t k = 0; k < sent; ++k)
      copies[(size_t)sourceIndex[k]] = dupString(results[k]);
    for(int i = 0; i < count; ++i) {
      if(!copies[i] && !isValidUtf8(inputs[i]))
        copies[i] = dupString(inputs[i]);  // passthrough
      if(!copies[i]) {
        for(int j = 0; j < count; ++j)
          std::free(copies[j]);
        setErr(err, errlen, "mcmat_translate: out of memory");
        return 4;
      }
    }
    for(int i = 0; i < count; ++i)
      outputs[i] = copies[i];
    return 0;
  } catch(const std::exception& e) {
    setErr(err, errlen, std::string("mcmat_translate: ") + e.what());
  } catch(...) {
    setErr(err, errlen, "mcmat_translate: unknown error");
  }
  return 5;
}

MCMAT_API void mcmat_free(char* s) {
  std::free(s);
}

MCMAT_API void mcmat_unload(mcmat_model* m) {
  if(!m)
    return;
  try {
    std::lock_guard<std::mutex> lock(apiMutex());
    delete m;
  } catch(...) {
  }
}

MCMAT_API const char* mcmat_version(void) {
  return MCMAT_VERSION_STRING;
}

}  // extern "C"
