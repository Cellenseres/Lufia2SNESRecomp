#!/usr/bin/env python3
"""Builds the import recipes for Frue Lufia 8.1 and 8.2.

For 8.1 the input is the US image after applying the RetroAchievements BPS.
For 8.2 the recipes read the player's IPS file directly, including the optional
Wrath of Foomy variant.
The result lies over the data of the English, a European or the Japanese
release. A range either brings bytes or copies some of the image under it. The
patches hold addresses and table values, but no content of Frue Lufia. Only
the English file has its text.
"""

import argparse
import bisect
import struct
import sys
import zlib
from pathlib import Path

import numpy

from european_import import MATCH, ROOM_SCRIPTS, Matcher, number, room_scripts, runs_of
from frue_routines import (
    BLUE_CHEST_ITEMS, BLUE_CHEST_SIZE, CAPSULE_WISHES, FIRST_FOOMY_ATTACK, FOOMY_ATTACK_COUNT,
    FOOMY_ATTACKS, FOOMY_NAME_SIZE, SCRIPT_END, SOUND_LENGTHS, SOUNDS)
from japanese_import import read_rom
from text_tool import (
    HEADER, IMAGE_LIMIT, LAYOUT_BYTES, RESOURCES, SCENE_COUNT, TABLE_ENDS, Image, Scene, TextError,
    address, offset, word, write_table)

USA_CRC = 0x20F2AC29
PATCHES = {0xEF2FE777: "frue81", 0x7DD0FE18: "frue", 0xF1A49C80: "foomy"}
KIND = 8
COPY = 0x80000000

RESOURCE_COUNT = 681
# Frue Lufia repairs these pictures and maps like the port does.
SHRINE = frozenset((0x10E, 0x126, 0x127, 0x128, 0x129, 0x12A, 0x130, 0x147, 0x15C))
# Tables of the routines in Frue Lufia: its address, ours, size
OWN_TABLES = (
    (0xE1D880, BLUE_CHEST_ITEMS, BLUE_CHEST_SIZE),
    # The upload reads one word past the end.
    (0xD1802D, SOUNDS, sum(SOUND_LENGTHS) + 2),
    (0xFFFC00, CAPSULE_WISHES, 470),
)
# Moved pictures, maps and room scripts, behind the tables
EXTRA = 0xF08800
ENGLISH_EXTRA = 0xD48000

MONSTER_COUNT, FRUE_MONSTERS = 224, 0xD0A000
ATTACK_NAMES, FRUE_ATTACK_NAMES, ATTACK_COUNT = 0x85F2D7, 0xD08000, 138
# Foomy takes the place of Daos.
FOOMY = 201
# His name and attacks in the Japanese release, with the words it uses for the
# capsule monster
JAPANESE_FOOMY = bytes.fromhex("a1b51da1")
JAPANESE_FOOMY_ATTACKS = tuple(map(bytes.fromhex, (
    "b51da17606af06d7", "b51da1fac2a5", "b51da1f0f7bdfac2a5", "b1c8f4f5c8a8", "6d5f5e6d85",
    "7969ce725e89")))
# Frue Lufia moved this jump table together with the code around it.
MENU_JUMPS = (0x82BF52, 0x82BF69)
# Frue Lufia moved pictures and maps to this place, since its scenes need more
# room and must be below bank C0.
FRUE_PICTURES = 0xD2ED27
NAME = 13
# Start and end of the monster table and the length of its names
MONSTERS = (0x9685C0, 0x96CF69, NAME)
JAPANESE_MONSTERS = (0x9185C0, 0x91CB09, 8)

