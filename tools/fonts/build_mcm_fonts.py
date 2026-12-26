"""Builds the font file of the MCM menus for Arabic, Urdu, Marathi and traditional Chinese.

The game's menu fonts (Futura Condensed / Futura CondensedLight, from fonts_en.swf) have no glyphs
for these scripts, so the MCM shows boxes. This script copies those three font tags into a new SWF
under new names (MCMAT Condensed Light / MCMAT Condensed), and adds the glyphs of a character list
from a TTF/OTF (Noto). Glyphs already in the copy (Latin) are kept as they are.

The fontconfig lines that use these names are in fontconfig_mcm.txt (the game's own fontconfig.txt
is not replaced: other mods edit it).

Pipeline:
  1. the game's fonts_en.swf -> XML (FFDec CLI, -swf2xml), done once;
  2. this script: rename the three font tags, add the glyphs, write XML;
  3. FFDec CLI -xml2swf packs the SWF.

Usage:
  python build_mcm_fonts.py --base-xml fonts_en.xml --out build\\MCMAT_fonts.swf \\
      --font NotoNaskhArabic.ttf --font NotoSansDevanagari.ttf --font NotoSansCJKtc-Regular.otf \\
      --charlist charlist_mcm.txt
"""

import argparse
import os
import subprocess
import xml.etree.ElementTree as ET

from fontTools.pens.basePen import BasePen
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.ttLib import TTFont

FFDEC = os.environ.get("FFDEC_CLI", r"C:\Users\MEU COMPUTADOR\AppData\Local\Temp\claude\s\815261483251\scratchpad\ffdec-dl\ffdec-review\ffdec-cli.exe")
EM_TWIPS = 20480  # 1024 SWF units per em, x20 twips
MAX_SHAPE_XML = 40000
RENAME = {
    "Futura CondensedLight": "MCMAT Condensed Light",
    "Futura Condensed": "MCMAT Condensed",
}


class OutlineRecorder(BasePen):
    def __init__(self, glyph_set):
        super().__init__(glyph_set)  # composite glyphs (accents, Arabic) need the glyph set
        self.contours = []

    def _moveTo(self, p):
        self.contours.append({"start": p, "segs": []})

    def _lineTo(self, p):
        self.contours[-1]["segs"].append(("L", p))

    def _qCurveToOne(self, c, p):
        self.contours[-1]["segs"].append(("Q", c, p))

    def _curveToOne(self, c1, c2, p):
        raise ValueError("cubic curve after Cu2Qu")


def nbits(vals):
    def bl(v):
        return (v.bit_length() + 1) if v >= 0 else ((-v - 1).bit_length() + 1)
    return max([1] + [bl(v) for v in vals])


def parse_base_contours(shape_el):
    contours = []
    cur = (0, 0)
    current = None
    for rec in shape_el.find("shapeRecords"):
        t = rec.get("type")
        if t == "StyleChangeRecord":
            if rec.get("stateMoveTo") == "true":
                cur = (int(rec.get("moveDeltaX")), int(rec.get("moveDeltaY")))
                current = [cur]
                contours.append(current)
        elif t == "StraightEdgeRecord":
            if rec.get("generalLineFlag") == "true":
                cur = (cur[0] + int(rec.get("deltaX")), cur[1] + int(rec.get("deltaY")))
            elif rec.get("vertLineFlag") == "true":
                cur = (cur[0], cur[1] + int(rec.get("deltaY")))
            else:
                cur = (cur[0] + int(rec.get("deltaX")), cur[1])
            if current is not None:
                current.append(cur)
        elif t == "CurvedEdgeRecord":
            ctrl = (cur[0] + int(rec.get("controlDeltaX")), cur[1] + int(rec.get("controlDeltaY")))
            cur = (ctrl[0] + int(rec.get("anchorDeltaX")), ctrl[1] + int(rec.get("anchorDeltaY")))
            if current is not None:
                current.append(cur)
    return contours


def shoelace(pts):
    s = 0
    for i in range(len(pts)):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % len(pts)]
        s += x1 * y2 - x2 * y1
    return s / 2.0


