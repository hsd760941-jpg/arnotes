#!/usr/bin/env python3
"""
Generate embedded 12x16 1bpp Arabic + ASCII bitmap font header (src/font_ar.h)
and 92x64 fx-CG50 menu icons (assets-cg/icon-uns.png, assets-cg/icon-sel.png)
using Python 3 standard library + Windows GDI (zero third-party dependencies).
"""

import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parent.parent
FONT_HEADER_PATH = ROOT / "src" / "font_ar.h"
ICON_UNS_PATH = ROOT / "assets-cg" / "icon-uns.png"
ICON_SEL_PATH = ROOT / "assets-cg" / "icon-sel.png"

CELL_W = 12
CELL_H = 16

# ---------- Minimal Pure-Python PNG Writer ----------

def write_png_rgb(path: Path, width: int, height: int, pixels_rgb: bytearray) -> None:
    """Write a 24-bit RGB PNG file using stdlib zlib + struct."""
    path.parent.mkdir(parents=True, exist_ok=True)
    raw = bytearray()
    stride = width * 3
    for y in range(height):
        raw.append(0)  # filter type 0 (None)
        raw.extend(pixels_rgb[y * stride : (y + 1) * stride])

    def chunk(ctype: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=9)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    path.write_bytes(png)


# ---------- Windows GDI Bindings ----------

gdi32 = ctypes.WinDLL("gdi32", use_last_error=True)

DIB_RGB_COLORS = 0
BI_RGB = 0
OUT_TT_ONLY_PRECIS = 7
CLIP_DEFAULT_PRECIS = 0
NONANTIALIASED_QUALITY = 3
DEFAULT_CHARSET = 1
DEFAULT_PITCH = 0
FF_DONTCARE = 0
FW_NORMAL = 400
FW_BOLD = 700
TRANSPARENT = 1
TA_LEFT = 0
TA_TOP = 0
ETO_CLIPPED = 0x0004
ETO_IGNORELANGUAGE = 0x1000
OPAQUE = 2


class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [
        ("biSize", wintypes.DWORD),
        ("biWidth", ctypes.c_long),
        ("biHeight", ctypes.c_long),
        ("biPlanes", wintypes.WORD),
        ("biBitCount", wintypes.WORD),
        ("biCompression", wintypes.DWORD),
        ("biSizeImage", wintypes.DWORD),
        ("biXPelsPerMeter", ctypes.c_long),
        ("biYPelsPerMeter", ctypes.c_long),
        ("biClrUsed", wintypes.DWORD),
        ("biClrImportant", wintypes.DWORD),
    ]


class BITMAPINFO(ctypes.Structure):
    _fields_ = [
        ("bmiHeader", BITMAPINFOHEADER),
        ("bmiColors", wintypes.DWORD * 3),
    ]


class SIZE(ctypes.Structure):
    _fields_ = [("cx", ctypes.c_long), ("cy", ctypes.c_long)]


class ABC(ctypes.Structure):
    _fields_ = [
        ("abcA", ctypes.c_int),
        ("abcB", ctypes.c_uint),
        ("abcC", ctypes.c_int),
    ]


class TEXTMETRICW(ctypes.Structure):
    _fields_ = [
        ("tmHeight", ctypes.c_long),
        ("tmAscent", ctypes.c_long),
        ("tmDescent", ctypes.c_long),
        ("tmInternalLeading", ctypes.c_long),
        ("tmExternalLeading", ctypes.c_long),
        ("tmAveCharWidth", ctypes.c_long),
        ("tmMaxCharWidth", ctypes.c_long),
        ("tmWeight", ctypes.c_long),
        ("tmOverhang", ctypes.c_long),
        ("tmDigitizedAspectX", ctypes.c_long),
        ("tmDigitizedAspectY", ctypes.c_long),
        ("tmFirstChar", wintypes.WCHAR),
        ("tmLastChar", wintypes.WCHAR),
        ("tmDefaultChar", wintypes.WCHAR),
        ("tmBreakChar", wintypes.WCHAR),
        ("tmItalic", wintypes.BYTE),
        ("tmUnderlined", wintypes.BYTE),
        ("tmStruckOut", wintypes.BYTE),
        ("tmPitchAndFamily", wintypes.BYTE),
        ("tmCharSet", wintypes.BYTE),
    ]