# USA table and its end, Japanese table, records, bytes of the name in both
ITEMS = (0x96CF69, 0x96FACE, 0x92BCE6, 467, 0, 8)
CAPSULES = (0x97DCB8, 0x97EE25, 0x91E447, 35, 13, 11)
SPELLS = (0x95FA5B, 0x95FF16, 0x92F6F2, 40, 8, 8)
ATTACKS = (0x95F1EF, 0x95FA5B, 0x90F14A, 141, 0, 0)
ITEM_EFFECTS, JAPANESE_ITEM_NAME = (13, 15), 8
# Frue Lufia puts this item behind shared scripts. The Japanese release needs
# room for its name there.
MOVED_ITEM, NAME_ROOM = 40, 2
LAST_RECORD_SIZE = 64
# A range costs eight bytes.
LONG_GAP = 32

# Number of byte and word operands of the battle script commands, 0 to 5C
OPERANDS = """
    - - - w w bw bww bww bww bww bww bww bw bw bw bw bw b bb bb bb bb bw bw bw b b b b - b w
    bb wwb wwb w bwb bb bb bb - - - w b b - b b - b - - b b - - - - - - b b bw b
    - w - bb bb bw w - - b - b - bb - - - - b b bw w wb - - b - -""".split()
# Commands with a jump and the place of its target
JUMPS = {0x03: 1, 0x04: 1, 0x05: 2, 0x06: 4, 0x07: 4, 0x08: 4, 0x09: 4, 0x0A: 4, 0x0B: 4,
         0x3F: 2, 0x46: 2}
SCRIPT_ENDS = (0x00, 0x03, 0x4F)

# Data outside of the tables: effects, palettes and sprites
PLACES = (
    (0x90C391, 0x90C3A5), (0x90F4E3, 0x90F4EB), (0x91BD9D, 0x91BDA4), (0x928C18, 0x928C23),
    (0x93D5A7, 0x93D691), (0x93F49B, 0x93F49C), (0x97C92D, 0x97C96A), (0x97F552, 0x97F553),
    (0xA4BC0A, 0xA4C593),
)
# The Japanese sound program is the USA one at another address.
SOUND_PROGRAM, SOUND_PROGRAM_END, JAPANESE_SOUND_PROGRAM = 0x90C000, 0x90FD37, 0x8FC000
CONTEXT = 24
JAPANESE_ROOM_SCRIPTS = 0x8E8000


class FrueRom:
    """The patched ROM and the position of each byte in the recipe input."""

    def __init__(self, rom, patch, version):
        self.foomy = version == "foomy"
        self.has_sound_table = version != "frue81"
        if version == "frue81":
            if len(patch) != IMAGE_LIMIT:
                raise TextError("expected the headerless Frue Lufia 8.1 image")
            self.data = patch
            self.places = numpy.arange(IMAGE_LIMIT)
            return
        self.data = bytearray(rom).ljust(IMAGE_LIMIT, b"\0")
        self.places = numpy.full(IMAGE_LIMIT, -1, numpy.int64)
        at = 5
        while patch[at:at + 3] != b"EOF":
            start = int.from_bytes(patch[at:at + 3], "big")
            size = int.from_bytes(patch[at + 3:at + 5], "big")
            at += 5
            if size:
                self.data[start:start + size] = patch[at:at + size]
                self.places[start:start + size] = numpy.arange(at, at + size)
                at += size
            else:
                size = int.from_bytes(patch[at:at + 2], "big")
                self.data[start:start + size] = patch[at + 2:at + 3] * size
                self.places[start:start + size] = at + 2
                at += 3
        self.data = bytes(self.data)


def unpack(data, start):
    """The unpacked resource and the end of its packed form."""
    size, at = word(data, start), start + 2
    out, flags, left = bytearray(), 0, 0
    while len(out) < size:
        if not left:
            flags, left = data[at], 8
            at += 1
        byte = data[at]
        at += 1
        if byte >= 0x80:
            packed, flags, left = flags & 0x80, flags << 1, left - 1
            if packed:
                code = byte << 8 | data[at]
                at += 1
                distance, length = 0x1000 - (code >> 4), (code & 15) + 2
                if length == 2:
                    distance = 4 * distance - (data[at] >> 6)
                    length = (data[at] & 63) + 3
                    at += 1
                for _ in range(length):
                    out.append(out[-distance])
                continue
        out.append(byte)
    return bytes(out[:size]), at


