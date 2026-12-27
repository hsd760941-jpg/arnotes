#!/usr/bin/env python3
"""
ARNOTES Companion Validator & Formatter (tools/convert_ar.py)
Stdlib-only Python 3 script to check and convert Arabic text files
so they display cleanly on the Casio fx-CG50 ARNOTES add-in.

Usage:
  python tools/convert_ar.py notes.txt                 # overwrite clean UTF-8
  python tools/convert_ar.py notes.txt -o out.txt      # write to new file
  python tools/convert_ar.py notes.txt --check         # validate only (exit 1 on issues)
  python tools/convert_ar.py notes_dir/ -o out_dir/    # batch convert directory
  python tools/convert_ar.py notes.txt --strip-tashkeel
"""

import argparse
from pathlib import Path
import re
import sys

SUPPORTED_EXTRAS = {
    0x060C, 0x061B, 0x061F, 0x0640, 0x066A, 0x066B, 0x066C,
    0x00AB, 0x00BB, 0x2013, 0x2014, 0x2018, 0x2019, 0x201C,
    0x201D, 0x2022, 0x2026, 0x00D7, 0x00F7, 0x00B1, 0x00B0,
    0x00B2, 0x00B3,
}

TASHKEEL_RE = re.compile(r"[\u0610-\u061A\u064B-\u065F\u0670\u06D6-\u06ED]")


def is_tashkeel(cp: int) -> bool:
    return (
        0x0610 <= cp <= 0x061A
        or 0x064B <= cp <= 0x065F
        or cp == 0x0670
        or 0x06D6 <= cp <= 0x06ED
    )


def is_supported_cp(cp: int) -> bool:
    if cp in (0x0A, 0x20):
        return True
    if 0x20 <= cp <= 0x7E:
        return True
    if 0x0621 <= cp <= 0x064A or cp == 0x0671:
        return True
    if 0x0660 <= cp <= 0x0669:
        return True
    if 0xFE70 <= cp <= 0xFEFF:
        return True
    if is_tashkeel(cp):
        return True
    return cp in SUPPORTED_EXTRAS


def decode_auto(raw: bytes) -> tuple[str, str]:
    """Auto-detect UTF-8 (with/without BOM), UTF-16, or Windows-1256 (cp1256)."""
    if raw.startswith(b"\xef\xbb\xbf"):
        return raw[3:].decode("utf-8"), "utf-8-bom"
    if raw.startswith(b"\xff\xfe") or raw.startswith(b"\xfe\xff"):
        return raw.decode("utf-16"), "utf-16"
    try:
        return raw.decode("utf-8"), "utf-8"
    except UnicodeDecodeError:
        return raw.decode("cp1256"), "cp1256"


def clean_text(text: str, strip_tashkeel: bool = False) -> str:
    # Normalize line endings to LF
    text = text.replace("\r\n", "\n").replace("\r", "\n")
    # Expand tabs
    text = text.replace("\t", "  ")
    # Remove invisible bidi/control chars except LF
    out_chars = []
    for ch in text:
        cp = ord(ch)
        if cp == 0x0A:
            out_chars.append(ch)
        elif cp < 0x20 or cp == 0x7F:
            continue
        elif cp in (0x200E, 0x200F, 0x202A, 0x202B, 0x202C, 0x202D, 0x202E, 0xFEFF, 0x00A0):
            if cp == 0x00A0:
                out_chars.append(" ")
            continue
        else:
            out_chars.append(ch)
    cleaned = "".join(out_chars)
    if strip_tashkeel:
        cleaned = TASHKEEL_RE.sub("", cleaned)
    return cleaned


