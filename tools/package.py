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
VERSION = sys.argv[1] if len(sys.argv) > 1 else "1.6.1"
GITHUB = "https://github.com/94diogo/MCMAutoTranslator"

# Since 1.3 every package reads the other languages through English: its own model
# (English -> its language) and the models of the other languages into English. German since 1.4,
# French since 1.5.
SOURCES = ["ru", "zh", "ko", "ja", "es", "pt", "it", "de", "fr"]


def pairs(code: str) -> list:
    own = [] if code == "en" else [f"en-{code}"]
    return own + [f"{src}-en" for src in SOURCES if src != code]


# file label, ini value, glossary column, model pairs
PACKAGES = [
    ("Portugues BR", "PTBR", "pt", pairs("pt")),
    ("Russian", "RUSSIAN", "ru", pairs("ru")),
    ("Japanese", "JAPANESE", "ja", pairs("ja")),
    ("Chinese Simplified", "CHINESE", "zh", pairs("zh")),
    ("Spanish", "SPANISH", "es", pairs("es")),
    ("Korean", "KOREAN", "ko", pairs("ko")),
    ("Italian", "ITALIAN", "it", pairs("it")),
    ("German", "GERMAN", "de", pairs("de")),
    ("French", "FRENCH", "fr", pairs("fr")),
    ("English", "ENGLISH", "en", pairs("en")),
]
# Labels of other languages that are also English words with another meaning ("Ore" is Italian
# for hours): pinning them would change English menus.
ENGLISH_LOOKALIKES = {"base", "salute", "ore", "vigor", "valor", "principal", "sim", "su", "alto", "tempo", "mai",
                      "controller", "idioma", "medio", "sons", "anterior", "facile", "basso", "tutti", "peso",
                      # German labels (1.4)
                      "links", "alle", "laden", "leer", "dialog", "standard", "an", "taste", "magie", "stufe", "ja",
                      "inventar", "aus", "modus", "über",
                      # French labels (1.5): English words, or words of the other languages, with another meaning
                      "importer", "exporter", "charger", "installer", "or", "son", "divers", "femme", "aide",
                      "performances", "pillage", "sorts", "non", "vide", "manuel", "touche", "touches",
                      "haut", "taille", "temps", "jamais", "de base", "infos", "niveau"}
# Labels of another language that are German words too: left out of the German column only.
GERMAN_LOOKALIKES = {"volumen", "niveau"}
# Labels of another language that are French words with another meaning ("Nombre" is a number in French):
# left out of the French column only.
FRENCH_LOOKALIKES = {"nombre", "salir", "varie", "ferma", "principale", "sobre", "cor"}
# English labels German menus use as they are: not pinned to a German word in the German column.
GERMAN_KEEP_ENGLISH = {"start", "update", "import", "export", "credits", "hotkey", "hotkeys", "level", "mode", "reset", "toggle"}
# English labels that are French words with another meaning ("Main" is a hand): not pinned in the French column.
FRENCH_KEEP_ENGLISH = {"main"}
LATIN = {"pt", "es", "it"}
LATIN_ONLY = {"pt": "ãõ", "es": "ñ¿¡", "it": ""}
CJK = {"ja", "zh"}
# Kana, and the Japanese forms Chinese writes otherwise; the simplified forms Japanese does not use.
CJK_ONLY = {"ja": "".join(chr(c) for c in range(0x3041, 0x30FB)) + "関戦闘撃顕択応単図顔剣薬錬経験専従効様気変",
            "zh": "们这个说时启敌设认让给还进发开关动务级战击伤杀显选择项键钮页难话语种类态应单图标颜输减护剑药锻炼钱财经验专长队从"}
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
    rows = [line.split("\t") for line in lines[1:] if line.strip()]
    seen = set()
    if column != "en":
        for cells in rows:
            source, target = cells[0], cells[index]
            # The same label shows up as "General", "GENERAL" and "general".
            # Spanish, Korean (new in 1.1), Italian (1.2) and German (1.4) also pin a label that stays the same ("No"):
            # the model alone may turn it into a phrase. The 1.0 languages keep these lines as they were.
            keep_same = column in ("es", "ko", "it", "de", "fr")
            # German (1.4): an English label that is also a German word ("Profile", the plural) stays.
            if column == "de" and (source.lower() in {c[index].lower() for c in rows} or source.lower() in GERMAN_KEEP_ENGLISH) \
                    and source.lower() != target.lower():
                continue
            if column == "fr" and source.lower() in FRENCH_KEEP_ENGLISH:
                continue
            for s, t in ((source, target), (source.upper(), target.upper()), (source.lower(), target.lower())):
                if s not in seen and (s != t or keep_same):
                    seen.add(s)
                    out.append(f"{escape(s)}\t{escape(t)}")
    # Since 1.3 the same labels in the other languages go straight to this one, without the
    # two steps through English. The English lines above come first and win. A key is left out
    # when it could be a word of this language or of English: then it would change a menu that
    # needs no change (values also count as our own output and are never translated again).
    english = {cells[0].lower() for cells in rows}
    own = {cells[index].lower() for cells in rows} if column != "en" else set()
    same_as_english = {cells[0].lower() for cells in rows if cells[0] == cells[index]} if column != "en" else set()
    targets: dict[str, set[str]] = {}
    for c, name in enumerate(header):
        if name not in ("en", column):
            for cells in rows:
                targets.setdefault(cells[c].lower(), set()).add(cells[index].lower())

    def allowed(key: str, source_lang: str) -> bool:
        k = key.lower()
        if k in english or k in ENGLISH_LOOKALIKES or k in own or len(targets.get(k, ())) > 1:
            return False
        if column == "de" and k in GERMAN_LOOKALIKES:
            return False
        if column == "fr" and k in FRENCH_LOOKALIKES:
            return False
        if column in LATIN and source_lang in LATIN:
            # Portuguese, Spanish and Italian share many words ("Salvar", "Guardar"): only a
            # spelling one of them alone uses.
            return any(ch in LATIN_ONLY[source_lang] for ch in k)
        if column in CJK and source_lang in CJK:
            # Kanji are shared too: only a form the other language alone writes.
            return any(ch in CJK_ONLY[source_lang] for ch in key)
        return True

    for c, name in enumerate(header):
        if name in ("en", column):
            continue
        for cells in rows:
            source, target = cells[c], cells[index]
            if target.lower() in same_as_english or not allowed(source, name):
                continue
            for s, t in ((source, target), (source.upper(), target.upper()), (source.lower(), target.lower())):
                if s not in seen:
                    seen.add(s)
                    if s != t:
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
            "; each language has its own download.\n"
            f"[General]\nLanguage={ini}\n", encoding="utf-8", newline="\r\n")
        shutil.copy2(engine, mod / "mcmat_translator.dll")
        if column:  # every package since 1.3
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
    webui_package(dist, stage_root, gpl)
    shutil.rmtree(stage_root)