def resource(data, index):
    entry = RESOURCES + 3 * index
    return RESOURCES + int.from_bytes(data[entry:entry + 3], "little")


class Target:
    """The image after the change and where its bytes come from.

    One patch serves every image with the same layout. Only bytes that are the
    same in all of them count as known; names are copied from their place.
    """

    def __init__(self, images, frue):
        self.images = [bytes(data).ljust(IMAGE_LIMIT, b"\0") for data, _ in images]
        self.base = self.images[0]
        arrays = [numpy.frombuffer(image, numpy.uint8) for image in self.images]
        self.present = numpy.ones(IMAGE_LIMIT, bool)
        for (_, present), array in zip(images, arrays):
            mask = numpy.frombuffer(bytes(present).ljust(IMAGE_LIMIT, b"\0"), numpy.uint8) != 0
            self.present &= mask & (array == arrays[0])
        self.data = bytearray(self.base)
        self.frue = frue
        self.written = numpy.zeros(IMAGE_LIMIT, bool)
        self.places = numpy.full(IMAGE_LIMIT, -1, numpy.int64)
        self.copies = {}
        self.extra = offset(EXTRA)

    def write(self, start, data):
        end = start + len(data)
        self.data[start:end] = data
        self.written[start:end] = True
        self.places[start:end] = -1

    def write_copy(self, start, source, size):
        self.write(start, self.base[source:source + size])
        self.copies[start] = source, size

    def write_frue(self, start, source, size):
        self.write(start, self.frue.data[source:source + size])
        self.places[start:start + size] = self.frue.places[source:source + size]

    def free(self, size):
        if (self.extra & 0x7FFF) + size > 0x8000:
            self.extra = (self.extra + 0x7FFF) & ~0x7FFF
        self.extra += size
        return self.extra - size

    def move(self, source, size):
        """Puts bytes of Frue Lufia into the free area."""
        start = self.free(size)
        self.write_frue(start, source, size)
        return start

    def ranges(self):
        """Yields start, end and the place in the image or None."""
        changed = self.written & (~self.present | (
            numpy.frombuffer(bytes(self.data), numpy.uint8)
            != numpy.frombuffer(self.base, numpy.uint8)))
        for start, (_, size) in self.copies.items():
            changed[start:start + size] = False
        # Equal bytes that the IPS file has too save ranges.
        same = self.present & ~changed & (self.frue.places >= 0) & (
            numpy.frombuffer(bytes(self.data), numpy.uint8)
            == numpy.frombuffer(self.frue.data, numpy.uint8))
        for start, end in runs_of(same):
            if start and end < IMAGE_LIMIT and changed[start - 1] and changed[end] and \
                    end - start < LONG_GAP and \
                    self.places[start - 1] == self.frue.places[start] - 1:
                changed[start:end] = True
                self.places[start:end] = self.frue.places[start:end]
        edges = numpy.flatnonzero(numpy.diff(changed.astype(numpy.int8), prepend=0, append=0))
        matcher = Matcher(self.base[:int(numpy.flatnonzero(self.present)[-1]) + 1])
        found = [(start, start + size, source) for start, (source, size) in self.copies.items()]
        for start, end in zip(edges[::2].tolist(), edges[1::2].tolist()):
            known = self.places[start:end] >= 0
            cuts = [0, *(numpy.flatnonzero(numpy.diff(known.astype(numpy.int8))) + 1).tolist(),
                    end - start]
            for first, last in zip(cuts, cuts[1:]):
                a, b = start + first, start + last
                if known[first]:
                    found.append((a, b, None))
                    continue
                if b - a < MATCH:
                    found.append((a, b, None))
                    continue
                for x, y, place in matcher.runs(bytes(self.data[a:b])):
                    copied = place is not None and self.present[place:place + y - x].all()
                    found.append((a + x, a + y, place if copied else None))
        return sorted(found)

    def patch(self, source, report):
        """The BPS patch that makes the data file out of the IPS file."""
        ranges = []
        for start, end, place in self.ranges():
            if place is None and ranges and ranges[-1][2] is None and ranges[-1][1] == start:
                ranges[-1][1] = end
            else:
                ranges.append([start, end, place])
        body = bytearray()
        for start, end, place in ranges:
            body += struct.pack("<II", start, end - start | (0 if place is None else COPY))
        places = [-1] * (HEADER.size + len(body))
        new = 0
        for start, end, place in ranges:
            if place is None:
                body += self.data[start:end]
                places += self.places[start:end].tolist()
                unknown = [i for i in range(start, end) if self.places[i] < 0]
                new += len(unknown)
                if report and unknown:
                    print(f"  {address(unknown[0]):06X} {len(unknown):5} "
                          f"{bytes(self.data[i] for i in unknown[:24]).hex()}")
            else:
                body += struct.pack("<I", place)
                places += [-1] * 4
        data = HEADER.pack(b"L2GD", 1, KIND, IMAGE_LIMIT, len(ranges), zlib.crc32(body)) + body
        out = bytearray(b"BPS1" + number(len(source)) + number(len(data)) + number(0))
        at = copied = 0
        while at < len(data):
            end = at + 1
            while end < len(data) and places[end] == (
                    -1 if places[at] < 0 else places[at] + end - at):
                end += 1
            if places[at] < 0:
                out += number(end - at - 1 << 2 | 1) + data[at:end]
            else:
                distance = places[at] - copied
                out += number(end - at - 1 << 2 | 2) + number(abs(distance) << 1 | (distance < 0))
                copied = places[at] + end - at
            at = end
        out += struct.pack("<II", zlib.crc32(source), zlib.crc32(data))
        return bytes(out + struct.pack("<I", zlib.crc32(out))), len(data), new


