#!/usr/bin/env python3
"""Zero-dependency pixel-art sprite sheet helper and validator for Omarchy Pet Studio.

Draws on a crisp 48x52 pixel-art grid per cell and upscales 4x nearest-neighbor
to the exact 1536x1872 (8 columns x 9 rows, 192x208 cells) transparent RGBA PNG.

Quick usage:
    from petkit import PetSheet

    sheet = PetSheet()
    for i in range(6):
        c = sheet.cell("idle", i)
        c.ellipse(24, 30, 10, 9, "#f29d4b")
        c.outline("#231c29")
        c.align_baseline(44)
    sheet.mirror_row("running-right", "running-left")
    sheet.save("spritesheet.png")
    sheet.save_contact_sheet("contact.png")
    sheet.write_manifest("My Pet", "Short description.")

CLI validation:
    python3 petkit.py --check
"""

from __future__ import annotations

import hashlib
import json
import math
import struct
import sys
import zlib
from pathlib import Path

CELL_W = 48
CELL_H = 52
SCALE = 4
OUT_CELL_W = CELL_W * SCALE   # 192
OUT_CELL_H = CELL_H * SCALE   # 208
COLS = 8
ROWS = 9
SHEET_W = COLS * OUT_CELL_W   # 1536
SHEET_H = ROWS * OUT_CELL_H   # 1872

ROW_SPEC = (
    ("idle", 6),
    ("running-right", 8),
    ("running-left", 8),
    ("waving", 4),
    ("jumping", 5),
    ("failed", 8),
    ("waiting", 6),
    ("working", 6),
    ("review", 6),
)
ROW_INDEX = {name: idx for idx, (name, _) in enumerate(ROW_SPEC)}


def parse_color(color) -> tuple[int, int, int, int]:
    """Convert '#rrggbb', '#rrggbbaa', None, or RGBA tuple to (r, g, b, a)."""
    if color is None or color == "" or color == ".":
        return (0, 0, 0, 0)
    if isinstance(color, str):
        s = color.strip().lstrip("#")
        if len(s) == 3:
            s = "".join(ch * 2 for ch in s) + "ff"
        elif len(s) == 4:
            s = "".join(ch * 2 for ch in s)
        elif len(s) == 6:
            s += "ff"
        if len(s) != 8:
            raise ValueError(f"Unsupported color string: {color!r}")
        return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16), int(s[6:8], 16))
    if len(color) == 3:
        return (int(color[0]), int(color[1]), int(color[2]), 255)
    if len(color) == 4:
        return (int(color[0]), int(color[1]), int(color[2]), int(color[3]))
    raise ValueError(f"Unsupported color value: {color!r}")


def _png_chunk(tag: bytes, data: bytes) -> bytes:
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)


def encode_rgba_png(width: int, height: int, rgba: bytes | bytearray) -> bytes:
    """Encode an 8-bit RGBA buffer into a valid PNG byte string."""
    stride = width * 4
    if len(rgba) != stride * height:
        raise ValueError(f"Expected {stride * height} RGBA bytes, got {len(rgba)}")
    raw = bytearray((stride + 1) * height)
    for y in range(height):
        dst = y * (stride + 1)
        raw[dst] = 0  # Filter type: None
        src = y * stride
        raw[dst + 1:dst + 1 + stride] = rgba[src:src + stride]
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (
        b"\x89PNG\r\n\x1a\n"
        + _png_chunk(b"IHDR", ihdr)
        + _png_chunk(b"IDAT", zlib.compress(bytes(raw), 6))
        + _png_chunk(b"IEND", b"")
    )


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    if pb <= pc:
        return b
    return c


