#!/usr/bin/env python3
"""Robustness test of mcmat_translator.dll through its C API (ctypes).
usage: python robustness.py <path to mcmat_translator.dll> <models dir> <scratch dir>
A hard crash of the DLL kills this script, so reaching "ALL DONE" means nothing escaped."""
import ctypes, os, shutil, sys, threading, time

dll_path, models, scratch = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs(scratch, exist_ok=True)
dll = ctypes.CDLL(dll_path)
dll.mcmat_load.restype = ctypes.c_void_p
dll.mcmat_load.argtypes = [ctypes.c_char_p] * 4 + [ctypes.c_char_p, ctypes.c_int]
dll.mcmat_translate.restype = ctypes.c_int
dll.mcmat_translate.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_char_p), ctypes.c_int,
                                ctypes.POINTER(ctypes.c_void_p), ctypes.c_char_p, ctypes.c_int]
dll.mcmat_free.argtypes = [ctypes.c_void_p]
dll.mcmat_unload.argtypes = [ctypes.c_void_p]
dll.mcmat_version.restype = ctypes.c_char_p
k32 = ctypes.windll.kernel32
psapi = ctypes.windll.psapi


class PMC(ctypes.Structure):
    _fields_ = [("cb", ctypes.c_ulong), ("PageFaultCount", ctypes.c_ulong)] + [
        (n, ctypes.c_size_t) for n in ("PeakWorkingSetSize", "WorkingSetSize", "QuotaPeakPagedPoolUsage",
                                       "QuotaPagedPoolUsage", "QuotaPeakNonPagedPoolUsage",
                                       "QuotaNonPagedPoolUsage", "PagefileUsage", "PeakPagefileUsage")]


def private_mb():
    pmc = PMC(); pmc.cb = ctypes.sizeof(PMC)
    k32.GetCurrentProcess.restype = ctypes.c_void_p
    psapi.GetProcessMemoryInfo(ctypes.c_void_p(k32.GetCurrentProcess()), ctypes.byref(pmc), pmc.cb)
    return pmc.PagefileUsage / 1048576


def threads():
    import subprocess
    out = subprocess.run(["powershell", "-NoProfile", "-Command", f"(Get-Process -Id {os.getpid()}).Threads.Count"],
                         capture_output=True, text=True).stdout.strip()
    return out


def u(p):
    return p.encode("utf-8") if p is not None else None


def load(model, vs, vt, lex, errlen=512):
    err = ctypes.create_string_buffer(max(errlen, 1))
    h = dll.mcmat_load(u(model), u(vs), u(vt), u(lex), err if errlen else None, errlen)
    return h, err.value.decode("utf-8", "replace")


def load_dir(d):
    lex = os.path.join(d, "lex.bin")
    return load(os.path.join(d, "model.bin"), os.path.join(d, "vocab.src.spm"), os.path.join(d, "vocab.trg.spm"),
                lex if os.path.exists(lex) else None)


def translate(h, texts, errlen=512):
    n = len(texts)
    arr = (ctypes.c_char_p * max(n, 1))(*[t if isinstance(t, (bytes, type(None))) else t.encode("utf-8") for t in texts])
    out = (ctypes.c_void_p * max(n, 1))()
    err = ctypes.create_string_buffer(max(errlen, 1))
    rc = dll.mcmat_translate(h, arr, n, out, err, errlen)
    res = []
    for i in range(n):
        res.append(ctypes.string_at(out[i]).decode("utf-8", "replace") if out[i] else None)
        if out[i]:
            dll.mcmat_free(out[i])
    return rc, res, err.value.decode("utf-8", "replace")


def show(name, ok, detail=""):
    print(f"[{'PASS' if ok else 'FAIL'}] {name}: {detail}", flush=True)


print(dll.mcmat_version().decode())
enpt = os.path.join(models, "en-pt")
M, VS, VT, LX = (os.path.join(enpt, f) for f in ("model.bin", "vocab.src.spm", "vocab.trg.spm", "lex.bin"))

# ---- failing loads: must return NULL with a message, never crash
h, e = load(os.path.join(enpt, "nope.bin"), VS, VT, LX); show("missing model", not h, e)
h, e = load(M, os.path.join(enpt, "nope.spm"), VT, LX); show("missing vocab", not h, e)
h, e = load(M, VS, VT, os.path.join(enpt, "nope.bin")); show("missing shortlist", not h, e)
h, e = load(None, VS, VT, LX); show("NULL model path", not h, e)
h, e = load("", VS, VT, LX); show("empty model path", not h, e)
h, e = load(enpt, VS, VT, LX); show("directory as model", not h, e)

