#!/usr/bin/env python3
"""Assemble a program listing into the image that the code generators read.

Only program code is filled in. Graphics, text, maps and sound stay zero, so the
image cannot run the game.
"""

import argparse
from pathlib import Path
import re

import cfg65816 as cpu

SYNTAX = {
    cpu.IMP: "", cpu.ACC: "A", cpu.IMM_M: "#{}", cpu.IMM_X: "#{}", cpu.IMM8: "#{}",
    cpu.DP: "{}", cpu.DPX: "{},X", cpu.DPY: "{},Y", cpu.DPIND: "({})", cpu.DPINDX: "({},X)",
    cpu.DPINDY: "({}),Y", cpu.DPLONG: "[{}]", cpu.DPLONGY: "[{}],Y", cpu.SR: "{},S",
    cpu.SRINDY: "({},S),Y", cpu.ABS: "{}", cpu.ABSX: "{},X", cpu.ABSY: "{},Y",
    cpu.ABSIND: "({})", cpu.ABSINDX: "({},X)", cpu.ABSLONGIND: "[{}]", cpu.LONG: "{}",
    cpu.LONGX: "{},X", cpu.REL: "{}", cpu.RELL: "{}", cpu.MOVE: "{}", cpu.PEA_M: "{}",
    cpu.PEI_M: "({})",
}
BRANCHES = {cpu.REL: 1, cpu.RELL: 2}


def operand_sizes(mode):
    if mode in (cpu.IMM_M, cpu.IMM_X):
        return 1, 2
    if mode in BRANCHES:
        return (2,)
    return (cpu.OPERAND_LEN[mode],)


# A branch is written with its target, everything else with its operand.
FORMS = {(name, SYNTAX[mode], size): (opcode, mode)
         for opcode, (name, mode) in enumerate(cpu.OPCODES) for size in operand_sizes(mode)}


def instruction(pc, text):
    name, _, operand = text.partition(" ")
    value = re.search(r"\$([0-9A-F]+)", operand)
    digits = value[1] if value else ""
    shape = operand.replace("$" + digits, "{}") if value else operand
    opcode, mode = FORMS[name, shape, len(digits) // 2]
    if mode not in BRANCHES:
        return bytes([opcode]) + bytes.fromhex(digits)[::-1]
    size = BRANCHES[mode]
    distance = (int(digits, 16) - (pc & 0xffff) - 1 - size) & 0xffff
    if size == 1 and 0x80 <= distance < 0xff80:
        raise ValueError("branch target out of reach")
    return bytes([opcode]) + distance.to_bytes(2, "little")[:size]


def assemble(text):
    image, pc = None, None
    for number, line in enumerate(text.splitlines(), 1):
        line = line.partition(";")[0].strip()
        if not line:
            continue
        directive, _, value = line.partition(" ")
        try:
            if directive == "size":
                image = bytearray(int(value[1:], 16))
                continue
            if directive == "org":
                pc = int(value[1:], 16)
                continue
            code = bytes.fromhex(value) if directive == "db" else instruction(pc, line)
            offset = (pc >> 16 & 0x7f) << 15 | pc & 0x7fff
            if pc & 0xffff < 0x8000 or (pc & 0x7fff) + len(code) > 0x8000 or offset + len(code) > len(image):
                raise ValueError("address outside the program")
            image[offset:offset + len(code)] = code
            pc += len(code)
        except (KeyError, TypeError, ValueError) as error:
            raise ValueError(f"line {number}: {line}: {error}") from error
    return bytes(image)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("listing", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    image = assemble(args.listing.read_text(encoding="utf-8"))
    if not args.output.is_file() or args.output.read_bytes() != image:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(image)


if __name__ == "__main__":
    main()
