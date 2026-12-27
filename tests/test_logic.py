#!/usr/bin/env python3
"""
Verification & Preview Suite for ARNOTES (fx-CG50)
1. Parses src/font_ar.h directly and verifies glyph coverage & bitmap integrity.
2. Unit-tests Arabic shaping, Lam-Alef ligatures, diacritic transparency,
   BiDi RTL/LTR reordering, bracket mirroring, word wrapping, heading extraction,
   and case-insensitive ASCII search (exact mirror of src/arabic.c & src/viewer.c).
3. Renders tests/preview_reader.png (396x224) and tests/preview_headings.png (396x224)
   using the exact 12x16 bitmaps from src/font_ar.h and dark-theme colors from src/config.h.
"""

from pathlib import Path
import re
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parent.parent
FONT_H = ROOT / "src" / "font_ar.h"
SAMPLE_TXT = ROOT / "sample" / "test_ar.txt"
OUT_READER = ROOT / "tests" / "preview_reader.png"
OUT_HEADINGS = ROOT / "tests" / "preview_headings.png"

SCREEN_W, SCREEN_H = 396, 224
TOP_BAR_H, BOT_BAR_H = 20, 18
VIEW_TOP, VIEW_BOTTOM = 22, 204
VIEW_H = VIEW_BOTTOM - VIEW_TOP
LINE_H = 18
MARGIN_L, MARGIN_R = 6, 10
TEXT_W = SCREEN_W - MARGIN_L - MARGIN_R
CELL_W, CELL_H = 12, 16