# ------------------------------------------------------- records and scripts

def starts_of(data, table, count):
    return [offset(table) + word(data, offset(table) + 2 * index) for index in range(count)]


def record_ends(starts, end):
    known = sorted(set(starts))
    return [dict(zip(known, known[1:] + [end]))[start] for start in starts]


def script_words(record, entries):
    """Places of the jump targets in the scripts that begin at the entries, and
    of all their bytes."""
    slots, commands, used, work = set(), set(), set(), list(entries)
    while work:
        at = work.pop()
        while at < len(record) and at not in commands:
            commands.add(at)
            command = record[at]
            if command in JUMPS:
                slots.add(at + JUMPS[command])
                work.append(word(record, at + JUMPS[command]))
            size = 1 + sum({"b": 1, "w": 2, "-": 0}[kind] for kind in OPERANDS[command])
            used.update(range(at, at + size))
            if command in SCRIPT_ENDS:
                break
            at += size
    return slots, used


def monster_entries(record):
    """Places of the script addresses: pairs of a number and a word up to a zero."""
    at, entries = NAME + 20, []
    while record[at]:
        if record[at] >= 6:
            entries.append(at + 1)
        at += 3
    return entries


def write_monsters(target, table, from_frue):
    """Builds the table at its old place. Records that end in the same script
    share it, which makes room for the longer ones."""
    first, end, name = table
    source = target.frue.data
    starts = starts_of(source, FRUE_MONSTERS, MONSTER_COUNT)
    # Script addresses count from the record of the monster that runs the
    # script, even if it runs one behind the last record.
    owners, entries, used = {}, [], numpy.zeros(IMAGE_LIMIT, bool)
    for start in starts:
        record = source[start:start + 0x8000]
        entries.append(monster_entries(record))
        slots, script = script_words(record, [word(record, entry) for entry in entries[-1]])
        for slot in slots | set(entries[-1]):
            if owners.setdefault(start + slot, start) != start:
                raise TextError(f"two monsters run the jump at {address(start + slot):06X}")
        used[[start + at for at in script]] = True
    last = max(starts)
    used[:last] = False
    used[last:last + max(entries[starts.index(last)]) + 3] = True
    (_, end_of_last), *islands = runs_of(used)
    ends = [end_of_last if start == last else min(other for other in starts if other > start)
            for start in starts]

    # The last owner of a shared script keeps it, so all addresses stay positive.
    known, tails = {}, []
    for index, (start, stop) in enumerate(zip(starts, ends)):
        inside = [start + word(source, start + entry) for entry in entries[index]]
        cut = max((entry for entry in inside if entry < stop), default=stop)
        tail = source[cut:stop]
        if any(cut <= slot < stop for slot in owners):
            tail = b""
        if tail:
            known[tail] = start, cut
        tails.append((cut, tail))
    position, layout = offset(first) + 2 * MONSTER_COUNT, {}
    for start, stop, (cut, tail) in zip(starts, ends, tails):
        shared = known[tail][1] if tail and known[tail][0] != start else None
        kept = stop if shared is None else cut
        layout[start] = position + name - NAME, kept, shared
        position += kept - start - NAME + name
    for start, stop in islands:
        layout[start] = position, stop, None
        position += stop - start
    if position > offset(end):
        raise TextError(f"the monsters are {position - offset(end)} bytes too long")
    order = sorted(layout)

    def place_of(at):
        start = order[bisect.bisect_right(order, at) - 1]
        position, kept, shared = layout[start]
        if at >= kept and shared is not None:
            return place_of(shared + at - kept)
        return position + at - start

    names = starts_of(target.base, first, MONSTER_COUNT)
    records = [place_of(start + NAME) - name for start in starts]
    for index, (start, record) in enumerate(zip(starts, records)):
        target.write(offset(first) + 2 * index, struct.pack("<H", record - offset(first)))
        if index == FOOMY and target.frue.foomy and table is JAPANESE_MONSTERS:
            target.write(record, JAPANESE_FOOMY.ljust(name, b"\x10"))
        elif from_frue or index == FOOMY and target.frue.foomy:
            target.write_frue(record, start, name)
        else:
            target.write_copy(record, names[index], name)
        target.write_frue(record + name, start + NAME, layout[start][1] - start - NAME)
    for start, stop in islands:
        target.write_frue(place_of(start), start, stop - start)
    for slot, owner in owners.items():
        goal = place_of(owner + word(source, slot))
        target.write(place_of(slot), struct.pack("<H", goal - records[starts.index(owner)]))


