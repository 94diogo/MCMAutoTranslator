"""Builds one Nexus package per language into dist/.

Usage: python tools/package.py [version]

Each zip is in Data layout:
  SKSE/Plugins/MCMAutoTranslator.dll
  SKSE/Plugins/MCMAutoTranslator.ini                    (the language of this package)
  SKSE/Plugins/MCMAutoTranslator/mcmat_translator.dll   (translation engine)
  SKSE/Plugins/MCMAutoTranslator/corrections.txt        (one-word labels, from tools/glossary.tsv)
  SKSE/Plugins/MCMAutoTranslator/models/<pair>/...
  SKSE/Plugins/MCMAutoTranslator/licenses/...
"""
import shutil
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = sys.argv[1] if len(sys.argv) > 1 else "1.2.0"
GITHUB = "https://github.com/94diogo/MCMAutoTranslator"

# file label, ini value, glossary column, model pairs
PACKAGES = [
    ("Portugues BR", "PTBR", "pt", ["en-pt"]),
    ("Russian", "RUSSIAN", "ru", ["en-ru"]),
    ("Japanese", "JAPANESE", "ja", ["en-ja"]),
    ("Chinese Simplified", "CHINESE", "zh", ["en-zh"]),
    ("Spanish", "SPANISH", "es", ["en-es"]),
    ("Korean", "KOREAN", "ko", ["en-ko"]),
    ("Italian", "ITALIAN", "it", ["en-it"]),
    ("English", "ENGLISH", None, ["ru-en", "zh-en", "ko-en"]),
]
MODEL_FILES = ["model.bin", "vocab.src.spm", "vocab.trg.spm"]


def escape(text: str) -> str:
    return text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")


def glossary(column: str) -> str:
    lines = (ROOT / "tools" / "glossary.tsv").read_text(encoding="utf-8").splitlines()
    header = lines[0].split("\t")
    index = header.index(column)
    out = ["# MCM Auto Translator - labels of one word.",
           "# A single word gives a translator no context, so these are fixed.",
           "# Do not edit: this file is replaced on update. Your own corrections go in",
           "# Documents\\My Games\\Skyrim Special Edition\\SKSE\\MCMAutoTranslator\\"]
    seen = set()
    for line in lines[1:]:
        if not line.strip():
            continue
        cells = line.split("\t")
        source, target = cells[0], cells[index]
        # The same label shows up as "General", "GENERAL" and "general".
        # Spanish, Korean (new in 1.1) and Italian (1.2) also pin a label that stays the same ("No"):
        # the model alone may turn it into a phrase. The 1.0 languages keep their file as it was.
        keep_same = column in ("es", "ko", "it")
        for s, t in ((source, target), (source.upper(), target.upper()), (source.lower(), target.lower())):
            if s not in seen and (s != t or keep_same):
                seen.add(s)
                out.append(f"{escape(s)}\t{escape(t)}")
    return "\n".join(out) + "\n"


