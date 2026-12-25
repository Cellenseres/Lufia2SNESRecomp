#!/usr/bin/env python3
"""Exports the game text, builds language files and converts European ROMs.

The tool works on the gamedata folder that the game writes on its first start.
"""

import argparse
import collections
import json
import re
import struct
import sys
import zlib
from pathlib import Path

IMAGE_SIZE = 0x2804C8
EXTRA_START = 0x288000
IMAGE_LIMIT = 0x400000
FILES = ("text", "font", "graphics", "music", "maps", "tables")
HEADER = struct.Struct("<4sHHIII")

SCENE_COUNT = 242
SCENE_TABLE = 0x878010
SCENE_BANK = 0x87
MAP_NAMES = 0x878810
LONG_WORDS = 0x8EEA00
LONG_WORD_COUNT = 640
LONG_WORDS_END = 0x8EFD2E
SHORT_WORDS = 0x9EDDCC
SHORT_WORDS_END = 0x9EF3A8
DESCRIPTIONS = 0x978000
DESCRIPTIONS_END = 0x97B126
FONT = 0x9AF970
FONT_SIZE = 0x600
RESOURCES = 0x138000
# Pictures in banks B9-BF that can move to the extended area
MOVABLE_RESOURCES = range(333, 348)

# name, address, entry count, text width
FIXED = (
    ("item", 0x9EC7E8, 467, 12),
    ("spell", 0x95FA5B, 40, 8),
    ("monster", 0x9685C0, 224, 13),
    ("capsule", 0x97DCB8, 35, 12),
)
# name, address, entry count, offsets count from the table
TABLES = (
    ("technique", 0x848F10, 168, False),
    ("skill", 0xA5DF00, 78, True),
    ("battle", 0x85EFD3, 7, False),
    ("attack", 0x85F2D7, 138, False),
    ("town", 0x8ED06E, 28, False),
)
TABLE_ENDS = {"technique": 0x849B3E, "skill": 0xA5E2FD, "battle": 0x85F030,
              "attack": 0x85FAAC, "town": 0x8ED1E9}
# Bytes before the text: technique data, a name marker, the place on the map
TABLE_HEADS = {"technique": 6, "attack": 1, "town": 3}

# Letters of the European fonts outside ASCII or at another place
EUROPEAN_LETTERS = {
    0x10: "À", 0x11: "Á", 0x12: "È", 0x13: "É", 0x14: "Ë", 0x15: "Ï", 0x16: "Ò", 0x17: "Ó",
    0x18: "Ö", 0x19: "Ù", 0x1A: "Ú", 0x1B: "Ü", 0x1C: "à", 0x1D: "á", 0x1E: "è", 0x1F: "é",
    0x22: "ë", 0x23: "ï", 0x24: "ò", 0x26: "ó", 0x28: "ö", 0x29: "ù", 0x2A: "ú", 0x3B: "ü",
    0x3C: "ä", 0x3D: "Ä", 0x3E: "í", 0x5B: "(", 0x5C: "ñ", 0x5D: ")", 0x5E: "Ñ", 0x60: "¿",
    0x7B: "“", 0x7C: "ß", 0x7D: "”", 0x7E: "ê", 0x7F: "¡"}


class TextError(Exception):
    pass


def offset(address):
    return (address >> 16 & 0x7F) << 15 | address & 0x7FFF


def address(position):
    return (0x80 + (position >> 15)) << 16 | position & 0x7FFF | 0x8000


def word(data, position):
    return data[position] | data[position + 1] << 8


def put_word(data, position, value):
    data[position:position + 2] = struct.pack("<H", value & 0xFFFF)


# ---------------------------------------------------------------- data files

# Window sizes and text positions in the code.
# LAYOUT_LOADS in native_continuations.py names the same instructions.
LAYOUT = (
    0x829BB1, 0x82E4AA, 0x82E4C3, 0x82E4C7, 0x82EE20, 0x82EF53,
    0x82F155, 0x84AEE9, 0x84AEFB, 0x84AF07, 0x84C57D, 0x84C58C,
    0x84C598, 0x84C5A4, 0x85A94F, 0x85A95A, 0x85A95D)
LAYOUT_BYTES = {offset(start) + byte for start in LAYOUT for byte in (1, 2)}

class Image:
    def __init__(self, folder):
        self.data = bytearray(b"\x42" * IMAGE_LIMIT)
        self.present = bytearray(IMAGE_LIMIT)
        for kind, name in enumerate(FILES, 1):
            size = self.apply(folder / f"{name}.dat", kind)
            if size != IMAGE_SIZE:
                raise TextError(f"{name}.dat has an unexpected image size")
        self.base = bytes(self.data)
        self.base_present = bytes(self.present)
        self.extra = EXTRA_START
        self.free = collections.defaultdict(list)
        for bank in (0x84, 0x85, 0x8E):
            start = None
            for position in range(offset(bank << 16), offset(bank << 16) + 0x8001):
                gap = position < offset(bank << 16) + 0x8000 and self.is_free(position)
                if gap and start is None:
                    start = position
                elif not gap and start is not None:
                    self.release(bank, start, position)
                    start = None

    def apply(self, path, kind):
        raw = path.read_bytes()
        magic, version, file_kind, size, count, crc = HEADER.unpack_from(raw)
        body = raw[HEADER.size:]
        if magic != b"L2GD" or version != 1 or file_kind != kind or zlib.crc32(body) != crc:
            raise TextError(f"{path} is damaged or not a data file")
        payload = count * 8
        for index in range(count):
            start, length = struct.unpack_from("<II", body, index * 8)
            self.data[start:start + length] = body[payload:payload + length]
            self.present[start:start + length] = b"\1" * length
            payload += length
        return size

    def apply_language(self, path):
        self.extra = max(self.extra, self.apply(path, 1))
        for bank, runs in list(self.free.items()):
            self.free[bank] = [
                run for start, end in runs for run in self.unused(start, end)]

    def is_free(self, position):
        return not self.present[position] and position not in LAYOUT_BYTES

    def unused(self, start, end):
        run = None
        for position in range(start, end + 1):
            gap = position < end and self.is_free(position)
            if gap and run is None:
                run = position
            elif not gap and run is not None:
                if position - run >= 32:
                    yield run, position
                run = None

    def release(self, bank, start, end):
        if end - start >= 32:
            self.free[bank].append((start, end))

    def write(self, position, data):
        self.data[position:position + len(data)] = data
        self.present[position:position + len(data)] = b"\1" * len(data)

    def allocate(self, bank, size):
        runs = self.free[bank]
        fitting = [run for run in runs if run[1] - run[0] >= size]
        if not fitting:
            raise TextError(f"bank {bank:02X} has no room for {size} more bytes")
        start, end = run = min(fitting, key=lambda r: r[1] - r[0])
        runs.remove(run)
        if end - start - size:
            runs.append((start + size, end))
        return start

    def allocate_extra(self, size, bank_offset=None):
        if bank_offset is not None:
            self.extra += bank_offset - self.extra & 0x7FFF
        start = self.extra
        self.extra += size
        if self.extra > IMAGE_LIMIT:
            raise TextError("the text does not fit into the extended area")
        return start

    def resource(self, data, index):
        entry = RESOURCES + 3 * index
        return RESOURCES + int.from_bytes(data[entry:entry + 3], "little")

    def extend_scene_room(self, wanted_end):
        """Moves pictures away until the scenes can grow to this position."""
        for index in MOVABLE_RESOURCES:
            start, end = self.resource(self.base, index), self.resource(self.base, index + 1)
            if start >= wanted_end:
                return
            if self.resource(self.data, index) == start:
                place = self.allocate_extra(end - start, start & 0x7FFF)
                self.write(place, self.base[start:end])
                self.write(RESOURCES + 3 * index, (place - RESOURCES).to_bytes(3, "little"))
        if end < wanted_end:
            raise TextError(f"the scenes are {wanted_end - end} bytes too long")

    def save(self, path):
        ranges = []
        for position in range(max(self.extra, IMAGE_SIZE)):
            if self.present[position] and (
                    self.data[position] != self.base[position] or not self.base_present[position]):
                if ranges and position - ranges[-1][1] < 8 and all(
                        self.present[ranges[-1][1]:position]):
                    ranges[-1][1] = position + 1
                else:
                    ranges.append([position, position + 1])
        size = IMAGE_SIZE
        if self.extra > EXTRA_START:
            size = (self.extra + 0x7FFF) & ~0x7FFF
        body = b"".join(struct.pack("<II", a, b - a) for a, b in ranges)
        body += b"".join(bytes(self.data[a:b]) for a, b in ranges)
        path.write_bytes(HEADER.pack(b"L2GD", 1, 1, size, len(ranges), zlib.crc32(body)) + body)


