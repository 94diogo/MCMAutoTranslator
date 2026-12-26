"""Builds one Nexus package per language into dist/.

Usage: python tools/package.py [version]

Each zip is in Data layout, so a manual unpack into Data still works (default INI). Since 1.7 it is
also a FOMOD installer, written in the language of the package:
  fomod/info.xml, fomod/ModuleConfig.xml, fomod/images/capa.jpg
  Options/<MCM|Names|Both>/SKSE/Plugins/MCMAutoTranslator.ini   (the installer copies one, from the player's choice)
  SKSE/Plugins/MCMAutoTranslator.dll                    (the installer always copies this and the folder below)
  SKSE/Plugins/MCMAutoTranslator.ini                    (default choice, used only by a manual unpack)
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
VERSION = sys.argv[1] if len(sys.argv) > 1 else "1.9.0"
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
    # 1.8: target only. Polish is never a source: no pl-en, and the other packages do not read it
    # (see the glossary loop below).
    ("Polish", "POLISH", "pl", pairs("pl")),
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
NEXUS = "https://www.nexusmods.com/skyrimspecialedition/mods/203404"

# The installer page, in the language of each package (1.7): step, group, then the two choices
# (name, description). The group needs at least one of them.
FOMOD_TEXT = {
    "en": ("Options", "What to translate (pick at least one)",
           "MCM texts", "Translates the menus inside each MCM: options, pages, help text and messages.",
           "Mod names in the MCM list", "Translates the names in the mod list on the left of the MCM. The list is "
           "sorted again by the translated names. Some names can come out odd, and they will not match the names on Nexus. "
           "Can be combined with the MCM texts."),
    "pt": ("Opções", "O que traduzir (escolha pelo menos um)",
           "Textos do MCM", "Traduz os menus dentro de cada MCM: opções, páginas, ajuda e mensagens.",
           "Nomes dos mods na lista do MCM", "Traduz os nomes da lista de mods à esquerda do MCM. A lista é "
           "reordenada pelos nomes traduzidos. Alguns nomes podem sair estranhos e não vão bater com os nomes do Nexus. "
           "Pode ser marcado junto com os textos do MCM."),
    "es": ("Opciones", "Qué traducir (elige al menos uno)",
           "Textos del MCM", "Traduce los menús dentro de cada MCM: opciones, páginas, ayuda y mensajes.",
           "Nombres de los mods en la lista del MCM", "Traduce los nombres de la lista de mods a la izquierda "
           "del MCM. La lista se reordena por los nombres traducidos. Algunos nombres pueden quedar raros y no "
           "coincidirán con los de Nexus. Se puede marcar junto con los textos del MCM."),
    "it": ("Opzioni", "Cosa tradurre (scegline almeno uno)",
           "Testi dell'MCM", "Traduce i menu dentro ogni MCM: opzioni, pagine, testi di aiuto e messaggi.",
           "Nomi delle mod nell'elenco dell'MCM", "Traduce i nomi nell'elenco delle mod a sinistra dell'MCM. "
           "L'elenco viene riordinato in base ai nomi tradotti. Alcuni nomi possono risultare strani e non "
           "corrisponderanno a quelli su Nexus. Si può scegliere insieme ai testi dell'MCM."),
    "de": ("Optionen", "Was soll übersetzt werden? (mindestens eine Option wählen)",
           "MCM-Texte", "Übersetzt die Menüs in jedem MCM: Optionen, Seiten, Hilfetexte und Meldungen.",
           "Mod-Namen in der MCM-Liste", "Übersetzt die Namen in der Mod-Liste links im MCM. Die Liste wird nach "
           "den übersetzten Namen neu sortiert. Manche Namen können seltsam klingen und stimmen nicht mit den Namen "
           "auf Nexus überein. Kann zusammen mit den MCM-Texten gewählt werden."),
    "fr": ("Options", "Que traduire (choisissez au moins une option)",
           "Textes du MCM", "Traduit les menus de chaque MCM : options, pages, aide et messages.",
           "Noms des mods dans la liste du MCM", "Traduit les noms de la liste des mods à gauche du MCM. La liste "
           "est triée à nouveau selon les noms traduits. Certains noms peuvent paraître étranges et ne correspondront "
           "pas à ceux de Nexus. Peut être coché en même temps que les textes du MCM."),
    "ru": ("Настройки", "Что переводить (выберите хотя бы один вариант)",
           "Тексты MCM", "Переводит меню внутри каждого MCM: настройки, страницы, подсказки и сообщения.",
           "Названия модов в списке MCM", "Переводит названия в списке модов слева в MCM. Список сортируется "
           "заново по переведённым названиям. Некоторые названия могут выглядеть странно и не совпадут с названиями "
           "на Nexus. Можно выбрать вместе с текстами MCM."),
    "ja": ("オプション", "翻訳する対象（少なくとも1つ選択）",
           "MCMのテキスト", "各MCM内のメニューを翻訳します：オプション、ページ、ヘルプ、メッセージ。",
           "MCMリストのMod名", "MCM左側のModリストの名前を翻訳します。リストは翻訳後の名前で並べ替えられます。"
           "不自然な訳になる名前もあり、Nexus上の名前とも一致しなくなります。MCMのテキストと一緒に選べます。"),
    "zh": ("选项", "翻译内容（至少选择一项）",
           "MCM 文本", "翻译每个 MCM 内的菜单：选项、页面、帮助文字和消息。",
           "MCM 列表中的模组名称", "翻译 MCM 左侧模组列表中的名称。列表会按翻译后的名称重新排序。"
           "部分名称可能显得奇怪，且与 Nexus 上的名称不一致。可与 MCM 文本同时选择。"),
    "pl": ("Opcje", "Co tłumaczyć (wybierz co najmniej jedną opcję)",
           "Teksty MCM", "Tłumaczy menu w każdym MCM: opcje, strony, teksty pomocy i komunikaty.",
           "Nazwy modów na liście MCM", "Tłumaczy nazwy na liście modów po lewej stronie MCM. Lista jest ponownie "
           "sortowana według przetłumaczonych nazw. Niektóre nazwy mogą wyjść dziwnie i nie pasować do nazw na Nexusie. "
           "Można zaznaczyć razem z tekstami MCM."),
    "ko": ("옵션", "번역할 항목 (하나 이상 선택)",
           "MCM 텍스트", "각 MCM 안의 메뉴를 번역합니다: 옵션, 페이지, 도움말, 메시지.",
           "MCM 목록의 모드 이름", "MCM 왼쪽 모드 목록의 이름을 번역합니다. 목록은 번역된 이름 순으로 다시 "
           "정렬됩니다. 일부 이름은 어색할 수 있으며 Nexus의 이름과 달라집니다. MCM 텍스트와 함께 선택할 수 있습니다."),
}
# Options/<folder>: (TranslateMCM, TranslateModNames)
INI_VARIANTS = {"MCM": (1, 0), "Names": (0, 1), "Both": (1, 1)}


def escape(text: str) -> str:
    return text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n").replace("\r", "\\r")


def glossary(column: str) -> str:
    lines = (ROOT / "tools" / "glossary.tsv").read_text(encoding="utf-8").splitlines()
    header = lines[0].split("\t")
    index = header.index(column)
    out = ["# MCM Auto Translator - labels of one word and a few fixed names.",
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
        if name not in ("en", column, "pl"):  # Polish is a target only: never a source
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
        if name in ("en", column, "pl"):  # Polish is a target only: never a source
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


def xml(text: str) -> str:
    return text.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace('"', "&quot;")


def ini_text(ini: str, mcm: int, names: int) -> str:
    # GetPrivateProfile reads no comment after a value: every comment has its own line.
    return ("; MCM Auto Translator\n; The language this download translates into. Do not change it:\n"
            "; each language has its own download.\n"
            f"[General]\nLanguage={ini}\n"
            "; 1 = translate the texts inside each MCM, 0 = leave them as they are.\n"
            f"TranslateMCM={mcm}\n"
            "; 1 = translate the mod names in the list on the left of the MCM, 0 = leave them as they are.\n"
            f"TranslateModNames={names}\n")


def fomod(stage: Path, label: str, column: str) -> None:
    """The installer: one page, two boxes, at least one. Each box sets a flag; the flags pick one
    of the three INI files. Where more than one rule matches, the higher priority is installed last
    and wins (both boxes: "Both")."""
    step, group, mcm_name, mcm_desc, names_name, names_desc = FOMOD_TEXT[column]
    folder = stage / "fomod"
    (folder / "images").mkdir(parents=True)
    shutil.copy2(ROOT / "tools" / "fomod" / "capa.jpg", folder / "images" / "capa.jpg")
    (folder / "info.xml").write_text(f"""<?xml version="1.0" encoding="UTF-8"?>