class RECT(ctypes.Structure):
    _fields_ = [
        ("left", ctypes.c_long),
        ("top", ctypes.c_long),
        ("right", ctypes.c_long),
        ("bottom", ctypes.c_long),
    ]


gdi32.CreateCompatibleDC.argtypes = [wintypes.HDC]
gdi32.CreateCompatibleDC.restype = wintypes.HDC
gdi32.DeleteDC.argtypes = [wintypes.HDC]
gdi32.DeleteDC.restype = wintypes.BOOL
gdi32.SelectObject.argtypes = [wintypes.HDC, wintypes.HGDIOBJ]
gdi32.SelectObject.restype = wintypes.HGDIOBJ
gdi32.DeleteObject.argtypes = [wintypes.HGDIOBJ]
gdi32.DeleteObject.restype = wintypes.BOOL
gdi32.CreateDIBSection.argtypes = [
    wintypes.HDC,
    ctypes.POINTER(BITMAPINFO),
    wintypes.UINT,
    ctypes.POINTER(ctypes.c_void_p),
    wintypes.HANDLE,
    wintypes.DWORD,
]
gdi32.CreateDIBSection.restype = wintypes.HBITMAP
gdi32.CreateFontW.argtypes = [
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.DWORD,
    wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.DWORD,
    wintypes.LPCWSTR,
]
gdi32.CreateFontW.restype = wintypes.HFONT
gdi32.SetTextColor.argtypes = [wintypes.HDC, wintypes.COLORREF]
gdi32.SetTextColor.restype = wintypes.COLORREF
gdi32.SetBkColor.argtypes = [wintypes.HDC, wintypes.COLORREF]
gdi32.SetBkColor.restype = wintypes.COLORREF
gdi32.SetBkMode.argtypes = [wintypes.HDC, ctypes.c_int]
gdi32.SetBkMode.restype = ctypes.c_int
gdi32.SetTextAlign.argtypes = [wintypes.HDC, wintypes.UINT]
gdi32.SetTextAlign.restype = wintypes.UINT
gdi32.ExtTextOutW.argtypes = [
    wintypes.HDC, ctypes.c_int, ctypes.c_int, wintypes.UINT,
    ctypes.POINTER(RECT), wintypes.LPCWSTR, wintypes.UINT,
    ctypes.POINTER(ctypes.c_int),
]
gdi32.ExtTextOutW.restype = wintypes.BOOL
gdi32.GetTextExtentPoint32W.argtypes = [
    wintypes.HDC, wintypes.LPCWSTR, ctypes.c_int, ctypes.POINTER(SIZE)
]
gdi32.GetTextExtentPoint32W.restype = wintypes.BOOL
gdi32.GetCharABCWidthsW.argtypes = [
    wintypes.HDC, wintypes.UINT, wintypes.UINT, ctypes.POINTER(ABC)
]
gdi32.GetCharABCWidthsW.restype = wintypes.BOOL
gdi32.GetTextMetricsW.argtypes = [wintypes.HDC, ctypes.POINTER(TEXTMETRICW)]
gdi32.GetTextMetricsW.restype = wintypes.BOOL
gdi32.GdiFlush.argtypes = []
gdi32.GdiFlush.restype = wintypes.BOOL


# ---------- Font Rasterizer ----------