def c_rgb(r: int, g: int, b: int) -> tuple[int, int, int]:
    """Convert 5-bit RGB565 C_RGB(r,g,b) components to 8-bit RGB for PNG preview."""
    return (r * 255 // 31, g * 255 // 31, b * 255 // 31)


COL_BG         = c_rgb(2, 3, 5)
COL_BG_BAR     = c_rgb(5, 7, 11)
COL_BG_SEL     = c_rgb(6, 12, 22)
COL_BORDER     = c_rgb(10, 13, 18)
COL_TEXT       = c_rgb(30, 30, 31)
COL_TEXT_DIM   = c_rgb(18, 20, 23)
COL_H1         = c_rgb(31, 25, 8)
COL_H2         = c_rgb(10, 27, 31)
COL_H3         = c_rgb(13, 29, 17)
COL_BULLET     = c_rgb(31, 20, 7)
COL_SCROLL_TRK = c_rgb(6, 8, 12)
COL_SCROLL_THB = c_rgb(14, 18, 24)


def parse_font_header(path: Path) -> tuple[dict[int, tuple[int, list[int]]], tuple[int, list[int]]]:
    text = path.read_text(encoding="utf-8")

    def parse_array(name: str, expected: int) -> list[tuple[int, list[int]]]:
        m = re.search(rf"static const ar_glyph_t {name}\[{expected}\]\s*=\s*\{{(.*?)\}};", text, re.S)
        assert m, f"Array {name}[{expected}] not found in {path}"
        entries = re.findall(r"\{\s*(\d+)\s*,\s*\{\s*([^}]+)\}\s*\}", m.group(1))
        assert len(entries) == expected, f"Expected {expected} entries in {name}, got {len(entries)}"
        out = []
        for w_s, rows_s in entries:
            rows = [int(x.strip(), 16) for x in rows_s.split(",")]
            assert len(rows) == CELL_H, f"Expected {CELL_H} rows, got {len(rows)}"
            out.append((int(w_s), rows))
        return out

    glyphs: dict[int, tuple[int, list[int]]] = {}
    for i, g in enumerate(parse_array("font_ascii", 95)):
        glyphs[0x0020 + i] = g
    for i, g in enumerate(parse_array("font_ar_digits", 10)):
        glyphs[0x0660 + i] = g
    for i, g in enumerate(parse_array("font_ar_pfb", 144)):
        glyphs[0xFE70 + i] = g

    me = re.search(r"static const ar_extra_glyph_t font_extras\[(\d+)\]\s*=\s*\{(.*?)\};", text, re.S)
    assert me, "font_extras not found"
    for cp_s, w_s, rows_s in re.findall(r"\{\s*(0x[0-9A-Fa-f]+)\s*,\s*\{\s*(\d+)\s*,\s*\{\s*([^}]+)\}\s*\}\s*\}", me.group(2)):
        glyphs[int(cp_s, 16)] = (int(w_s), [int(x.strip(), 16) for x in rows_s.split(",")])

    mf = re.search(r"static const ar_glyph_t font_fallback\s*=\s*\{\s*(\d+)\s*,\s*\{\s*([^}]+)\}\s*\};", text, re.S)
    assert mf, "font_fallback not found"
    fallback = (int(mf.group(1)), [int(x.strip(), 16) for x in mf.group(2).split(",")])
    return glyphs, fallback


# ---------- Mirror of src/arabic.c ----------

AR_FORMS = {
    0x0621: (0xFE80, 0, 0, 0),
    0x0622: (0xFE81, 0xFE82, 0, 0),
    0x0623: (0xFE83, 0xFE84, 0, 0),
    0x0624: (0xFE85, 0xFE86, 0, 0),
    0x0625: (0xFE87, 0xFE88, 0, 0),
    0x0626: (0xFE89, 0xFE8A, 0xFE8B, 0xFE8C),
    0x0627: (0xFE8D, 0xFE8E, 0, 0),
    0x0628: (0xFE8F, 0xFE90, 0xFE91, 0xFE92),
    0x0629: (0xFE93, 0xFE94, 0, 0),
    0x062A: (0xFE95, 0xFE96, 0xFE97, 0xFE98),
    0x062B: (0xFE99, 0xFE9A, 0xFE9B, 0xFE9C),
    0x062C: (0xFE9D, 0xFE9E, 0xFE9F, 0xFEA0),
    0x062D: (0xFEA1, 0xFEA2, 0xFEA3, 0xFEA4),
    0x062E: (0xFEA5, 0xFEA6, 0xFEA7, 0xFEA8),
    0x062F: (0xFEA9, 0xFEAA, 0, 0),
    0x0630: (0xFEAB, 0xFEAC, 0, 0),
    0x0631: (0xFEAD, 0xFEAE, 0, 0),
    0x0632: (0xFEAF, 0xFEB0, 0, 0),
    0x0633: (0xFEB1, 0xFEB2, 0xFEB3, 0xFEB4),
    0x0634: (0xFEB5, 0xFEB6, 0xFEB7, 0xFEB8),
    0x0635: (0xFEB9, 0xFEBA, 0xFEBB, 0xFEBC),
    0x0636: (0xFEBD, 0xFEBE, 0xFEBF, 0xFEC0),
    0x0637: (0xFEC1, 0xFEC2, 0xFEC3, 0xFEC4),
    0x0638: (0xFEC5, 0xFEC6, 0xFEC7, 0xFEC8),
    0x0639: (0xFEC9, 0xFECA, 0xFECB, 0xFECC),
    0x063A: (0xFECD, 0xFECE, 0xFECF, 0xFED0),
    0x0640: (0x0640, 0x0640, 0x0640, 0x0640),
    0x0641: (0xFED1, 0xFED2, 0xFED3, 0xFED4),
    0x0642: (0xFED5, 0xFED6, 0xFED7, 0xFED8),
    0x0643: (0xFED9, 0xFEDA, 0xFEDB, 0xFEDC),
    0x0644: (0xFEDD, 0xFEDE, 0xFEDF, 0xFEE0),
    0x0645: (0xFEE1, 0xFEE2, 0xFEE3, 0xFEE4),
    0x0646: (0xFEE5, 0xFEE6, 0xFEE7, 0xFEE8),
    0x0647: (0xFEE9, 0xFEEA, 0xFEEB, 0xFEEC),
    0x0648: (0xFEED, 0xFEEE, 0, 0),
    0x0649: (0xFEEF, 0xFEF0, 0, 0),
    0x064A: (0xFEF1, 0xFEF2, 0xFEF3, 0xFEF4),
}

MIRROR = {
    ord("("): ord(")"), ord(")"): ord("("),
    ord("["): ord("]"), ord("]"): ord("["),
    ord("{"): ord("}"), ord("}"): ord("{"),
    ord("<"): ord(">"), ord(">"): ord("<"),
    0x00AB: 0x00BB, 0x00BB: 0x00AB,
}


def is_diacritic(cp: int) -> bool:
    return (
        0x0610 <= cp <= 0x061A
        or 0x064B <= cp <= 0x065F
        or cp == 0x0670
        or 0x06D6 <= cp <= 0x06ED
        or cp in (0x200E, 0x200F, 0xFEFF)
    )


def shape_line(text: str) -> list[int]:
    cps = [ord(ch) for ch in text if not is_diacritic(ord(ch)) and ch not in "\r\n"]
    out: list[int] = []
    prev_joins_left = False
    k = 0
    while k < len(cps):
        cur = cps[k]
        if cur == 0x0644 and k + 1 < len(cps):
            nxt = 0x0627 if cps[k + 1] == 0x0671 else cps[k + 1]
            lig_map = {
                0x0622: (0xFEF5, 0xFEF6),
                0x0623: (0xFEF7, 0xFEF8),
                0x0625: (0xFEF9, 0xFEFA),
                0x0627: (0xFEFB, 0xFEFC),
            }
            if nxt in lig_map:
                out.append(lig_map[nxt][1 if prev_joins_left else 0])
                prev_joins_left = False
                k += 2
                continue
        key = 0x0627 if cur == 0x0671 else cur
        if key in AR_FORMS:
            iso, fin, ini, med = AR_FORMS[key]
            nxt_key = (0x0627 if cps[k + 1] == 0x0671 else cps[k + 1]) if k + 1 < len(cps) else 0
            nxt_jr = nxt_key in AR_FORMS and (AR_FORMS[nxt_key][1] != 0 or AR_FORMS[nxt_key][3] != 0)
            jp = prev_joins_left and (fin != 0 or med != 0)
            jn = nxt_jr and (ini != 0 or med != 0)
            if jp and jn and med:
                out.append(med)
            elif jp and fin:
                out.append(fin)
            elif jn and ini:
                out.append(ini)
            else:
                out.append(iso)
            prev_joins_left = (ini != 0 or med != 0)
        else:
            out.append(cur)
            prev_joins_left = False
        k += 1
    return out


def glyph_cls(cp: int) -> int:
    if (0x0621 <= cp <= 0x064A) or cp == 0x0671 or (0xFE70 <= cp <= 0xFEFE) or cp in (0x060C, 0x061B, 0x061F):
        return 2  # RTL
    if (ord("A") <= cp <= ord("Z")) or (ord("a") <= cp <= ord("z")) or (ord("0") <= cp <= ord("9")) or (0x0660 <= cp <= 0x0669):
        return 1  # LTR
    return 0  # NEU


def is_ar_punct(cp: int) -> bool:
    return cp in (0x060C, 0x061B, 0x061F)


def reorder_visual(shaped: list[int], force_ltr: int = 0) -> tuple[list[int], bool]:
    if not shaped or force_ltr == 1:
        return list(shaped), False
    has_ar = any(glyph_cls(c) == 2 for c in shaped)
    if not has_ar and force_ltr != 2:
        return list(shaped), False

    g = list(shaped)
    cls = [glyph_cls(c) for c in g]
    keep_ltr_brk = [False] * len(g)

    for i, open_cp in enumerate(g):
        close_cp = {ord("["): ord("]"), ord("("): ord(")"), ord("{"): ord("}")}.get(open_cp, 0)
        if not close_cp:
            continue
        match = -1
        has_ltr = False
        has_rtl = False
        for j in range(i + 1, len(g)):
            if g[j] == close_cp:
                match = j
                break
            if g[j] == open_cp:
                break
            if cls[j] == 1:
                has_ltr = True
            elif cls[j] == 2:
                has_rtl = True
        if match > i + 1 and has_ltr and not has_rtl:
            for k in range(i, match + 1):
                cls[k] = 1
                keep_ltr_brk[k] = True

    for i, cp in enumerate(g):
        if keep_ltr_brk[i]:
            continue
        if cp in MIRROR:
            pl = i > 0 and cls[i - 1] == 1
            nl = i + 1 < len(g) and cls[i + 1] == 1
            if not (pl and nl):
                g[i] = MIRROR[cp]

    for i in range(len(g)):
        if cls[i] != 0 or is_ar_punct(g[i]):
            continue
        l = i - 1
        while l >= 0 and cls[l] == 0 and not is_ar_punct(g[l]):
            l -= 1
        r = i + 1
        while r < len(g) and cls[r] == 0 and not is_ar_punct(g[r]):
            r += 1
        if l >= 0 and r < len(g) and cls[l] == 1 and cls[r] == 1:
            if g[i] in (ord("("), ord(")"), ord("["), ord("]"), ord("{"), ord("}"), 0x00AB, 0x00BB):
                if g[i] in (ord("("), ord(")")) and ((i > 0 and cls[i - 1] == 1) or (i + 1 < len(g) and cls[i + 1] == 1)):
                    cls[i] = 1
            else:
                cls[i] = 1

    g.reverse()
    cls.reverse()

    i = 0
    while i < len(g):
        if cls[i] == 1:
            j = i
            while j < len(g) and cls[j] == 1:
                j += 1
            g[i:j] = g[i:j][::-1]
            i = j
        else:
            i += 1
    return g, True


def measure(text: str, glyphs, fallback) -> int:
    return sum(glyphs.get(cp, fallback)[0] for cp in shape_line(text))


def find_wrap_len(text: str, max_px: int, glyphs, fallback) -> int:
    if not text:
        return 0
    if measure(text, glyphs, fallback) <= max_px:
        return len(text)
    last_sp = 0
    last_fit = 0
    for i in range(len(text)):
        nxt = i + 1
        if not is_diacritic(ord(text[i])):
            if measure(text[:nxt], glyphs, fallback) > max_px:
                return last_sp if last_sp > 0 else (last_fit if last_fit > 0 else nxt)
        last_fit = nxt
        if text[i] in (" ", "\t"):
            last_sp = nxt
    return len(text)


# ---------- Minimal PNG Canvas ----------

class Canvas:
    def __init__(self, w: int, h: int, bg: tuple[int, int, int]):
        self.w = w
        self.h = h
        self.buf = bytearray(bg * (w * h))

    def put_px(self, x: int, y: int, c: tuple[int, int, int]) -> None:
        if 0 <= x < self.w and 0 <= y < self.h:
            i = (y * self.w + x) * 3
            self.buf[i], self.buf[i + 1], self.buf[i + 2] = c

    def rect(self, x0: int, y0: int, x1: int, y1: int, c: tuple[int, int, int]) -> None:
        for y in range(max(0, y0), min(self.h, y1 + 1)):
            for x in range(max(0, x0), min(self.w, x1 + 1)):
                self.put_px(x, y, c)

    def draw_glyph(self, x: int, y: int, cp: int, c: tuple[int, int, int], glyphs, fallback, ct=0, cb=None) -> int:
        if cb is None:
            cb = self.h
        w, rows = glyphs.get(cp, fallback)
        for ry in range(CELL_H):
            py = y + ry
            if py < ct or py >= cb:
                continue
            bits = rows[ry]
            if not bits:
                continue
            for rx in range(w):
                if bits & (1 << (CELL_W - 1 - rx)):
                    self.put_px(x + rx, py, c)
        return w

    def draw_ascii(self, x: int, y: int, s: str, c: tuple[int, int, int], glyphs, fallback) -> int:
        for ch in s:
            x += self.draw_glyph(x, y, ord(ch), c, glyphs, fallback)
        return x

    def measure_ascii(self, s: str, glyphs, fallback) -> int:
        return sum(glyphs.get(ord(ch), fallback)[0] for ch in s)

    def draw_text_box(self, x_left: int, x_right: int, y: int, text: str, c: tuple[int, int, int], glyphs, fallback, ct=VIEW_TOP, cb=VIEW_BOTTOM, force_ltr: int = 0) -> None:
        shaped = shape_line(text)
        vis, is_rtl = reorder_visual(shaped, force_ltr=force_ltr)
        total_w = sum(glyphs.get(cp, fallback)[0] for cp in vis)
        x = (x_right - total_w) if is_rtl else x_left
        for cp in vis:
            w = glyphs.get(cp, fallback)[0]
            if x >= x_left - CELL_W and x < x_right:
                self.draw_glyph(x, y, cp, c, glyphs, fallback, ct, cb)
            x += w
            if x >= x_right:
                break

    def draw_topbar(self, left: str, right: str, glyphs, fallback) -> None:
        self.rect(0, 0, SCREEN_W - 1, TOP_BAR_H - 1, COL_BG_BAR)
        self.rect(0, TOP_BAR_H - 1, SCREEN_W - 1, TOP_BAR_H - 1, COL_BORDER)
        rw = self.measure_ascii(right, glyphs, fallback)
        if rw:
            self.draw_ascii(SCREEN_W - 6 - rw, 2, right, COL_H2, glyphs, fallback)
        self.draw_ascii(6, 2, left, COL_H1, glyphs, fallback)

    def draw_fkeybar(self, labels: list[str], glyphs, fallback) -> None:
        y0 = SCREEN_H - BOT_BAR_H
        cw = SCREEN_W // 6
        self.rect(0, y0, SCREEN_W - 1, SCREEN_H - 1, COL_BG_BAR)
        self.rect(0, y0, SCREEN_W - 1, y0, COL_BORDER)
        for i, lbl in enumerate(labels):
            x0 = i * cw
            x1 = (SCREEN_W - 1) if i == 5 else (x0 + cw - 1)
            if i > 0:
                self.rect(x0, y0 + 2, x0, SCREEN_H - 2, COL_BORDER)
            if lbl:
                lw = self.measure_ascii(lbl, glyphs, fallback)
                self.draw_ascii(x0 + (x1 - x0 + 1 - lw) // 2, y0 + 1, lbl, COL_TEXT, glyphs, fallback)

    def save_png(self, path: Path) -> None:
        raw = bytearray()
        stride = self.w * 3
        for y in range(self.h):
            raw.append(0)
            raw.extend(self.buf[y * stride : (y + 1) * stride])

        def chunk(t: bytes, d: bytes) -> bytes:
            return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

        ihdr = struct.pack(">IIBBBBB", self.w, self.h, 8, 2, 0, 0, 0)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


def run_tests() -> int:
    glyphs, fallback = parse_font_header(FONT_H)
    print(f"[PASS] Parsed {len(glyphs)} glyphs from src/font_ar.h")

    # 1. Verify required ranges exist and non-space glyphs have ink
    for cp in range(0x21, 0x7F):
        assert cp in glyphs and any(glyphs[cp][1]), f"Blank ASCII glyph U+{cp:04X}"
    for cp in range(0x0660, 0x066A):
        assert cp in glyphs and any(glyphs[cp][1]), f"Blank Arabic digit U+{cp:04X}"
    for cp in range(0xFE70, 0xFEFF):
        assert cp in glyphs, f"Missing PFB U+{cp:04X}"
    non_empty_pfb = sum(1 for cp in range(0xFE70, 0xFF00) if any(glyphs[cp][1]))
    assert non_empty_pfb >= 140, f"Too few non-empty PFB glyphs: {non_empty_pfb}"
    print(f"[PASS] Font coverage verified (94/94 visible ASCII, 10/10 Arabic digits, {non_empty_pfb}/144 PFB)")

    # 2. Verify Lam-Alef ligatures (isolated & final)
    assert shape_line("لا") == [0xFEFB]
    assert shape_line("لأ") == [0xFEF7]
    assert shape_line("لإ") == [0xFEF9]
    assert shape_line("لآ") == [0xFEF5]
    assert shape_line("بلا") == [0xFE91, 0xFEFC]  # Beh init + Lam-Alef final
    assert shape_line("إلا") == [0xFE87, 0xFEFB]  # Alef Hamza Below iso + Lam-Alef iso
    print("[PASS] Lam-Alef ligatures (isolated & final) verified")

    # 3. Verify diacritic-transparent shaping
    assert shape_line("العِلْمُ") == shape_line("العلم")
    assert shape_line("بِسْمِ") == shape_line("بسم")
    print("[PASS] Diacritic-transparent Arabic joining verified")

    # 4. Verify BiDi RTL/LTR ordering & bracket mirroring
    vis, is_rtl = reorder_visual(shape_line("تطبيق ARNOTES على fx-CG50"))
    assert is_rtl
    vis_ascii = "".join(chr(c) for c in vis if c < 0x80)
    assert "ARNOTES" in vis_ascii and "fx-CG50" in vis_ascii
    # In RTL, first word in logical order ("ARNOTES") is to the RIGHT of later word ("fx-CG50")
    assert vis_ascii.index("fx-CG50") < vis_ascii.index("ARNOTES"), f"Wrong BiDi order: {vis_ascii!r}"

    vis_num, is_rtl_num = reorder_visual(shape_line("التاريخ: 2026-12-27"))
    assert is_rtl_num
    assert "2026-12-27" in "".join(chr(c) for c in vis_num if c < 0x80)

    vis_brk, _ = reorder_visual(shape_line("(مثال)"))
    assert vis_brk[0] == ord("(") and vis_brk[-1] == ord(")"), f"Bracket mirroring failed: {vis_brk}"

    vis_tag, _ = reorder_visual(shape_line("[CH1] ملخص"))
    vis_tag_ascii = "".join(chr(c) for c in vis_tag if c < 0x80).strip()
    assert vis_tag_ascii == "[CH1]", f"Expected [CH1], got {vis_tag_ascii!r}"
    print("[PASS] BiDi RTL/LTR reordering, [CH1] tags, math/date preservation, and bracket mirroring verified")

    # 5. Parse sample/test_ar.txt and wrap + extract headings + search
    sample = SAMPLE_TXT.read_text(encoding="utf-8")
    wrapped_lines = []
    headings = []
    for raw in sample.split("\n"):
        s = raw.rstrip(" ")
        lead = len(s) - len(s.lstrip(" "))
        flags = 0
        indent = 0
        content = s
        if lead < len(s) and s[lead] == "#":
            hashes = 0
            while lead + hashes < len(s) and s[lead + hashes] == "#":
                hashes += 1
            lvl = min(3, hashes)
            flags = lvl
            content = s[lead + hashes:].lstrip(" ")
            headings.append((len(wrapped_lines), lvl, content))
        elif s[lead:].startswith("- "):
            flags = 10
            indent = 14
            content = s[lead + 2:]
        elif s[lead:].startswith("•"):
            flags = 10
            indent = 14
            content = s[lead + 1:].lstrip(" ")

        para_rtl = any(glyph_cls(ord(ch)) == 2 for ch in content)

        if not content:
            wrapped_lines.append((flags, indent, "", True, para_rtl))
        else:
            sub = 0
            first = True
            while sub < len(content):
                take = find_wrap_len(content[sub:], TEXT_W - indent, glyphs, fallback)
                chunk = content[sub:sub + take].rstrip(" ")
                wrapped_lines.append((flags, indent, chunk, first, para_rtl))
                sub += take
                while sub < len(content) and content[sub] == " ":
                    sub += 1
                first = False

    assert len(headings) == 8, f"Expected 8 headings, got {len(headings)}"
    # Verify case-insensitive search for ASCII tag & number
    matches_ch2 = [i for i, (_, _, t, _, _) in enumerate(wrapped_lines) if "ch2" in t.lower()]
    matches_981 = [i for i, (_, _, t, _, _) in enumerate(wrapped_lines) if "9.81" in t.lower()]
    assert len(matches_ch2) >= 1 and len(matches_981) >= 1
    print(f"[PASS] Sample wrapped to {len(wrapped_lines)} visual lines, {len(headings)} headings, search OK")

    # 6. Render reader preview (396x224)
    cv = Canvas(SCREEN_W, SCREEN_H, COL_BG)
    cv.draw_topbar("test_ar.txt", "0%", glyphs, fallback)
    for idx in range(min(10, len(wrapped_lines))):
        flags, indent, text, first, para_rtl = wrapped_lines[idx]
        y = VIEW_TOP + idx * LINE_H
        col = COL_H1 if flags == 1 else (COL_H2 if flags == 2 else (COL_H3 if flags == 3 else COL_TEXT))
        if flags in (1, 2, 3):
            cv.rect(SCREEN_W - 9, y + 2, SCREEN_W - 8, y + LINE_H - 3, col)
            if flags == 1 and first:
                cv.rect(MARGIN_L, y + LINE_H - 1, SCREEN_W - MARGIN_R - 2, y + LINE_H - 1, COL_BORDER)
        if flags == 10 and first:
            cv.draw_glyph(SCREEN_W - MARGIN_R - 8, y + 1, 0x2022, COL_BULLET, glyphs, fallback, VIEW_TOP, VIEW_BOTTOM)
        if text:
            draw_indent = indent + (6 if flags in (1, 2, 3) else 0)
            dir_mode = 2 if para_rtl else 0
            cv.draw_text_box(MARGIN_L + draw_indent, SCREEN_W - MARGIN_R - draw_indent, y + 1, text, col, glyphs, fallback, force_ltr=dir_mode)
    # Scrollbar
    cv.rect(SCREEN_W - 5, VIEW_TOP, SCREEN_W - 3, VIEW_BOTTOM - 1, COL_SCROLL_TRK)
    cv.rect(SCREEN_W - 5, VIEW_TOP, SCREEN_W - 3, VIEW_TOP + 34, COL_SCROLL_THB)
    cv.draw_fkeybar(["PgUp", "PgDn", "Head", "Find", "", "Exit"], glyphs, fallback)
    cv.save_png(OUT_READER)

    # 7. Render headings menu preview (396x224)
    cv2 = Canvas(SCREEN_W, SCREEN_H, COL_BG)
    cv2.draw_topbar("Jump to Heading", f"2/{len(headings)}", glyphs, fallback)
    for r, (_, lvl, htxt) in enumerate(headings):
        y = VIEW_TOP + r * LINE_H
        if r == 1:
            cv2.rect(0, y, SCREEN_W - 8, y + LINE_H - 1, COL_BG_SEL)
        col = COL_H1 if lvl == 1 else (COL_H2 if lvl == 2 else COL_H3)
        cv2.draw_ascii(6, y + 1, f"H{lvl}", col, glyphs, fallback)
        indent = (lvl - 1) * 10
        cv2.draw_text_box(32, SCREEN_W - MARGIN_R - indent, y + 1, htxt, col, glyphs, fallback)
    cv2.draw_fkeybar(["PgUp", "PgDn", "", "", "", "Back"], glyphs, fallback)
    cv2.save_png(OUT_HEADINGS)

    print(f"[PASS] Saved previews: {OUT_READER} and {OUT_HEADINGS}")
    return 0


if __name__ == "__main__":
    raise SystemExit(run_tests())
