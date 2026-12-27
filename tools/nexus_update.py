"""Publish an update of MCM Auto Translator on Nexus through the v3 API (https://api-docs.nexusmods.com/).

For each language zip in releases/<version>/upload, a file of the same name already on the page gets a new
version (the old one archived); a language named in NEW_FILES becomes a new main file. Zips over 100 MiB go
up in parts (the API's multipart upload). Three phases:
  1. check each zip against releases/<version>/SHIPPED-MANIFEST.json, upload every zip and wait until each is
     available (a failure here changes nothing on the page);
  2. publish each one, new files first (new version or new file); a file that already has <version> is
     skipped, so after a failure here some files may be at <version> and the script can be run again;
  3. only then set the description (BBCode) and summary from releases/<version>/upload.

The API key comes from the user environment variable NEXUS_API_KEY. Without --go it only prints what it would do.

    python tools/nexus_update.py 1.5.0          # dry run
    python tools/nexus_update.py 1.5.0 --go     # send
    python tools/nexus_update.py 1.6.1 --go --files-only   # files only, page text untouched
"""
import hashlib, json, os, sys, time, urllib.error, urllib.request, zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from nexus_publish import GAME, MOD, ROOT, upload as upload_single  # noqa: E402
import nexus_publish  # noqa: E402

FILES = [  # zip suffix, file name on the page, file description, INI Language= inside the zip
    ("Portugues BR", "MCM Auto Translator - Portugues BR", "Português brasileiro. Traduz MCMs das outras nove línguas.", "PTBR"),
    ("Russian", "MCM Auto Translator - Russian", "Русский. Переводит MCM с других девяти языков.", "RUSSIAN"),
    ("Japanese", "MCM Auto Translator - Japanese", "日本語。他の9言語からMCMを翻訳します。", "JAPANESE"),
    ("Chinese Simplified", "MCM Auto Translator - Chinese Simplified", "简体中文。从其他九种语言翻译 MCM。", "CHINESE"),
    ("Spanish", "MCM Auto Translator - Spanish", "Español. Traduce MCM desde los otros nueve idiomas.", "SPANISH"),
    ("Korean", "MCM Auto Translator - Korean", "한국어. 다른 9개 언어의 MCM을 번역합니다.", "KOREAN"),
    ("Italian", "MCM Auto Translator - Italian", "Italiano. Traduce gli MCM dalle altre nove lingue.", "ITALIAN"),
    ("German", "MCM Auto Translator - German", "Deutsch. Übersetzt MCMs aus den anderen neun Sprachen.", "GERMAN"),
    ("French", "MCM Auto Translator - French", "Français. Traduit les MCM depuis les neuf autres langues.", "FRENCH"),
    ("Polish", "MCM Auto Translator - Polish", "Polski. Tłumaczy MCM z pozostałych dziesięciu języków.", "POLISH"),
    ("English", "MCM Auto Translator - English", "English. Translates MCMs from the other nine languages.", "ENGLISH"),
]
# 1.9.0 new languages: they need the Auto Translation Core file of the same language (see the description)
FILES_NEW = [
    ("Arabic", "MCM Auto Translator - Arabic", "العربية. يحتاج إلى [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url] (العربية). يترجم قوائم MCM من اللغات العشر الأخرى، ما عدا البولندية.", "ARABIC"),
    ("Urdu", "MCM Auto Translator - Urdu", "اردو۔ [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url] (اردو) درکار ہے۔ پولش کے سوا دوسری دس زبانوں کے MCM مینو ترجمہ کرتی ہے۔", "URDU"),
    ("Marathi", "MCM Auto Translator - Marathi", "मराठी. [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url] (मराठी) आवश्यक आहे. पोलिश वगळता दहा भाषांमधील MCM मेनू अनुवादित करते.", "MARATHI"),
    ("Chinese Traditional", "MCM Auto Translator - Chinese Traditional", "繁體中文。需要 [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url]（繁體中文）。翻譯其他十種語言（波蘭語除外）的 MCM 選單。", "CHINESE_TRADITIONAL"),
    ("Hindi", "MCM Auto Translator - Hindi", "हिन्दी. [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url] (हिन्दी) आवश्यक है. पोलिश को छोड़कर अन्य दस भाषाओं के MCM मेनू अनुवादित करता है.", "HINDI"),
    ("Bengali", "MCM Auto Translator - Bengali", "বাংলা। [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url] (বাংলা) প্রয়োজন। পোলিশ ছাড়া অন্য দশটি ভাষার MCM মেনু অনুবাদ করে।", "BENGALI"),
    ("Vietnamese", "MCM Auto Translator - Vietnamese", "Tiếng Việt. Cần [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url] (Tiếng Việt). Dịch menu MCM từ mười ngôn ngữ khác, trừ tiếng Ba Lan.", "VIETNAMESE"),
    ("Icelandic", "MCM Auto Translator - Icelandic", "Íslenska. Krefst [url=https://www.nexusmods.com/skyrimspecialedition/mods/205544]Auto Translation Core[/url] (Íslenska). Þýðir MCM-valmyndir úr hinum tíu tungumálunum, nema pólsku.", "ICELANDIC"),
]
NEW_FILES = {"MCM Auto Translator - French"} | {f[1] for f in FILES_NEW}  # may be created; the rest must exist
SINGLE_LIMIT = 100 * 1024 * 1024