def third_party() -> str:
    def read(path: Path) -> str:
        return path.read_text(encoding="utf-8", errors="replace").strip()

    ext = ROOT / "translator" / "extern"
    marian = ext / "translations" / "inference" / "marian-fork"
    vcpkg = ROOT / "native" / "build" / "release" / "vcpkg_installed" / "x64-windows-static-md" / "share"
    parts = [f"""MCM Auto Translator - licences

Source code of both libraries, with the exact commits and patches they were built from: {GITHUB}

== MCMAutoTranslator.dll (the SKSE plugin) ==

Licensed under the GNU General Public License, version 3 or later (GPL-3.0.txt), because it links
CommonLibSSE-NG. Built into it:

1. CommonLibSSE-NG (alandtse fork): GPL-3.0-or-later WITH the Modding Exception and the GPL-3.0 Linking
   Exception (with Corresponding Source). The exceptions' text is in the source repository.
2. spdlog, {{fmt}}, LZ4: texts below.

== mcmat_translator.dll (the translation engine) ==

A separate library with a C interface, loaded by the plugin when there is text to translate. Its own source
files are under the Mozilla Public License 2.0 (MPL-2.0.txt). Built into it:

1. bergamot-translator, from Mozilla's Firefox Translations project (https://github.com/mozilla/translations):
   MPL-2.0.
2. Marian, intgemm, SentencePiece, ssplit-cpp, PCRE2: texts below. Marian bundles further small libraries
   under their own permissive licences (src/3rd_party in its source tree).

== models/ (the language models) ==

From Mozilla's Firefox Translations project, MPL-2.0, redistributed unmodified. Origin, original file names
and checksums are in MODELS-SOURCES.md.
"""]
    for title, path in [
        ("spdlog", vcpkg / "spdlog" / "copyright"),
        ("{fmt}", vcpkg / "fmt" / "copyright"),
        ("LZ4", vcpkg / "lz4" / "copyright"),
        ("Marian", marian / "LICENSE.md"),
        ("intgemm", marian / "src" / "3rd_party" / "intgemm" / "LICENSE"),
        ("SentencePiece", marian / "src" / "3rd_party" / "sentencepiece" / "LICENSE"),
        ("ssplit-cpp", ext / "translations" / "inference" / "3rd_party" / "ssplit-cpp" / "LICENSE.md"),
        ("PCRE2", ext / "pcre2" / "LICENCE"),
    ]:
        parts.append(f"\n{'=' * 78}\n{title}\n{'=' * 78}\n\n{read(path)}\n")
    return "\n".join(parts)


def main() -> None:
    dist = ROOT / "dist"
    stage_root = dist / "stage"
    if stage_root.exists():
        shutil.rmtree(stage_root)
    for old in dist.glob("*.zip"):
        old.unlink()

    plugin = ROOT / "native" / "build" / "release" / "MCMAutoTranslator.dll"
    engine = ROOT / "translator" / "bin" / "mcmat_translator.dll"
    gpl = ROOT.parent / "FollowerAutoInstinct" / "native" / "FollowerAutoInstinct-LICENSE.txt"
    mpl = ROOT / "translator" / "extern" / "translations" / "LICENSE"
    notices = third_party()

    for label, ini, column, pairs in PACKAGES:
        stage = stage_root / label
        plugins = stage / "SKSE" / "Plugins"
        mod = plugins / "MCMAutoTranslator"
        (mod / "licenses").mkdir(parents=True)
        shutil.copy2(plugin, plugins / "MCMAutoTranslator.dll")
        (plugins / "MCMAutoTranslator.ini").write_text(
            "; MCM Auto Translator\n; The language this download translates into. Do not change it:\n"
            "; each language has its own download with its own language model.\n"
            f"[General]\nLanguage={ini}\n", encoding="utf-8", newline="\r\n")
        shutil.copy2(engine, mod / "mcmat_translator.dll")
        if column:
            (mod / "corrections.txt").write_text(glossary(column), encoding="utf-8", newline="\n")
        for pair in pairs:
            (mod / "models" / pair).mkdir(parents=True)
            for name in MODEL_FILES:
                shutil.copy2(ROOT / "models" / pair / name, mod / "models" / pair / name)
        shutil.copy2(gpl, mod / "licenses" / "GPL-3.0.txt")
        shutil.copy2(mpl, mod / "licenses" / "MPL-2.0.txt")
        (mod / "licenses" / "THIRD-PARTY.txt").write_text(notices, encoding="utf-8", newline="\n")
        shutil.copy2(ROOT / "models" / "SOURCES.md", mod / "licenses" / "MODELS-SOURCES.md")

        target = dist / f"MCM Auto Translator {VERSION} - {label}.zip"
        with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for file in sorted(stage.rglob("*")):
                if file.is_file():
                    z.write(file, file.relative_to(stage).as_posix())
        print(f"{target.name}: {target.stat().st_size / 1048576:.1f} MB")
    shutil.rmtree(stage_root)


if __name__ == "__main__":
    main()