def decode_rgba_png(data: bytes) -> tuple[int, int, bytearray]:
    """Decode an 8-bit RGBA (or RGB/indexed+tRNS) PNG into (width, height, rgba)."""
    if not data.startswith(b"\x89PNG\r\n\x1a\n"):
        raise ValueError("File is not a PNG image.")
    pos = 8
    width = height = bit_depth = color_type = interlace = 0
    idat = bytearray()
    palette = None
    trns = None
    while pos + 8 <= len(data):
        length = struct.unpack(">I", data[pos:pos + 4])[0]
        tag = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if tag == b"IHDR":
            width, height, bit_depth, color_type, _, _, interlace = struct.unpack(">IIBBBBB", chunk)
        elif tag == b"PLTE":
            palette = chunk
        elif tag == b"tRNS":
            trns = chunk
        elif tag == b"IDAT":
            idat.extend(chunk)
        elif tag == b"IEND":
            break
    if interlace != 0 or bit_depth != 8:
        raise ValueError(f"Unsupported PNG format (bit_depth={bit_depth}, interlace={interlace}).")
    if color_type not in (3, 6):
        raise ValueError(f"PNG must have transparency (RGBA color_type=6 or indexed+tRNS); got color_type={color_type}.")
    if color_type == 3 and (palette is None or trns is None):
        raise ValueError("Indexed PNG is missing palette or transparency (tRNS).")
    bpp = 4 if color_type == 6 else 1
    stride = width * bpp
    raw = zlib.decompress(bytes(idat))
    if len(raw) != (stride + 1) * height:
        raise ValueError("Corrupt PNG image data.")

    recon = bytearray(stride * height)
    prev = bytearray(stride)
    for y in range(height):
        src = y * (stride + 1)
        ftype = raw[src]
        row = bytearray(raw[src + 1:src + 1 + stride])
        if ftype == 1:  # Sub
            for i in range(bpp, stride):
                row[i] = (row[i] + row[i - bpp]) & 0xFF
        elif ftype == 2:  # Up
            for i in range(stride):
                row[i] = (row[i] + prev[i]) & 0xFF
        elif ftype == 3:  # Average
            for i in range(stride):
                left = row[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:  # Paeth
            for i in range(stride):
                left = row[i - bpp] if i >= bpp else 0
                up = prev[i]
                up_left = prev[i - bpp] if i >= bpp else 0
                row[i] = (row[i] + _paeth(left, up, up_left)) & 0xFF
        elif ftype != 0:
            raise ValueError(f"Unsupported PNG filter type {ftype}.")
        recon[y * stride:(y + 1) * stride] = row
        prev = row

    if color_type == 6:
        return width, height, recon

    rgba = bytearray(width * height * 4)
    for i, idx in enumerate(recon):
        p = idx * 3
        a = trns[idx] if idx < len(trns) else 255
        rgba[i * 4:i * 4 + 4] = bytes((palette[p], palette[p + 1], palette[p + 2], a))
    return width, height, rgba


class Cell:
    """Single 48x52 pixel-art cell canvas."""

    def __init__(self, width: int = CELL_W, height: int = CELL_H):
        self.width = width
        self.height = height
        self.buf = bytearray(width * height * 4)

    def copy(self) -> "Cell":
        other = Cell(self.width, self.height)
        other.buf[:] = self.buf
        return other

    def clear(self) -> None:
        self.buf[:] = bytearray(self.width * self.height * 4)

    def get(self, x: int, y: int) -> tuple[int, int, int, int]:
        if 0 <= x < self.width and 0 <= y < self.height:
            i = (y * self.width + x) * 4
            return (self.buf[i], self.buf[i + 1], self.buf[i + 2], self.buf[i + 3])
        return (0, 0, 0, 0)

    def px(self, x: int, y: int, color) -> None:
        ix, iy = int(round(x)), int(round(y))
        if not (0 <= ix < self.width and 0 <= iy < self.height):
            return
        r, g, b, a = parse_color(color)
        i = (iy * self.width + ix) * 4
        if a == 255:
            self.buf[i:i + 4] = bytes((r, g, b, 255))
        elif a == 0:
            self.buf[i:i + 4] = b"\x00\x00\x00\x00"
        else:
            dr, dg, db, da = self.buf[i], self.buf[i + 1], self.buf[i + 2], self.buf[i + 3]
            oa = a + (da * (255 - a)) // 255
            if oa == 0:
                self.buf[i:i + 4] = b"\x00\x00\x00\x00"
            else:
                self.buf[i] = (r * a + dr * da * (255 - a) // 255) // oa
                self.buf[i + 1] = (g * a + dg * da * (255 - a) // 255) // oa
                self.buf[i + 2] = (b * a + db * da * (255 - a) // 255) // oa
                self.buf[i + 3] = oa

    def rect(self, x: int, y: int, w: int, h: int, color) -> None:
        x0, y0 = int(round(x)), int(round(y))
        for yy in range(y0, y0 + int(round(h))):
            for xx in range(x0, x0 + int(round(w))):
                self.px(xx, yy, color)

    def rrect(self, x: int, y: int, w: int, h: int, r: int, color) -> None:
        x0, y0, iw, ih = int(round(x)), int(round(y)), int(round(w)), int(round(h))
        rad = max(0, min(int(round(r)), iw // 2, ih // 2))
        for yy in range(y0, y0 + ih):
            for xx in range(x0, x0 + iw):
                dx = max(0, (x0 + rad) - xx, xx - (x0 + iw - 1 - rad))
                dy = max(0, (y0 + rad) - yy, yy - (y0 + ih - 1 - rad))
                if dx * dx + dy * dy <= rad * rad + rad * 0.35:
                    self.px(xx, yy, color)

    def ellipse(self, cx: float, cy: float, rx: float, ry: float, color) -> None:
        if rx <= 0 or ry <= 0:
            return
        x0 = max(0, int(math.floor(cx - rx - 1)))
        x1 = min(self.width - 1, int(math.ceil(cx + rx + 1)))
        y0 = max(0, int(math.floor(cy - ry - 1)))
        y1 = min(self.height - 1, int(math.ceil(cy + ry + 1)))
        for yy in range(y0, y1 + 1):
            ny = (yy - cy) / ry
            for xx in range(x0, x1 + 1):
                nx = (xx - cx) / rx
                if nx * nx + ny * ny <= 1.0:
                    self.px(xx, yy, color)

    def line(self, x0: int, y0: int, x1: int, y1: int, color, thickness: int = 1) -> None:
        ix0, iy0, ix1, iy1 = int(round(x0)), int(round(y0)), int(round(x1)), int(round(y1))
        dx, dy = abs(ix1 - ix0), abs(iy1 - iy0)
        sx = 1 if ix0 < ix1 else -1
        sy = 1 if iy0 < iy1 else -1
        err = dx - dy
        half = max(0, thickness // 2)
        while True:
            if thickness <= 1:
                self.px(ix0, iy0, color)
            else:
                self.rect(ix0 - half, iy0 - half, thickness, thickness, color)
            if ix0 == ix1 and iy0 == iy1:
                break
            e2 = 2 * err
            if e2 > -dy:
                err -= dy
                ix0 += sx
            if e2 < dx:
                err += dx
                iy0 += sy

    def poly(self, points, color) -> None:
        pts = [(float(px), float(py)) for px, py in points]
        if len(pts) < 3:
            return
        min_y = max(0, int(math.floor(min(p[1] for p in pts))))
        max_y = min(self.height - 1, int(math.ceil(max(p[1] for p in pts))))
        n = len(pts)
        for y in range(min_y, max_y + 1):
            scan = y + 0.5
            xs = []
            for i in range(n):
                x1, y1 = pts[i]
                x2, y2 = pts[(i + 1) % n]
                if (y1 <= scan < y2) or (y2 <= scan < y1):
                    xs.append(x1 + (scan - y1) * (x2 - x1) / (y2 - y1))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                x_start = max(0, int(math.ceil(xs[i] - 0.5)))
                x_end = min(self.width, int(math.ceil(xs[i + 1] - 0.5)))
                for x in range(x_start, x_end):
                    self.px(x, y, color)

    def stamp(self, pattern: str | list[str], palette: dict[str, object], x: int = 0, y: int = 0,
              flip_x: bool = False) -> None:
        """Draw a character-grid pixel map at (x, y). '.' and ' ' are transparent."""
        rows = [line for line in pattern.splitlines() if line] if isinstance(pattern, str) else list(pattern)
        for dy, row in enumerate(rows):
            line = row[::-1] if flip_x else row
            for dx, ch in enumerate(line):
                if ch in (".", " "):
                    continue
                if ch in palette:
                    self.px(x + dx, y + dy, palette[ch])

    def outline(self, color="#231c29", mode: str = "4") -> None:
        """Add a crisp 1px pixel-art outline around all currently opaque pixels."""
        rgba = parse_color(color)
        offsets = [(-1, 0), (1, 0), (0, -1), (0, 1)]
        if mode == "8":
            offsets += [(-1, -1), (1, -1), (-1, 1), (1, 1)]
        to_paint = []
        for y in range(self.height):
            for x in range(self.width):
                if self.buf[(y * self.width + x) * 4 + 3] > 0:
                    continue
                for ox, oy in offsets:
                    nx, ny = x + ox, y + oy
                    if 0 <= nx < self.width and 0 <= ny < self.height:
                        if self.buf[(ny * self.width + nx) * 4 + 3] > 0:
                            to_paint.append((x, y))
                            break
        for x, y in to_paint:
            i = (y * self.width + x) * 4
            self.buf[i:i + 4] = bytes(rgba)

    def flip_x(self) -> "Cell":
        out = Cell(self.width, self.height)
        for y in range(self.height):
            for x in range(self.width):
                src = (y * self.width + x) * 4
                dst = (y * self.width + (self.width - 1 - x)) * 4
                out.buf[dst:dst + 4] = self.buf[src:src + 4]
        return out

    def shift(self, dx: int, dy: int) -> None:
        dx, dy = int(round(dx)), int(round(dy))
        if dx == 0 and dy == 0:
            return
        src = bytes(self.buf)
        self.clear()
        for y in range(self.height):
            ny = y + dy
            if not (0 <= ny < self.height):
                continue
            for x in range(self.width):
                nx = x + dx
                if 0 <= nx < self.width:
                    si = (y * self.width + x) * 4
                    di = (ny * self.width + nx) * 4
                    self.buf[di:di + 4] = src[si:si + 4]

    def bbox(self) -> tuple[int, int, int, int] | None:
        min_x, min_y, max_x, max_y = self.width, self.height, -1, -1
        for y in range(self.height):
            for x in range(self.width):
                if self.buf[(y * self.width + x) * 4 + 3] > 0:
                    if x < min_x:
                        min_x = x
                    if x > max_x:
                        max_x = x
                    if y < min_y:
                        min_y = y
                    if y > max_y:
                        max_y = y
        return None if max_x < 0 else (min_x, min_y, max_x, max_y)

    def align_baseline(self, target_y: int = 44) -> None:
        """Shift vertically so the sprite's bottom pixel lands on target_y (44 -> y=179 in 192x208)."""
        box = self.bbox()
        if box is not None:
            self.shift(0, target_y - box[3])


class PetSheet:
    """8x9 sprite sheet of 48x52 pixel-art cells, exported 4x nearest-neighbor to 1536x1872."""

    def __init__(self):
        self.cells: dict[tuple[int, int], Cell] = {}
        for row, (_, count) in enumerate(ROW_SPEC):
            for col in range(count):
                self.cells[(row, col)] = Cell()

    def _row_idx(self, row: int | str) -> int:
        if isinstance(row, str):
            if row not in ROW_INDEX:
                raise KeyError(f"Unknown animation row {row!r}. Valid rows: {list(ROW_INDEX)}")
            return ROW_INDEX[row]
        return int(row)

    def cell(self, row: int | str, col: int) -> Cell:
        r = self._row_idx(row)
        key = (r, int(col))
        if key not in self.cells:
            name, count = ROW_SPEC[r]
            raise IndexError(f"Row {r} ({name}) expects col in 0..{count - 1}, got {col}")
        return self.cells[key]

    def set_cell(self, row: int | str, col: int, cell: Cell) -> None:
        r = self._row_idx(row)
        self.cells[(r, int(col))] = cell

    def mirror_row(self, src_row: int | str = "running-right", dst_row: int | str = "running-left") -> None:
        sr = self._row_idx(src_row)
        dr = self._row_idx(dst_row)
        count = ROW_SPEC[sr][1]
        if ROW_SPEC[dr][1] != count:
            raise ValueError("Source and destination rows must have the same frame count.")
        for col in range(count):
            self.cells[(dr, col)] = self.cells[(sr, col)].flip_x()

    def render_rgba(self) -> bytearray:
        out = bytearray(SHEET_W * SHEET_H * 4)
        for (row, col), cell in self.cells.items():
            ox = col * OUT_CELL_W
            oy = row * OUT_CELL_H
            cbuf = cell.buf
            for y in range(CELL_H):
                # Build one scaled scanline (192 * 4 bytes) and copy SCALE times
                line = bytearray(OUT_CELL_W * 4)
                row_off = y * CELL_W * 4
                for x in range(CELL_W):
                    px = cbuf[row_off + x * 4:row_off + x * 4 + 4]
                    if px[3] == 0:
                        continue
                    dx = x * SCALE * 4
                    line[dx:dx + SCALE * 4] = px * SCALE
                for sy in range(SCALE):
                    dst = ((oy + y * SCALE + sy) * SHEET_W + ox) * 4
                    out[dst:dst + OUT_CELL_W * 4] = line
        return out

    def save(self, path: str | Path = "spritesheet.png") -> Path:
        dest = Path(path)
        dest.write_bytes(encode_rgba_png(SHEET_W, SHEET_H, self.render_rgba()))
        return dest

    def save_contact_sheet(self, path: str | Path = "contact.png") -> Path:
        """Save a 2x-scaled (768x936) dark checkerboard contact sheet for quick visual inspection."""
        scale = 2
        cw, ch = CELL_W * scale, CELL_H * scale  # 96x104
        w, h = COLS * cw, ROWS * ch              # 768x936
        out = bytearray(w * h * 4)
        # Checkerboard background + cell borders
        for y in range(h):
            cy = y % ch
            for x in range(w):
                cx = x % cw
                i = (y * w + x) * 4
                if cx == 0 or cy == 0:
                    out[i:i + 4] = b"\x37\x41\x3b\xff"
                elif ((x // 8) + (y // 8)) % 2 == 0:
                    out[i:i + 4] = b"\x1b\x22\x1e\xff"
                else:
                    out[i:i + 4] = b"\x22\x2a\x25\xff"
        # Composite sprites at 2x
        for (row, col), cell in self.cells.items():
            ox, oy = col * cw, row * ch
            for y in range(CELL_H):
                for x in range(CELL_W):
                    r, g, b, a = cell.get(x, y)
                    if a == 0:
                        continue
                    for sy in range(scale):
                        for sx in range(scale):
                            i = ((oy + y * scale + sy) * w + (ox + x * scale + sx)) * 4
                            if a == 255:
                                out[i:i + 4] = bytes((r, g, b, 255))
                            else:
                                inv = 255 - a
                                out[i] = (r * a + out[i] * inv) // 255
                                out[i + 1] = (g * a + out[i + 1] * inv) // 255
                                out[i + 2] = (b * a + out[i + 2] * inv) // 255
                                out[i + 3] = 255
        dest = Path(path)
        dest.write_bytes(encode_rgba_png(w, h, out))
        return dest

    def write_manifest(self, display_name: str, description: str, path: str | Path = "pet.json",
                       spritesheet_path: str = "spritesheet.png") -> Path:
        dest = Path(path)
        payload = {
            "displayName": display_name.strip(),
            "description": description.strip(),
            "spritesheetPath": spritesheet_path,
        }
        dest.write_text(json.dumps(payload, indent=2) + "\n", encoding="utf-8")
        return dest


def check_bundle(manifest_path: str | Path = "pet.json") -> tuple[bool, list[str], list[str]]:
    """Validate pet.json and its spritesheet for structure AND animation quality."""
    errors: list[str] = []
    warnings: list[str] = []
    mpath = Path(manifest_path)
    if not mpath.is_file():
        return False, [f"Missing manifest: {mpath}"], []
    try:
        manifest = json.loads(mpath.read_text(encoding="utf-8"))
    except Exception as exc:
        return False, [f"Invalid JSON in {mpath}: {exc}"], []
    if not isinstance(manifest, dict):
        return False, ["pet.json must contain a JSON object."], []
    for key in ("displayName", "description", "spritesheetPath"):
        if not str(manifest.get(key, "")).strip():
            errors.append(f"pet.json is missing a non-empty '{key}'.")
    sheet_rel = str(manifest.get("spritesheetPath", "spritesheet.png"))
    spath = mpath.parent / sheet_rel
    if not spath.is_file():
        errors.append(f"Missing spritesheet: {spath}")
        return False, errors, warnings
    try:
        w, h, rgba = decode_rgba_png(spath.read_bytes())
    except Exception as exc:
        errors.append(f"Could not decode PNG {spath}: {exc}")
        return False, errors, warnings

    if (w, h) not in ((1536, 1872), (1536, 2288)):
        errors.append(f"Expected 1536x1872 (or 1536x2288) PNG, got {w}x{h}.")
        return False, errors, warnings

    def extract_cell(row: int, col: int) -> bytes:
        out = bytearray(OUT_CELL_W * OUT_CELL_H * 4)
        for y in range(OUT_CELL_H):
            src = ((row * OUT_CELL_H + y) * w + col * OUT_CELL_W) * 4
            out[y * OUT_CELL_W * 4:(y + 1) * OUT_CELL_W * 4] = rgba[src:src + OUT_CELL_W * 4]
        return bytes(out)

    row_hashes: dict[str, list[str]] = {}
    row_max_y: dict[str, list[int]] = {}
    row_cells: dict[str, list[bytes]] = {}

    for row, (name, count) in enumerate(ROW_SPEC):
        hashes = []
        max_ys = []
        cells = []
        clipped = 0
        for col in range(COLS):
            cb = extract_cell(row, col)
            vis = 0
            trans = 0
            max_y = -1
            border_hit = False
            for y in range(OUT_CELL_H):
                row_off = y * OUT_CELL_W * 4
                for x in range(OUT_CELL_W):
                    a = cb[row_off + x * 4 + 3]
                    if a > 0:
                        vis += 1
                        if y > max_y:
                            max_y = y
                        if x == 0 or x == OUT_CELL_W - 1 or y == 0 or y == OUT_CELL_H - 1:
                            border_hit = True
                    else:
                        trans += 1
            if col < count:
                if vis == 0:
                    errors.append(f"Required cell row {row} ({name}) col {col} is blank.")
                elif trans == 0:
                    errors.append(f"Required cell row {row} ({name}) col {col} has no transparent background.")
                elif vis < 256:
                    warnings.append(f"Cell row {row} ({name}) col {col} is tiny ({vis} visible pixels).")
                if border_hit:
                    clipped += 1
                hashes.append(hashlib.md5(cb).hexdigest())
                max_ys.append(max_y)
                cells.append(cb)
            else:
                if vis > 0:
                    errors.append(f"Unused cell row {row} ({name}) col {col} must be fully transparent ({vis} opaque pixels).")
        if clipped:
            errors.append(f"Row {row} ({name}) touches the cell border in {clipped}/{count} frame(s); add margin to prevent clipping.")
        unique_count = len(set(hashes))
        min_unique = min(count, 3)
        if unique_count < min_unique:
            errors.append(f"Row {row} ({name}) has only {unique_count}/{count} unique frames; animate distinct poses.")
        row_hashes[name] = hashes
        row_max_y[name] = max_ys
        row_cells[name] = cells

    # Check jumping actually leaves the idle baseline
    if row_max_y.get("idle") and row_max_y.get("jumping"):
        idle_base = max(row_max_y["idle"])
        jump_lift = idle_base - min(row_max_y["jumping"])
        if jump_lift < 12:
            errors.append(f"Jumping row barely lifts off the baseline (lift={jump_lift}px; expected >= 12px).")

    # Check grounded baseline consistency across grounded rows
    if row_max_y.get("idle"):
        idle_base = round(sum(row_max_y["idle"]) / len(row_max_y["idle"]))
        for name in ("waving", "waiting", "working", "review"):
            ys = [y for y in row_max_y.get(name, []) if y >= 0]
            if ys and max(abs(y - idle_base) for y in ys) > 16:
                warnings.append(f"Row '{name}' baseline ({min(ys)}..{max(ys)}) drifts from idle baseline (~{idle_base}).")

    # Check state distinctness vs idle (reject copy-pasted idle rows)
    idle_set = set(row_hashes.get("idle", []))
    for name in ("waving", "failed", "waiting", "working", "review"):
        overlap = len(set(row_hashes.get(name, [])) & idle_set)
        if overlap == len(set(row_hashes.get(name, []))) and overlap > 0:
            errors.append(f"Row '{name}' reuses identical frames from 'idle'; give it distinct poses/props.")

    return len(errors) == 0, errors, warnings


def main(argv: list[str]) -> int:
    if "--check" in argv:
        manifest = "pet.json"
        for i, arg in enumerate(argv):
            if arg == "--manifest" and i + 1 < len(argv):
                manifest = argv[i + 1]
        ok, errors, warnings = check_bundle(manifest)
        for warn in warnings:
            print(f"WARN: {warn}")
        for err in errors:
            print(f"FAIL: {err}")
        if ok:
            print("PASS: pet.json and spritesheet.png passed all structure and animation quality checks.")
            return 0
        return 1
    print("Usage: python3 petkit.py --check [--manifest pet.json]")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
