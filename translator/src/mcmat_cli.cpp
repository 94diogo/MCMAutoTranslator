// MCM Auto Translator - test CLI for mcmat_translator.dll. Uses only the C API.
//
//   mcmat_cli [--unescape] [--no-shortlist] [--batch N] <modeldir> [<modeldir2>] < input.txt > output.txt
//
// One text per line, UTF-8, in and out. Timing goes to stderr.
//   --unescape   turn the two characters \n in a line into a real newline before translating
//                (and back afterwards), to test multi-line texts
//   --no-shortlist  do not load lex.bin even if it is there
//   --batch N    call mcmat_translate with N texts at a time (default: all lines in one call)
//   <modeldir2>  optional second model, loaded at the same time; the output of the first model is
//                not chained: both translate the same input, second result goes to stderr summary
//
// <modeldir> must hold: model.bin, vocab.src.spm, vocab.trg.spm and optionally lex.bin.
//
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>

#include <fcntl.h>
#include <io.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "mcmat_translator.h"

namespace {

std::string wideToUtf8(const std::wstring& w) {
  if(w.empty())
    return {};
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
  std::string s((size_t)n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
  return s;
}

struct ModelFiles {
  std::string model, vocabSrc, vocabTrg, shortlist;
};

bool exists(const std::wstring& path) {
  DWORD a = GetFileAttributesW(path.c_str());
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// Fixed layout: <dir>\model.bin, vocab.src.spm, vocab.trg.spm and optionally lex.bin
bool findFiles(const std::wstring& dir, ModelFiles& f) {
  if(!exists(dir + L"\\model.bin") || !exists(dir + L"\\vocab.src.spm") || !exists(dir + L"\\vocab.trg.spm"))
    return false;
  f.model = wideToUtf8(dir + L"\\model.bin");
  f.vocabSrc = wideToUtf8(dir + L"\\vocab.src.spm");
  f.vocabTrg = wideToUtf8(dir + L"\\vocab.trg.spm");
  if(exists(dir + L"\\lex.bin"))
    f.shortlist = wideToUtf8(dir + L"\\lex.bin");
  return true;
}

double seconds(std::chrono::steady_clock::time_point a, std::chrono::steady_clock::time_point b) {
  return std::chrono::duration<double>(b - a).count();
}

size_t peakWorkingSetMB() {
  PROCESS_MEMORY_COUNTERS pmc{};
  pmc.cb = sizeof(pmc);
  if(K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
    return (size_t)(pmc.PeakWorkingSetSize >> 20);
  return 0;
}
size_t workingSetMB() {
  PROCESS_MEMORY_COUNTERS pmc{};
  pmc.cb = sizeof(pmc);
  if(K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
    return (size_t)(pmc.WorkingSetSize >> 20);
  return 0;
}

// user + kernel CPU time of the whole process, seconds (shows that only one core is used)
double cpuSeconds() {
  FILETIME c, e, k, u;
  if(!GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u))
    return 0;
  auto to = [](FILETIME f) { return (double)(((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime) / 1e7; };
  return to(k) + to(u);
}

void replaceAll(std::string& s, const char* from, const char* to) {
  size_t n = strlen(from), m = strlen(to), pos = 0;
  while((pos = s.find(from, pos)) != std::string::npos) {
    s.replace(pos, n, to);
    pos += m;
  }
}

size_t countWords(const std::string& s) {
  size_t words = 0;
  bool in = false;
  for(unsigned char c : s) {
    bool space = c == ' ' || c == '\t' || c == '\n' || c == '\r';
    if(!space && !in)
      ++words;
    in = !space;
  }
  return words;
}

// Test tool only: on a hard crash print where it happened (module + offset; see the linker .map).
LONG WINAPI crashFilter(EXCEPTION_POINTERS* info) {
  void* addr = info->ExceptionRecord->ExceptionAddress;
  HMODULE mod = nullptr;
  char name[MAX_PATH] = "?";
  if(GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                        (LPCSTR)addr, &mod))
    GetModuleFileNameA(mod, name, sizeof(name));
  fprintf(stderr, "CRASH: exception 0x%08lX at %p = %s + 0x%llX", info->ExceptionRecord->ExceptionCode, addr, name,
          (unsigned long long)((char*)addr - (char*)mod));
  if(info->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION)
    fprintf(stderr, " (%s address %p)", info->ExceptionRecord->ExceptionInformation[0] ? "writing" : "reading",
            (void*)info->ExceptionRecord->ExceptionInformation[1]);
  fprintf(stderr, "\n  return addresses (module offsets):");
  void* frames[24];
  USHORT n = RtlCaptureStackBackTrace(0, 24, frames, nullptr);
  for(USHORT i = 0; i < n; ++i)
    fprintf(stderr, " 0x%llX", (unsigned long long)((char*)frames[i] - (char*)mod));
  fprintf(stderr, "\n");
  fflush(stderr);
  return EXCEPTION_EXECUTE_HANDLER;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
  SetUnhandledExceptionFilter(crashFilter);
  bool unescape = false, noShortlist = false;
  int batchSize = 0;
  std::vector<std::wstring> dirs;
  for(int i = 1; i < argc; ++i) {
    std::wstring a = argv[i];
    if(a == L"--unescape")
      unescape = true;
    else if(a == L"--no-shortlist")
      noShortlist = true;
    else if(a == L"--batch" && i + 1 < argc)
      batchSize = _wtoi(argv[++i]);
    else
      dirs.push_back(a);
  }
  if(dirs.empty() || dirs.size() > 2) {
    fprintf(stderr, "usage: mcmat_cli [--unescape] [--no-shortlist] [--batch N] <modeldir> [<modeldir2>] < input.txt > output.txt\n");
    return 2;
  }
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);

  fprintf(stderr, "%s\n", mcmat_version());

  char err[512];
  std::vector<mcmat_model*> models;
  for(auto& dir : dirs) {
    ModelFiles f;
    if(!findFiles(dir, f)) {
      fprintf(stderr, "error: model files not found in %s\n", wideToUtf8(dir).c_str());
      return 1;
    }
    auto t0 = std::chrono::steady_clock::now();
    mcmat_model* m = mcmat_load(f.model.c_str(), f.vocabSrc.c_str(), f.vocabTrg.c_str(),
                                (noShortlist || f.shortlist.empty()) ? nullptr : f.shortlist.c_str(), err, (int)sizeof(err));
    auto t1 = std::chrono::steady_clock::now();
    if(!m) {
      fprintf(stderr, "error: mcmat_load failed: %s\n", err);
      return 1;
    }
    fprintf(stderr, "loaded %s (%s) in %.3f s (working set %zu MB)\n", wideToUtf8(dir).c_str(),
            (noShortlist || f.shortlist.empty()) ? "no shortlist" : "with shortlist", seconds(t0, t1), workingSetMB());
    models.push_back(m);
  }

  // read all of stdin
  std::string data;
  char buf[1 << 16];
  size_t got;
  while((got = fread(buf, 1, sizeof(buf), stdin)) > 0)
    data.append(buf, got);
  if(data.compare(0, 3, "\xEF\xBB\xBF") == 0)
    data.erase(0, 3);

  std::vector<std::string> lines;
  size_t pos = 0;
  while(pos < data.size()) {
    size_t nl = data.find('\n', pos);
    if(nl == std::string::npos)
      nl = data.size();
    std::string line = data.substr(pos, nl - pos);
    if(!line.empty() && line.back() == '\r')
      line.pop_back();
    if(unescape)
      replaceAll(line, "\\n", "\n");
    lines.push_back(std::move(line));
    pos = nl + 1;
  }

  size_t words = 0, bytes = 0;
  for(auto& l : lines) {
    words += countWords(l);
    bytes += l.size();
  }

  int rc = 0;
  for(size_t mi = 0; mi < models.size(); ++mi) {
    std::vector<const char*> in(lines.size());
    std::vector<char*> out(lines.size(), nullptr);
    for(size_t i = 0; i < lines.size(); ++i)
      in[i] = lines[i].c_str();

    size_t step = batchSize > 0 ? (size_t)batchSize : lines.size();
    double cpu0 = cpuSeconds();
    auto t0 = std::chrono::steady_clock::now();
    for(size_t off = 0; off < lines.size() && rc == 0; off += step) {
      int n = (int)std::min(step, lines.size() - off);
      if(mcmat_translate(models[mi], in.data() + off, n, out.data() + off, err, (int)sizeof(err)) != 0) {
        fprintf(stderr, "error: mcmat_translate failed: %s\n", err);
        rc = 1;
      }
    }
    auto t1 = std::chrono::steady_clock::now();
    double s = seconds(t0, t1);
    fprintf(stderr,
            "model %zu: %zu texts, %zu words, %zu bytes in %.3f s (process CPU time %.3f s)  ->  %.1f texts/s, %.1f "
            "words/s  (peak working set %zu MB)\n",
            mi + 1, lines.size(), words, bytes, s, cpuSeconds() - cpu0, s > 0 ? lines.size() / s : 0.0,
            s > 0 ? words / s : 0.0, peakWorkingSetMB());

    for(size_t i = 0; i < lines.size(); ++i) {
      if(mi == 0 && out[i]) {
        std::string o = out[i];
        if(unescape)
          replaceAll(o, "\n", "\\n");
        else
          replaceAll(o, "\n", " ");
        fwrite(o.data(), 1, o.size(), stdout);
        fputc('\n', stdout);
      }
      mcmat_free(out[i]);
    }
  }
  fflush(stdout);
  for(auto* m : models)
    mcmat_unload(m);
  fprintf(stderr, "unloaded; working set now %zu MB\n", workingSetMB());
  return rc;
}
