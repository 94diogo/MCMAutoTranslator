# MCM Auto Translator: source

Source code of **MCM Auto Translator**, a Skyrim Special Edition mod that translates the MCM (SkyUI mod configuration menus) of every installed mod into the language the player plays in: Brazilian Portuguese, Russian, Japanese, Simplified Chinese, Spanish, Korean, Italian, German, French or English. Each language reads menus in the other nine (English directly, the others through English). It works offline, once, and keeps the result.

The mod itself (one download per language, with its language models) is on Nexus Mods. This repository holds the source of the three DLLs, published as their licences require.

## What is here

```text
native/                     MCMAutoTranslator.dll, the SKSE plugin (C++23, CommonLibSSE-NG)
├── src/
│   ├── main.cpp            SKSE entry points, settings, start-up
│   ├── Hook.cpp/.h         wraps the SkyUI config panel's ActionScript functions; "$KEY" lookup; main menu notice
│   ├── Scan.cpp/.h         reads the MCM scripts (.pex, loose and in BSAs), MCM Helper config.json and translation files
│   ├── Worker.cpp/.h       background thread: scan, queue, translate while the game is paused, notices
│   ├── Pipeline.cpp/.h     sends texts to the engine and checks what comes back
│   ├── Store.cpp/.h        cache, queue, corrections, files under Documents\My Games\...\SKSE\MCMAutoTranslator
│   ├── Engine.cpp/.h       loads mcmat_translator.dll and the models
│   ├── Text.cpp/.h         text rules: which texts go to the model, tags, glossary terms, Portuguese fixes
│   └── Api.cpp             MCMAT_GetApi: the C API the optional add-on uses (include/MCMAutoTranslatorAPI.h)
├── webui/                  MCMAutoTranslator_WebUI.dll, the optional add-on for web-page menus
│   ├── Prisma.cpp          Prisma UI: wraps CreateView, puts the page script in each page
│   ├── Magelight.cpp       Magelight UI: finds the pages, puts the page script in each one
│   ├── PageScript.h        the script run in the page: finds visible text, swaps in translations
│   ├── Bridge.cpp/.h       messages from the pages to the main plugin's cache and back
│   ├── Scan.cpp            reads PRiSMA Redux JSON and page HTML at start-up
│   └── extern/             Magelight UI's API header (MIT)
└── tests/                  offline end-to-end test and scan test (run against a real Data folder)
translator/                 mcmat_translator.dll, the translation engine (C API over Mozilla's bergamot-translator)
├── src/, CMakeLists.txt    the C API and the build
├── build.ps1               fetches mozilla/translations at the pinned commit, applies patches/, builds
└── RESULTS.md              build notes and measurements
tools/                      build scripts, package.py (builds the Nexus zips), glossary.tsv
models/                     where the models come from (Firefox Translations, MPL-2.0) and their checksums
nexus/                      page description and summary
licenses/                   GPL-3.0, MPL-2.0, third-party notices
extern/CommonLibSSE-NG      submodule, alandtse fork, tag v16.12.0
```

## Build

Requirements: Visual Studio 2022 Build Tools (C++ workload), CMake 3.21+, Ninja, git, and vcpkg with `VCPKG_ROOT` set. Run from a "x64 Native Tools" / VS developer shell.

```powershell
git clone --recurse-submodules https://github.com/94diogo/MCMAutoTranslator
cd MCMAutoTranslator\native
cmake --preset release
cmake --build build/release
```

The plugins land in `native\build\release\` (`MCMAutoTranslator.dll` and the optional `MCMAutoTranslator_WebUI.dll`). The Web UI add-on needs the main plugin 1.6.0 or newer (the API table it reads is unchanged since 1.9.3). One build covers SE and AE (Address Library); tested on 1.6.1170.

The engine:

```powershell
cd translator
powershell -ExecutionPolicy Bypass -File build.ps1
```

`translator\tools\fetch_models.py` downloads the language models listed in `models/sources.json` and checks their hashes.

## Licences

- `MCMAutoTranslator.dll` and `MCMAutoTranslator_WebUI.dll`: GPL-3.0-or-later (`LICENSE`), because they link CommonLibSSE-NG. `native/webui/extern/MagelightUI_API.h`: MIT (its licence file is beside it).
- `mcmat_translator.dll`: MPL-2.0 (`licenses/MPL-2.0.txt`), built from Mozilla's Firefox Translations inference code.
- Language models: MPL-2.0, from Mozilla's Firefox Translations, redistributed unmodified.
- Third-party notices: `licenses/THIRD-PARTY.txt`.

Author: SirTanejo.