# ------------------------------------------------------------- scene scripts

SCENE_OPERANDS = {}
for _count, _codes in (
        (0, "00 01 02 03 08 09 0B 0C 0D 0E 0F 11 19 28 39 3C 3E 3F 40 42 4E 50 51 56 57 5C "
            "5D 61 62 63 64 65 66 67 6B 70 71 72 75 76 78 79 82 84 88 8A 97 A4 A6 AA AD B5 "
            "B8 BB BC C5 C7 CC"),
        (1, "04 05 06 07 13 17 18 1A 1B 2B 2C 2D 2E 36 37 38 3B 3D 47 49 4A 4B 4C 4D 4F 52 "
            "53 54 55 58 59 5E 5F 69 6F 74 77 7C 7D 7E 7F 80 81 83 89 92 99 9A 9D 9E A2 A5 "
            "A7 A8 AB AE B0 B3 B7 B9 BA BE CB"),
        (2, "0A 1C 1D 1E 1F 20 21 22 23 24 25 26 27 30 31 32 33 34 3A 43 48 5B 60 68 73 7A "
            "7B 85 86 87 91 98 A1 A3 A9 AC AF B1 B2 B6 BD C1 C4 C6"),
        (3, "15 16 29 2A 2F 35 44 45 46 5A 6A 6C 8B 8C 8E 8F 90 93 94 95 96 9C 9F B4 BF C0 CA"),
        (5, "9B"), (6, "8D A0 C2 C3"), (7, "C8 C9")):
    for _code in _codes.split():
        SCENE_OPERANDS[int(_code, 16)] = _count

STARTS_TEXT = {0x08, 0x10, 0x13, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x9E}
STOPS_TEXT = {0x01, 0x0B}
ENDS_SCRIPT = {0x00, 0x12, 0x16, 0x18, 0x19, 0x1C, 0x42, 0xA5}
VISIBLE = {0x03, 0x05, 0x06, 0x09, 0x0A, 0x0C, 0x0D, 0x0E, 0x0F}
LINE_ENDINGS = {0x0C: "?", 0x0D: "!", 0x0E: ",", 0x0F: "."}

Unit = collections.namedtuple("Unit", "start end text targets")


def condition(data, position):
    targets = []
    while True:
        kind = data[position]
        position += 1
        if kind == 0xFF:
            return position, targets
        if kind & 0xC0 == 0xC0:
            position += {0xC0: 4, 0xC8: 3, 0xD0: 3, 0xD8: 3}.get(kind & 0xF8, 2)
        elif kind & 0x20:
            targets.append(position)
            position += 2
        else:
            position += 2 if kind & 0x10 else 1


def scene_unit(data, start, text):
    code = data[start]
    targets = []
    if text and code >= 0x10:
        return Unit(start, start + 1, True, targets)
    if code == 0x14:
        end, targets = condition(data, start + 1)
    elif code in (0x10, 0x12):
        first = start + (2 if code == 0x10 else 3)
        targets = [first + 2 * i for i in range(data[first - 1])]
        end = first + 2 * len(targets)
    elif code == 0x41:
        end = start + 3 + (data[start + 2] != 0xFF and data[start + 1] & 0xF0 == 0x60)
    elif code in (0x6D, 0x6E):
        end = data.index(0, start + 3) + 1
    elif code in SCENE_OPERANDS:
        end = start + 1 + SCENE_OPERANDS[code]
        if code in (0x15, 0x6A):
            targets = [start + 2]
        elif code == 0x1C:
            targets = [start + 1]
    else:
        raise TextError(f"unknown script code {code:02X} at {address(start):06X}")
    return Unit(start, end, text, targets)