def quant(p, scale):
    return (round(p[0] * scale), round(-p[1] * scale))


def to_int_contours(rec, scale):
    out = []
    for c in rec.contours:
        start = quant(c["start"], scale)
        cur = start
        segs = []
        for s in c["segs"]:
            if s[0] == "L":
                p = quant(s[1], scale)
                if p == cur:
                    continue
                segs.append(("L", p))
            else:
                ctrl = quant(s[1], scale)
                p = quant(s[2], scale)
                if p == cur and ctrl == cur:
                    continue
                segs.append(("Q", ctrl, p))
            cur = p
        if cur != start:
            segs.append(("L", start))
        if segs:
            out.append((start, segs))
    return out


def contour_points(start, segs):
    return [start] + [s[-1] for s in segs][:-1]


def reverse_contour(start, segs):
    pts = [start] + [s[-1] for s in segs]
    n = len(segs)
    new_segs = []
    for i in range(n - 1, -1, -1):
        seg = segs[i]
        prev = pts[i]
        if seg[0] == "L":
            new_segs.append(("L", prev))
        else:
            new_segs.append(("Q", seg[1], prev))
    return pts[n], new_segs


def outer_sign(contours):
    big = max(contours, key=lambda c: abs(shoelace(contour_points(*c))))
    return 1 if shoelace(contour_points(*big)) > 0 else -1


def build_shape(contours):
    shape = ET.Element("item", type="SHAPE", numFillBits="1", numLineBits="0")
    recs = ET.SubElement(shape, "shapeRecords")
    if not contours:
        ET.SubElement(recs, "item", type="StyleChangeRecord", fillStyle0="1",
                      stateFillStyle0="true", stateFillStyle1="false",
                      stateLineStyle="false", stateMoveTo="false", stateNewStyles="false")
        ET.SubElement(recs, "item", type="EndShapeRecord", endOfShape="0")
        return shape
    first = True
    for start, segs in contours:
        ET.SubElement(recs, "item", type="StyleChangeRecord", fillStyle0="1",
                      moveBits=str(nbits([start[0], start[1]])),
                      moveDeltaX=str(start[0]), moveDeltaY=str(start[1]),
                      stateFillStyle0="true" if first else "false",
                      stateFillStyle1="false", stateLineStyle="false",
                      stateMoveTo="true", stateNewStyles="false")
        first = False
        cur = start
        for s in segs:
            if s[0] == "L":
                p = s[1]
                dx, dy = p[0] - cur[0], p[1] - cur[1]
                if dx and dy:
                    ET.SubElement(recs, "item", type="StraightEdgeRecord",
                                  deltaX=str(dx), deltaY=str(dy), generalLineFlag="true",
                                  numBits=str(nbits([dx, dy])))
                elif dx == 0:
                    ET.SubElement(recs, "item", type="StraightEdgeRecord",
                                  deltaY=str(dy), generalLineFlag="false",
                                  numBits=str(nbits([dy])), vertLineFlag="true")
                else:
                    ET.SubElement(recs, "item", type="StraightEdgeRecord",
                                  deltaX=str(dx), generalLineFlag="false",
                                  numBits=str(nbits([dx])), vertLineFlag="false")
                cur = p
            else:
                ctrl, p = s[1], s[2]
                cdx, cdy = ctrl[0] - cur[0], ctrl[1] - cur[1]
                adx, ady = p[0] - ctrl[0], p[1] - ctrl[1]
                ET.SubElement(recs, "item", type="CurvedEdgeRecord",
                              controlDeltaX=str(cdx), controlDeltaY=str(cdy),
                              anchorDeltaX=str(adx), anchorDeltaY=str(ady),
                              numBits=str(nbits([cdx, cdy, adx, ady])))
                cur = p
    ET.SubElement(recs, "item", type="EndShapeRecord", endOfShape="0")
    return shape