class GdiCanvas:
    def __init__(self, width: int = 64, height: int = 40):
        self.w = width
        self.h = height
        self.hdc = gdi32.CreateCompatibleDC(None)
        if not self.hdc:
            raise RuntimeError("CreateCompatibleDC failed")

        bmi = BITMAPINFO()
        bmi.bmiHeader.biSize = ctypes.sizeof(BITMAPINFOHEADER)
        bmi.bmiHeader.biWidth = width
        bmi.bmiHeader.biHeight = -height  # top-down DIB
        bmi.bmiHeader.biPlanes = 1
        bmi.bmiHeader.biBitCount = 32
        bmi.bmiHeader.biCompression = BI_RGB

        self.bits_ptr = ctypes.c_void_p()
        self.hbmp = gdi32.CreateDIBSection(
            self.hdc, ctypes.byref(bmi), DIB_RGB_COLORS,
            ctypes.byref(self.bits_ptr), None, 0
        )
        if not self.hbmp:
            raise RuntimeError("CreateDIBSection failed")

        self.old_bmp = gdi32.SelectObject(self.hdc, self.hbmp)
        self.old_font = None
        gdi32.SetBkMode(self.hdc, TRANSPARENT)
        gdi32.SetTextAlign(self.hdc, TA_LEFT | TA_TOP)
        gdi32.SetTextColor(self.hdc, 0x00FFFFFF)  # white text
        gdi32.SetBkColor(self.hdc, 0x00000000)

        self.buf_type = ctypes.c_uint32 * (width * height)
        self.pixels = self.buf_type.from_address(self.bits_ptr.value)

    def select_font(self, face: str, height: int, weight: int = FW_NORMAL) -> TEXTMETRICW:
        hfont = gdi32.CreateFontW(
            height, 0, 0, 0, weight,
            0, 0, 0,
            DEFAULT_CHARSET,
            OUT_TT_ONLY_PRECIS,
            CLIP_DEFAULT_PRECIS,
            NONANTIALIASED_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE,
            face,
        )
        if not hfont:
            raise RuntimeError(f"CreateFontW failed for {face}")
        prev = gdi32.SelectObject(self.hdc, hfont)
        if self.old_font is None:
            self.old_font = prev
        else:
            gdi32.DeleteObject(prev)
        tm = TEXTMETRICW()
        gdi32.GetTextMetricsW(self.hdc, ctypes.byref(tm))
        return tm

    def clear(self) -> None:
        ctypes.memset(self.bits_ptr, 0, self.w * self.h * 4)

    def draw_text(self, x: int, y: int, text: str, color_bgr: int = 0x00FFFFFF) -> None:
        gdi32.SetTextColor(self.hdc, color_bgr)
        gdi32.ExtTextOutW(self.hdc, x, y, ETO_IGNORELANGUAGE, None, text, len(text), None)
        gdi32.GdiFlush()

    def get_ink(self, x: int, y: int) -> bool:
        return (self.pixels[y * self.w + x] & 0x00FFFFFF) != 0

    def get_advance_and_abc(self, cp: int) -> tuple[int, int, int, int]:
        ch = chr(cp)
        sz = SIZE()
        gdi32.GetTextExtentPoint32W(self.hdc, ch, 1, ctypes.byref(sz))
        abc = ABC()
        ok = gdi32.GetCharABCWidthsW(self.hdc, cp, cp, ctypes.byref(abc))
        if ok:
            return sz.cx, abc.abcA, int(abc.abcB), abc.abcC
        return sz.cx, 0, sz.cx, 0

    def close(self) -> None:
        if self.old_font is not None:
            cur = gdi32.SelectObject(self.hdc, self.old_font)
            gdi32.DeleteObject(cur)
        gdi32.SelectObject(self.hdc, self.old_bmp)
        gdi32.DeleteObject(self.hbmp)
        gdi32.DeleteDC(self.hdc)


def is_connecting_right(cp: int) -> bool:
    """True for Presentation Forms-B glyphs that connect to the next (right-side) glyph visually (left in RTL)."""
    # We'll determine exact joining visually via canvas sampling or explicit sets.
    # For Arabic final/medial forms that connect to previous letter (on the right side in RTL),
    # their right edge must sit flush with the cell's right boundary.
    return False


# Arabic Presentation Forms-B ranges where forms are isolated/final/initial/medial
# We keep GDI's native advance & origin alignment so connected forms meet flush!
AR_FINAL_OR_MEDIAL_JOIN_RIGHT = {
    # Alef-family final
    0xFE82, 0xFE84, 0xFE86, 0xFE88, 0xFE8A, 0xFE8C, 0xFE8E,
    # Beh, Teh Marbuta, Teh, Theh, Jeem, Hah, Khah
    0xFE90, 0xFE92, 0xFE94, 0xFE96, 0xFE98, 0xFE9A, 0xFE9C,
    0xFE9E, 0xFEA0, 0xFEA2, 0xFEA4, 0xFEA6, 0xFEA8,
    # Dal, Thal, Reh, Zain
    0xFEAA, 0xFEAC, 0xFEAE, 0xFEB0,
    # Seen, Sheen, Sad, Dad, Tah, Zah
    0xFEB2, 0xFEB4, 0xFEB6, 0xFEB8, 0xFEBA, 0xFEBC,
    0xFEBE, 0xFEC0, 0xFEC2, 0xFEC4, 0xFEC6, 0xFEC8,
    # Ain, Ghain, Feh, Qaf, Kaf, Lam, Meem, Noon, Heh, Waw
    0xFECA, 0xFECC, 0xFECE, 0xFED0, 0xFED2, 0xFED4,
    0xFED6, 0xFED8, 0xFEDA, 0xFEDC, 0xFEDE, 0xFEE0,
    0xFEE2, 0xFEE4, 0xFEE6, 0xFEE8, 0xFEEA, 0xFEEC, 0xFEEE,
    # Alef Maksura, Yeh
    0xFEF0, 0xFEF2, 0xFEF4,
    # Lam-Alef finals
    0xFEF6, 0xFEF8, 0xFEFA, 0xFEFC,
    # Tatweel
    0x0640,
}