class Scene:
    def __init__(self, image, index):
        self.data = data = image.data
        self.entry = offset(SCENE_TABLE) + 8 * index
        self.index = index
        low = word(data, self.entry) + 0x8000
        bank = SCENE_BANK + data[self.entry + 2]
        self.base = ((bank & 0x7F) << 15) + (low - 0x8000 & 0xFFFF)
        self.words = [self.base + 2 + 2 * i for i in range(6)]
        self.units = {}
        self.starts = set()
        self.end = self.base
        pending = []
        for table in range(6):
            record = self.target(self.words[table])
            while data[record] != 0xFF:
                self.words.append(record + 1)
                if (table, data[record]) == (0, 3):
                    self.starts.add(self.target(record + 1))
                else:
                    pending.append((self.target(record + 1), False))
                record += 3
            self.end = max(self.end, record + 1)
        self.starts.update(start for start, _ in pending)
        while pending:
            position, text = pending.pop()
            while position not in self.units:
                unit = scene_unit(data, position, text)
                self.units[position] = unit
                self.end = max(self.end, unit.end)
                code = data[position]
                if not (text and code >= 0x10):
                    if code in STARTS_TEXT:
                        text = True
                    elif code in STOPS_TEXT:
                        text = False
                    for target in unit.targets:
                        self.words.append(target)
                        self.starts.add(self.target(target))
                        pending.append((self.target(target), text and code != 0x10))
                    if code in ENDS_SCRIPT:
                        break
                position = unit.end

    def target(self, operand):
        return self.base + word(self.data, operand)

    def runs(self):
        """Stretches of text without a jump target inside."""
        found, current = [], []

        def close():
            while current and self.data[current[-1].start] < 0x10 and \
                    self.data[current[-1].start] not in VISIBLE:
                current.pop()
            if any(self.data[u.start] in VISIBLE or self.data[u.start] >= 0x10 for u in current):
                found.append(list(current))
            current.clear()

        for start in sorted(self.units):
            unit = self.units[start]
            code = self.data[start]
            if current and (current[-1].end != start or start in self.starts):
                close()
            visible = unit.text and (code >= 0x10 or code in VISIBLE)
            if visible or (current and unit.text and not unit.targets and
                           code not in ENDS_SCRIPT | STOPS_TEXT | STARTS_TEXT):
                current.append(unit)
            else:
                close()
        close()
        return found

    def referenced(self, start):
        back = word(self.data, start + 1)
        source = start + 1 - (back & 0xFFF)
        return source, (back >> 12) + 2

    def rebuild(self, limit, edits):
        """The scene with new text runs."""
        data = self.data
        edited = {}
        for run, new in edits:
            edited[run[0].start] = (run[-1].end, new)
        inside = [(start, end) for start, (end, _) in edited.items()]
        for start in sorted(self.units):
            if not self.units[start].text or data[start] != 0x0A:
                continue
            if any(a <= start < b for a, b in inside):
                continue
            source, length = self.referenced(start)
            if any(a < start and b > source for a, b in inside):
                edited[start] = (start + 3, bytes(data[source:source + length]))
        output, moved, position = bytearray(), {}, self.base
        while position < limit:
            if position in edited:
                end, new = edited[position]
                moved[position] = len(output)
                output += new
                position = end
            else:
                moved[position] = len(output)
                output.append(data[position])
                position += 1
        for operand in self.words:
            put_word(output, moved[operand], moved[self.target(operand)])
        return bytes(output)


def scene_limits(scenes):
    starts = sorted({scene.base for scene in scenes})
    limits = {}
    for scene in scenes:
        following = [start for start in starts if start > scene.base]
        limits[scene.index] = min([scene.end] + following[:1])
        if following and scene.end > following[0]:
            raise TextError(f"scene {scene.index} overlaps the next one")
    return limits


def place_scenes(image, contents, limits, holes):
    """Stores scenes in the holes, the rest where pictures can make room.

    The game reaches its variables through the bank of the running script.
    That only works up to bank BF, so scenes cannot use the extended area.
    """
    overflow = image.resource(image.base, MOVABLE_RESOURCES[0])
    end = max([overflow] + [limit for index, limit in limits.items()
                            if index not in contents])
    for index in sorted(contents, key=lambda i: -len(contents[i])):
        size = len(contents[index])
        fitting = [hole for hole in holes if hole[1] - hole[0] >= size and
                   (hole[0] & 0x7FFF) + size <= 0x10000]
        if fitting:
            hole = min(fitting, key=lambda h: h[1] - h[0])
            start = hole[0]
            hole[0] += size
        else:
            if (end & 0x7FFF) + size > 0x10000:
                end = (end + 0x7FFF) & ~0x7FFF
            start = end
            end += size
            image.extend_scene_room(end)
        image.write(start, contents[index])
        place = address(start)
        image.write(offset(SCENE_TABLE) + 8 * index, bytes(
            (place & 0xFF, (place >> 8 & 0xFF) - 0x80, (place >> 16) - SCENE_BANK)))


# ---------------------------------------------------------- readable text

class Letters:
    def __init__(self, image):
        font = zlib.crc32(image.data[offset(FONT):offset(FONT) + FONT_SIZE])
        self.decode_map = {}
        for edition in EDITIONS:
            if edition.font_crc == font:
                self.decode_map = {code: letter for code, letter in EUROPEAN_LETTERS.items()
                                   if code >= 0x20}
                self.decode_map.update(
                    (new, EUROPEAN_LETTERS[old]) for old, new in edition.moved_letters.items())
        self.encode_map = {letter: code for code, letter in self.decode_map.items()}

    def show(self, code):
        if code in self.decode_map:
            return self.decode_map[code]
        if 0x20 <= code < 0x7F and code not in (0x7B, 0x7D):
            return chr(code)
        return f"{{{code:02X}}}"

    def code(self, letter):
        if letter in self.encode_map:
            return self.encode_map[letter]
        if " " <= letter <= "~" and ord(letter) not in self.decode_map:
            return ord(letter)
        raise TextError(f"the font has no letter '{letter}'")


def split_text(text):
    """Yields letters, line breaks and {hex} codes as bytes objects."""
    for part in re.finditer(r"\{([0-9A-F]{2}(?::(?:[0-9A-F]{2})+)?)\}|(.)", text, re.S):
        if part.group(1):
            yield bytes.fromhex(part.group(1).replace(":", "")), None
        elif part.group(2) == "{":
            raise TextError("a brace is only allowed around a hexadecimal code")
        else:
            yield None, part.group(2)


def dictionary(image):
    base = offset(LONG_WORDS)
    words = []
    for index in range(LONG_WORD_COUNT):
        start = base + word(image.data, base + 2 * index)
        words.append(bytes(image.data[start:image.data.index(0, start)]))
    return words


def show_run(scene, run, words, letters):
    data, out = scene.data, []

    def literal(codes):
        for code in codes:
            if code in LINE_ENDINGS:
                out.append(LINE_ENDINGS[code] + "\n")
            elif code == 0x03:
                out.append("\n")
            else:
                out.append(letters.show(code))

    for unit in run:
        code = data[unit.start]
        if code >= 0x80:
            literal(words[0x200 + code - 0x80])
        elif code in (0x05, 0x06):
            literal(words[(code - 5) * 256 + data[unit.start + 1]])
        elif code == 0x0A:
            source, length = scene.referenced(unit.start)
            literal(data[source:source + length])
        elif unit.end - unit.start == 1:
            literal([code])
        else:
            out.append(f"{{{code:02X}:{data[unit.start + 1:unit.end].hex().upper()}}}")
    return "".join(out)


class SceneEncoder:
    def __init__(self, words, letters):
        self.letters = letters
        self.codes = {}
        self.longest = 1
        for index, text in enumerate(words):
            if len(text) < 2 or min(text) < 0x10:
                continue
            code = bytes((0x80 + index - 0x200,)) if index >= 0x200 else \
                bytes((5 + (index >> 8), index & 0xFF))
            if text not in self.codes or len(code) < len(self.codes[text]):
                self.codes[text] = code
                self.longest = max(self.longest, len(text))

    def encode(self, text):
        out, plain = bytearray(), bytearray()

        def flush():
            out.extend(shortest(bytes(plain), self.codes, self.longest))
            plain.clear()

        parts = list(split_text(text))
        endings = {letter: code for code, letter in LINE_ENDINGS.items()}
        index = 0
        while index < len(parts):
            raw, letter = parts[index]
            index += 1
            if raw is not None:
                flush()
                out.extend(raw)
            elif letter == "\n":
                flush()
                out.append(0x03)
            elif letter in endings and index < len(parts) and parts[index][1] == "\n":
                flush()
                out.append(endings[letter])
                index += 1
            else:
                plain.append(self.letters.code(letter))
        flush()
        return bytes(out)


