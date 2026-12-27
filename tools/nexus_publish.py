"""Fill the MCM Auto Translator Nexus page through the v3 API (https://api-docs.nexusmods.com/).

The page itself was created on the site (the API cannot create a mod). This script:
  - sets the full description (BBCode) and the summary from nexus/;
  - first release (no files on the page yet): uploads the five language zips of releases/<version>/upload as main files.

The API key comes from the user environment variable NEXUS_API_KEY. Without --go it only prints what it would do.

    python tools/nexus_publish.py 1.0.0          # dry run
    python tools/nexus_publish.py 1.0.0 --go     # send
"""
import base64, glob, hashlib, json, os, sys, time, urllib.error, urllib.request

API = "https://api.nexusmods.com/v3"
GAME = "skyrimspecialedition"
MOD = "203404"
UA = "MCMAT-publish/1.0"
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FILES = [  # zip suffix, file name on the page, file description
    ("Portugues BR", "MCM Auto Translator - Portugues BR", "Brazilian Portuguese. Translates English MCMs."),
    ("Russian", "MCM Auto Translator - Russian", "Russian. Translates English MCMs."),
    ("Japanese", "MCM Auto Translator - Japanese", "Japanese. Translates English MCMs."),
    ("Chinese Simplified", "MCM Auto Translator - Chinese Simplified", "Simplified Chinese. Translates English MCMs."),
    ("English", "MCM Auto Translator - English", "English. Translates Russian and Chinese MCMs."),
]


def call(method, path, key, body=None):
    headers = {"Accept": "application/json", "User-Agent": UA, "apikey": key}
    data = None
    if body is not None:
        data = json.dumps(body).encode()
        headers["Content-Type"] = "application/json"
    req = urllib.request.Request(API + path, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(req, timeout=60) as r:
            raw = r.read()
            return json.loads(raw) if raw else {}
    except urllib.error.HTTPError as e:
        sys.exit(f"{method} {path}: HTTP {e.code}\n{e.read().decode(errors='replace')[:2000]}")


def upload(key, path):
    blob = open(path, "rb").read()
    md5 = hashlib.md5(blob)
    fname = os.path.basename(path)
    u = call("POST", "/uploads", key, {"size_bytes": len(blob), "filename": fname, "md5": md5.hexdigest()})["data"]
    put = urllib.request.Request(u["presigned_url"], data=blob, method="PUT", headers={
        "Content-Disposition": f'attachment; filename="{fname}"',
        "Content-MD5": base64.b64encode(md5.digest()).decode(),
        "Content-Length": str(len(blob)),
        "Content-Type": "application/octet-stream",  # the presigned URL signs it
    })
    try:
        with urllib.request.urlopen(put, timeout=900) as r:
            print(f"  PUT {fname}: HTTP {r.status}")
    except urllib.error.HTTPError as e:
        sys.exit(f"  PUT {fname}: HTTP {e.code} " + e.read().decode(errors="replace")[:2000])
    call("POST", f"/uploads/{u['id']}/finalise", key)
    for _ in range(120):
        state = call("GET", f"/uploads/{u['id']}", key)["data"]["state"]
        if state == "available":
            return u["id"]
        time.sleep(5)
    sys.exit(f"upload {u['id']} not available after 10 min (state {state})")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    version, go = sys.argv[1], "--go" in sys.argv
    key = os.environ.get("NEXUS_API_KEY", "")
    if not key:
        sys.exit("NEXUS_API_KEY is not set")
    desc = open(os.path.join(ROOT, "nexus", "description.bbcode"), encoding="utf-8").read().strip()
    summary = open(os.path.join(ROOT, "nexus", "summary.txt"), encoding="utf-8").read().strip()
    up = os.path.join(ROOT, "releases", version, "upload")
    zips = []
    for suffix, name, fdesc in FILES:
        found = glob.glob(os.path.join(up, f"MCM Auto Translator {version} - {suffix}.zip"))
        if len(found) != 1:
            sys.exit(f"zip for {suffix} not found in {up}")
        zips.append((found[0], name, fdesc))

    mod = call("GET", f"/games/{GAME}/mods/{MOD}", key)["data"]
    mod_id = mod["id"]
    files = call("GET", f"/mods/{mod_id}/files", key)["data"]["mod_files"]
    print(f"mod: {mod.get('name')} (id {mod_id}), files on page: {[f.get('name') for f in files]}")
    print(f"description: {len(desc)} chars; summary: {len(summary)} chars")
    for p, name, _ in zips:
        print(f"  {name}  <- {os.path.basename(p)} ({os.path.getsize(p)} bytes)")
    if files:
        sys.exit("the page already has files: this script only does the first upload")
    if not go:
        print("dry run: nothing sent. Add --go to send.")
        return

    call("PATCH", f"/mods/{mod_id}", key, {"summary": summary, "description": desc})
    print("description and summary set")
    for p, name, fdesc in zips:
        uid = upload(key, p)
        r = call("POST", "/mod-files", key, {
            "upload_id": uid, "mod_id": mod_id, "name": name, "version": version,
            "description": fdesc, "file_category": "main", "update_mod_version": True,
        })
        print(f"  file created: {name} -> {r.get('data', {}).get('id')}")
    print(f"done. Check https://www.nexusmods.com/{GAME}/mods/{MOD}?tab=files")


if __name__ == "__main__":
    main()