def write_records(target, usa, table, distance=0):
    """A table of a release that differs from the USA one only in the names."""
    first, end, _, count, name, _ = table
    ours, theirs = starts_of(usa, first, count), starts_of(target.frue.data, first, count)
    names = numpy.zeros(IMAGE_LIMIT, bool)
    for old, new in zip(ours, theirs):
        names[new:new + name] = True
        if old != new:
            target.write_copy(new + distance, old + distance, name)
    for at in range(offset(first), offset(end)):
        if names[at] or usa[at] == target.frue.data[at]:
            continue
        target.write_frue(at + distance, at, 1)


def write_longer_records(target, usa, table):
    """The names have another length in the Japanese release, so everything
    lies elsewhere there. Item scripts can be in the record of another item."""
    first, _, japanese, count, name, their_name = table
    source, base = target.frue.data, target.base
    starts, theirs = starts_of(usa, first, count), starts_of(source, first, count)
    places = starts_of(base, japanese, count)
    ends = record_ends(starts, max(starts) + LAST_RECORD_SIZE)
    order = sorted(range(count), key=lambda index: starts[index])
    sorted_starts = [starts[index] for index in order]

    def moved(at):
        index = order[bisect.bisect_right(sorted_starts, at) - 1]
        return places[index] + at - starts[index] + their_name - name

    # The moved one goes last, since it lies in the record of another.
    for index in sorted(range(count), key=lambda index: theirs[index] != starts[index]):
        start, end = starts[index], ends[index]
        if theirs[index] != start:
            if table is not ITEMS or index != MOVED_ITEM:
                raise TextError(f"record {index} moved")
            body = theirs[index]
            size = theirs[order[bisect.bisect_right(sorted_starts, body)]] - body - NAME_ROOM
            place = moved(body) + NAME_ROOM - their_name
            target.write_copy(place, places[index], their_name)
            write_body(target, body, size, place + their_name, set(ITEM_EFFECTS), moved)
            target.write(offset(japanese) + 2 * index,
                         struct.pack("<H", place - offset(japanese)))
        elif usa[start + name:end] != source[start + name:end]:
            slots = set()
            if table is ITEMS:
                slots = {at for at in ITEM_EFFECTS if start + at + 2 <= end
                         and word(base, places[index] + their_name + at)
                         == word(usa, start + at) + their_name}
            write_body(target, start + name, end - start - name,
                       places[index] + their_name, slots, moved)