<fomod>
\t<Name>MCM Auto Translator ({xml(label)})</Name>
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

    def rule(flags: list, variant: str, priority: int) -> str:
        deps = "".join(f'\t\t\t\t<flagDependency flag="{f}" value="On"/>\n' for f in flags)
        return f"""\t\t<pattern>
\t\t\t<dependencies operator="And">
{deps}\t\t\t</dependencies>
\t\t\t<files>
\t\t\t\t<folder source="Options\\{variant}" destination="" priority="{priority}"/>
\t\t\t</files>
\t\t</pattern>
"""

    # 1.8.1: the Polish package also ships the game's own Polish font config (see main()).
    extra_required = '\n\t\t<folder source="Interface" destination="Interface"/>' if label == "Polish" else ""
    (folder / "ModuleConfig.xml").write_text(f"""<?xml version="1.0" encoding="UTF-8"?>
<config xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xsi:noNamespaceSchemaLocation="http://qconsulting.ca/fo3/ModConfig5.0.xsd">
\t<moduleName>MCM Auto Translator ({xml(label)})</moduleName>
\t<moduleImage path="fomod\\images\\capa.jpg"/>
\t<requiredInstallFiles>
\t\t<file source="SKSE\\Plugins\\MCMAutoTranslator.dll" destination="SKSE\\Plugins\\MCMAutoTranslator.dll"/>
\t\t<folder source="SKSE\\Plugins\\MCMAutoTranslator" destination="SKSE\\Plugins\\MCMAutoTranslator"/>{extra_required}
\t</requiredInstallFiles>
\t<installSteps order="Explicit">
\t\t<installStep name="{xml(step)}">
\t\t\t<optionalFileGroups order="Explicit">
\t\t\t\t<group name="{xml(group)}" type="SelectAtLeastOne">
\t\t\t\t\t<plugins order="Explicit">
{option(mcm_name, mcm_desc, "mcm", "Recommended")}{option(names_name, names_desc, "names", "Optional")}\t\t\t\t\t</plugins>
\t\t\t\t</group>
\t\t\t</optionalFileGroups>
\t\t</installStep>
\t</installSteps>
\t<conditionalFileInstalls>
\t\t<patterns>
{rule(["mcm"], "MCM", 0)}{rule(["names"], "Names", 1)}{rule(["mcm", "names"], "Both", 2)}\t\t</patterns>
\t</conditionalFileInstalls>
</config>
""", encoding="utf-8", newline="\r\n")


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
        for variant, (mcm, names) in INI_VARIANTS.items():
            folder = stage / "Options" / variant / "SKSE" / "Plugins"
            folder.mkdir(parents=True)
            (folder / "MCMAutoTranslator.ini").write_text(ini_text(ini, mcm, names), encoding="utf-8", newline="\r\n")
        # Manual unpack into Data: the default choice (the installer copies one from Options instead).
        (plugins / "MCMAutoTranslator.ini").write_text(ini_text(ini, *INI_VARIANTS["MCM"]), encoding="utf-8", newline="\r\n")
        fomod(stage, label, column)
        if label == "Polish":
            # 1.8.1: the English fontconfig points at fonts_en.swf, which has no Polish letters
            # (ł ś ż ę ć ą ź ń). The game's own fontconfig_pl.txt uses fonts_pl.swf, which has them.
            (stage / "Interface").mkdir()
            shutil.copy2(ROOT / "tools" / "fonts" / "fontconfig.txt", stage / "Interface" / "fontconfig.txt")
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
