#!/usr/bin/env python3
"""Makes the patches that turn a European ROM into game data files.

The game applies patches/data/europe_<language>.bps to the ROM of the player.
The result is a bundle: the files that all European ROMs share and the text
file of the language. The patches hold addresses, table values and our own
first screen, but no text, pictures or music of the game.
"""

import argparse
import struct
import sys
import zlib
from pathlib import Path

import numpy

from text_tool import (
    EXTRA_START, FILES, FIXED, FONT, FONT_SIZE, HEADER, IMAGE_LIMIT, IMAGE_SIZE, LAYOUT,
    LONG_WORDS, LONG_WORD_COUNT, MOVABLE_RESOURCES, MOVED_LETTERS, NOTICE_LOADS, RESOURCES,
    SCENE_BANK, SCENE_COUNT, SCENE_TABLE, TABLES, TABLE_ENDS, TABLE_HEADS, Image, Scene,
    TextError, address, build_descriptions, fixed_places, map_names, menu_blocks, menu_rows,
    menu_step, offset, place_scenes, read_descriptions, table_bytes, table_places, table_words,
    word, write_menu_string, write_table)

EUROPEAN_SIZE = 0x300000
SCENE_BANKS = 0x20
EUROPEAN_RESOURCES = 0xB78000
EUROPEAN_DESCRIPTIONS = 0xB58000
MENU_FONT = 0x9F8500
# The European games draw this message as two strings.
LEARNS_SPELL = 0x85F1CD
CARD_HANDS = 0x84B7AB
CARD_HAND_COUNT = 7
ROOM_SCRIPTS = 0x8F8000
NOTICES = 0x858000
CAVE_NAME = 0x858019
CAVE_NAME_SIZE = 20
CREDITS = 0x919AFF
CREDITS_START = b"\2\1\5Scenario composer"
CREDITS_END = b"\2\x1C\4\3\0"
# Shared by messages of all languages, behind a longer English one
LINE_BREAK = 0x85F085
LAST_ROOM_SCRIPT_SIZE = 56
# Tables with the same size in all games: US address, length
COPIES = ((0x8ED2DE, 26), (0x8ED558, 36))


class Edition:
    """Where a European ROM keeps its text.

    fixed, tables, copies and layout follow the order of the US lists.
    save_message: the US game shows it in a narrow and a flat window, so it
    must be short.
    notices: messages for something locked and something used, then the name of
    the Ancient Cave floors. The US code puts the item name behind the second.
    labels: pictures and maps that depend on the language, US number and number
    in this ROM.
    """

    def __init__(self, **values):
        self.__dict__.update(values)
        self.moved_letters = MOVED_LETTERS[self.font_crc]

    def move(self, text):
        return bytes(self.moved_letters.get(code, code) for code in text)


