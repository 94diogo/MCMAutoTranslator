"""Builds the single MCM Auto Translator file (one zip for every language).

Usage: python tools/package_unico.py [version]    (default 2.0.0)

The zip has no translation engine and no models: they come from the Auto Translation Core file of the
language the player picks (TranslationCore\\models\\<pair>, Nexus 205544). The installer asks two
things: the language, then what to translate (MCM texts, mod names). The installer text is in English.

Layout:
  fomod/                                       installer (one language, English)
  SKSE/Plugins/MCMAutoTranslator.dll           the plugin
  SKSE/Plugins/MCMAutoTranslator.ini           default for a manual unpack (Language=PTBR)
  SKSE/Plugins/MCMAutoTranslator/licenses/...
  Options/<code>/Common/SKSE/Plugins/MCMAutoTranslator/corrections.txt   one-word labels of the language
  Options/<code>/Common/Interface/fontconfig.txt                          Polish only (fonts_pl.swf)
  Options/<code>/<MCM|Names|Both>/SKSE/Plugins/MCMAutoTranslator.ini      Language and the two switches
"""
import shutil
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = sys.argv[1] if len(sys.argv) > 1 else "2.0.0"
GITHUB = "https://github.com/94diogo/MCMAutoTranslator"
NEXUS = "https://www.nexusmods.com/skyrimspecialedition/mods/203404"
CORE_NEXUS = "https://www.nexusmods.com/skyrimspecialedition/mods/205544"

# code (folder and flag), [General] Language, column of tools/glossary.tsv (None: no word list yet),
# name in the language, name in English
LANGUAGES = [
    ("pt", "PTBR", "pt", "Português (Brasil)", "Portuguese (Brazil)"),
    ("ru", "RUSSIAN", "ru", "Русский", "Russian"),
    ("ja", "JAPANESE", "ja", "日本語", "Japanese"),
    ("zh", "CHINESE", "zh", "简体中文", "Chinese (Simplified)"),
    ("es", "SPANISH", "es", "Español", "Spanish"),
    ("ko", "KOREAN", "ko", "한국어", "Korean"),
    ("it", "ITALIAN", "it", "Italiano", "Italian"),
    ("de", "GERMAN", "de", "Deutsch", "German"),
    ("fr", "FRENCH", "fr", "Français", "French"),
    ("en", "ENGLISH", "en", "English", "English"),
    ("pl", "POLISH", "pl", "Polski", "Polish"),
    ("ar", "ARABIC", None, "العربية", "Arabic"),
    ("ur", "URDU", None, "اردو", "Urdu"),
    ("mr", "MARATHI", None, "मराठी", "Marathi"),
    ("zh_hant", "CHINESE_TRADITIONAL", None, "繁體中文", "Chinese (Traditional)"),
    ("vi", "VIETNAMESE", "vi", "Tiếng Việt", "Vietnamese"),
    ("is", "ICELANDIC", "is", "Íslenska", "Icelandic"),
    ("hi", "HINDI", "hi", "हिन्दी", "Hindi"),
    ("bn", "BENGALI", "bn", "বাংলা", "Bengali"),
]
# [General] switches: TranslateMCM, TranslateModNames
VARIANTS = {"MCM": (1, 0), "Names": (0, 1), "Both": (1, 1)}
CORE_ONLY_NOTE = ("Needs the Auto Translation Core file of the same language (Nexus 205544). "
                  "Install it first and keep it enabled.")


def escape(text: str) -> str:
    return text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")


def xml(text: str) -> str:
    return text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace('"', "&quot;")


def glossary(column: str | None) -> str:
    """Same rules as tools/package.py; a language with no column in the table gets an empty list."""
    header_lines = ["# MCM Auto Translator - labels of one word and a few fixed names.",
                    "# A single word gives a translator no context, so these are fixed.",
                    "# Do not edit: this file is replaced on update. Your own corrections go in",
                    "# Documents\\My Games\\Skyrim Special Edition\\SKSE\\MCMAutoTranslator\\"]
    if column is None:
        return "\n".join(header_lines) + "\n"
    import importlib.util
    spec = importlib.util.spec_from_file_location("package_mat", ROOT / "tools" / "package.py")
    package = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(package)
    return package.glossary(column)