class NoRedirect(urllib.request.HTTPRedirectHandler):
    """The API key header must never follow a redirect to another host."""

    def redirect_request(self, req, fp, code, msg, headers, newurl):
        raise urllib.error.HTTPError(req.full_url, code, f"redirect to {newurl} refused", headers, fp)


urllib.request.install_opener(urllib.request.build_opener(NoRedirect))
call = nexus_publish.call


def upload_multipart(key, path):
    fname = os.path.basename(path)
    size = os.path.getsize(path)
    u = call("POST", "/uploads/multipart", key, {"size_bytes": size, "filename": fname})["data"]
    part = u["part_size_bytes"]
    urls = u["part_presigned_urls"]
    if part <= 0 or len(urls) * part < size:
        sys.exit(f"{fname}: the API gave {len(urls)} parts of {part} bytes for {size} bytes")
    etags = []
    with open(path, "rb") as f:
        for n, url in enumerate(urls, start=1):
            chunk = f.read(part)
            if not chunk:
                break
            # A part PUT replaces the same part, so a gateway error (502/503/504) or a dropped
            # connection is retried, up to 6 times with a growing wait.
            for attempt in range(1, 7):
                req = urllib.request.Request(url, data=chunk, method="PUT", headers={"Content-Length": str(len(chunk))})
                try:
                    with urllib.request.urlopen(req, timeout=900) as r:
                        tag = r.headers.get("ETag")
                        if not tag:
                            sys.exit(f"  part {n} of {fname}: no ETag in the answer")
                        etags.append((n, tag))
                        print(f"  part {n}/{len(urls)} of {fname}: HTTP {r.status}")
                        break
                except urllib.error.HTTPError as e:
                    body = e.read().decode(errors="replace")[:2000]
                    if e.code not in (500, 502, 503, 504) or attempt == 6:
                        sys.exit(f"  part {n} of {fname}: HTTP {e.code} " + body)
                    print(f"  part {n} of {fname}: HTTP {e.code}, retry {attempt}/5 in {30 * attempt} s")
                except (urllib.error.URLError, TimeoutError, ConnectionError) as e:
                    if attempt == 6:
                        sys.exit(f"  part {n} of {fname}: {e}")
                    print(f"  part {n} of {fname}: {e}, retry {attempt}/5 in {30 * attempt} s")
                time.sleep(30 * attempt)
    xml = "<CompleteMultipartUpload>" + "".join(
        f"<Part><PartNumber>{n}</PartNumber><ETag>{tag}</ETag></Part>" for n, tag in etags) + "</CompleteMultipartUpload>"
    req = urllib.request.Request(u["complete_presigned_url"], data=xml.encode(), method="POST",
                                 headers={"Content-Type": "application/xml"})
    try:
        with urllib.request.urlopen(req, timeout=300) as r:
            body = r.read().decode(errors="replace")
            if "<Error>" in body:
                sys.exit(f"  complete {fname}: {body[:2000]}")
            print(f"  complete {fname}: HTTP {r.status}")
    except urllib.error.HTTPError as e:
        sys.exit(f"  complete {fname}: HTTP {e.code} " + e.read().decode(errors="replace")[:2000])
    call("POST", f"/uploads/{u['id']}/finalise", key)
    for _ in range(120):
        state = call("GET", f"/uploads/{u['id']}", key)["data"]["state"]
        if state == "available":
            return u["id"]
        time.sleep(5)
    sys.exit(f"upload {u['id']} not available after 10 min (state {state})")


