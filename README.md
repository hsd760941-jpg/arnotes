# ARNOTES — Arabic UTF-8 Note Reader for Casio fx-CG50

`ARNOTES` is a lightweight native C add-in (`.g3a`) for the **Casio fx-CG50** built with **fxSDK + gint**. It renders Arabic UTF-8 `.txt` notes directly on the 396×224 VRAM with full letter shaping, Lam-Alef ligatures, RTL/LTR BiDi text ordering, colored `#` headings, smooth vertical scrolling, a Jump-to-Heading menu, and ASCII/tag search.

---

## Features

- **Embedded 12×16 Arabic + ASCII Bitmap Font** (`src/font_ar.h`, ~9.1 KiB in flash ROM, 0 bytes RAM):
  - Printable ASCII (`U+0020..U+007E`)
  - Arabic Presentation Forms-B (`U+FE70..U+FEFF`)
  - Arabic-Indic digits (`٠..٩`, `U+0660..U+0669`)
  - Arabic & math punctuation (`، ؛ ؟ ـ « » • – — × ÷ ± ° ² ³`)
- **Arabic Shaping & BiDi**:
  - Isolated, initial, medial, and final forms (`U+0621..U+064A` + `U+0671`)
  - All four mandatory Lam-Alef ligatures (`لا`, `لأ`, `لإ`, `لآ`)
  - Diacritic-transparent shaping (tashkeel marks never break letter joins)
  - RTL base lines with embedded English words, numbers, dates, and math formulas kept LTR
  - Paired bracket mirroring (`( ) [ ] { } < > « »`)
- **Dark High-Contrast UI**:
  - Color-coded Markdown headings: `#` (Gold), `##` (Cyan), `###` (Mint)
  - Bullet list formatting for `- ` and `• `
  - File & folder browser starting at `\fls0\ARNOTES\` (falls back gracefully to `\fls0\` if missing)
  - Smooth pixel scrolling (`UP`/`DOWN`, `F1`/`F2` page up/down)
  - **F3 Jump-to-Heading Menu** listing all `#`/`##`/`###` sections
  - **F4 Search** for ASCII words, numbers, formulas, or `#` heading tags (`Prev`/`Next` cycling with `F1`/`F2` or `LEFT`/`RIGHT`)
- **Companion Python Tool** (`tools/convert_ar.py`, stdlib-only): validates and converts UTF-8/UTF-16/Windows-1256 files into clean UTF-8 (no BOM, LF).

---

## Controls

### File Browser
| Key | Action |
|---|---|
| `UP` / `DOWN` | Select file or folder |
| `F1` / `F2` | Page up / Page down |
| `EXE` | Open folder or read `.txt` file |
| `F5` | Toggle between `\fls0\ARNOTES\` and `\fls0\` |
| `EXIT` / `F6` | Parent folder (or exit add-in at root) |

### Note Reader
| Key | Action |
|---|---|
| `UP` / `DOWN` | Smooth vertical scroll (6 px step) |
| `F1` / `F2` | Page up / Page down (or Prev / Next match during search) |
| `LEFT` / `RIGHT` | Prev / Next match during active search |
| `F3` | Jump-to-Heading menu (`#`, `##`, `###`) |
| `F4` | Search (ASCII / numbers / heading tags) |
| `F5` | Clear active search highlight |
| `EXIT` / `F6` | Return to file browser |

### F4 Search Dialog
| Key | Action |
|---|---|
| `ALPHA` / `F6` | Toggle `[ABC]` / `[123]` input mode |
| `F5` | Insert `#` |
| `DEL` | Backspace |
| `AC/ON` | Clear query |
| `EXE` | Run search and jump to first match |
| `EXIT` | Cancel |

---

## Building `ARNOTES.g3a`

### Option 1: GitHub Actions (Zero Local Installs)
1. Push this folder to a GitHub repository.
2. Open the **Actions** tab → **Build ARNOTES.g3a (fx-CG50)**.
3. Download the **`ARNOTES-fxCG50`** artifact (`ARNOTES.g3a` + `test_ar.txt`).

### Option 2: Docker (Local)
```powershell
# Using helper script:
.\build.ps1

# Or extract directly via multi-stage Docker build:
docker build --target export --output dist .
```

### Option 3: WSL 2 (Ubuntu with fxSDK + gint)
```bash
fxsdk build-cg
```
`build.ps1` automatically detects WSL if Docker is not installed.

---

## Installing on the fx-CG50

1. Connect the fx-CG50 to your PC via USB and press **F1 (USB Flash)**.
2. Copy **`ARNOTES.g3a`** to the **root** of the calculator's USB drive (`\fls0\`).
3. Create folder **`ARNOTES`** on the USB drive (`\fls0\ARNOTES\`).
4. Copy **`sample/test_ar.txt`** (and your own UTF-8 `.txt` notes) into **`\fls0\ARNOTES\`**.
5. Safely eject USB and launch **ARNOTES** from the fx-CG50 Main Menu.

---

## Preparing Your Own Arabic Notes

```powershell
# Validate a file without modifying it:
python tools/convert_ar.py --check my_notes.txt

# Convert Windows-1256 / UTF-16 / CRLF to clean fx-CG50 UTF-8:
python tools/convert_ar.py my_notes.txt -o ARNOTES\my_notes.txt

# Strip tashkeel (diacritics) if desired:
python tools/convert_ar.py my_notes.txt --strip-tashkeel -o ARNOTES\my_notes.txt
```

## Regenerating the Font or Menu Icons

```powershell
# Windows Python 3 (stdlib only, no pip packages required):
python tools/gen_font.py
```

## Running Logic Tests & Generating Screen Previews

```powershell
python tests/test_logic.py
```
Outputs `tests/preview_reader.png` and `tests/preview_headings.png` (396×224) rendered directly from `src/font_ar.h`.