def ini_text(ini: str, mcm: int, names: int) -> str:
    # GetPrivateProfile reads no comment after a value: every comment has its own line.
    return ("; MCM Auto Translator\n; The language this download translates into. Do not change it:\n"
            "; the installer writes it from your choice.\n"
            f"[General]\nLanguage={ini}\n"
            "; 1 = translate the texts inside each MCM, 0 = leave them as they are.\n"
            f"TranslateMCM={mcm}\n"
            "; 1 = translate the mod names in the list on the left of the MCM, 0 = leave them as they are.\n"
            f"TranslateModNames={names}\n")


def licenses() -> str:
    gpl_note = ("MCMAutoTranslator.dll is licensed under the GNU General Public License, version 3 or later "
                "(GPL-3.0.txt), because it links CommonLibSSE-NG.\n\nSource code: " + GITHUB + "\n\n"
                "The translation engine and the language models are not in this file. They come from the Auto "
                "Translation Core (Nexus " + CORE_NEXUS.rsplit("/", 1)[-1] + "), whose licences are in that file.\n\n")
    parts = [gpl_note]
    dll_vcpkg = ROOT / "native" / "build" / "release" / "vcpkg_installed" / "x64-windows-static-md" / "share"
    for title, path in [
        ("spdlog", dll_vcpkg / "spdlog" / "copyright"),
        ("{fmt}", dll_vcpkg / "fmt" / "copyright"),
        ("LZ4", dll_vcpkg / "lz4" / "copyright"),
    ]:
        parts.append(f"\n{'=' * 78}\n{title}\n{'=' * 78}\n\n{path.read_text(encoding='utf-8', errors='replace').strip()}\n")
    return "\n".join(parts)


def installer(folder: Path) -> None:
    folder.mkdir(parents=True)
    (folder / "images").mkdir()
    shutil.copy2(ROOT / "tools" / "fomod" / "capa.jpg", folder / "images" / "capa.jpg")
    (folder / "info.xml").write_text(f"""<?xml version="1.0" encoding="UTF-8"?>
<fomod>
\t<Name>MCM Auto Translator</Name>
\t<Author>SirTanejo</Author>
\t<Version>{VERSION}</Version>
\t<Website>{NEXUS}</Website>
\t<Groups>
\t\t<element>User Interface</element>
\t</Groups>
</fomod>
""", encoding="utf-8", newline="\r\n")

    def option(name: str, desc: str, flag: str, kind: str) -> str:
        return f"""\t\t\t\t\t\t<plugin name="{xml(name)}">
\t\t\t\t\t\t\t<description>{xml(desc)}</description>
\t\t\t\t\t\t\t<image path="fomod\\images\\capa.jpg"/>
\t\t\t\t\t\t\t<conditionFlags>
\t\t\t\t\t\t\t\t<flag name="{flag}">On</flag>
\t\t\t\t\t\t\t</conditionFlags>
\t\t\t\t\t\t\t<typeDescriptor>
\t\t\t\t\t\t\t\t<type name="{kind}"/>
\t\t\t\t\t\t\t</typeDescriptor>
\t\t\t\t\t\t</plugin>
"""

    language_options = "".join(
        option(f"{name} ({english})" if name != english else name,
               f"Translates every MCM into {english}. {CORE_ONLY_NOTE}", f"lang_{code}", "Optional")
        for code, _ini, _col, name, english in LANGUAGES)
    what_options = (
        option("MCM texts", "Translates the menus inside each MCM: options, pages, help text and messages.", "mcm", "Recommended")
        + option("Mod names in the MCM list",
                 "Translates the names in the mod list on the left of the MCM. The list is sorted again by the "
                 "translated names. Some names can come out odd, and they will not match the names on Nexus. "
                 "Can be combined with the MCM texts.", "names", "Optional"))

    def rule(flags: list, variant: str, priority: int) -> str:
        deps = "".join(f'\t\t\t\t<flagDependency flag="{f}" value="On"/>\n' for f in flags)
        return f"""\t\t<pattern>
\t\t\t<dependencies operator="And">
{deps}\t\t\t</dependencies>
\t\t\t<files>
\t\t\t\t<folder source="{variant}" destination="" priority="{priority}"/>
\t\t\t</files>
\t\t</pattern>
"""

    patterns = []
    for code, *_ in LANGUAGES:
        patterns.append(rule([f"lang_{code}"], f"Options\\{code}\\Common", 0))
        patterns.append(rule([f"lang_{code}", "mcm"], f"Options\\{code}\\MCM", 1))
        patterns.append(rule([f"lang_{code}", "names"], f"Options\\{code}\\Names", 1))
        patterns.append(rule([f"lang_{code}", "mcm", "names"], f"Options\\{code}\\Both", 2))
    (folder / "ModuleConfig.xml").write_text(f"""<?xml version="1.0" encoding="UTF-8"?>
<config xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:noNamespaceSchemaLocation="http://qconsulting.ca/fo3/ModConfig5.0.xsd">
\t<moduleName>MCM Auto Translator</moduleName>
\t<moduleImage path="fomod\\images\\capa.jpg"/>
\t<requiredInstallFiles>
\t\t<file source="SKSE\\Plugins\\MCMAutoTranslator.dll" destination="SKSE\\Plugins\\MCMAutoTranslator.dll"/>
\t\t<folder source="SKSE\\Plugins\\MCMAutoTranslator\\licenses" destination="SKSE\\Plugins\\MCMAutoTranslator\\licenses"/>
\t</requiredInstallFiles>
\t<installSteps order="Explicit">
\t\t<installStep name="Language">
\t\t\t<optionalFileGroups order="Explicit">
\t\t\t\t<group name="Language you play in (pick one)" type="SelectExactlyOne">
\t\t\t\t\t<plugins order="Explicit">
{language_options}\t\t\t\t\t</plugins>
\t\t\t\t</group>
\t\t\t</optionalFileGroups>
\t\t</installStep>
\t\t<installStep name="What to translate">
\t\t\t<optionalFileGroups order="Explicit">
\t\t\t\t<group name="What to translate (pick at least one)" type="SelectAtLeastOne">
\t\t\t\t\t<plugins order="Explicit">
{what_options}\t\t\t\t\t</plugins>
\t\t\t\t</group>
\t\t\t</optionalFileGroups>
\t\t</installStep>
\t</installSteps>
\t<conditionalFileInstalls>
\t\t<patterns>
{''.join(patterns)}\t\t</patterns>
\t</conditionalFileInstalls>
</config>
""", encoding="utf-8", newline="\r\n")