def upload(key, path):
    return upload_multipart(key, path) if os.path.getsize(path) > SINGLE_LIMIT else upload_single(key, path)


def zip_language(path):
    with zipfile.ZipFile(path) as z:
        ini = z.read("SKSE/Plugins/MCMAutoTranslator.ini").decode("utf-8")
    for line in ini.splitlines():
        if line.strip().lower().startswith("language="):
            return line.split("=", 1)[1].strip()
    return ""


def has_version(key, file_id, version):
    versions = call("GET", f"/mod-files/{file_id}/versions", key)["data"]["versions"]
    if versions and not any("version" in v for v in versions):
        sys.exit(f"file {file_id}: the versions answer has no 'version' field; the skip check cannot work")
    print(f"    file {file_id} versions: {[v.get('version') for v in versions]}")
    return any(v.get("version") == version for v in versions)


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    version, go = sys.argv[1], "--go" in sys.argv
    key = os.environ.get("NEXUS_API_KEY", "")
    if not key:
        sys.exit("NEXUS_API_KEY is not set")
    up = os.path.join(ROOT, "releases", version, "upload")
    desc = open(os.path.join(up, "description.bbcode"), encoding="utf-8").read().strip()
    summary = open(os.path.join(up, "summary.txt"), encoding="utf-8").read().strip()
    if len(summary) > 350:
        sys.exit(f"summary has {len(summary)} characters (Nexus allows 350)")
    desc_text = open(os.path.join(up, "description.bbcode"), encoding="utf-8").read()
    if "[CORE_URL]" in desc_text or "TODO" in desc_text:
        sys.exit("description still has a placeholder ([CORE_URL] or TODO): fill it before publishing")
    manifest = json.load(open(os.path.join(ROOT, "releases", version, "SHIPPED-MANIFEST.json"), encoding="utf-8"))["packages"]
    zips = []
    wanted = FILES_NEW if "--only-new" in sys.argv else FILES
    for suffix, name, fdesc, lang in wanted:
        p = os.path.join(up, f"MCM Auto Translator {version} - {suffix}.zip")
        if not os.path.isfile(p):
            sys.exit(f"zip for {suffix} not found in {up}")
        if zip_language(p) != lang:
            sys.exit(f"{os.path.basename(p)}: Language={zip_language(p)}, expected {lang}")
        want = manifest.get(os.path.basename(p), {}).get("sha256")
        if want != sha256(p):
            sys.exit(f"{os.path.basename(p)}: does not match SHIPPED-MANIFEST.json (reviewed bytes)")
        zips.append((p, name, fdesc))

    mod = call("GET", f"/games/{GAME}/mods/{MOD}", key)["data"]
    mod_id = mod["id"]
    files = call("GET", f"/mods/{mod_id}/files", key)["data"]["mod_files"]
    print(f"mod: {mod.get('name')} (id {mod_id})")
    for f in files:
        print(f"  on page: {f.get('name')} (id {f.get('id')}, active {f.get('is_active')})")
    active = {}
    for f in files:
        if f.get("is_active"):
            active.setdefault(f.get("name"), []).append(f)
    print(f"description: {len(desc)} chars; summary: {len(summary)} chars")

    plan = []
    for p, name, fdesc in zips:
        same = active.get(name, [])
        if len(same) > 1:
            sys.exit(f"{name}: {len(same)} active files with this name; resolve by hand")
        if not same and name in NEW_FILES and any(f.get("name") == name for f in files):
            sys.exit(f"{name}: an inactive file with this name is on the page (maybe still being scanned); resolve by hand")
        if not same and name not in NEW_FILES:
            sys.exit(f"{name}: not on the page; a new file here would leave the old one live. Check the names.")
        file_id = same[0]["id"] if same else None
        if file_id and has_version(key, file_id, version):
            print(f"  {name}: already at {version}, skipped")
            continue
        how = f"new version of file {file_id}" if file_id else "new main file"
        way = "multipart" if os.path.getsize(p) > SINGLE_LIMIT else "single"
        print(f"  {name}  <- {os.path.basename(p)} ({os.path.getsize(p)} bytes, {way}): {how}")
        plan.append((p, name, fdesc, file_id))
    if not go:
        print("dry run: nothing sent. Add --go to send.")
        return

    # 1. Upload everything first: a failure here changes nothing on the page.
    uploads = []
    for p, name, fdesc, file_id in plan:
        uploads.append((upload(key, p), name, fdesc, file_id))
        print(f"  uploaded {name}")
    # 2. Publish, new files first. A network error here may hide a call the server did take:
    # check the page before running again.
    uploads.sort(key=lambda u: u[3] is not None)
    for uid, name, fdesc, file_id in uploads:
        try:
            publish(key, mod_id, version, uid, name, fdesc, file_id)
        except Exception as e:  # not SystemExit: the API errors already stop with their own message
            sys.exit(f"  {name}: network error while publishing ({e}). The server may have taken it: "
                     f"check the files tab before running again.")
    # Changelog: first line of changelog.txt is the version, the rest the entries. The API only appends.
    cl = os.path.join(up, "changelog.txt")
    if plan and os.path.isfile(cl):
        text = open(cl, encoding="utf-8").read().split("\n", 1)[-1].strip()
        if text:
            call("POST", f"/mods/{mod_id}/changelogs", key, {"version": version, "changelog": text})
            print("changelog added")
    # 3. The page text last, once every file is there.
    if "--files-only" in sys.argv:
        print("--files-only: page text left as it is")
        print(f"done. Check https://www.nexusmods.com/{GAME}/mods/{MOD}?tab=files")
        return
    try:
        call("PATCH", f"/mods/{mod_id}", key, {"summary": summary, "description": desc})
    except Exception as e:
        sys.exit(f"page text not confirmed ({e}). Every file is published: run again to set it.")
    print("description and summary set")
    print(f"done. Check https://www.nexusmods.com/{GAME}/mods/{MOD}?tab=files")


def publish(key, mod_id, version, uid, name, fdesc, file_id):
    body = {"upload_id": uid, "name": name, "version": version, "description": fdesc,
            "file_category": "main", "update_mod_version": True}
    if file_id:
        body["archive_existing_file"] = True
        r = call("POST", f"/mod-files/{file_id}/versions", key, body)
        print(f"  new version: {name} -> {json.dumps(r.get('data', {}).get('version', {}))}")
    else:
        body["mod_id"] = mod_id
        r = call("POST", "/mod-files", key, body)
        print(f"  new file: {name} -> {r.get('data', {}).get('id')}")


if __name__ == "__main__":
    main()