def shortest(text, codes, longest):
    size = len(text)
    cost, choice = [0] * (size + 1), [None] * size
    for start in range(size - 1, -1, -1):
        cost[start] = cost[start + 1] + 1
        for length in range(2, min(longest, size - start) + 1):
            code = codes.get(text[start:start + length])
            if code and len(code) + cost[start + length] < cost[start]:
                cost[start] = len(code) + cost[start + length]
                choice[start] = length
    out, start = bytearray(), 0
    while start < size:
        if choice[start]:
            out += codes[text[start:start + choice[start]]]
            start += choice[start]
        else:
            out.append(text[start])
            start += 1
    return bytes(out)


# ------------------------------------------------------------ menu strings

def menu_step(data, start):
    """Returns end, offset of a string pointer or None, last unit of a string."""
    code = data[start]
    kind = data[start + 1]
    pointer = None
    if code >= 0x10 or code in (0x04, 0x05, 0x07, 0x08, 0x0A, 0x0F):
        return start + 1, None, False
    if code == 0:
        return start + 1, None, True
    if code == 1:
        return start + 5 + (kind & 3 == 1), None, False
    if code == 2:
        kind &= 0x7F
        if kind == 0:
            pointer = start + 2
        if kind == 2 and data[start + 4] == 0x80 + (start >> 15):
            pointer = start + 2
        if kind > 9:
            raise TextError(f"unknown menu code at {address(start):06X}")
        end = start + {2: 5, 7: 6, 8: 6, 9: 6}.get(kind, 4)
    elif code == 3:
        if kind & 7 > 3:
            raise TextError(f"unknown menu code at {address(start):06X}")
        if kind & 7 == 3:
            return start + 4, start + 2, True
        pointer = start + (10 if kind & 8 else 6)
        end = pointer + 2
    else:
        end = start + {0x06: 3, 0x0B: 3, 0x0E: 3, 0x09: 2, 0x0C: 2, 0x0D: 5}[code]
    if pointer is not None and word(data, pointer) < 0x8000:
        pointer = None
    return end, pointer, False


def menu_blocks(data, roots):
    """Units and pointer operands of all strings reachable in one bank."""
    units, pointers, starts = {}, set(), set()
    pending = list(roots)
    while pending:
        position = pending.pop()
        starts.add(position)
        while position not in units:
            end, pointer, last = menu_step(data, position)
            units[position] = (end, last)
            if pointer is not None:
                pointers.add(pointer)
                pending.append(position & ~0x7FFF | word(data, pointer) & 0x7FFF)
            if last:
                break
            position = end
    return units, pointers, starts


def menu_strings(data, roots):
    units, _, starts = menu_blocks(data, roots)
    strings = []
    for start in sorted(starts):
        position, last = start, False
        while not last:
            position, last = units[position]
            if position in starts:
                break
        strings.append((start, position, last))
    return strings


def show_menu(data, start, end, letters):
    out = []
    while start < end:
        code = data[start]
        following, _, _ = menu_step(data, start)
        if following - start == 1:
            out.append("\n" if code == 0x0A else letters.show(code))
        else:
            out.append(f"{{{code:02X}:{data[start + 1:following].hex().upper()}}}")
        start = following
    return "".join(out)


def plain_bytes(text, letters):
    out = bytearray()
    for raw, letter in split_text(text):
        out += raw if raw is not None else \
            b"\x0A" if letter == "\n" else bytes((letters.code(letter),))
    return bytes(out)


def write_menu_string(image, start, end, last, kind, new):
    """Uses the old place, or leaves a reference to a new one."""
    bank = 0x80 + (start >> 15)
    if not last and len(new) != end - start:
        new += b"\x03\x03" + struct.pack("<H", end & 0x7FFF | 0x8000)
    if len(new) <= end - start:
        image.write(start, new)
        return
    if kind == "plain":
        raise TextError(f"menu text at {address(start):06X} is limited to "
                        f"{end - start - 1} characters")
    if end - start < 4 + 2 * (kind == "copy"):
        raise TextError(f"menu text at {address(start):06X} is too short to be replaced")
    place = address(image.allocate(bank, len(new)))
    pointer = struct.pack("<H", place & 0xFFFF)
    image.write(place_offset := offset(place), new)
    assert place_offset >> 15 == start >> 15
    image.write(start, b"\x02\x02" + pointer + bytes((bank, 0)) if kind == "copy"
                else b"\x03\x03" + pointer)


def menu_rows():
    """US address, use and the address in each European edition."""
    rows = json.loads(Path(__file__).with_name("text_strings.json").read_text())
    return [(int(us, 16), kind, *(int(place, 16) for place in places))
            for us, kind, *places in rows]


# ------------------------------------------------------------ descriptions

def description_words(data, base, count):
    words = []
    for index in range(count):
        start = base + word(data, base + 2 * index)
        words.append(bytes(data[start:data.index(0, start)]))
    return words


def table_size(data, base):
    """The table ends where the first text begins."""
    count, first = 0, 0x10000
    while 2 * count < first:
        first = min(first, word(data, base + 2 * count))
        count += 1
    return count


def table_words(data, start):
    base = offset(start)
    return description_words(data, base, table_size(data, base))


def read_descriptions(data, table, short_table, long_table, european):
    count = table_size(data, table)
    short = description_words(data, short_table, table_size(data, short_table))
    long = description_words(data, long_table, LONG_WORD_COUNT)
    long_base = 0x0D if european else 0x10
    texts = []
    for index in range(count):
        position, text = table + word(data, table + 2 * index), bytearray()
        while data[position]:
            code = data[position]
            position += 1
            if code >= 0x80:
                text += short[code - 0x80]
            elif code >= (0x10 if european else 0x20) or code == 0x0A:
                text.append(code)
            else:
                number = data[position] - european
                position += 1
                if code < 0x0A:
                    text += short[0x80 + (code - 5) * 255 + number]
                else:
                    text += long[(code - long_base) * 255 + number]
        texts.append(bytes(text))
    return texts


def pack_shared(texts):
    """Lets a text end inside a longer one. Returns places and data."""
    data, places = bytearray(), {}
    for text in sorted(set(texts), key=lambda t: t[::-1], reverse=True):
        stored = text + b"\0"
        if data and bytes(data).endswith(stored):
            places[text] = len(data) - len(stored)
        else:
            places[text] = len(data)
            data += stored
    return places, bytes(data)


