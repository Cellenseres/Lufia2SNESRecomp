"""Corrections that need more code than the game has at a place.

They are written once with the addresses of the USA release and are compiled
into every program. A program reaches one only if the port installs it, so the
unchanged game stays available for comparisons.
"""

from typing import NamedTuple

from cfg65816 import OPCODES, OPERAND_LEN, LoRom

RELATIVE = "rel"
IMMEDIATE = ("imm_m", "imm_x")
RELEASES = ("usa", "japan")


class Routine(NamedTuple):
    # The routine runs in place of the instruction here and jumps back itself.
    site: int
    # (instruction, addressing mode, operand[, width]) or a label.
    code: tuple
    releases: tuple = RELEASES


PORT_ROUTINES = (
    # The German and Spanish releases check the battle again after poison.
    # Otherwise the party has to choose commands once more when the last enemy
    # died that way.
    Routine(0x81894b, (
        ("TDC", "imp"),
        "portrait",
        ("PHA", "imp"),
        ("JSR", "abs", 0x81bafb),
        ("PLA", "imp"),
        ("INC", "acc"),
        ("CMP", "imm_m", 4, 1),
        ("BNE", RELATIVE, "portrait"),
        ("SEP", "imm8", 0x20),
        ("LDA", "imm_m", 0xff, 1),
        ("STA", "long", 0x0012f3),
        ("REP", "imm8", 0x20),
        ("JSL", "long", 0x859bda),
        ("SEP", "imm8", 0x20),
        ("JSL", "long", 0x85ec81),
        ("JSL", "long", 0x85ec81),
        ("JSL", "long", 0x8593b7),
        ("JSR", "abs", 0x81dee9),
        ("JMP", "abs", 0x81894e),
    )),
    # The Statue does not tell the menu that it heals, which the European
    # releases correct. The menu shows a wrong picture then, and using the
    # Statue crashes the USA release.
    Routine(0x8295c2, (
        ("LDA", "abs", 0x000a62),
        ("BNE", RELATIVE, "known"),
        ("LDA", "imm_m", 4, 1),
        ("STA", "abs", 0x000a62),
        "known",
        ("JMP", "abs", 0x8295c5),
    )),
)


class PortRom(LoRom):
    """The ROM with the routines placed over data the program never executes."""

    def __init__(self, data):
        super().__init__(data)
        self.placed = {}

    def byte(self, address):
        placed = self.placed.get(address | 0x800000)
        return super().byte(address) if placed is None else placed


def _length(line):
    mode = line[1]
    return 1 + (line[3] if mode in IMMEDIATE else OPERAND_LEN[mode])


def _operand(value, address):
    """Banks from C0 on only hold data of the port, at the same place for all."""
    if value >= 0xc00000:
        return value
    if value >> 17 == 0x3f:
        return 0x7e0000 + address(value & 0x1ffff)
    return address(value)


def assemble(routine, start, address):
    opcodes = {form: opcode for opcode, form in enumerate(OPCODES)}
    labels, pc = {}, start
    for line in routine.code:
        if isinstance(line, str):
            labels[line] = pc
        else:
            pc += _length(line)
    result, pc = bytearray(), start
    for line in routine.code:
        if isinstance(line, str):
            continue
        name, mode, operand = line[0], line[1], line[2] if len(line) > 2 else 0
        length = _length(line)
        if mode == RELATIVE:
            operand = labels[operand] - pc - length
        elif mode in ("abs", "long", "long,x"):
            operand = _operand(operand, address)
            if mode == "abs" and operand >> 16 not in (0, start >> 16):
                raise ValueError(f"{name} at {routine.site:06x} leaves its bank")
        size = length - 1
        result.append(opcodes[name, mode])
        result += (operand & (1 << 8 * size) - 1).to_bytes(size, "little")
        pc += length
    return bytes(result)


def place(rom, executed, program, groups):
    """Put every routine into its bank and return (site, start) pairs per group."""
    result, free = [], {}
    for routines in groups:
        placed = []
        for routine in routines:
            if program.name not in routine.releases:
                continue
            site = program.address(routine.site)
            bank = site & 0xff0000
            if bank not in free:
                ends = sorted({pc for pc in executed if pc & 0xff0000 == bank})
                # Leaves room for the operands of the instruction in front of a gap.
                free[bank] = [[start + 8, end - 8] for start, end in zip(ends, ends[1:])]
            gap = max(free[bank], key=lambda gap: gap[1] - gap[0])
            start = gap[0]
            code = assemble(routine, start, program.address)
            gap[0] += len(code)
            if gap[0] > gap[1]:
                raise ValueError(f"No room for the port routine at {site:06x}")
            rom.placed.update((start + index, value) for index, value in enumerate(code))
            placed.append((site, start))
        result.append(placed)
    return result
