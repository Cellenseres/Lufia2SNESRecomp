#!/usr/bin/env python3
"""Makes the patch that turns the Japanese ROM into its game data file.

The game applies patches/data/japan.bps to the ROM of the player. The file
holds everything except the program code, which the build translates.
"""

import argparse
import bisect
import sys
import zlib
from collections import Counter
from pathlib import Path

import numpy

from european_import import Matcher, make_patch, pack_file
from text_tool import HEADER, IMAGE_LIMIT, TextError, offset

CRC = 0xD9665BBC
USA_CRC = 0x20F2AC29
KIND = 7
BANK_SIZE = 0x8000
CODE_BANKS = ((0x80, 0x80), (0x81, 0x81), (0x82, 0x82), (0x83, 0x83), (0x84, 0x84), (0x85, 0x85),
              (0x86, 0x8D), (0x8E, 0xA6))
# The game sends this program to the sound processor. The USA revision takes
# the same commands and is the one that the port has as native code.
USA_SOUND_PROGRAM, SOUND_PROGRAM, SOUND_PROGRAM_SIZE = 0x90C000, 0x8FC000, 0x3D37
KEY = 7
BRIDGE = 60


def unique_places(data):
    keys = [data[place:place + KEY] for place in range(len(data) - KEY)]
    count = Counter(keys)
    return {key: place for place, key in enumerate(keys) if count[key] == 1}


def common_order(pairs):
    """The longest run of places that rises in both releases."""
    ends, chosen, previous = [], [], []
    for index, (_, place) in enumerate(pairs):
        at = bisect.bisect_left(ends, place)
        ends[at:at + 1] = [place]
        chosen[at:at + 1] = [index]
        previous.append(chosen[at - 1] if at else None)
    result, index = [], chosen[-1]
    while index is not None:
        result.append(pairs[index])
        index = previous[index]
    return result[::-1]


def align(usa, japan):
    """Maps places of the USA bank to the same code in the Japanese one."""
    ours, theirs = unique_places(usa), unique_places(japan)
    order = common_order(sorted((ours[key], theirs[key]) for key in ours if key in theirs))
    places = {x + step: y + step for x, y in order for step in range(KEY)}
    for (x, y), (next_x, next_y) in zip(order, order[1:]):
        if next_x - x == next_y - y < BRIDGE:
            places.update((x + step, y + step) for step in range(next_x - x))
    return places


def usa_data(folder):
    """Marks the bytes of the USA image that are data."""
    mask = numpy.zeros(IMAGE_LIMIT, bool)
    for path in folder.glob("*.dat"):
        if path.name.startswith("text-"):
            continue
        raw = path.read_bytes()
        count = HEADER.unpack_from(raw)[4]
        for start, size in numpy.frombuffer(raw, "<u4", 2 * count, HEADER.size).reshape(-1, 2).tolist():
            mask[start:start + size] = True
    return mask


def read_rom(path, crc):
    data = path.read_bytes()
    data = data[len(data) % 1024:]
    if zlib.crc32(data) != crc:
        raise TextError(f"{path} is not the expected ROM")
    return data


def build(folder, usa_path, path, output):
    usa, rom = read_rom(usa_path, USA_CRC), read_rom(path, CRC)
    image = bytearray(rom)
    start = offset(SOUND_PROGRAM)
    image[start:start + SOUND_PROGRAM_SIZE] = \
        usa[offset(USA_SOUND_PROGRAM):offset(USA_SOUND_PROGRAM) + SOUND_PROGRAM_SIZE]

    is_data, keep = usa_data(folder), numpy.ones(len(image), bool)
    for ours, theirs in CODE_BANKS:
        first, second = offset(ours << 16 | BANK_SIZE), offset(theirs << 16 | BANK_SIZE)
        for x, y in align(usa[first:first + BANK_SIZE], rom[second:second + BANK_SIZE]).items():
            keep[second + y] = is_data[first + x]
    target, _ = pack_file(image, keep, KIND, len(image))
    patch, new = make_patch(rom, target, Matcher(rom))
    (output / "japan.bps").write_bytes(patch)
    print(f"japan.bps: {len(patch)} bytes, {new} of them new; {int((~keep).sum())} bytes of code left out")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("gamedata", type=Path, help="files exported from the USA ROM")
    parser.add_argument("usa", type=Path, help="USA ROM")
    parser.add_argument("rom", type=Path, help="Japanese ROM")
    parser.add_argument("--output", type=Path,
                        default=Path(__file__).resolve().parent.parent / "patches/data")
    arguments = parser.parse_args()
    try:
        build(arguments.gamedata, arguments.usa, arguments.rom, arguments.output)
    except (TextError, OSError) as error:
        sys.exit(f"error: {error}")


if __name__ == "__main__":
    main()
