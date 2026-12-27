"""Offline tests of the single MCM Auto Translator file (T12, T13, T14, T18).

Usage: python tools/teste_unico.py [zip]     (default: dist/MCM Auto Translator 2.0.0.zip)

T12  every language has its folders, its word list and its INI language code; 19 flags, 19 options
T13  simulates the installer for all 19 languages x 3 choices: the installed files and the INI values
T14  the two switches of each choice (TranslateMCM, TranslateModNames) are the ones the choice names
T18  the zip has no engine, no models, no fonts_en.swf and no lex.bin
Exit code 0 if all pass.
"""
import sys
import zipfile
import xml.dom.minidom
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ZIP = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "dist" / "MCM Auto Translator 2.0.0.zip"

sys.path.insert(0, str(ROOT / "tools"))
import package_unico as pu  # noqa: E402  (the same tables the zip was built from)

FAILS = []


def check(label: str, ok: bool, detail: str = "") -> None:
    print(("ok   " if ok else "FAIL ") + label + (f"  [{detail}]" if detail and not ok else ""))
    if not ok:
        FAILS.append(label)


def read_ini(text: str) -> dict:
    values = {}
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith(";") or line.startswith("["):
            continue
        if "=" in line:
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip()
    return values


def simulate(z: zipfile.ZipFile, names: set, code: str, what: set) -> dict:
    """Installed files: destination -> (source, priority). Follows ModuleConfig.xml like an installer."""
    cfg = xml.dom.minidom.parseString(z.read("fomod/ModuleConfig.xml"))
    flags = {f"lang_{code}"} | what
    installed = {}
    for req in cfg.getElementsByTagName("requiredInstallFiles")[0].childNodes:
        if req.nodeType != req.ELEMENT_NODE:
            continue
        src = req.getAttribute("source").replace("\\", "/")
        dst = req.getAttribute("destination").replace("\\", "/")
        if req.tagName == "file":
            installed[dst] = (src, -1)
        else:
            for n in names:
                if n.startswith(src + "/"):
                    installed[dst + n[len(src):]] = (n, -1)
    matched = []
    for pattern in cfg.getElementsByTagName("pattern"):
        deps = {d.getAttribute("flag") for d in pattern.getElementsByTagName("flagDependency")}
        if deps <= flags:
            folder = pattern.getElementsByTagName("folder")[0]
            matched.append((int(folder.getAttribute("priority")), folder.getAttribute("source").replace("\\", "/")))
    for priority, src in sorted(matched, key=lambda m: m[0]):
        for n in names:
            if n.startswith(src + "/"):
                dst = n[len(src) + 1:]
                if dst not in installed or installed[dst][1] <= priority:
                    installed[dst] = (n, priority)
    return installed


def main() -> int:
    if not ZIP.exists():
        print(f"no zip: {ZIP}")
        return 2
    with zipfile.ZipFile(ZIP) as z:
        names = set(z.namelist())
        cfg = xml.dom.minidom.parseString(z.read("fomod/ModuleConfig.xml"))

        print(f"zip: {ZIP.name}  ({len(names)} entries)")

        # T12
        flags = [p.getElementsByTagName("conditionFlags")[0].getElementsByTagName("flag")[0].getAttribute("name")
                 for p in cfg.getElementsByTagName("plugin")]
        check("T12 19 language flags", sum(f.startswith("lang_") for f in flags) == 19, str(len(flags)))
        check("T12 language group is SelectExactlyOne",
              any(g.getAttribute("type") == "SelectExactlyOne" for g in cfg.getElementsByTagName("group")))
        t12_ok = True
        for code, ini, column, _n, _e in pu.LANGUAGES:
            common = f"Options/{code}/Common/SKSE/Plugins/MCMAutoTranslator/corrections.txt"
            if common not in names:
                t12_ok = False
                check(f"T12 {code} word list present", False, common)
                continue
            if not z.read(common).decode("utf-8").startswith("# MCM Auto Translator"):
                t12_ok = False
                check(f"T12 {code} word list header", False)
            for variant, (mcm, nm) in pu.VARIANTS.items():
                path = f"Options/{code}/{variant}/SKSE/Plugins/MCMAutoTranslator.ini"
                if path not in names:
                    t12_ok = False
                    check(f"T12 {code}/{variant} INI present", False, path)
                    continue
                v = read_ini(z.read(path).decode("utf-8"))
                if v.get("Language") != ini or v.get("TranslateMCM") != str(mcm) or v.get("TranslateModNames") != str(nm):
                    t12_ok = False
                    check(f"T12 {code}/{variant} INI values", False, str(v))
        check("T12 each language: word list + 3 INI choices", t12_ok)

        # T13 + T14
        t13_ok = True
        t14_ok = True
        scenarios = 0
        for code, ini, column, _n, _e in pu.LANGUAGES:
            for choice, what in (("MCM", {"mcm"}), ("Names", {"names"}), ("Both", {"mcm", "names"})):
                scenarios += 1
                installed = simulate(z, names, code, what)
                # the plugin and its licences always install
                if "SKSE/Plugins/MCMAutoTranslator.dll" not in installed:
                    t13_ok = False
                # no file of another language
                others = [d for d in installed if d.startswith("SKSE/Plugins/MCMAutoTranslator/corrections")
                          and installed[d][0] != f"Options/{code}/Common/{d}"]
                if others:
                    t13_ok = False
                    print("     other language file:", code, choice, others)
                ini_dst = "SKSE/Plugins/MCMAutoTranslator.ini"
                if ini_dst not in installed:
                    t13_ok = False
                    check(f"T13 {code}/{choice} installs an INI", False)
                    continue
                values = read_ini(z.read(installed[ini_dst][0]).decode("utf-8"))
                mcm, nm = pu.VARIANTS[choice]
                if values.get("Language") != ini or values.get("TranslateMCM") != str(mcm) or values.get("TranslateModNames") != str(nm):
                    t14_ok = False
                    print("     INI mismatch:", code, choice, values)
                if installed[ini_dst][0] != f"Options/{code}/{choice}/SKSE/Plugins/MCMAutoTranslator.ini":
                    t13_ok = False
                if code == "pl":
                    if "Interface/fontconfig.txt" not in installed:
                        t13_ok = False
                elif "Interface/fontconfig.txt" in installed:
                    t13_ok = False
                    print("     fontconfig installed for", code)
        check(f"T13 {scenarios} installer scenarios (19 languages x 3 choices): right files", t13_ok)
        check("T14 switches and language code match the choice in every scenario", t14_ok)

        # T18
        forbidden = [n for n in names if n.endswith(("mcmat_translator.dll", ".swf", "lex.bin"))
                     or "/models/" in n or n.startswith("models/")]
        check("T18 no engine, models, fonts_en.swf or lex.bin in the zip", not forbidden, ", ".join(forbidden[:5]))
        check("T18 no mcmat_translator.dll path at all",
              not any("mcmat_translator" in n for n in names))
        size = ZIP.stat().st_size
        print(f"size: {size / 1048576:.2f} MB")

    print("ALL PASS" if not FAILS else f"FAILED: {len(FAILS)}")
    return 0 if not FAILS else 1


if __name__ == "__main__":
    sys.exit(main())