def build_stage(stage: Path, plugin: Path) -> None:
    plugins = stage / "SKSE" / "Plugins"
    (plugins / "MCMAutoTranslator" / "licenses").mkdir(parents=True)
    shutil.copy2(plugin, plugins / "MCMAutoTranslator.dll")
    (plugins / "MCMAutoTranslator.ini").write_text(ini_text("PTBR", *VARIANTS["MCM"]), encoding="utf-8", newline="\r\n")
    (plugins / "MCMAutoTranslator" / "licenses" / "GPL-3.0.txt").write_bytes(
        (ROOT.parent / "FollowerAutoInstinct" / "native" / "FollowerAutoInstinct-LICENSE.txt").read_bytes())
    (plugins / "MCMAutoTranslator" / "licenses" / "THIRD-PARTY.txt").write_text(licenses(), encoding="utf-8", newline="\n")
    installer(stage / "fomod")
    for code, ini, column, _name, _english in LANGUAGES:
        common = stage / "Options" / code / "Common" / "SKSE" / "Plugins" / "MCMAutoTranslator"
        common.mkdir(parents=True)
        (common / "corrections.txt").write_text(glossary(column), encoding="utf-8", newline="\n")
        if code == "pl":
            # 1.8.1: the English fontconfig points at fonts_en.swf, which has no Polish letters. Only the Polish
            # file installs the game's own Polish fontconfig (fonts_pl.swf).
            (stage / "Options" / code / "Common" / "Interface").mkdir(parents=True)
            shutil.copy2(ROOT / "tools" / "fonts" / "fontconfig.txt",
                         stage / "Options" / code / "Common" / "Interface" / "fontconfig.txt")
        for variant, (mcm, names) in VARIANTS.items():
            folder = stage / "Options" / code / variant / "SKSE" / "Plugins"
            folder.mkdir(parents=True)
            (folder / "MCMAutoTranslator.ini").write_text(ini_text(ini, mcm, names), encoding="utf-8", newline="\r\n")


def main() -> None:
    dist = ROOT / "dist"
    dist.mkdir(exist_ok=True)
    stage = dist / "stage-unico"
    if stage.exists():
        shutil.rmtree(stage)
    plugin = ROOT / "native" / "build" / "release" / "MCMAutoTranslator.dll"
    build_stage(stage, plugin)
    target = dist / f"MCM Auto Translator {VERSION}.zip"
    if target.exists():
        target.unlink()
    with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for file in sorted(stage.rglob("*")):
            if file.is_file():
                z.write(file, file.relative_to(stage).as_posix())
    shutil.rmtree(stage)
    print(f"{target.name}: {target.stat().st_size / 1048576:.2f} MB")


if __name__ == "__main__":
    main()