def build_rect(contours):
    if not contours:
        return ET.Element("item", type="RECT", Xmax="0", Xmin="1073741823",
                          Ymax="0", Ymin="1073741823", nbits="31")
    xs, ys = [], []
    for start, segs in contours:
        for p in contour_points(start, segs):
            xs.append(p[0]); ys.append(p[1])
        for s in segs:
            if s[0] == "Q":
                xs.append(s[1][0]); ys.append(s[1][1])
    xmin, xmax, ymin, ymax = min(xs), max(xs), min(ys), max(ys)
    return ET.Element("item", type="RECT", Xmax=str(xmax), Xmin=str(xmin),
                      Ymax=str(ymax), Ymin=str(ymin),
                      nbits=str(nbits([xmin, xmax, ymin, ymax])))


def run_ffdec(args):
    r = subprocess.run([FFDEC] + args, capture_output=True, text=True)
    if r.returncode != 0:
        raise SystemExit(f"FFDec failed ({args[0]}): {r.stdout}\n{r.stderr}")


def add_glyphs(font_el, font_files, chars):
    """Adds the glyphs of chars that the font does not have yet. The first font file that has
    a character supplies it."""
    gst = font_el.find("glyphShapeTable")
    cdt = font_el.find("codeTable")
    adt = font_el.find("fontAdvanceTable")
    bdt = font_el.find("fontBoundsTable")
    entries = {}
    for i, code in enumerate(int(x.text) for x in cdt):
        entries[code] = (list(gst)[i], [x.text for x in adt][i], list(bdt)[i])
    base_sign = None
    for probe in (ord("O"), ord("o"), ord("H")):
        if probe in entries:
            ref = parse_base_contours(entries[probe][0])
            if ref:
                base_sign = 1 if shoelace(max(ref, key=lambda p: abs(shoelace(p)))) > 0 else -1
                break
    added = 0
    too_big = []
    pending = [ch for ch in chars if ord(ch) not in entries]
    for path, upem, cmap, gs, hmtx, scale in font_files:
        still = []
        for ch in pending:
            cp = ord(ch)
            name = cmap.get(cp)
            if name is None:
                still.append(ch)
                continue
            rec = OutlineRecorder(gs)
            gs[name].draw(Cu2QuPen(rec, max_err=max(1.0, upem / 1000.0)))
            contours = to_int_contours(rec, scale)
            if contours and base_sign is not None and outer_sign(contours) != base_sign:
                contours = [reverse_contour(s, g) for s, g in contours]
            shape = build_shape(contours)
            if len(ET.tostring(shape)) > MAX_SHAPE_XML:
                # The writer keeps 16-bit offsets in some tags: a glyph this big (Arabic
                # ligatures such as U+FDFD) would overflow it. It stays out of the font.
                still.append(ch)
                too_big.append(ch)
                continue
            adv = str(round(hmtx[name][0] * scale))
            entries[cp] = (shape, adv, build_rect(contours))
            added += 1
        pending = still
    codes = sorted(entries)
    gst[:] = [entries[c][0] for c in codes]
    cdt[:] = [ET.Element("item") for _ in codes]
    for el, c in zip(cdt, codes):
        el.text = str(c)
    adt[:] = [ET.Element("item") for _ in codes]
    for el, c in zip(adt, codes):
        el.text = entries[c][1]
    bdt[:] = [entries[c][2] for c in codes]
    if too_big:
        print("left out (glyph too big for the writer):", " ".join(f"U+{ord(c):04X}" for c in too_big))
    return added, len(pending), len(codes)