def write_body(target, start, size, place, effects, moved):
    """Bytes of a record behind the name, with the script addresses moved."""
    source, record = target.frue.data, place - JAPANESE_ITEM_NAME
    code = source[start:start + 0x3000]
    slots = script_words(code, [word(code, at) for at in effects])[0] | effects
    target.write_frue(place, start, size)
    for slot in slots:
        if slot < size:
            distance = word(code, slot)
            inside = distance < size
            goal = place + distance if inside else moved(start + distance)
            target.write(place + slot, struct.pack("<H", goal - record))


# ------------------------------------------------------------------- images

def write_places(target, usa):
    for start, end in PLACES:
        for at in range(offset(start), offset(end)):
            if usa[at] != target.frue.data[at]:
                if target.base[at] != usa[at]:
                    raise TextError(f"{address(at):06X} differs from the USA release")
                target.write_frue(at, at, 1)


def write_japanese_places(target, usa):
    """Finds the bytes around a change in the Japanese release."""
    for start, end in PLACES:
        first, last = offset(start), offset(end)
        if SOUND_PROGRAM <= start < SOUND_PROGRAM_END:
            place = first + offset(JAPANESE_SOUND_PROGRAM) - offset(SOUND_PROGRAM)
        else:
            around = usa[first - CONTEXT:last + CONTEXT]
            place = target.base.find(around)
            if place < 0 or target.base.find(around, place + 1) >= 0:
                print(f"  {start:06X} has no counterpart")
                continue
            place += CONTEXT
        for at in range(first, last):
            if usa[at] != target.frue.data[at]:
                target.write_frue(place + at - first, at, 1)


def write_resources(target, usa):
    for index in range(RESOURCE_COUNT):
        if index in SHRINE:
            continue
        start = resource(target.frue.data, index)
        try:
            original, _ = unpack(usa, resource(usa, index))
            wanted, end = unpack(target.frue.data, start)
        except IndexError:
            continue
        if original == wanted:
            continue
        # The later releases already have some of the corrections.
        if any(unpack(image, resource(image, index))[0] not in (original, wanted)
               for image in target.images):
            print(f"  picture or map {index:03X} stays")
            continue
        place = target.move(start, end - start)
        target.write(RESOURCES + 3 * index,
                     (place - RESOURCES).to_bytes(3, "little"))


def resource_ends(data):
    """End of every picture and map. Unused numbers have no data."""
    ends = {}
    for index in range(RESOURCE_COUNT):
        try:
            ends[index] = unpack(data, resource(data, index))[1]
        except IndexError:
            continue
    return ends