def webui_package(dist: Path, stage_root: Path, gpl: Path) -> None:
    """Optional file, one for every language: needs the main file of the same version or newer."""
    stage = stage_root / "WebUI"
    plugins = stage / "SKSE" / "Plugins"
    lic = plugins / "MCMAutoTranslator_WebUI"
    lic.mkdir(parents=True)
    shutil.copy2(ROOT / "native" / "build" / "release" / "MCMAutoTranslator_WebUI.dll", plugins / "MCMAutoTranslator_WebUI.dll")
    shutil.copy2(gpl, lic / "GPL-3.0.txt")
    vcpkg = ROOT / "native" / "build" / "release" / "vcpkg_installed" / "x64-windows-static-md" / "share"
    parts = [f"""MCM Auto Translator - Web UI add-on - licences

Source code: {GITHUB}

MCMAutoTranslator_WebUI.dll is licensed under the GNU General Public License, version 3 or later
(GPL-3.0.txt), because it links CommonLibSSE-NG (GPL-3.0-or-later WITH the Modding Exception and the
GPL-3.0 Linking Exception). Built into it: spdlog and {{fmt}} (texts below) and the interface header of
Magelight UI by Severause (MIT, text below). It contains no code of Prisma UI or Magelight UI: it talks
to them through their public plugin interfaces at runtime.
"""]
    for title, path in [
        ("spdlog", vcpkg / "spdlog" / "copyright"),
        ("{fmt}", vcpkg / "fmt" / "copyright"),
        ("Magelight UI (MagelightUI_API.h)", ROOT / "native" / "webui" / "extern" / "MagelightUI-LICENSE.txt"),
    ]:
        parts.append(f"\n{'=' * 78}\n{title}\n{'=' * 78}\n\n{path.read_text(encoding='utf-8', errors='replace').strip()}\n")
    (lic / "THIRD-PARTY.txt").write_text("\n".join(parts), encoding="utf-8", newline="\n")
    target = dist / f"MCM Auto Translator {VERSION} - Web UI add-on (Prisma UI, Magelight UI).zip"
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for file in sorted(stage.rglob("*")):
            if file.is_file():
                z.write(file, file.relative_to(stage).as_posix())
    print(f"{target.name}: {target.stat().st_size / 1048576:.1f} MB")


if __name__ == "__main__":
    main()