def add_exports(root, targets, exports):
    """Adds one ExportAssetsTag per font id, before ShowFrame. Medium uses the second
    'Futura Condensed' (the bold one takes the first)."""
    parent = None
    for par in root.iter():
        for child in list(par):
            if child.get("type") == "ShowFrameTag":
                parent, show = par, child
    if parent is None:
        raise SystemExit("ShowFrame not found")
    ids = {}
    seen_condensed = 0
    for el, old in targets:
        if RENAME[old] == "MCMAT Condensed":
            seen_condensed += 1
            ids[("MCMAT Condensed", seen_condensed)] = el.get("fontID")
        else:
            ids[("MCMAT Condensed Light", 1)] = el.get("fontID")
    pairs = [
        (ids[("MCMAT Condensed Light", 1)], exports["MCMAT Condensed Light"][0]),
        (ids[("MCMAT Condensed Light", 1)], exports["MCMAT Condensed Light"][1]),
        (ids[("MCMAT Condensed", 1)], exports["MCMAT Condensed"][0]),
        (ids[("MCMAT Condensed", 1)], exports["MCMAT Condensed"][1]),
        (ids[("MCMAT Condensed", 2)], "$EverywhereMediumFont"),
    ]
    idx = list(parent).index(show)
    for font_id, name in pairs:
        tag = ET.Element("item", type="ExportAssetsTag", forceWriteAsLong="true")
        tags = ET.SubElement(tag, "tags")
        ET.SubElement(tags, "item").text = font_id
        names = ET.SubElement(tag, "names")
        ET.SubElement(names, "item").text = name
        parent.insert(idx, tag)
        idx += 1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--base-xml", required=True, help="fonts_en.swf exported with FFDec -swf2xml")
    ap.add_argument("--font", action="append", required=True, help="TTF/OTF; the first one that has a character wins")
    ap.add_argument("--charlist", required=True)
    ap.add_argument("--out", required=True, help="SWF to write")
    args = ap.parse_args()

    tree = ET.parse(args.base_xml)
    root = tree.getroot()
    targets = []
    for it in root.iter("item"):
        if it.get("type") == "DefineFont3Tag":
            name = it.get("fontName", "").replace("\\u0000", "").rstrip("\x00")
            if name in RENAME:
                targets.append((it, name))
    if not targets:
        raise SystemExit("no Futura Condensed font in the base SWF")

    font_files = []
    for path in args.font:
        font = TTFont(path)
        upem = font["head"].unitsPerEm
        font_files.append((path, upem, font.getBestCmap(), font.getGlyphSet(), font["hmtx"].metrics, EM_TWIPS / upem))
    with open(args.charlist, encoding="utf-8") as f:
        chars = sorted({ch for ch in f.read() if ch not in "\r\n"})

    for el, old in targets:
        added, missing, total = add_glyphs(el, font_files, chars)
        el.set("fontName", RENAME[old])
        # Flash reads the name from the DefineFontName tag of the same font id, not from the
        # font tag: without this the new name does not resolve and the game falls back to Futura.
        for name_tag in root.iter("item"):
            if name_tag.get("type") == "DefineFontNameTag" and name_tag.get("fontId") == el.get("fontID"):
                name_tag.set("fontName", RENAME[old])
        # The base uses 16-bit glyph offsets; the new shapes do not fit in them.
        el.set("fontFlagsWideOffsets", "true")
        print(f"{RENAME[old]}: glyphs {total}, added {added}, not in any font {missing}")
        font_el = el
        hhea = TTFont(args.font[0])["hhea"]
        scale = EM_TWIPS / TTFont(args.font[0])["head"].unitsPerEm
        font_el.set("fontAscent", str(round(hhea.ascent * scale)))
        font_el.set("fontDescent", str(round(-hhea.descent * scale)))
        font_el.set("fontLeading", str(round(hhea.lineGap * scale)))

    # The DAT font works because its fontlib exports each font under the symbol name the game
    # looks up ($EverywhereFont, $DialogueFont, ...). Same here: the three fonts are exported
    # under those names, in addition to the fontconfig lines.
    exports = {
        "MCMAT Condensed Light": ["$EverywhereFont", "$DialogueFont"],
        "MCMAT Condensed": ["$EverywhereBoldFont", "$StartMenuFont"],
    }
    add_exports(root, targets, exports)

    out_dir = os.path.dirname(os.path.abspath(args.out))
    os.makedirs(out_dir, exist_ok=True)
    out_xml = os.path.splitext(args.out)[0] + ".xml"
    tree.write(out_xml, encoding="UTF-8", xml_declaration=True)
    if os.path.exists(args.out):
        os.remove(args.out)
    run_ffdec(["-xml2swf", out_xml, args.out])
    print(f"written: {args.out} ({os.path.getsize(args.out) / 1024:.0f} KB)")


if __name__ == "__main__":
    main()