def write_scenes_between_pictures(target):
    """Puts the scenes where Frue Lufia has them. Our pictures and maps there
    move away."""
    spans = {index: (resource(target.base, index), end)
             for index, end in resource_ends(target.base).items()}
    first = min(start for start, _ in spans.values())
    scenes = numpy.zeros(IMAGE_LIMIT, bool)
    for index in range(SCENE_COUNT):
        scene = Scene(target.frue, index)
        if scene.base >= first:
            scenes[scene.base:scene.end] = True
    for start, end in runs_of(scenes):
        target.write_frue(start, start, end - start)
    for index, (start, end) in spans.items():
        if scenes[start:end].any():
            place = target.free(end - start)
            target.write_copy(place, start, end - start)
            target.write(RESOURCES + 3 * index, (place - RESOURCES).to_bytes(3, "little"))


def write_rooms(target, usa, first=ROOM_SCRIPTS):
    images = [room_scripts(image, first) for image in target.images]
    for index, (ours, theirs) in enumerate(zip(room_scripts(usa),
                                               room_scripts(target.frue.data))):
        if not ours or usa[slice(*ours)] == target.frue.data[slice(*theirs)]:
            continue
        size = ours[1] - ours[0]
        if any(not rooms[index] or image[rooms[index][0]:rooms[index][0] + size] != usa[slice(*ours)]
               for image, rooms in zip(target.images, images)):
            print(f"  room script {index} stays")
            continue
        place = target.move(theirs[0], theirs[1] - theirs[0])
        target.write(offset(first) + 3 * index,
                     (address(place) - first).to_bytes(3, "little"))


def write_own_tables(target, japanese_names=False):
    for source, place, size in OWN_TABLES:
        if place == SOUNDS and not target.frue.has_sound_table:
            continue
        target.write_frue(offset(place), offset(source), size)
    target.write(offset(SCRIPT_END), b"\0")
    if target.frue.foomy:
        write_foomy_attacks(target, japanese_names)


def write_foomy_attacks(target, japanese_names):
    source, names = target.frue.data, offset(FRUE_ATTACK_NAMES)
    for index in range(FOOMY_ATTACK_COUNT):
        place = offset(FOOMY_ATTACKS) + index * FOOMY_NAME_SIZE
        start = names + word(source, names + 2 * (FIRST_FOOMY_ATTACK + index)) - 0x8000
        if japanese_names:
            name = source[start:start + 1] + JAPANESE_FOOMY_ATTACKS[index]
            target.write(place, name.ljust(FOOMY_NAME_SIZE, b"\0"))
        else:
            if b"\0" not in source[start + 1:start + FOOMY_NAME_SIZE]:
                raise TextError(f"the name of attack {index} is too long")
            target.write_frue(place, start, FOOMY_NAME_SIZE)
    # The game copies words that begin at the second byte.
    target.write(offset(FOOMY_ATTACKS) + FOOMY_ATTACK_COUNT * FOOMY_NAME_SIZE, b"\0")


def english(image, usa, frue):
    """Everything that is not code. The monsters and the names of the attacks
    go back to their old places, where the code reads them."""
    target = Target([(image.base, image.base_present)], frue)
    target.extra = offset(ENGLISH_EXTRA)
    ours = numpy.frombuffer(usa.ljust(IMAGE_LIMIT, b"\0"), numpy.uint8)
    theirs = numpy.frombuffer(frue.data, numpy.uint8)
    wanted = target.present.copy()
    wanted[:len(usa)] |= numpy.isin(numpy.arange(len(usa)), list(LAYOUT_BYTES))
    wanted &= ours != theirs
    wanted[RESOURCES:len(usa)] = False
    wanted[offset(FRUE_PICTURES):] = False
    attacks = offset(ATTACK_NAMES), offset(TABLE_ENDS["attack"])
    menu_jumps = offset(MENU_JUMPS[0]), offset(MENU_JUMPS[1])
    for start, end in ((offset(MONSTERS[0]), offset(MONSTERS[1])), attacks, menu_jumps):
        wanted[start:end] = False
    edges = numpy.flatnonzero(numpy.diff(wanted.astype(numpy.int8), prepend=0, append=0))
    for start, end in zip(edges[::2].tolist(), edges[1::2].tolist()):
        target.write_frue(start, start, end - start)
    write_monsters(target, MONSTERS, True)
    write_scenes_between_pictures(target)
    write_resources(target, usa)

    names = []
    for index in range(ATTACK_COUNT):
        start = offset(FRUE_ATTACK_NAMES) + word(
            frue.data, offset(FRUE_ATTACK_NAMES) + 2 * index) - 0x8000
        names.append((start, frue.data[start:frue.data.index(b"\0", start + 1)]))
    write_table(image, "attack", [name for _, name in names])
    for start, end in runs_of(numpy.frombuffer(bytes(image.written), numpy.uint8)):
        target.write(start, image.data[start:end])
    for index, (source, name) in enumerate(names):
        place = offset(ATTACK_NAMES & 0xFF0000 | word(image.data, attacks[0] + 2 * index))
        target.write_frue(place, source, len(name) + 1)
    write_own_tables(target)
    return target