def number_codes(first, words, start=0):
    """Table numbers below 0x80 take one byte, the others two."""
    codes = {}
    for index, text in enumerate(words, start):
        codes[text] = bytes((first + index // 255, index % 255))
    return codes


def tokens(text, codes, names, longest):
    line, position, found = shortest(text, codes, longest), 0, []
    while position < len(line):
        size = 2 if line[position] < 0x20 and line[position] != 0x0A else 1
        code = line[position:position + size]
        found.append((names.get(code, code), size))
        position += size
    return found


def choose_words(texts, short_words, long_words, room):
    """Improves the phrase table until the texts are short and it fits."""
    long_codes = number_codes(0x10, long_words)
    long_codes = {text: code for text, code in long_codes.items()
                  if len(text) > 2 and min(text) >= 0x20}
    chosen = [text for text in dict.fromkeys(short_words) if len(text) > 1]

    def table(words):
        codes = dict(long_codes)
        codes.update(number_codes(5, words[0x80:]))
        codes.update((text, bytes((0x80 + i,))) for i, text in enumerate(words[:0x80]))
        return codes

    def measure(words):
        codes = table(words)
        names = {code: text for text, code in codes.items()}
        longest = max(map(len, codes))
        parsed = [tokens(text, codes, names, longest) for text in texts]
        return codes, longest, parsed, collections.Counter(
            token for line in parsed for token, _ in line)

    def worth(text, uses):
        return uses[text] * (len(text) * 0.7 - 1.5) - len(text) * 0.8 - 3

    for final in [False] * 14 + [True] * 4:
        _, _, parsed, uses = measure(chosen)
        chosen = sorted((text for text in chosen if uses[text] > 1),
                        key=lambda text: (-uses[text], text))
        if final:
            size = 2 * len(chosen) + len(pack_shared(chosen)[1])
            ranked = sorted(chosen, key=lambda text: worth(text, uses) / (len(text) + 3))
            while size > room:
                weakest = ranked.pop(0)
                size -= len(weakest) + 3
                chosen.remove(weakest)
            continue
        gains = collections.Counter()
        for line in parsed:
            for first in range(len(line)):
                text, cost = line[first]
                for token, size in line[first + 1:first + 6]:
                    text, cost = text + token, cost + size
                    if b"\x0A" in text or len(text) > 30:
                        break
                    gains[text] += cost - 2
        added = [text for text, gain in gains.most_common(400)
                 if gain > len(text) + 3 and text not in long_codes]
        chosen += [text for text in added[:60] if text not in chosen]
        chosen = chosen[:0x80 + 5 * 255]
    codes, longest, _, _ = measure(chosen)
    return chosen, codes, longest


def build_descriptions(image, texts, short_words):
    text_room = DESCRIPTIONS_END - DESCRIPTIONS - 2 * len(texts)
    unique = sorted(set(texts))
    chosen, codes, longest = choose_words(
        unique, short_words, dictionary(image), SHORT_WORDS_END - SHORT_WORDS)
    places, word_data = pack_shared(chosen)
    lines = {text: shortest(text, codes, longest) for text in unique}
    line_places, line_data = pack_shared(list(lines.values()))
    if len(line_data) > text_room:
        raise TextError(f"the descriptions are {len(line_data) - text_room} bytes too long")
    table = 2 * len(chosen)
    image.write(offset(SHORT_WORDS), struct.pack(
        f"<{len(chosen)}H", *(table + places[text] for text in chosen)) + word_data)
    table = 2 * len(texts)
    image.write(offset(DESCRIPTIONS), struct.pack(
        f"<{len(texts)}H", *(table + line_places[lines[text]] for text in texts)) + line_data)
    return text_room - len(line_data)


# ------------------------------------------------------------- all entries

def fixed_places(data, name, start, count):
    base = offset(start)
    if name == "item":
        return [base + 12 * index for index in range(count)]
    return [base + word(data, base + 2 * index) for index in range(count)]


def table_places(data, start, count, relative):
    base = offset(start)
    if relative:
        return [base + word(data, base + 2 * index) for index in range(count)]
    return [base & ~0x7FFF | word(data, base + 2 * index) & 0x7FFF for index in range(count)]


def map_names(data):
    """Start, end and text of each name.

    References hold 12 bits, but the US names are longer than that, so the
    original game shows a few of them wrong. This reads the intended names.
    """
    names, position = [], offset(MAP_NAMES)
    bank = position & ~0x7FFF
    for _ in range(SCENE_COUNT):
        start, text = position, bytearray()
        while data[position]:
            if data[position] == 0x0A:
                back = word(data, position + 1)
                source = position & ~0xFFF | back & 0xFFF
                source -= 0x1000 * (source > position)
                text += data[source:source + (back >> 12) + 2]
                position += 3
            else:
                text.append(data[position])
                position += 1
        position += 1
        names.append((start, position, bytes(text)))
    return names


def collect(image):
    """All texts by name, each with a function that stores a new version."""
    data, letters = image.data, Letters(image)
    entries = collections.OrderedDict()

    for name, start, count, width in FIXED:
        for index, place in enumerate(fixed_places(data, name, start, count)):
            text = "".join(map(letters.show, bytes(data[place:place + width]).rstrip(b" ")))
            entries[f"{name} {index:03d}"] = (text, ("fixed", place, width))
    for name, start, count, relative in TABLES:
        for index, place in enumerate(table_places(data, start, count, relative)):
            head = TABLE_HEADS.get(name, 0)
            text = table_bytes(data, place, name)[head:] + b"\0"
            entries[f"{name} {index:03d}"] = (
                show_menu(text, 0, len(text) - 1, letters), ("table", name, index))
    texts = read_descriptions(data, offset(DESCRIPTIONS), offset(SHORT_WORDS),
                              offset(LONG_WORDS), False)
    for index, text in enumerate(texts):
        shown = "".join("\n" if code == 0x0A else letters.show(code) for code in text)
        entries[f"description {index:03d}"] = (shown, ("description", index))
    kinds = {offset(place): kind for place, kind, *_ in menu_rows()}
    by_bank = collections.defaultdict(list)
    for place in kinds:
        by_bank[place >> 15].append(place)
    for roots in by_bank.values():
        for start, end, last in menu_strings(data, roots):
            entries[f"menu {address(start):06X}"] = (
                show_menu(data, start, end - last_size(data, start, end, last), letters),
                ("menu", start, end, last, kinds.get(start, "vm")))
    for index, (_, _, text) in enumerate(map_names(data)):
        entries[f"map {index:03d}"] = ("".join(map(letters.show, text)), ("map", index))
    words = dictionary(image)
    for index in range(SCENE_COUNT):
        scene = Scene(image, index)
        for run in scene.runs():
            name = f"scene {index:03d}:{run[0].start - scene.base:04X}"
            entries[name] = (show_run(scene, run, words, letters),
                             ("scene", index, run[0].start - scene.base))
    return entries


def last_size(data, start, end, last):
    return 1 if last and data[end - 1] == 0 and data[end - 4:end - 2] != b"\x03\x03" else 0


# ------------------------------------------------------------------ export

def export_text(image, path, base):
    lines = ["# Lufia II text. Lines before the first entry are ignored.",
             "# {..} are control codes. Keep them and change the words around them.",
             f"base: {base or 'english'}"]
    for name, (text, _) in collect(image).items():
        lines.append(f"== {name}")
        lines.append(text)
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def read_text(path):
    base, entries, name, body = "", collections.OrderedDict(), None, []

    def close():
        if name is not None:
            if name in entries:
                raise TextError(f"entry '{name}' appears twice")
            entries[name] = "\n".join(body)

    for line in path.read_text(encoding="utf-8-sig").splitlines():
        if line.startswith("== "):
            close()
            name, body = line[3:].strip(), []
        elif name is None:
            if line.startswith("base:"):
                base = line[5:].strip()
        else:
            body.append(line)
    close()
    return "" if base == "english" else base, entries


def write_table(image, name, texts):
    """Stores all texts of a pointer table; some may move within the bank."""
    _, start, count, relative = next(row for row in TABLES if row[0] == name)
    base, bank = offset(start), start >> 16
    first, end = base + 2 * count + (2 if name == "town" else 0), offset(TABLE_ENDS[name])
    kept, places = list(texts), {}
    shared, body = pack_shared(kept)
    while len(body) > end - first:
        if relative:
            raise TextError(f"the {name} texts are {len(body) - end + first} bytes too long")
        text = max(kept, key=len)
        kept = [other for other in kept if other != text]
        places[text] = image.allocate(bank, len(text) + 1)
        image.write(places[text], text + b"\0")
        shared, body = pack_shared(kept)
    image.write(first, body)
    places.update((text, first + place) for text, place in shared.items())
    for index, text in enumerate(texts):
        place = places[text]
        value = place - base if relative else place & 0x7FFF | 0x8000
        image.write(base + 2 * index, struct.pack("<H", value))


def table_bytes(data, start, name):
    end = start + TABLE_HEADS.get(name, 0)
    while data[end]:
        end = menu_step(data, end)[0]
    return bytes(data[start:end])


def pack_name(name, body, start, shortest_match):
    """Shortest form of a name with references to the names before it."""
    size = len(name)
    best = [(0, b"")] * (size + 1)
    for position in range(size - 1, -1, -1):
        cost, tail = best[position + 1]
        best[position] = (cost + 1, name[position:position + 1] + tail)
        for length in range(shortest_match, min(17, size - position) + 1):
            source = start + body.find(name[position:position + length])
            if source < start or source >= 0x1000:
                break
            cost, tail = best[position + length]
            if cost + 3 < best[position][0]:
                best[position] = (cost + 3, b"\x0A" + struct.pack(
                    "<H", (length - 2) << 12 | source) + tail)
    return best[0][1] + b"\0"


def write_map_names(image, names):
    old = map_names(image.data)
    start = old[0][0]
    bank = start & ~0x7FFF
    packed = []
    # Short references save little and can break up better matches later.
    for shortest_match in range(4, 13):
        body, places = b"", []
        for name in names:
            places.append(start - bank + len(body))
            body += pack_name(name, body, start - bank, shortest_match)
        packed.append((len(body), body, places))
    _, body, places = min(packed)
    room = old[-1][1] - start
    if len(body) > room:
        raise TextError(f"the map names are {len(body) - room} bytes too long")
    starts = {entry[0] - bank: index for index, entry in enumerate(old)}
    for index in range(SCENE_COUNT):
        entry = offset(SCENE_TABLE) + 8 * index + 6
        image.write(entry, struct.pack("<H", places[starts[word(image.data, entry)]]))
    image.write(start, body)


def build_text(image, path):
    _, wanted = read_text(path)
    entries = collect(image)
    letters = Letters(image)
    unknown = [name for name in wanted if name not in entries]
    if unknown:
        raise TextError(f"unknown entry '{unknown[0]}'")
    changed = [(name, wanted[name]) for name in wanted if wanted[name] != entries[name][0]]
    problems, tables, scenes = [], collections.defaultdict(dict), collections.defaultdict(dict)
    descriptions, maps = {}, {}
    encoder = SceneEncoder(dictionary(image), letters)
    for name, text in changed:
        kind, *place = entries[name][1]
        try:
            if kind == "scene":
                scenes[place[0]][place[1]] = encoder.encode(text)
                continue
            new = plain_bytes(text, letters)
            if kind == "fixed":
                if len(new) > place[1]:
                    raise TextError(f"longer than {place[1]} letters")
                image.write(place[0], new.ljust(place[1]))
            elif kind == "table":
                tables[place[0]][place[1]] = new
            elif kind == "description":
                descriptions[place[0]] = new
            elif kind == "map":
                maps[place[0]] = new
            else:
                start, end, last, usage = place
                write_menu_string(image, start, end, last, usage,
                                  new + b"\0" * last_size(image.data, start, end, last))
        except TextError as error:
            problems.append(f"{name}: {error}")
    if problems:
        raise TextError("\n".join(problems))
    for name, edits in tables.items():
        _, start, count, relative = next(row for row in TABLES if row[0] == name)
        texts = [table_bytes(image.data, place, name)
                 for place in table_places(image.data, start, count, relative)]
        for index, new in edits.items():
            texts[index] = texts[index][:TABLE_HEADS.get(name, 0)] + new
        write_table(image, name, texts)
    if maps:
        names = [text for _, _, text in map_names(image.data)]
        for index, new in maps.items():
            names[index] = new
        write_map_names(image, names)
    if descriptions:
        texts = read_descriptions(image.data, offset(DESCRIPTIONS), offset(SHORT_WORDS),
                                  offset(LONG_WORDS), False)
        for index, new in descriptions.items():
            texts[index] = new
        build_descriptions(image, texts, table_words(image.data, SHORT_WORDS))
    if scenes:
        all_scenes = [Scene(image, index) for index in range(SCENE_COUNT)]
        limits = scene_limits(all_scenes)
        contents, holes = {}, []
        for index, edits in scenes.items():
            scene = all_scenes[index]
            runs = {run[0].start - scene.base: run for run in scene.runs()}
            contents[index] = scene.rebuild(
                limits[index], [(runs[place], new) for place, new in edits.items()])
        for index in sorted(scenes, key=lambda i: all_scenes[i].base):
            start, end = all_scenes[index].base, limits[index]
            if holes and holes[-1][1] == start:
                holes[-1][1] = end
            else:
                holes.append([start, end])
        place_scenes(image, contents, limits, holes)
    return len(changed)


# ----------------------------------------------------------- European ROMs

EUROPEAN_SIZE = 0x300000
SCENE_BANKS = 0x20
EUROPEAN_RESOURCES = 0xB78000
EUROPEAN_DESCRIPTIONS = 0xB58000
MENU_FONT = 0x9F8500
# The European games draw this message as two strings.
LEARNS_SPELL = 0x85F1CD
CARD_HANDS = 0x84B7AB
CARD_HAND_COUNT = 7
# Tables with the same size in all games: US address, length
COPIES = ((0x8ED2DE, 26), (0x8ED558, 36))


class Edition:
    """Where a European ROM keeps its text.

    fixed, tables, copies and layout follow the order of the US lists.
    moved_letters: the US code cannot draw letters below 0x20, so those in use
    take the place of letters that the language does not need.
    save_message: the US game shows it in a narrow and a flat window, so it
    must be short.
    labels: pictures with words, US number and number in this ROM.
    """

    def __init__(self, **values):
        self.__dict__.update(values)

    def move(self, text):
        return bytes(self.moved_letters.get(code, code) for code in text)


EDITIONS = (
    Edition(
        language="de", crc=0x8278693D, font_crc=0x60735747,
        fixed=(0x9EDED5, 0xB3FA5B, 0xB485C0, 0xB5E394),
        tables=(0x848F11, 0xA5E100, 0x85EFD7, 0x85F308, 0x8ED038),
        short_words=0x9EC7E8, font=0xA1B222, card_hands=0x84B79F,
        copies=(0x8ED2DB, 0x8ED56C),
        moved_letters={0x1B: 0x22, 0x18: 0x23, 0x13: 0x24},
        save_message=(b"Spiel ge-\n\nspeichert.\0", b"Gespeichert.\0"),
        labels=((0x289, 0x28A), (0x25A, 0x25B), (0x18D, 0x18E), (0x18E, 0x18F)),
        layout=(
            0x829BB1, 0x82E4A3, 0x82E4BC, 0x82E4C0, 0x82EE19, 0x82EF4C,
            0x82F151, 0x84AEDD, 0x84AEEF, 0x84AEFB, 0x84C577, 0x84C586,
            0x84C592, 0x84C59E, 0x85A950, 0x85A95B, 0x85A95E)),
    Edition(
        language="es", crc=0xD93C0DD4, font_crc=0xBB00E02F,
        fixed=(0x9EC7E8, 0xB3FA5B, 0xB485C0, 0xB5E5CB),
        tables=(0x848F13, 0xA59700, 0x85EFCF, 0x85F2F3, 0x8ED08B),
        short_words=0x9EDDCC, font=0xA1B022, card_hands=0x84B7D3,
        copies=(0x8ED30A, 0x8ED59F),
        moved_letters={0x11: 0x22, 0x13: 0x23, 0x17: 0x24, 0x1A: 0x28, 0x1D: 0x3C, 0x1F: 0x3D},
        save_message=(b"Juego guardado.\0", b"Guardado.\0"),
        labels=((0x289, 0x28A), (0x25A, 0x25B)),
        layout=(
            0x829BB1, 0x82E4C9, 0x82E4E2, 0x82E4E6, 0x82EE3F, 0x82EF72,
            0x82F174, 0x84AF11, 0x84AF23, 0x84AF2F, 0x84C5AB, 0x84C5BA,
            0x84C5C6, 0x84C5D2, 0x85A949, 0x85A954, 0x85A957)),
    Edition(
        language="nl", crc=0x380D91FE, font_crc=0x4D582E4B,
        fixed=(0x9EDED9, 0xB3FA5B, 0xB485C0, 0xB5DFC1),
        tables=(0x848F20, 0xA5E100, 0x85EFD0, 0x85F2C7, 0x8ED09E),
        short_words=0x9EC7E8, font=0xA1B222, card_hands=0x84B7B3,
        copies=(0x8ED31B, 0x8ED5A3),
        moved_letters={0x1E: 0x24, 0x1F: 0x28},
        save_message=(b"Spel is\n\nopgeslagen.\0", b"Opgeslagen.\0"),
        labels=((0x289, 0x28A), (0x25A, 0x16F), (0x18D, 0x16D), (0x18E, 0x16E)),
        layout=(
            0x829BB1, 0x82E4C9, 0x82E4E2, 0x82E4E6, 0x82EE3F, 0x82EF72,
            0x82F177, 0x84AEF1, 0x84AF03, 0x84AF0F, 0x84C585, 0x84C594,
            0x84C5A0, 0x84C5AC, 0x85A94A, 0x85A955, 0x85A958)),
)


class EuropeanRom:
    def __init__(self, path):
        data = path.read_bytes()
        if len(data) % 1024 == 512:
            data = data[512:]
        crc = zlib.crc32(data)
        found = [index for index, edition in enumerate(EDITIONS) if edition.crc == crc]
        if len(data) != EUROPEAN_SIZE or not found:
            raise TextError("this is not a supported German, Spanish or Dutch ROM")
        self.edition = EDITIONS[found[0]]
        long, short = self.edition.save_message
        self.data = data.replace(long, short.ljust(len(long), b"\0"))
        self.menus = [(row[0], row[2 + found[0]], row[1]) for row in menu_rows()]

    def menu_text(self, start, end):
        """Menu text with moved letters; other tile pages hold no letters."""
        data, moved = self.data, self.edition.moved_letters
        text, page, position = bytearray(data[start:end]), 0x3C, start
        while position < end:
            following, _, last = menu_step(data, position)
            if last:
                page = 0x3C
            elif data[position] == 0x09:
                page = data[position + 1]
            elif page == 0x3C and data[position] in moved:
                text[position - start] = moved[data[position]]
            position = following
        return bytes(text)

    def resource(self, index):
        entry = offset(EUROPEAN_RESOURCES) + 3 * index
        base = offset(EUROPEAN_RESOURCES)
        first, end = (int.from_bytes(self.data[entry + 3 * i:entry + 3 * i + 3], "little")
                      for i in range(2))
        return self.data[base + first:base + end]


def convert_fonts(image, rom):
    font = offset(rom.edition.font) + 0x100
    image.write(offset(FONT), rom.data[font:font + FONT_SIZE])
    menu = offset(MENU_FONT)
    image.write(menu + 0x200, rom.data[menu + 0x200:menu + 0x840])
    for old, new in rom.edition.moved_letters.items():
        glyph = font + 16 * (old - 0x20)
        image.write(offset(FONT) + 16 * (new - 0x20), rom.data[glyph:glyph + 16])
        image.write(menu + 16 * new, rom.data[menu + 16 * old:menu + 16 * old + 16])


def convert_words(image, rom):
    base = offset(LONG_WORDS)
    words = bytearray(rom.data[base:base + 2 * LONG_WORD_COUNT])
    for index in range(LONG_WORD_COUNT):
        start = base + word(rom.data, base + 2 * index)
        end = rom.data.index(0, start) + 1
        words.extend(b"\0" * (end - base - len(words)))
        words[start - base:end - base] = rom.edition.move(rom.data[start:end])
    image.write(base, bytes(words))


def convert_scenes(image, rom):
    data, moved = rom.data, rom.edition.moved_letters
    banks = SCENE_BANKS << 15
    first, last = offset(SCENE_TABLE), offset(0x8E8000)
    start = offset(SCENE_BANK << 16)
    image.write(start, data[start + banks:last + banks])
    bases = [offset(SCENE_BANK << 16) + (data[entry + banks + 2] << 15) +
             word(data, entry + banks) for entry in range(first, first + 8 * SCENE_COUNT, 8)]
    probe = Image.__new__(Image)
    probe.data = data[banks:]
    end = max(Scene(probe, index).end for index in range(SCENE_COUNT))
    contents, limits = {}, {}
    for index, base in enumerate(bases):
        limit = min([other for other in bases if other > base], default=end)
        if limit > last:
            contents[index] = data[base + banks:limit + banks]
        else:
            limits[index] = limit
    place_scenes(image, contents, limits, [])
    image.release(0x8E, last, offset(0x8EA89E))
    for index in range(SCENE_COUNT):
        for start, unit in Scene(image, index).units.items():
            code = image.data[start]
            if unit.text and code in moved and unit.end == start + 1:
                image.write(start, bytes((moved[code],)))
    for start, end, _ in map_names(image.data):
        while start < end:
            if image.data[start] in moved:
                image.write(start, rom.edition.move(image.data[start:start + 1]))
            start += 3 if image.data[start] == 0x0A else 1


def convert_menus(image, rom):
    for bank in (0x84, 0x8E):
        pairs = [(offset(us), offset(place)) for us, place, _ in rom.menus if us >> 16 == bank]
        old, _, _ = menu_blocks(image.data, [us for us, _ in pairs])
        new, pointers, _ = menu_blocks(rom.data, [source for _, source in pairs])
        kept = set()
        for us, _ in pairs:
            kept.update(range(us, us + 4))
        run = None
        used = {p for start, (end, _) in old.items() for p in range(start, end)} - kept
        for position in sorted(used) + [IMAGE_LIMIT]:
            if run and position != run[1]:
                image.release(bank, *run)
                run = None
            run = [run[0] if run else position, position + 1]
        moved, block = {}, []
        for start in sorted(new) + [IMAGE_LIMIT]:
            if block and new[block[-1]][0] != start:
                first, end = block[0], new[block[-1]][0]
                place = image.allocate(bank, end - first)
                image.write(place, rom.menu_text(first, end))
                moved.update((position, place + position - first)
                             for position in range(first, end))
                block = []
            block.append(start)
        for pointer in pointers:
            target = pointer & ~0x7FFF | word(rom.data, pointer) & 0x7FFF
            image.write(moved[pointer], struct.pack("<H", moved[target] & 0x7FFF | 0x8000))
        for us, source in pairs:
            image.write(us, b"\x03\x03" + struct.pack("<H", moved[source] & 0x7FFF | 0x8000))


def convert_battle(image, rom):
    for us, place, kind in rom.menus:
        if us >> 16 != 0x85:
            continue
        ends = []
        for data, start in ((image.data, offset(us)), (rom.data, offset(place))):
            end, last = start, False
            while not last:
                end, _, last = menu_step(data, end)
            ends.append((start, end))
        text = rom.menu_text(*ends[1])
        if us == LEARNS_SPELL:
            tail = ends[1][1]
            end, last = tail, False
            while not last:
                end, _, last = menu_step(rom.data, end)
            text = text[:-2] + b" " + rom.menu_text(tail, end).lstrip(b" ")
        if kind == "plain" and len(text) > ends[0][1] - ends[0][0]:
            text = text.rstrip(b".\0") + b"\0"
        if text != image.data[ends[0][0]:ends[0][1]]:
            write_menu_string(image, *ends[0], True, kind, text)


def convert_card_hands(image, rom):
    """Hand names of the card game: two layout words and a text pointer each."""
    data = rom.data
    for index in range(CARD_HAND_COUNT):
        target = offset(CARD_HANDS) + 6 * index
        pointer = offset(rom.edition.card_hands) + 6 * index + 4
        start = end = pointer & ~0x7FFF | word(data, pointer) & 0x7FFF
        last = False
        while not last:
            end, _, last = menu_step(data, end)
        place = image.allocate(0x84, end - start)
        image.write(place, rom.menu_text(start, end))
        image.write(target, data[pointer - 4:pointer])
        image.write(target + 4, struct.pack("<H", place & 0x7FFF | 0x8000))


def convert_labels(image, rom):
    for index, source in rom.edition.labels:
        picture = rom.resource(source)
        place = image.allocate_extra(len(picture))
        image.write(place, picture)
        image.write(RESOURCES + 3 * index, (place - RESOURCES).to_bytes(3, "little"))


def convert_tables(image, rom):
    data, edition = rom.data, rom.edition
    for (name, _, count, relative), source in zip(TABLES, edition.tables):
        head = TABLE_HEADS.get(name, 0)
        texts = []
        for place in table_places(data, source, count, relative):
            end = place + len(table_bytes(data, place, name))
            texts.append(data[place:place + head] + rom.menu_text(place + head, end))
        write_table(image, name, texts)


def convert_rom(image, rom):
    data, edition = rom.data, rom.edition
    convert_fonts(image, rom)
    convert_words(image, rom)
    convert_scenes(image, rom)
    for (name, start, count, width), other in zip(FIXED, edition.fixed):
        for target, source in zip(fixed_places(image.data, name, start, count),
                                  fixed_places(data, name, other, count)):
            image.write(target, edition.move(data[source:source + width]))
    convert_menus(image, rom)
    convert_tables(image, rom)
    convert_battle(image, rom)
    for (target, length), source in zip(COPIES, edition.copies):
        image.write(offset(target), data[offset(source):offset(source) + length])
    for target, source in zip(LAYOUT, edition.layout):
        image.write(offset(target) + 1, data[offset(source) + 1:offset(source) + 3])
    convert_card_hands(image, rom)
    convert_labels(image, rom)
    texts = read_descriptions(data, offset(EUROPEAN_DESCRIPTIONS), offset(edition.short_words),
                              offset(LONG_WORDS), True)
    build_descriptions(image, list(map(edition.move, texts)),
                       list(map(edition.move, table_words(data, edition.short_words))))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data", type=Path, default=Path("gamedata"),
                        help="folder with the exported game data")
    commands = parser.add_subparsers(dest="command", required=True)
    export = commands.add_parser("export", help="write all text to a file")
    export.add_argument("output", type=Path)
    export.add_argument("--language", default="", help="start from text-<language>.dat")
    build = commands.add_parser("build", help="make text-<name>.dat from an edited file")
    build.add_argument("input", type=Path)
    build.add_argument("name")
    convert = commands.add_parser("rom", aliases=["german"],
                                  help="make a language file from a German, Spanish or Dutch ROM")
    convert.add_argument("rom", type=Path)
    arguments = parser.parse_args()
    try:
        image = Image(arguments.data)
        if arguments.command == "export":
            if arguments.language:
                image.apply_language(arguments.data / f"text-{arguments.language}.dat")
            export_text(image, arguments.output, arguments.language)
        elif arguments.command in ("rom", "german"):
            rom = EuropeanRom(arguments.rom)
            convert_rom(image, rom)
            path = arguments.data / f"text-{rom.edition.language}.dat"
            image.save(path)
            print(f"{path} written")
        else:
            if not re.fullmatch(r"[\w-]{1,23}", arguments.name):
                raise TextError("the language name may only use letters, digits, _ and -")
            base, _ = read_text(arguments.input)
            if base:
                image.apply_language(arguments.data / f"text-{base}.dat")
            count = build_text(image, arguments.input)
            image.save(arguments.data / f"text-{arguments.name}.dat")
            print(f"{count} changed texts")
    except (TextError, OSError) as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
