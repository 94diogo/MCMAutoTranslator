#!/usr/bin/env python3
"""Download the Firefox Translations models used by MCM Auto Translator.

usage: python fetch_models.py <models_dir> [pair ...]      (default pairs: all of PAIRS)

Reads Mozilla's public model registry, picks for each pair the variant Firefox ships on desktop,
downloads model / vocab(s) / lexical shortlist, gunzips them and stores them under fixed names:

    <models_dir>/<src>-<trg>/model.bin  vocab.src.spm  vocab.trg.spm  lex.bin

and (re)writes <models_dir>/SOURCES.md with the exact URLs, sizes and SHA-256.
"""
import gzip, hashlib, json, os, sys, urllib.request

REGISTRY = "https://storage.googleapis.com/moz-fx-translations-data--303e-prod-translations-data/db/models.json"
PAIRS = ["en-pt", "en-ru", "en-ja", "en-zh", "en-es", "en-ko", "en-it", "ru-en", "zh-en", "ko-en", "ja-en", "es-en", "pt-en", "it-en", "en-de", "de-en", "en-fr", "fr-en", "en-pl"]


def rank(m):
    """Lower is better: what Firefox desktop ships."""
    status, arch = m.get("releaseStatus"), m.get("architecture")
    if status == "Release Desktop":
        return 0
    if status == "Release":
        return {"base-memory": 1, "base": 2, "tiny": 3}.get(arch, 4)
    return 99


def fetch(url):
    req = urllib.request.Request(url, headers={"User-Agent": "model-fetch/1.0"})
    with urllib.request.urlopen(req, timeout=300) as r:
        return r.read()


def sha256(b):
    return hashlib.sha256(b).hexdigest()


def main():
    out_dir = sys.argv[1]
    pairs = sys.argv[2:] or PAIRS
    os.makedirs(out_dir, exist_ok=True)
    reg = json.loads(fetch(REGISTRY))
    base = reg["baseUrl"].rstrip("/")
    state_path = os.path.join(out_dir, "sources.json")
    state = json.load(open(state_path, encoding="utf-8")) if os.path.exists(state_path) else {}

    for pair in pairs:
        cands = sorted(reg["models"][pair], key=rank)
        m = cands[0]
        if rank(m) >= 99:
            raise SystemExit(f"{pair}: no Release variant in the registry")
        files = m["files"]
        plan = [("model.bin", files["model"])]
        if "vocab" in files:
            plan += [("vocab.src.spm", files["vocab"]), ("vocab.trg.spm", files["vocab"])]
        else:
            plan += [("vocab.src.spm", files["srcVocab"]), ("vocab.trg.spm", files["trgVocab"])]
        if "lexicalShortlist" in files:
            plan.append(("lex.bin", files["lexicalShortlist"]))
        pair_dir = os.path.join(out_dir, pair)
        os.makedirs(pair_dir, exist_ok=True)
        entry = {"variant": m["architecture"], "releaseStatus": m["releaseStatus"], "files": []}
        cache = {}
        for name, info in plan:
            url = f"{base}/{info['path']}"
            if url not in cache:
                print(f"{pair}: {url}", flush=True)
                gz = fetch(url)
                cache[url] = (len(gz), gzip.decompress(gz) if url.endswith(".gz") else gz)
            gz_size, raw = cache[url]
            digest = sha256(raw)
            want = info.get("uncompressedHash")
            if want and want != digest:
                raise SystemExit(f"{pair}/{name}: SHA-256 mismatch (registry {want}, got {digest})")
            with open(os.path.join(pair_dir, name), "wb") as f:
                f.write(raw)
            entry["files"].append({"name": name, "original": os.path.basename(info["path"]), "url": url,
                                   "downloadBytes": gz_size, "bytes": len(raw), "sha256": digest,
                                   "registryHashVerified": bool(want)})
        state[pair] = entry

    state["_registry"] = {"url": REGISTRY, "generated": reg.get("generated")}
    json.dump(state, open(state_path, "w", encoding="utf-8"), indent=1)

    lines = ["# Model sources", "",
             "Translation models from Mozilla's Firefox Translations project "
             "(https://github.com/mozilla/translations, https://github.com/mozilla/firefox-translations-models).",
             "", "Licence: **Mozilla Public License 2.0** (MPL-2.0, https://www.mozilla.org/MPL/2.0/). "
             "The files are redistributed unmodified (only gunzipped and renamed); keep this file with them.",
             "", f"Registry: {REGISTRY} (generated {state['_registry']['generated']}).",
             "Variant rule: the one Firefox ships on desktop (`Release Desktop`, else `Release`; "
             "between two `Release` variants, base-memory).",
             "Downloaded with `translator/tools/fetch_models.py`.", ""]
    for pair in PAIRS:
        if pair not in state:
            continue
        e = state[pair]
        total = sum(f["bytes"] for f in {f["url"]: f for f in e["files"]}.values())
        lines += [f"## {pair}", "", f"Variant: `{e['variant']}`, release status: `{e['releaseStatus']}`. "
                  f"Unique files total: {total / 1048576:.1f} MB uncompressed.", "",
                  "| File | Original name | Bytes | Download bytes (.gz) | SHA-256 | URL |", "| --- | --- | ---: | ---: | --- | --- |"]
        for f in e["files"]:
            note = " (matches registry hash)" if f["registryHashVerified"] else ""
            lines.append(f"| `{pair}/{f['name']}` | `{f['original']}` | {f['bytes']} | {f['downloadBytes']} | "
                         f"`{f['sha256']}`{note} | {f['url']} |")
        if e["files"][1]["url"] == e["files"][2]["url"]:
            lines += ["", "`vocab.src.spm` and `vocab.trg.spm` are the same shared vocabulary file, stored twice."]
        lines.append("")
    open(os.path.join(out_dir, "SOURCES.md"), "w", encoding="utf-8", newline="\n").write("\n".join(lines))


if __name__ == "__main__":
    main()