def european(images, usa, frue):
    target = Target(images, frue)
    write_monsters(target, MONSTERS, False)
    for table in (ITEMS, CAPSULES, SPELLS, ATTACKS):
        write_records(target, usa, table)
    write_places(target, usa)
    write_resources(target, usa)
    write_rooms(target, usa)
    write_own_tables(target)
    return target


def japanese(image, usa, frue):
    target = Target([image], frue)
    write_monsters(target, JAPANESE_MONSTERS, False)
    for table in (ITEMS, CAPSULES):
        write_longer_records(target, usa, table)
    for table in (SPELLS, ATTACKS):
        write_records(target, usa, table, offset(table[2]) - offset(table[0]))
    write_japanese_places(target, usa)
    write_resources(target, usa)
    write_rooms(target, usa, JAPANESE_ROOM_SCRIPTS)
    write_own_tables(target, True)
    return target


def loaded(folder, language=None):
    image = Image(folder)
    if language:
        image.apply_language(folder / f"text-{language}.dat")
    return image.data, image.present


def build(folder, european_folder, usa_path, patch_path, output, report):
    usa = read_rom(usa_path, USA_CRC)
    patch = patch_path.read_bytes()
    prefix = PATCHES.get(zlib.crc32(patch))
    if not prefix:
        raise TextError(f"{patch_path} is not a supported Frue Lufia input")
    frue = FrueRom(usa, patch, prefix)
    japan = Image.__new__(Image)
    japan.data, japan.present = bytearray(IMAGE_LIMIT), bytearray(IMAGE_LIMIT)
    japan.apply(european_folder / "text-ja.dat", 7)
    shared = [loaded(european_folder, language) for language in ("de", "es", "nl")]
    for name, make in (
            ("english", lambda: english(Image(folder), usa, frue)),
            ("europe", lambda: european(shared + [loaded(folder)], usa, frue)),
            ("japan", lambda: japanese((japan.data, japan.present), usa, frue))):
        print(f"{prefix}_{name}:")
        data, size, new = make().patch(patch, report)
        (output / f"{prefix}_{name}.bps").write_bytes(data)
        print(f"  {len(data)} bytes, {new} of them new, data file {size}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gamedata", type=Path, help="files exported from the USA ROM")
    parser.add_argument("others", type=Path,
                        help="files of the German, Spanish, Dutch and Japanese ROM")
    parser.add_argument("usa", type=Path, help="USA ROM")
    parser.add_argument("patch", type=Path,
                        help="Patched 8.1 US image or headerless 8.2 IPS (Frue or Foomy)")
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parent.parent / "patches/data")
    parser.add_argument("--report", action="store_true", help="list the new bytes")
    arguments = parser.parse_args()
    try:
        build(arguments.gamedata, arguments.others, arguments.usa, arguments.patch,
              arguments.output, arguments.report)
    except (TextError, OSError) as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
