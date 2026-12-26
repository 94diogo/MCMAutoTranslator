"""Builds the MCM packages of the new languages (ar, ur, mr, zh_hant) into dist/.

These packages have no translation engine and no models: they need the Auto Translation Core
package of the same language (TranslationCore.dll and models under
Data\\SKSE\\Plugins\\TranslationCore), and the installer refuses to run without it
(moduleDependencies). The core package is a separate download, built by the core project.

Usage: python tools/package_nucleo.py [version]
"""
import shutil
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import package as P  # noqa: E402  (same folder: the shared FOMOD and INI writers)

ROOT = P.ROOT
VERSION = sys.argv[1] if len(sys.argv) > 1 else "1.9.0"

# label, ini value, column of the installer texts (English until a native speaker reviews them)
PACKAGES = [
    ("Arabic", "ARABIC", "ar"),
    ("Urdu", "URDU", "ur"),
    ("Marathi", "MARATHI", "mr"),
    ("Chinese Traditional", "CHINESE_TRADITIONAL", "zh_hant"),
]

# The installer texts of a language: English here, the package's own language once reviewed.
for code in ("ar", "ur", "mr", "zh_hant"):
    P.FOMOD_TEXT[code] = P.FOMOD_TEXT["en"]

REQUIRES_CORE = """\t<moduleDependencies>
\t\t<fileDependency file="SKSE\\Plugins\\TranslationCore\\TranslationCore.dll" state="Active"/>
\t</moduleDependencies>
"""

# Each language's menu font: a fonts_en.swf in Data\Interface with the vanilla Futura names plus the
# glyphs of that script (tested in game 26/12: menus render, no boxes). It replaces the vanilla
# fonts_en.swf while the package is installed; the description says so. Font licences ship with it.
FONTS = {
    "ar": ("arabic-fonts_en.swf", "OFL-NotoNaskhArabic.txt"),
    "ur": ("urdu-fonts_en.swf", "OFL-NotoNaskhArabic.txt"),
    "mr": ("marathi-fonts_en.swf", "OFL-NotoSansDevanagari.txt"),
    "zh_hant": ("chinese-traditional-fonts_en.swf", "OFL-NotoSansCJKtc.txt"),
}
FONT_DIR = ROOT / "tools" / "fonts" / "nucleo"
INTERFACE_FOLDER = '\t\t<folder source="Interface" destination="Interface"/>\n'
SKSE_FOLDER = '\t\t<folder source="SKSE\\Plugins\\MCMAutoTranslator" destination="SKSE\\Plugins\\MCMAutoTranslator"/>\n'


def main() -> None:
    dist = ROOT / "dist"
    stage_root = dist / "stage-core"
    if stage_root.exists():
        shutil.rmtree(stage_root)
    dist.mkdir(exist_ok=True)
    plugin = ROOT / "native" / "build" / "release" / "MCMAutoTranslator.dll"
    gpl = ROOT.parent / "FollowerAutoInstinct" / "native" / "FollowerAutoInstinct-LICENSE.txt"

    for (label, ini, column), code in zip(PACKAGES, ("ar", "ur", "mr", "zh_hant")):
        stage = stage_root / label
        plugins = stage / "SKSE" / "Plugins"
        mod = plugins / "MCMAutoTranslator"
        (mod / "licenses").mkdir(parents=True)
        shutil.copy2(plugin, plugins / "MCMAutoTranslator.dll")
        font_file, font_licence = FONTS[code]
        (stage / "Interface").mkdir()
        shutil.copy2(FONT_DIR / font_file, stage / "Interface" / "fonts_en.swf")
        shutil.copy2(FONT_DIR / font_licence, mod / "licenses" / font_licence)
        for variant, (mcm, names) in P.INI_VARIANTS.items():
            folder = stage / "Options" / variant / "SKSE" / "Plugins"
            folder.mkdir(parents=True)
            (folder / "MCMAutoTranslator.ini").write_text(P.ini_text(ini, mcm, names), encoding="utf-8", newline="\r\n")
        (plugins / "MCMAutoTranslator.ini").write_text(P.ini_text(ini, *P.INI_VARIANTS["MCM"]), encoding="utf-8", newline="\r\n")
        P.fomod(stage, label, column)
        config = stage / "fomod" / "ModuleConfig.xml"
        text = config.read_text(encoding="utf-8")
        text = text.replace("\t<requiredInstallFiles>", REQUIRES_CORE + "\t<requiredInstallFiles>", 1)
        if SKSE_FOLDER not in text:
            raise SystemExit(f"{label}: the SKSE folder line is not in ModuleConfig.xml; the Interface folder would be lost")
        text = text.replace(SKSE_FOLDER, SKSE_FOLDER + INTERFACE_FOLDER, 1)
        config.write_text(text, encoding="utf-8", newline="\r\n")
        shutil.copy2(gpl, mod / "licenses" / "GPL-3.0.txt")
        (mod / "licenses" / "README.txt").write_text(
            "MCM Auto Translator, " + label + " package.\n"
            "This package has no translation models. They come from the TranslationCore package for this\n"
            "language, which must be installed first. Source of this package: " + P.GITHUB + "\n"
            "Interface\\fonts_en.swf is the game's menu font file with the " + label + " glyphs added. It replaces\n"
            "the vanilla fonts_en.swf while this package is installed. Font licence: " + font_licence + ".\n"
            "The MCM Auto Translator plugin is licensed under GPL-3.0 (GPL-3.0.txt).\n", encoding="utf-8", newline="\n")

        target = dist / f"MCM Auto Translator {VERSION} - {label}.zip"
        with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
            for file in sorted(stage.rglob("*")):
                if file.is_file():
                    z.write(file, file.relative_to(stage).as_posix())
        print(f"{target.name}: {target.stat().st_size / 1048576:.2f} MB")
    shutil.rmtree(stage_root)


if __name__ == "__main__":
    main()