def analyze_text(text: str, max_bytes: int) -> dict:
    raw_bytes = text.encode("utf-8")
    lines = text.split("\n")
    h1 = h2 = h3 = 0
    unsupported: dict[int, int] = {}
    tashkeel_count = 0

    for line in lines:
        s = line.lstrip(" ")
        if s.startswith("###"):
            h3 += 1
        elif s.startswith("##"):
            h2 += 1
        elif s.startswith("#"):
            h1 += 1

    for ch in text:
        cp = ord(ch)
        if is_tashkeel(cp):
            tashkeel_count += 1
        if not is_supported_cp(cp):
            unsupported[cp] = unsupported.get(cp, 0) + 1

    return {
        "bytes": len(raw_bytes),
        "max_bytes": max_bytes,
        "lines": len(lines),
        "h1": h1,
        "h2": h2,
        "h3": h3,
        "tashkeel": tashkeel_count,
        "unsupported": unsupported,
    }


def process_file(
    src: Path,
    dst: Path | None,
    check_only: bool,
    strip_tashkeel: bool,
    max_kb: int,
) -> bool:
    raw = src.read_bytes()
    text, enc = decode_auto(raw)
    cleaned = clean_text(text, strip_tashkeel=strip_tashkeel)
    max_bytes = max_kb * 1024
    stats = analyze_text(cleaned, max_bytes)

    ok = True
    print(f"[FILE] {src} (detected: {enc})")
    print(
        f"  Size: {stats['bytes']:,} / {max_bytes:,} bytes "
        f"({stats['bytes'] / max_bytes * 100:.1f}%)"
    )
    print(
        f"  Lines: {stats['lines']} | Headings: "
        f"H1={stats['h1']} H2={stats['h2']} H3={stats['h3']} "
        f"(total={stats['h1'] + stats['h2'] + stats['h3']})"
    )
    if stats["tashkeel"]:
        print(f"  Tashkeel marks: {stats['tashkeel']} (skipped safely during shaping)")

    if stats["bytes"] > max_bytes:
        print(f"  WARNING: File exceeds {max_kb} KiB fx-CG50 safe limit!", file=sys.stderr)
        ok = False

    if enc != "utf-8" or raw != cleaned.encode("utf-8"):
        if check_only:
            print("  NOTE: File would be normalized (BOM/CRLF/encoding/controls).")

    if stats["unsupported"]:
        samples = ", ".join(
            f"U+{cp:04X} (x{cnt})"
            for cp, cnt in sorted(stats["unsupported"].items())[:10]
        )
        more = ""
        if len(stats["unsupported"]) > 10:
            more = f" ... +{len(stats['unsupported']) - 10} more"
        print(f"  WARNING: Unsupported characters: {samples}{more}", file=sys.stderr)
        ok = False

    if not check_only:
        out_path = dst if dst is not None else src
        out_path.parent.mkdir(parents=True, exist_ok=True)
        out_path.write_bytes(cleaned.encode("utf-8"))
        print(f"  Wrote clean UTF-8 (no BOM, LF): {out_path}")
    else:
        print(f"  Check: {'PASS' if ok else 'ISSUES FOUND'}")

    return ok


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate and format Arabic UTF-8 .txt notes for Casio fx-CG50 ARNOTES."
    )
    parser.add_argument("input", type=Path, help="Input .txt file or directory")
    parser.add_argument("-o", "--output", type=Path, default=None, help="Output file or directory")
    parser.add_argument("--check", action="store_true", help="Validate only without writing")
    parser.add_argument("--strip-tashkeel", action="store_true", help="Remove Arabic diacritics")
    parser.add_argument("--max-kb", type=int, default=512, help="Safe file size limit in KiB (default: 512)")
    args = parser.parse_args()

    if not args.input.exists():
        print(f"Error: path not found: {args.input}", file=sys.stderr)
        return 1

    all_ok = True
    if args.input.is_dir():
        files = sorted(p for p in args.input.rglob("*.txt") if p.is_file())
        if not files:
            print("No .txt files found.")
            return 0
        for f in files:
            rel = f.relative_to(args.input)
            dst = (args.output / rel) if args.output is not None else f
            if not process_file(f, dst, args.check, args.strip_tashkeel, args.max_kb):
                all_ok = False
    else:
        if not process_file(args.input, args.output, args.check, args.strip_tashkeel, args.max_kb):
            all_ok = False

    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