EDITIONS = (
    Edition(
        language="de", crc=0x8278693D, font_crc=0x60735747,
        fixed=(0x9EDED5, 0xB3FA5B, 0xB485C0, 0xB5E394),
        tables=(0x848F11, 0xA5E100, 0x85EFD7, 0x85F308, 0x8ED038),
        short_words=0x9EC7E8, font=0xA1B222, card_hands=0x84B79F,
        copies=(0x8ED2DB, 0x8ED56C),
        save_message=(b"Spiel ge-\n\nspeichert.\0", b"Gespeichert.\0"),
        notices=(b"Verschlossen!", b"Benutzt: ", b"Ebene U"),
        labels=((0x289, 0x28A), (0x25A, 0x25B), (0x18D, 0x18E), (0x18E, 0x18F), (0x281, 0x28B),
                (0xEE, 0xEF), (0x11A, 0x11B), (0x127, 0x128), (0x12B, 0x12C)),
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
        save_message=(b"Juego guardado.\0", b"Guardado.\0"),
        notices=(b"Est\x1D cerrado", b"Usado ", b"Antigua mazmorra B"),
        labels=((0x289, 0x28A), (0x25A, 0x25B), (0x18D, 0x16D), (0x18E, 0x16E), (0x281, 0x28B)),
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
        save_message=(b"Spel is\n\nopgeslagen.\0", b"Opgeslagen.\0"),
        notices=(b"Op slot", b"Gebruikt ", b"Oude Grot K "),
        labels=((0x289, 0x28A), (0x25A, 0x16F), (0x18D, 0x16D), (0x18E, 0x16E), (0x281, 0x28B)),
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
        self.original = data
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


def convert_notices(image, rom):
    locked, used, cave = (rom.edition.move(text) + b"\0" for text in rom.edition.notices)
    if len(locked + used) > CAVE_NAME - NOTICES or len(cave) > CAVE_NAME_SIZE:
        raise TextError("the notices are too long")
    image.write(offset(NOTICES), (locked + used).ljust(CAVE_NAME - NOTICES, b"\0"))
    image.write(offset(CAVE_NAME), cave.ljust(CAVE_NAME_SIZE, b"\0"))
    for load, place in zip(NOTICE_LOADS, (NOTICES, NOTICES + len(locked))):
        image.write(offset(load) + 1, struct.pack("<H", place & 0xFFFF))


def credits_of(data):
    start = data.index(CREDITS_START)
    return data[start:data.index(CREDITS_END, start) + len(CREDITS_END)]


def convert_credits(image, rom):
    names = credits_of(rom.data)
    if len(names) > len(credits_of(image.base)):
        raise TextError("the credits are too long")
    image.write(offset(CREDITS), names)


def room_scripts(data, first=ROOM_SCRIPTS):
    """Start and end of the script of every room."""
    table = offset(first)
    distances = [int.from_bytes(data[table + 3 * i:table + 3 * i + 3], "little")
                 for i in range(SCENE_COUNT)]
    starts = [None if distance == 0xFFFFFF else offset(first + distance)
              for distance in distances]
    known = sorted({start for start in starts if start is not None})
    ends = dict(zip(known, known[1:] + [known[-1] + LAST_ROOM_SCRIPT_SIZE]))
    return [None if start is None else (start, ends[start]) for start in starts]


def convert_rooms(image, rom, rooms):
    """Room scripts belong to the scenes: some use other flags in Europe."""
    scripts = room_scripts(rom.data)
    for index in rooms:
        start, end = scripts[index]
        if (image.extra & 0x7FFF) + end - start > 0x8000:
            image.allocate_extra(0, 0)
        place = image.allocate_extra(end - start)
        image.write(place, rom.data[start:end])
        image.write(offset(ROOM_SCRIPTS) + 3 * index,
                    (address(place) - ROOM_SCRIPTS).to_bytes(3, "little"))


def convert_tables(image, rom):
    data, edition = rom.data, rom.edition
    for (name, _, count, relative), source in zip(TABLES, edition.tables):
        head = TABLE_HEADS.get(name, 0)
        texts = []
        for place in table_places(data, source, count, relative):
            end = place + len(table_bytes(data, place, name))
            texts.append(data[place:place + head] + rom.menu_text(place + head, end))
        write_table(image, name, texts)


def convert_rom(image, rom, rooms):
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
    convert_notices(image, rom)
    convert_credits(image, rom)
    convert_rooms(image, rom, rooms)
    texts = read_descriptions(data, offset(EUROPEAN_DESCRIPTIONS), offset(edition.short_words),
                              offset(LONG_WORDS), True)
    build_descriptions(image, list(map(edition.move, texts)),
                       list(map(edition.move, table_words(data, edition.short_words))))


# ---------------------------------------------------- files shared by Europe

# Pictures and maps that differ from the US game: US number, European number.
# 281 and 289 are labels. The Daos shrine is intact in Europe, so its tiles
# and maps have to come from the same game.
SHARED_PICTURES = tuple((us, us + 1) for us in (
    0x71, 0x72, 0x73, 0xB4, 0xB5, 0xB6, 0xBA, 0xE7, 0xEA, 0x10E, 0x113, 0x126, 0x127, 0x128,
    0x129, 0x12A, 0x130, 0x13C, 0x147, 0x15C, 0x28D))
FIRST_SCREEN = 0x3F
# Left over memory contents behind the last data of a bank. No code reads them.
UNUSED = (
    (0x83FD0B, 0x848000), (0x84AA9B, 0x84AB40), (0x85FAB6, 0x868000), (0x86F3A4, 0x86FBA0),
    (0x86FC70, 0x878000), (0x8EFD2E, 0x8F8000), (0x90BDF2, 0x90C000), (0x90FD37, 0x918000),
    (0x94F17B, 0x958000), (0x97FE66, 0x988000), (0xA6FB2D, 0xA78000),
    (0xCFE300, 0xCFF000), (0xCFFF92, 0xD08000))
MATCH = 8

LETTERS = {
    "A": "007C828282FE8282", "B": "00FC8282FC8282FC", "C": "007C82808080827C",
    "D": "00F88482828284F8", "E": "00FE8080FC8080FE", "F": "00FE8080FC808080",
    "H": "00828282FE828282", "I": "0038101010101038", "L": "00808080808080FE",
    "N": "0082C2A2928A8682", "O": "007C82828282827C", "R": "00FC8282FC888482",
    "S": "007C82807C02827C", "T": "00FE101010101010", "U": "008282828282827C",
    "Y": "0082442810101010"}
SCREEN_LINES = ((2, "LUFIA II"), (4, "RISE OF THE SINISTRALS"), (6, "LICENSED BY NINTENDO"))


def pack(data):
    """The packed format of the game."""
    out, flags, flag_place, used = bytearray(struct.pack("<H", len(data))), 0, None, 8
    position = 0
    while position < len(data):
        if used == 8:
            flag_place, flags, used = len(out), 0, 0
            out.append(0)
        length, distance = 0, 0
        for start in range(max(0, position - 0x800), position):
            size = 0
            while size < 17 and position + size < len(data) and \
                    data[start + size] == data[position + size]:
                size += 1
            if size > length:
                length, distance = size, position - start
        if length >= 3:
            code = (0x1000 - distance) << 4 | length - 2
            out += bytes((code >> 8 & 0xFF, code & 0xFF))
            flags |= 0x80 >> used
            used += 1
            position += length
        else:
            out.append(data[position])
            used += data[position] >= 0x80
            position += 1
        out[flag_place] = flags
    return bytes(out)


def first_screen():
    """Two maps of 32 x 8 tiles, padding, 160 tiles and two palettes."""
    glyphs = " " + "".join(sorted(LETTERS))
    maps = [[2] * 256, [0] * 256]
    for row, line in SCREEN_LINES:
        for column, letter in enumerate(line, 16 - len(line) // 2):
            maps[1][32 * row + column] = 0x400 + (0 if letter == " " else 2 + glyphs.index(letter))
    tiles = bytearray(160 * 32)
    for index, letter in enumerate(glyphs[1:], 3):
        for row, bits in enumerate(bytes.fromhex(LETTERS[letter])):
            tiles[32 * index + 2 * row:32 * index + 2 * row + 2] = bytes((bits, bits))
    map_data = struct.pack("<512H", *maps[0], *maps[1]).ljust(0x700, b"\0")
    tiles = bytes(tiles[:0x12C0])
    palette = struct.pack("<16H", *([0] + [0x7BDE] * 15)) * 2
    header = struct.pack("<8H", 0x10, 0x700, 0x710, len(tiles), 0x710 + len(tiles), 0, 0x40, 0)
    return pack(header + map_data + tiles + palette)


class Matcher:
    """Finds the longest copy of target bytes in a ROM."""

    def __init__(self, source):
        self.source = source
        self.keys = self.key_array(source)
        self.order = numpy.argsort(self.keys, kind="stable")
        self.sorted = self.keys[self.order]

    @staticmethod
    def key_array(data):
        raw = numpy.frombuffer(data, numpy.uint8).astype(numpy.uint64)
        keys = numpy.zeros(len(raw) - MATCH + 1, numpy.uint64)
        for index in range(MATCH):
            keys = keys << numpy.uint64(8) | raw[index:index + len(keys)]
        return keys

    def extend(self, target, position, place):
        length = 0
        while True:
            a = target[position + length:position + length + 256]
            b = self.source[place + length:place + length + len(a)]
            if a != b or not a:
                for x, y in zip(a, b):
                    if x != y:
                        break
                    length += 1
                return length
            length += len(a)

    def runs(self, target):
        """Yields (start, end, place); place is None for new bytes."""
        keys = self.key_array(target)
        first = numpy.searchsorted(self.sorted, keys, "left")
        last = numpy.searchsorted(self.sorted, keys, "right")
        position = start = shift = 0
        while position < len(keys):
            if first[position] == last[position]:
                position += 1
                continue
            places = [int(p) for p in self.order[first[position]:last[position]][:24]]
            near = position + shift
            if 0 <= near < len(self.source):
                places.append(near)
            length, place = max((self.extend(target, position, p), p) for p in places)
            if start < position:
                yield start, position, None
            yield position, position + length, place
            shift = place - position
            position = start = position + length
        if start < len(target):
            yield start, len(target), None


def number(value):
    out = bytearray()
    while True:
        low, value = value & 0x7F, value >> 7
        if not value:
            out.append(low | 0x80)
            return bytes(out)
        out.append(low)
        value -= 1


def make_patch(source, target, matcher):
    out = bytearray(b"BPS1" + number(len(source)) + number(len(target)) + number(0))
    copied, new = 0, 0
    for start, end, place in matcher.runs(target):
        if place is None:
            out += number(end - start - 1 << 2 | 1) + target[start:end]
            new += end - start
        elif place == start:
            out += number(end - start - 1 << 2)
        else:
            distance = place - copied
            out += number(end - start - 1 << 2 | 2) + number(abs(distance) << 1 | (distance < 0))
            copied = place + end - start
    out += struct.pack("<II", zlib.crc32(source), zlib.crc32(target))
    return bytes(out + struct.pack("<I", zlib.crc32(out))), new


def pack_file(data, mask, kind, size):
    edges = numpy.flatnonzero(numpy.diff(mask[:size].astype(numpy.int8), prepend=0, append=0))
    ranges = list(zip(edges[::2].tolist(), edges[1::2].tolist()))
    body = b"".join(struct.pack("<II", a, b - a) for a, b in ranges)
    body += b"".join(bytes(data[a:b]) for a, b in ranges)
    crc = zlib.crc32(body)
    return HEADER.pack(b"L2GD", 1, kind, size, len(ranges), crc) + body, crc


def looks_unused(run):
    """Memory that was never written holds AA with a few flipped bits."""
    return len(run) >= 16 and \
        sum(bin(byte ^ 0xAA).count("1") <= 2 for byte in run) >= 0.8 * len(run)


def known_bytes(matcher, data, mask):
    """Marks the bytes of the image that a ROM contains."""
    known = numpy.zeros(len(data), bool)
    edges = numpy.flatnonzero(numpy.diff(mask.astype(numpy.int8), prepend=0, append=0))
    for start, end in zip(edges[::2].tolist(), edges[1::2].tolist()):
        if end - start >= MATCH:
            for a, b, place in matcher.runs(bytes(data[start:end])):
                known[start + a:start + b] = place is not None
    return known


def shared_image(folder, rom):
    """The US image with everything replaced that Europe does not have."""
    image = Image(folder)
    image.extra = IMAGE_SIZE
    pictures = [(us, rom.resource(other)) for us, other in SHARED_PICTURES]
    pictures.append((FIRST_SCREEN, first_screen()))
    labels = set.intersection(*({us for us, _ in edition.labels} for edition in EDITIONS))
    room = {index: [image.resource(image.base, index + i) for i in range(2)]
            for index in labels.union(us for us, _ in pictures)}
    for start, end in room.values():
        image.present[start:end] = bytes(end - start)
    moved = []
    for index, picture in pictures:
        start, end = room[index]
        if len(picture) <= end - start:
            image.write(start, picture)
            room[index][0] += len(picture)
        else:
            moved.append((index, picture))
    for index, picture in sorted(moved, key=lambda entry: -len(entry[1])):
        fitting = [place for place in room.values() if place[1] - place[0] >= len(picture)]
        if fitting:
            hole = min(fitting, key=lambda place: place[1] - place[0])
            start = hole[0]
            hole[0] += len(picture)
        else:
            start = image.allocate_extra(len(picture))
        image.write(start, picture)
        image.write(RESOURCES + 3 * index, (start - RESOURCES).to_bytes(3, "little"))
    if image.extra > EXTRA_START:
        raise TextError("the shared pictures do not fit")
    return image


def runs_of(mask):
    edges = numpy.flatnonzero(numpy.diff(mask.astype(numpy.int8), prepend=0, append=0))
    return list(zip(edges[::2].tolist(), edges[1::2].tolist()))


def build(folder, paths, output, report):
    roms = sorted(map(EuropeanRom, paths), key=lambda rom: rom.edition.language)
    if [rom.edition.language for rom in roms] != ["de", "es", "nl"]:
        raise TextError("one German, one Spanish and one Dutch ROM are needed")
    kinds = numpy.zeros(IMAGE_LIMIT, numpy.uint8)
    for kind, name in enumerate(FILES, 1):
        part = Image.__new__(Image)
        part.data, part.present = bytearray(IMAGE_LIMIT), bytearray(IMAGE_LIMIT)
        part.apply(folder / f"{name}.dat", kind)
        kinds[numpy.frombuffer(part.present, numpy.uint8) != 0] = kind

    for name, end in TABLE_ENDS.items():
        start = next(table[1] for table in TABLES if table[0] == name)
        kinds[offset(start):offset(end)] = 1

    base = Image(folder).base
    us_rooms = room_scripts(base)
    rooms = sorted({
        index for rom in roms for index, (us, other) in enumerate(
            zip(us_rooms, room_scripts(rom.data)))
        if us and base[slice(*us)] != rom.data[slice(*other)]})
    matchers = [Matcher(rom.original) for rom in roms]
    languages = []
    for rom, matcher in zip(roms, matchers):
        image = Image(folder)
        convert_rom(image, rom, rooms)
        data = numpy.frombuffer(bytes(image.data), numpy.uint8)
        written = numpy.frombuffer(bytes(image.written), numpy.uint8) != 0
        text = (kinds == 1) & ~written
        for runs in image.free.values():
            for start, end in runs:
                text[start:end] = False
        # Long English remains are not read any more. Short pieces may be numbers.
        keep = text & known_bytes(matcher, data, text)
        for start, end in runs_of(text & ~keep):
            if end - start < MATCH:
                keep[start:end] = True
        keep[offset(LINE_BREAK):offset(LINE_BREAK) + 2] = True
        languages.append((image, data, written, keep))

    shared = shared_image(folder, roms[1])
    kinds[IMAGE_SIZE:EXTRA_START] = FILES.index("graphics") + 1
    everywhere = numpy.logical_and.reduce([written for _, _, written, _ in languages])
    data = numpy.frombuffer(bytes(shared.data), numpy.uint8)
    keep = (numpy.frombuffer(bytes(shared.present), numpy.uint8) != 0) & (kinds > 1) & ~everywhere
    for index in rooms:
        keep[slice(*us_rooms[index])] = False
    for start, end in UNUSED:
        keep[offset(start):offset(end)] = False
    # Editing longer texts needs the original places of these pictures.
    keep[RESOURCES + 3 * MOVABLE_RESOURCES[0]:RESOURCES + 3 * MOVABLE_RESOURCES[-1] + 6] = True
    missing = keep & ~numpy.logical_and.reduce(
        [known_bytes(matcher, data, keep) for matcher in matchers])
    for start, end in runs_of(missing):
        if looks_unused(bytes(data[start:end])):
            keep[start:end] = missing[start:end] = False
    if report:
        for start, end in runs_of(missing):
            print(f"{address(start):06X} {end - start:5} {bytes(data[start:end])[:40].hex()}")

    common, checks = b"", []
    for kind in range(2, len(FILES) + 1):
        packed, crc = pack_file(data, keep & (kinds == kind), kind, EXTRA_START)
        common += packed
        checks.append(crc)
    print("shared files:", ", ".join(f"0x{crc:08x}u" for crc in checks))
    output.mkdir(parents=True, exist_ok=True)
    for rom, matcher, (image, words, written, text) in zip(roms, matchers, languages):
        size = (image.extra + 0x7FFF) & ~0x7FFF
        packed, _ = pack_file(words, written | text, 1, size)
        patch, new = make_patch(rom.original, common + packed, matcher)
        path = output / f"europe_{rom.edition.language}.bps"
        path.write_bytes(patch)
        print(f"{path}: {len(patch)} bytes, {new} new, bundle {len(common + packed)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gamedata", type=Path, help="files exported from the US ROM")
    parser.add_argument("roms", type=Path, nargs=3, help="German, Spanish and Dutch ROM")
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parent.parent / "patches/data")
    parser.add_argument("--report", action="store_true", help="list bytes that no ROM provides")
    arguments = parser.parse_args()
    try:
        build(arguments.gamedata, arguments.roms, arguments.output, arguments.report)
    except (TextError, OSError) as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