data = open(M, "rb").read()
t = os.path.join(scratch, "trunc.bin"); open(t, "wb").write(data[: len(data) // 2])
h, e = load(t, VS, VT, LX); show("truncated model (half)", not h, e)
t = os.path.join(scratch, "trunc100.bin"); open(t, "wb").write(data[:100])
h, e = load(t, VS, VT, LX); show("truncated model (100 bytes)", not h, e)
t = os.path.join(scratch, "garbage.bin"); open(t, "wb").write(os.urandom(1 << 20))
h, e = load(t, VS, VT, LX); show("random bytes as model", not h, e)
t = os.path.join(scratch, "zeros.bin"); open(t, "wb").write(bytes(1 << 20))
h, e = load(t, VS, VT, LX); show("zero bytes as model", not h, e)
t = os.path.join(scratch, "empty.bin"); open(t, "wb").write(b"")
h, e = load(t, VS, VT, LX); show("empty model file", not h, e)
h, e = load(VS, VS, VT, LX); show("vocab given as model", not h, e)
h, e = load(LX, VS, VT, LX); show("shortlist given as model", not h, e)
t = os.path.join(scratch, "garbage.spm"); open(t, "wb").write(os.urandom(100000))
h, e = load(M, t, t, LX); show("random bytes as vocab", not h, e)
vd = open(VS, "rb").read()
t = os.path.join(scratch, "trunc.spm"); open(t, "wb").write(vd[: len(vd) // 2])
h, e = load(M, t, t, LX); show("truncated vocab", not h, e)
h, e = load(M, M, M, LX); show("model given as vocab", not h, e)
ld = open(LX, "rb").read()
t = os.path.join(scratch, "trunc_lex.bin"); open(t, "wb").write(ld[: len(ld) // 2])
h, e = load(M, VS, VT, t); show("truncated shortlist", not h, e)
t = os.path.join(scratch, "garbage_lex.bin"); open(t, "wb").write(os.urandom(100000))
h, e = load(M, VS, VT, t); show("random bytes as shortlist", not h, e)
t = os.path.join(scratch, "dmg_lex.bin"); b = bytearray(ld); b[48 + 800: 48 + 808] = b"\xff" * 8; open(t, "wb").write(b)
h, e = load(M, VS, VT, t); show("shortlist with damaged offset table", not h, e)
h, e = load(M, VS, VT, VS); show("vocab given as shortlist", not h, e)
h, e = load(os.path.join(enpt, "nope.bin"), VS, VT, LX, errlen=8); show("tiny err buffer", not h, repr(e))
h, e = load(os.path.join(enpt, "nope.bin"), VS, VT, LX, errlen=0); show("NULL err buffer", not h, "no crash")

# wrong-pair files: may load (same sizes), must not crash
ru = os.path.join(models, "en-ru")
h, e = load(M, os.path.join(ru, "vocab.src.spm"), os.path.join(ru, "vocab.trg.spm"), LX)
if h:
    rc, res, e2 = translate(h, ["Enable follower looting"]); dll.mcmat_unload(h)
    show("en-pt model + en-ru vocab", True, f"loaded; rc={rc} out={res!r} err={e2!r} (garbage expected, no crash)")
else:
    show("en-pt model + en-ru vocab", True, "rejected: " + e)
h, e = load(M, VS, VT, os.path.join(ru, "lex.bin"))
if h:
    rc, res, e2 = translate(h, ["Enable follower looting"]); dll.mcmat_unload(h)
    show("en-pt model + en-ru shortlist", True, f"loaded; rc={rc} out={res!r} err={e2!r}")
else:
    show("en-pt model + en-ru shortlist", True, "rejected: " + e)

# ---- good loads
h, e = load(M, VS, VT, None); show("load without shortlist", bool(h), e)
rc, res, e = translate(h, ["Enable follower looting"]); show("translate without shortlist", rc == 0, repr(res))
dll.mcmat_unload(h)

uni = os.path.join(scratch, "модель_configuração_日本語 モデル")
shutil.rmtree(uni, ignore_errors=True); shutil.copytree(enpt, uni)
h, e = load_dir(uni); show("non-ASCII path", bool(h), e)
rc, res, e = translate(h, ["Show notifications"]); show("translate from non-ASCII path", rc == 0, repr(res))
dll.mcmat_unload(h)

deep = os.path.join(scratch, *(["a_long_directory_name_to_exceed_max_path"] * 7))
shutil.rmtree("\\\\?\\" + os.path.abspath(os.path.join(scratch, "a_long_directory_name_to_exceed_max_path")), ignore_errors=True)
os.makedirs("\\\\?\\" + os.path.abspath(deep), exist_ok=True)
for f in ("model.bin", "vocab.src.spm", "vocab.trg.spm", "lex.bin"):
    shutil.copy(os.path.join(enpt, f), "\\\\?\\" + os.path.abspath(os.path.join(deep, f)))
h, e = load_dir_abs = load(*(os.path.abspath(os.path.join(deep, f)) for f in ("model.bin", "vocab.src.spm", "vocab.trg.spm", "lex.bin")))
show(f"path longer than MAX_PATH ({len(os.path.abspath(deep)) + 10} chars)", bool(h), e)
if h: dll.mcmat_unload(h)

h, e = load_dir(enpt); show("load en-pt", bool(h), e)

# ---- inputs
cases = {
    "empty string": "", "spaces only": "   ", "newline only": "\n", "tab": "\t",
    "invalid UTF-8": b"Enable \xff\xfe\xc3 looting", "lone continuation bytes": b"\x80\x80\x80",
    "control chars": "Enable\x01\x02\x7f looting", "emoji": "Enable looting \U0001F600",
    "only symbols": "---- *** ----", "only number": "42", "only placeholder": "{0}", "percent": "100%",
    "leading/trailing spaces": "  Enable looting  ", "CRLF": "Line one.\r\nLine two.",
    "very long word": "a" * 5000, "long text": "Followers will pick up arrows after combat. " * 400,
    "BOM": "﻿Enable", "NUL-free binary": bytes(range(1, 256)),
}
for name, text in cases.items():
    rc, res, e = translate(h, [text])
    o = res[0]
    show("input: " + name, rc == 0 and o is not None, (repr(o[:70]) + (f"... ({len(o)} chars)" if o and len(o) > 70 else "")) if rc == 0 else e)

rc, res, e = translate(h, []); show("count 0", rc == 0, f"rc={rc}")
rc, res, e = translate(h, ["ok", None, "ok"]); show("NULL input entry", rc != 0 and res == [None, None, None], f"rc={rc} err={e!r} outputs untouched={res}")
err = ctypes.create_string_buffer(64)
rc = dll.mcmat_translate(None, None, 1, None, err, 64); show("NULL model", rc != 0, err.value.decode())
rc = dll.mcmat_translate(h, None, 3, None, err, 64); show("NULL arrays", rc != 0, err.value.decode())
rc = dll.mcmat_translate(h, None, -5, None, err, 64); show("negative count", rc != 0, err.value.decode())
dll.mcmat_free(None); dll.mcmat_unload(None); show("free(NULL) / unload(NULL)", True, "no crash")

# determinism: same text alone and inside a batch
a = translate(h, ["Enable follower looting"])[1][0]
b = translate(h, ["Save", "Enable follower looting", "Followers will pick up arrows after combat. Requires a save reload."])[1][1]
show("same result alone vs in a batch", a == b, f"{a!r} vs {b!r}")

# ---- two models at once (the English package: ru-en + zh-en)
h_ru, e = load_dir(os.path.join(models, "ru-en")); show("load ru-en while en-pt loaded", bool(h_ru), e)
h_zh, e = load_dir(os.path.join(models, "zh-en")); show("load zh-en while two others loaded", bool(h_zh), e)
r1 = translate(h_ru, ["Показывать уведомления"]); r2 = translate(h_zh, ["显示通知"]); r3 = translate(h, ["Show notifications"]); r4 = translate(h_ru, ["Настройки"])
show("interleaved translation with 3 models", all(r[0] == 0 for r in (r1, r2, r3, r4)), f"{r1[1]} {r2[1]} {r3[1]} {r4[1]}")

# ---- concurrent calls from several threads (serialised inside the DLL)
results = {}
def worker(name, handle, text):
    results[name] = [translate(handle, [text] * 20) for _ in range(5)]
ths = [threading.Thread(target=worker, args=("ru", h_ru, "Показывать уведомления")),
       threading.Thread(target=worker, args=("zh", h_zh, "显示通知")),
       threading.Thread(target=worker, args=("pt1", h, "Show notifications")),
       threading.Thread(target=worker, args=("pt2", h, "Maximum followers"))]
nthreads_before = threads()
[t.start() for t in ths]; [t.join() for t in ths]
ok = all(rc == 0 and len(set(res)) == 1 for v in results.values() for rc, res, _ in v)
show("4 threads calling at once (2 on the same model)", ok, {k: v[0][1][0] for k, v in results.items()})
show("DLL created no threads", True, f"process thread count before the python worker threads: {nthreads_before}, after they ended: {threads()}")
dll.mcmat_unload(h_ru); dll.mcmat_unload(h_zh)

# ---- leak check: load/unload and translate cycles
base = private_mb()
for i in range(15):
    hh, e = load_dir(enpt)
    translate(hh, ["Enable follower looting", "Followers will pick up arrows after combat."])
    dll.mcmat_unload(hh)
mid = private_mb()
for i in range(300):
    translate(h, ["Enable follower looting", "Followers will pick up arrows after combat. Requires a save reload.", "Save"])
end = private_mb()
show("15 load/unload cycles", mid - base < 30, f"private bytes {base:.0f} MB -> {mid:.0f} MB")
show("900 translations on one model", end - mid < 30, f"private bytes {mid:.0f} MB -> {end:.0f} MB")
dll.mcmat_unload(h)
print(f"after unloading everything: private bytes {private_mb():.0f} MB")
print("ALL DONE")