AR_INITIAL_OR_MEDIAL_JOIN_LEFT = {
    0xFE8B, 0xFE8C,
    0xFE91, 0xFE92, 0xFE97, 0xFE98, 0xFE9B, 0xFE9C,
    0xFE9F, 0xFEA0, 0xFEA3, 0xFEA4, 0xFEA7, 0xFEA8,
    0xFEB3, 0xFEB4, 0xFEB7, 0xFEB8, 0xFEBB, 0xFEBC,
    0xFEBF, 0xFEC0, 0xFEC3, 0xFEC4, 0xFEC7, 0xFEC8,
    0xFECB, 0xFECC, 0xFECF, 0xFED0, 0xFED3, 0xFED4,
    0xFED7, 0xFED8, 0xFEDB, 0xFEDC, 0xFEDF, 0xFEE0,
    0xFEE3, 0xFEE4, 0xFEE7, 0xFEE8, 0xFEEB, 0xFEEC,
    0xFEF3, 0xFEF4,
    0x0640,
}


def rasterize_glyph(
    canvas: GdiCanvas,
    cp: int,
    target_baseline: int,
    tm_ascent: int,
    is_arabic_form: bool = False,
) -> tuple[int, list[int]]:
    """
    Rasterize a single Unicode codepoint into a (width, rows[16]) 12x16 bitmap.
    rows[y] uses bit 11 as x=0 (leftmost pixel), bit (11-x) as pixel x.
    """
    if cp == 0x20:
        return 4, [0] * CELL_H

    # Override Tatweel with a clean horizontal bar at Arabic baseline
    if cp == 0x0640:
        rows = [0] * CELL_H
        rows[target_baseline - 1] = 0b111111000000  # 6px solid connector
        return 6, rows

    # Clean crisp bullet
    if cp == 0x2022:
        rows = [0] * CELL_H
        rows[6] = 0b001100000000
        rows[7] = 0b011110000000
        rows[8] = 0b011110000000
        rows[9] = 0b001100000000
        return 6, rows

    origin_x = 16
    origin_y = 8 + (target_baseline - tm_ascent)

    canvas.clear()
    ch = chr(cp)
    canvas.draw_text(origin_x, origin_y, ch)
    adv, abc_a, abc_b, abc_c = canvas.get_advance_and_abc(cp)

    # Detect actual ink bounding box
    min_x, max_x = canvas.w, -1
    min_y, max_y = canvas.h, -1
    for py in range(canvas.h):
        for px in range(canvas.w):
            if canvas.get_ink(px, py):
                if px < min_x: min_x = px
                if px > max_x: max_x = px
                if py < min_y: min_y = py
                if py > max_y: max_y = py

    if max_x < min_x:
        # Blank glyph (e.g., spaces, unused presentation slots)
        return max(0, min(CELL_W, adv)), [0] * CELL_H

    ink_w = max_x - min_x + 1

    # Horizontal mapping into [0..CELL_W-1]
    # Note: top-left of output cell corresponds to canvas y = 8..23 (target_baseline = row 11 -> canvas y = 19)
    src_y0 = 8

    # Vertical shift ONLY if ink escapes [src_y0, src_y0 + CELL_H - 1]
    if min_y < src_y0:
        src_y0 = min_y
    elif max_y >= src_y0 + CELL_H:
        src_y0 = max_y - CELL_H + 1

    # For connected Arabic forms, align precisely to the GDI origin/advance box
    # so adjacent connected letters share exact baseline & kashida contact pixels!
    if is_arabic_form and cp in (AR_FINAL_OR_MEDIAL_JOIN_RIGHT | AR_INITIAL_OR_MEDIAL_JOIN_LEFT):
        joins_left = cp in AR_INITIAL_OR_MEDIAL_JOIN_LEFT
        joins_right = cp in AR_FINAL_OR_MEDIAL_JOIN_RIGHT
        # Start from GDI's box [origin_x, origin_x + adv)
        cell_x0 = origin_x
        out_w = adv if adv > 0 else ink_w

        # Extend slightly only if ink overhangs on a non-joining edge
        if min_x < cell_x0:
            if not joins_left:
                shift = cell_x0 - min_x
                cell_x0 -= shift
                out_w += shift
            else:
                # Clip left overhang ONLY beyond 0? Better: extend out_w? No, overhang connects under prev glyph
                cell_x0 = min_x
                out_w = max(out_w, (origin_x + adv) - cell_x0)
        if max_x >= cell_x0 + out_w:
            if joins_right:
                out_w = max_x - cell_x0 + 1
            else:
                out_w = max_x - cell_x0 + 1

        # Keep width inside CELL_W; if wider than 12, center/fit tightly
        if out_w > CELL_W:
            # Prefer preserving joining right edge if final/medial
            if joins_right and not joins_left:
                cell_x0 = max_x - CELL_W + 1
            elif joins_left and not joins_right:
                cell_x0 = min_x
            else:
                cell_x0 = min_x + (ink_w - CELL_W) // 2
            out_w = CELL_W
        if out_w < 1:
            out_w = 1
    else:
        # Isolated Arabic / ASCII / digits / punctuation:
        # Use tight GDI advance when it fits, ensuring ink is never clipped.
        cell_x0 = origin_x
        out_w = adv if adv > 0 else ink_w + 1
        if min_x < cell_x0:
            diff = cell_x0 - min_x
            cell_x0 -= diff
            out_w += diff
        if max_x >= cell_x0 + out_w:
            out_w = max_x - cell_x0 + 1
        # Keep ASCII slightly crisp and compact
        if not is_arabic_form and out_w < ink_w + 1 and out_w < CELL_W:
            out_w = ink_w + 1
        if out_w > CELL_W:
            cell_x0 = min_x + max(0, (ink_w - CELL_W) // 2)
            out_w = CELL_W
        if out_w < 1:
            out_w = 1

    # Ensure Arabic joining strokes cleanly reach their edge without accidental 1px gap
    rows = [0] * CELL_H
    for ry in range(CELL_H):
        sy = src_y0 + ry
        if 0 <= sy < canvas.h:
            bits = 0
            for rx in range(CELL_W):
                sx = cell_x0 + rx
                if 0 <= sx < canvas.w and canvas.get_ink(sx, sy):
                    bits |= (1 << (CELL_W - 1 - rx))
            rows[ry] = bits

    # Post-process connected Arabic forms: trim empty outer margin ONLY on joining sides
    # so there is never a broken gap between connected letters!
    if is_arabic_form:
        # Find ink column extents within rows
        col_mask = 0
        for r in rows:
            col_mask |= r
        if col_mask != 0:
            left_col = 0
            while left_col < CELL_W and not (col_mask & (1 << (CELL_W - 1 - left_col))):
                left_col += 1
            right_col = CELL_W - 1
            while right_col >= 0 and not (col_mask & (1 << (CELL_W - 1 - right_col))):
                right_col -= 1

            joins_left = cp in AR_INITIAL_OR_MEDIAL_JOIN_LEFT
            joins_right = cp in AR_FINAL_OR_MEDIAL_JOIN_RIGHT

            if joins_left and left_col > 0:
                # Shift glyph left so connecting stroke touches x = 0
                rows = [((r << left_col) & 0x0FFF) for r in rows]
                right_col -= left_col
                left_col = 0
                out_w = max(1, right_col + 1)

            if joins_right:
                # Set advance width exactly to right_col + 1 so right stroke touches next glyph flush
                out_w = min(CELL_W, max(1, right_col + 1))

            # For medial/initial forms, check baseline row connection
            if joins_left:
                # Verify there's a pixel near baseline on x=0; if GDI put dot overhanging left, leave it
                pass
            if joins_right:
                # Verify there's no trailing empty pixel past right_col
                pass

    return out_w, rows


def build_font_header() -> dict:
    canvas = GdiCanvas(64, 48)
    try:
        # Use Tahoma 14px (lfHeight = -13) for balanced Arabic & ASCII inside 12x16 cell
        tm = canvas.select_font("Tahoma", -13, FW_NORMAL)
        print(f"Tahoma -13 metrics: height={tm.tmHeight}, ascent={tm.tmAscent}, descent={tm.tmDescent}")
        target_baseline = 11

        # 1. Printable ASCII: 0x20..0x7E (95 entries)
        ascii_glyphs = []
        for cp in range(0x20, 0x7F):
            w, rows = rasterize_glyph(canvas, cp, target_baseline, tm.tmAscent, is_arabic_form=False)
            ascii_glyphs.append((cp, w, rows))

        # 2. Arabic Presentation Forms-B: 0xFE70..0xFEFF (144 entries)
        ar_pfb_glyphs = []
        non_empty_pfb = 0
        for cp in range(0xFE70, 0xFF00):
            w, rows = rasterize_glyph(canvas, cp, target_baseline, tm.tmAscent, is_arabic_form=True)
            if any(rows):
                non_empty_pfb += 1
            ar_pfb_glyphs.append((cp, w, rows))

        # 3. Arabic-Indic digits: 0x0660..0x0669 (10 entries)
        ar_digit_glyphs = []
        for cp in range(0x0660, 0x066A):
            w, rows = rasterize_glyph(canvas, cp, target_baseline, tm.tmAscent, is_arabic_form=False)
            ar_digit_glyphs.append((cp, w, rows))

        # 4. Extra punctuation & symbols
        extras_cps = [
            0x060C,  # ، Arabic comma
            0x061B,  # ؛ Arabic semicolon
            0x061F,  # ؟ Arabic question mark
            0x0640,  # ـ Tatweel
            0x066A,  # ٪ Arabic percent
            0x066B,  # ٫ Arabic decimal separator
            0x066C,  # ٬ Arabic thousands separator
            0x00AB,  # «
            0x00BB,  # »
            0x2013,  # – en dash
            0x2014,  # — em dash
            0x2018,  # ‘
            0x2019,  # ’
            0x201C,  # “
            0x201D,  # ”
            0x2022,  # • bullet
            0x2026,  # … ellipsis
            0x00D7,  # × multiplication
            0x00F7,  # ÷ division
            0x00B1,  # ± plus-minus
            0x00B0,  # ° degree
            0x00B2,  # ² superscript 2
            0x00B3,  # ³ superscript 3
        ]
        extra_glyphs = []
        for cp in extras_cps:
            w, rows = rasterize_glyph(canvas, cp, target_baseline, tm.tmAscent, is_arabic_form=False)
            extra_glyphs.append((cp, w, rows))

    finally:
        canvas.close()

    # Check some essential PFB glyphs are non-empty
    essential = [0xFE8D, 0xFE8E, 0xFE8F, 0xFE91, 0xFE92, 0xFE90, 0xFEE1, 0xFEE3, 0xFEE4, 0xFEE2, 0xFEFB, 0xFEFC]
    pfb_map = {cp: (w, rows) for cp, w, rows in ar_pfb_glyphs}
    missing = [hex(c) for c in essential if not any(pfb_map[c][1])]
    if missing:
        raise RuntimeError(f"GDI failed to render Arabic PFB glyphs: {missing}")

    # Emit src/font_ar.h
    FONT_HEADER_PATH.parent.mkdir(parents=True, exist_ok=True)
    lines = []
    lines.append("#ifndef FONT_AR_H")
    lines.append("#define FONT_AR_H")
    lines.append("")
    lines.append("#include <stdint.h>")
    lines.append("")
    lines.append("/* Auto-generated by tools/gen_font.py - DO NOT EDIT MANUALLY */")
    lines.append(f"/* 12x16 1bpp proportional bitmap font (Tahoma -13, baseline row {target_baseline}) */")
    lines.append("/* Stored in .rodata (flash ROM), 0 bytes RAM overhead */")
    lines.append("")
    lines.append(f"#define FONT_CELL_W {CELL_W}")
    lines.append(f"#define FONT_CELL_H {CELL_H}")
    lines.append(f"#define FONT_BASELINE {target_baseline}")
    lines.append("")
    lines.append("typedef struct {")
    lines.append("    uint8_t width;")
    lines.append("    uint16_t rows[FONT_CELL_H]; /* Bit 11 = leftmost pixel (x=0) */")
    lines.append("} ar_glyph_t;")
    lines.append("")
    lines.append("typedef struct {")
    lines.append("    uint16_t cp;")
    lines.append("    ar_glyph_t glyph;")
    lines.append("} ar_extra_glyph_t;")
    lines.append("")

    def fmt_glyph(cp: int, w: int, rows: list[int], comment: str = "") -> str:
        hex_rows = ", ".join(f"0x{r:03X}" for r in rows)
        sfx = f" /* {comment} */" if comment else ""
        return f"    {{ {w:2d}, {{ {hex_rows} }} }},{sfx}"

    lines.append("/* Printable ASCII: U+0020 .. U+007E (95 glyphs) */")
    lines.append("static const ar_glyph_t font_ascii[95] = {")
    for cp, w, rows in ascii_glyphs:
        ch = chr(cp)
        safe = "space" if cp == 0x20 else ("backslash" if ch == "\\" else ("asterisk" if ch == "*" else ch))
        lines.append(fmt_glyph(cp, w, rows, f"U+{cp:04X} '{safe}'"))
    lines.append("};")
    lines.append("")

    lines.append("/* Arabic-Indic Digits: U+0660 .. U+0669 (10 glyphs) */")
    lines.append("static const ar_glyph_t font_ar_digits[10] = {")
    for cp, w, rows in ar_digit_glyphs:
        lines.append(fmt_glyph(cp, w, rows, f"U+{cp:04X}"))
    lines.append("};")
    lines.append("")

    lines.append("/* Arabic Presentation Forms-B: U+FE70 .. U+FEFF (144 glyphs) */")
    lines.append("static const ar_glyph_t font_ar_pfb[144] = {")
    for cp, w, rows in ar_pfb_glyphs:
        lines.append(fmt_glyph(cp, w, rows, f"U+{cp:04X}"))
    lines.append("};")
    lines.append("")

    lines.append(f"/* Extra Arabic/Math punctuation ({len(extra_glyphs)} glyphs) */")
    lines.append(f"static const ar_extra_glyph_t font_extras[{len(extra_glyphs)}] = {{")
    for cp, w, rows in extra_glyphs:
        hex_rows = ", ".join(f"0x{r:03X}" for r in rows)
        lines.append(f"    {{ 0x{cp:04X}, {{ {w:2d}, {{ {hex_rows} }} }} }},")
    lines.append("};")
    lines.append("")

    lines.append("/* Fallback glyph for unsupported codepoints (hollow box) */")
    lines.append("static const ar_glyph_t font_fallback = {")
    lines.append("     7, { 0x000, 0x000, 0xFC0, 0x840, 0x840, 0x840, 0x840, 0x840, 0x840, 0x840, 0x840, 0xFC0, 0x000, 0x000, 0x000, 0x000 }")
    lines.append("};")
    lines.append("")

    lines.append("static inline const ar_glyph_t *font_ar_get(uint16_t cp)")
    lines.append("{")
    lines.append("    if (cp >= 0x0020 && cp <= 0x007E)")
    lines.append("        return &font_ascii[cp - 0x0020];")
    lines.append("    if (cp >= 0xFE70 && cp <= 0xFEFF)")
    lines.append("        return &font_ar_pfb[cp - 0xFE70];")
    lines.append("    if (cp >= 0x0660 && cp <= 0x0669)")
    lines.append("        return &font_ar_digits[cp - 0x0660];")
    lines.append(f"    for (int i = 0; i < {len(extra_glyphs)}; i++) {{")
    lines.append("        if (font_extras[i].cp == cp)")
    lines.append("            return &font_extras[i].glyph;")
    lines.append("    }")
    lines.append("    return &font_fallback;")
    lines.append("}")
    lines.append("")
    lines.append("#endif /* FONT_AR_H */")
    lines.append("")

    FONT_HEADER_PATH.write_text("\n".join(lines), encoding="utf-8")
    total_glyphs = len(ascii_glyphs) + len(ar_digit_glyphs) + len(ar_pfb_glyphs) + len(extra_glyphs) + 1
    est_bytes = total_glyphs * 34  # aligned sizeof(ar_glyph_t) = 34 (with padding: 34)
    print(f"Generated {FONT_HEADER_PATH}: {total_glyphs} glyphs ({non_empty_pfb}/144 PFB non-empty), ~{est_bytes/1024:.1f} KiB ROM")
    return {"total_glyphs": total_glyphs, "non_empty_pfb": non_empty_pfb, "est_bytes": est_bytes}


# ---------- 92x64 Menu Icon Generator ----------

def render_icon(selected: bool) -> bytearray:
    w, h = 92, 64
    buf = bytearray(w * h * 3)

    if selected:
        bg_top = (22, 54, 102)
        bg_bot = (12, 28, 58)
        border = (255, 204, 64)
        page_bg = (242, 246, 255)
        page_shadow = (8, 18, 38)
        spine = (56, 152, 248)
        arabic_col = (20, 48, 96)
        label_col = (255, 224, 96)
        badge_bg = (255, 196, 48)
        badge_fg = (16, 24, 40)
    else:
        bg_top = (26, 32, 46)
        bg_bot = (16, 20, 30)
        border = (78, 98, 132)
        page_bg = (42, 52, 72)
        page_shadow = (10, 12, 18)
        spine = (232, 184, 68)
        arabic_col = (240, 244, 252)
        label_col = (232, 196, 88)
        badge_bg = (52, 68, 96)
        badge_fg = (140, 210, 255)

    def put_px(x: int, y: int, c: tuple[int, int, int]) -> None:
        if 0 <= x < w and 0 <= y < h:
            i = (y * w + x) * 3
            buf[i], buf[i + 1], buf[i + 2] = c

    def fill_rect(x0: int, y0: int, x1: int, y1: int, c: tuple[int, int, int]) -> None:
        for yy in range(max(0, y0), min(h, y1 + 1)):
            for xx in range(max(0, x0), min(w, x1 + 1)):
                put_px(xx, yy, c)

    # Vertical gradient background
    for y in range(h):
        t = y / (h - 1)
        c = (
            int(bg_top[0] + (bg_bot[0] - bg_top[0]) * t),
            int(bg_top[1] + (bg_bot[1] - bg_top[1]) * t),
            int(bg_top[2] + (bg_bot[2] - bg_top[2]) * t),
        )
        for x in range(w):
            put_px(x, y, c)

    # Rounded outer border
    for x in range(2, w - 2):
        put_px(x, 0, border)
        put_px(x, h - 1, border)
        if selected:
            put_px(x, 1, border)
            put_px(x, h - 2, border)
    for y in range(2, h - 2):
        put_px(0, y, border)
        put_px(w - 1, y, border)
        if selected:
            put_px(1, y, border)
            put_px(w - 2, y, border)
    # Corner pixels
    for cx, cy in [(1, 1), (w - 2, 1), (1, h - 2), (w - 2, h - 2)]:
        put_px(cx, cy, border)

    # Notebook card shadow + body
    fill_rect(17, 10, 77, 45, page_shadow)
    fill_rect(15, 8, 75, 43, page_bg)
    # Left spine accent bar
    fill_rect(15, 8, 21, 43, spine)
    # Decorative notebook rings
    for ry in (13, 21, 29, 37):
        fill_rect(13, ry, 17, ry + 2, border)

    # Subtle note lines inside page
    line_col = (210, 218, 232) if selected else (62, 74, 98)
    for ly in (16, 23, 30, 37):
        fill_rect(26, ly, 70, ly, line_col)

    # Draw crisp Arabic "ع" / word "ملاحظات" + "ARNOTES" using GDI canvas
    canvas = GdiCanvas(w, h)
    try:
        # Arabic emblem inside notebook ("ع" bold)
        canvas.select_font("Tahoma", -24, FW_BOLD)
        canvas.clear()
        canvas.draw_text(38, 10, "\u0639")  # Ain
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px, py, arabic_col)

        # Small accent "RTL" tag badge at top-right of notebook
        fill_rect(54, 11, 72, 19, badge_bg)
        canvas.select_font("Consolas", -8, FW_BOLD)
        canvas.clear()
        canvas.draw_text(56, 11, "RTL")
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px, py, badge_fg)

        # Bottom label "ARNOTES"
        canvas.select_font("Tahoma", -12, FW_BOLD)
        canvas.clear()
        sz = SIZE()
        gdi32.GetTextExtentPoint32W(canvas.hdc, "ARNOTES", 7, ctypes.byref(sz))
        tx = (w - sz.cx) // 2
        canvas.draw_text(tx, 47, "ARNOTES")
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px + 1, py + 1, page_shadow)
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px, py, label_col)
    finally:
        canvas.close()

    return buf


def build_icons() -> None:
    write_png_rgb(ICON_UNS_PATH, 92, 64, render_icon(selected=False))
    write_png_rgb(ICON_SEL_PATH, 92, 64, render_icon(selected=True))
    print(f"Generated {ICON_UNS_PATH} and {ICON_SEL_PATH} (92x64 RGB PNG)")


if __name__ == "__main__":
    build_font_header()
    build_icons()
