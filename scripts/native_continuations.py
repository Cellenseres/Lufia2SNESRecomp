#!/usr/bin/env python3
"""Generate native continuations for the ROM code reachable from known entries and tables."""

import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
from typing import NamedTuple

from cfg65816 import CONDITIONAL, IMM_M, IMM_X, OPCODES, OPERAND_LEN
from frue_routines import FRUE_ROUTINES, Since82
from port_routines import PORT_ROUTINES, PortRom, place

MODES = ((0, 0), (0, 1), (1, 0), (1, 1))
INLINE_TABLE_CALL = 0x828028
REGION_INSTRUCTIONS = 160
# The reset vector jumps to the startup code from here.
RESET_JUMP = 0x80ffaa
# Marks a dispatch entry that holds an operand byte instead of an opcode.
FETCH_END = 0x200

CONTROL = {0x20, 0x22, 0x60, 0x6b, 0x6c, 0x7c, 0xdc, 0xfc, 0x44, 0x54}
JUMPS = {0x80, 0x82, 0x4c, 0x5c}
REGISTERS = set(bytes.fromhex("0a1a2a3a4a6a88c8cae8 183858 78b8d8f8ea 8a98a8aa9bbbeb 1b3b5b7b9aba"))
STACK = set(bytes.fromhex("080b282b484b5a687a8babdafaf4"))
MODIFY = set(bytes.fromhex("04140c1c c6d6cede e6f6eefe 06160e1e 26362e3e 46564e5e 66766e7e"))
INDIRECT_MODES = {0x01, 0x03, 0x07, 0x11, 0x12, 0x13, 0x17}
SYSTEM = {0x02, 0x40, 0x42, 0x62, 0xcb, 0xd4, 0xdb, 0xfb}
# BRK is recognized at runtime because it may be a bridge marker.
BREAK = 0x00
PUSHED_LOADS = {0xa9: 0x48, 0xa2: 0xda, 0xa0: 0x5a}
# Window sizes and text positions that a language file may replace.
LAYOUT_LOADS = {
    0x829bb1, 0x82e4aa, 0x82e4c3, 0x82e4c7, 0x82ee20, 0x82ef53, 0x82f155,
    0x84aee9, 0x84aefb, 0x84af07, 0x84c57d, 0x84c58c, 0x84c598, 0x84c5a4,
    0x85a94f, 0x85a95a, 0x85a95d, 0x8eb741, 0x8eb764}
CHANGING = {"INC", "DEC", "INX", "DEX", "INY", "DEY", "ADC", "SBC", "TSB", "TRB",
            "ASL", "LSR", "ROL", "ROR"}


class Program(NamedTuple):
    """What the code search needs to know about one release of the game."""
    name: str
    banks: tuple
    entries: tuple
    # An indirect jump through RAM reads its handler from this ROM table.
    pointer_tables: dict
    layout_loads: frozenset
    # Moved code and variables: USA address to the address in this release.
    code_addresses: dict
    ram_addresses: tuple

    def address(self, usa):
        if usa >= 0x800000 and self.code_addresses:
            return self.code_addresses[usa]
        for first, last, shift in self.ram_addresses:
            if first <= usa <= last:
                return usa + shift
        return usa


USA = Program("usa", (0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x8e), (),
              {0x82bade: 0x82bb66}, frozenset(LAYOUT_LOADS), {}, ())


def canonical(pc):
    return pc | 0x800000 if pc & 0xffff >= 0x8000 and pc >> 16 < 0x40 else pc


class Code:
    def __init__(self, rom, entries, program=USA):
        self.rom = rom
        self.program = program
        self.entries = {canonical(entry) for entry in entries}
        self.states = set()
        self.indirect = set()
        self.pushed = set()
        self.routines = [[], []]
        self.frue81_count = 0

    def word(self, pc):
        low = self.rom.byte(pc)
        high = self.rom.byte((pc & 0xff0000) | ((pc + 1) & 0xffff))
        return None if low is None or high is None else low | high << 8

    def decode(self, pc, m, x):
        opcode = self.rom.byte(pc)
        name, mode = OPCODES[opcode]
        size = (1 if m else 2) if mode == IMM_M else (1 if x else 2) if mode == IMM_X else OPERAND_LEN[mode]
        if (pc & 0xffff) + size >= 0x10000:
            return None
        operand = sum(self.rom.byte(pc + 1 + i) << 8 * i for i in range(size))
        return opcode, name, operand, size + 1

    def successors(self, pc, m, x):
        decoded = self.decode(pc, m, x)
        if decoded is None:
            return
        opcode, name, operand, length = decoded
        bank = pc & 0xff0000
        following = bank | ((pc + length) & 0xffff)
        # Code pushes its own return address with PEA or an immediate load in front of a jump.
        if opcode == 0xf4 or (length == 3 and PUSHED_LOADS.get(opcode) == self.rom.byte(following)):
            self.pushed.add(bank | ((operand + 1) & 0xffff))
        if name in CONDITIONAL or opcode == 0x80:
            yield bank | ((pc + 2 + ((operand ^ 0x80) - 0x80)) & 0xffff), m, x
            if opcode == 0x80:
                return
        elif opcode == 0x82:
            yield bank | ((pc + 3 + operand) & 0xffff), m, x
            return
        elif opcode in (0x4c, 0x5c):
            yield bank | operand if opcode == 0x4c else canonical(operand), m, x
            return
        elif opcode in (0x20, 0x22):
            target = bank | operand if opcode == 0x20 else canonical(operand)
            # Recorded return widths are incomplete, so every combination stays possible.
            for mode in MODES:
                yield target, *mode
                if target != INLINE_TABLE_CALL:
                    yield following, *mode
            return
        elif opcode in (0x6c, 0x7c, 0xdc, 0xfc):
            self.indirect.add(pc)
            if opcode == 0xfc:
                for mode in MODES:
                    yield following, *mode
            return
        elif name in ("RTS", "RTL", "RTI", "STP", "COP", "BRK"):
            return
        if opcode == 0x28:
            for mode in MODES:
                yield following, *mode
        elif opcode == 0xc2:
            yield following, 0 if operand & 0x20 else m, 0 if operand & 0x10 else x
        elif opcode == 0xe2:
            yield following, 1 if operand & 0x20 else m, 1 if operand & 0x10 else x
        else:
            yield following, m, x

    def walk(self, entries):
        work = [(entry, *mode) for entry in entries for mode in MODES]
        while work:
            state = work.pop()
            pc = state[0]
            if state in self.states or pc >> 16 not in self.program.banks or pc & 0xffff < 0x8000:
                continue
            self.states.add(state)
            work.extend(self.successors(*state))

    def table(self, address):
        bank, base = address & 0xff0000, address & 0xffff
        limit, found = 0x10000, False
        for index in range(256):
            entry = base + 2 * index
            if entry >= limit or entry >= 0xfffe:
                break
            target = self.word(bank | entry)
            if target < 0x8000:
                # Tables indexed from a later entry start inside preceding bytes.
                if found or index >= 4:
                    break
                continue
            found = True
            if target > entry:
                limit = min(limit, target)
            yield bank | target

    def explore(self):
        known, entries = set(), self.entries
        while entries:
            self.walk(entries)
            known |= entries
            entries = {pc for pc in self.pushed if pc & 0xffff >= 0x8000}
            for pc in self.indirect:
                operand = self.word(pc + 1)
                if self.rom.byte(pc) in (0x7c, 0xfc) and operand >= 0x8000:
                    entries.update(self.table((pc & 0xff0000) | operand))
                elif pc in self.program.pointer_tables:
                    entries.update(self.table(self.program.pointer_tables[pc]))
            for pc in {pc for pc, _, _ in self.states}:
                if self.rom.byte(pc) == 0x20 and (pc & 0xff0000) | self.word(pc + 1) == INLINE_TABLE_CALL:
                    entries.update(self.table(pc + 3))
            entries -= known

    def add_port_routines(self):
        self.routines = place(self.rom, {pc for pc, _, _ in self.states}, self.program,
                              (PORT_ROUTINES, FRUE_ROUTINES))
        # Order the hook table after placement so existing routine addresses stay stable.
        added = {self.program.address(r.site) for r in FRUE_ROUTINES
                 if isinstance(r, Since82) and self.program.name in r.releases}
        self.routines[1].sort(key=lambda pair: pair[0] in added)
        self.frue81_count = len(self.routines[1]) - len(added)
        self.entries = {start for group in self.routines for _, start in group}
        self.explore()


def step_name(opcode, wide=None):
    name, mode = OPCODES[opcode]
    parts = {"(dp)": "DpInd", "(dp,x)": "DpIndX", "(dp),y": "DpIndY", "[dp]": "DpLong",
             "[dp],y": "DpLongY", "(sr),y": "SrIndY", "(abs)": "AbsInd", "(abs,x)": "AbsIndX",
             "[abs]": "AbsLongInd", "dp,x": "DpX", "dp,y": "DpY", "abs,x": "AbsX",
             "abs,y": "AbsY", "long,x": "LongX", "imm_m": "", "imm_x": "", "imp": "", "imm8": ""}
    suffix = parts.get(mode, mode.capitalize())
    return f"Step{name.capitalize()}{suffix}" + ("" if wide is None else "Word" if wide else "Byte")


def core(opcode):
    name, mode = OPCODES[opcode]
    if opcode in CONTROL:
        return "ContinuationControl"
    if opcode in SYSTEM:
        return "ContinuationSystem"
    if opcode in (0xc2, 0xe2):
        return "ContinuationStatus"
    if name in CONDITIONAL:
        return "ContinuationBranch"
    if opcode in JUMPS:
        return "ContinuationJump"
    if opcode in REGISTERS:
        return "ContinuationRegister"
    if opcode in STACK:
        return "ContinuationStack"
    if opcode in MODIFY:
        return "ContinuationModify"
    if opcode & 0x1f in INDIRECT_MODES:
        return "ContinuationIndirect"
    return "ContinuationMemory"


def bridge_addresses(roots):
    """Addresses named in hand-written bridges own their entry and must start a span."""
    addresses = set()
    for root in roots:
        files = [root] if root.is_file() else sorted(root.iterdir())
        for path in files:
            if path.suffix in (".c", ".h", ".inc", ".cmake"):
                for value in re.findall(r"0x(8[0-9a-fA-F]{5})u?\b", path.read_text(encoding="utf-8")):
                    addresses.add(int(value, 16))
                for value in re.findall(r"0x(0[0-9a-fA-F]{5})u?\b", path.read_text(encoding="utf-8")):
                    addresses.add(0x800000 | int(value, 16))
    return addresses


class Emitter:
    def __init__(self, code, owned):
        self.code = code
        self.modes = defaultdict(set)
        for pc, m, x in code.states:
            if code.rom.byte(pc) != BREAK and code.decode(pc, m, x):
                self.modes[pc].add((m, x))
        self.boundaries = set(owned) | {pc for pc in self.modes if code.rom.byte(pc) in CONTROL}
        self.boundaries |= {pc for routine in code.routines for pc in routine}
        self.used = set()
        self.find_loops()

    def forms(self, pc):
        """Distinct decodes of one address: (wide or None, operand, length)."""
        opcode = self.code.rom.byte(pc)
        mode = OPCODES[opcode][1]
        result = {}
        # The analysis may miss a width, so immediates always keep both forms.
        for m, x in MODES if mode in (IMM_M, IMM_X) else self.modes[pc]:
            decoded = self.code.decode(pc, m, x)
            if decoded is None:
                continue
            _, _, operand, length = decoded
            wide = None
            if mode in (IMM_M, IMM_X):
                wide = not (m if mode == IMM_M else x)
            result[wide] = (operand, length)
        return opcode, sorted(result.items(), key=lambda item: item[0] is True)

    def find_loops(self):
        """Loop heads start a span; polling loops stay visible instruction by instruction."""
        addresses = sorted(self.modes)
        for pc in addresses:
            opcode, forms = self.forms(pc)
            if OPCODES[opcode][0] not in CONDITIONAL and opcode not in (0x80, 0x82, 0x4c):
                continue
            operand = forms[0][1][0]
            target = self.target(pc, opcode, operand)
            if target > pc:
                continue
            self.boundaries.add(target)
            body = [address for address in addresses if target <= address <= pc] if pc - target <= 256 else []
            names = {OPCODES[self.code.rom.byte(address)][0] for address in body}
            if body and not names & CHANGING and not any(
                    name.startswith(("ST", "PH", "PE", "JS", "MV")) for name in names):
                self.boundaries |= set(body)

    @staticmethod
    def target(pc, opcode, operand):
        bank = pc & 0xff0000
        if opcode == 0x4c:
            return bank | operand
        if opcode == 0x82:
            return bank | ((pc + 3 + operand) & 0xffff)
        return bank | ((pc + 2 + ((operand ^ 0x80) - 0x80)) & 0xffff)

    def regions(self):
        current = []
        for pc in sorted(self.modes):
            ends = current and (self.code.rom.byte(current[-1]) in CONTROL | JUMPS)
            if current and (pc >> 16 != current[-1] >> 16 or pc - current[-1] > 256 or
                            (ends and len(current) >= REGION_INSTRUCTIONS) or
                            len(current) >= 4 * REGION_INSTRUCTIONS):
                yield current
                current = []
            current.append(pc)
        if current:
            yield current

    def goto(self, pc, target, members):
        if target > pc and target in members and target not in self.boundaries:
            return f"goto L_{target & 0xffff:04x};"
        return "return;"

    def statement(self, pc, opcode, wide, operand, length, members):
        self.used.add((opcode, wide))
        value = f"0x{operand:x}u"
        if pc in self.code.program.layout_loads and wide:
            value = f"ContinuationLayout(run, 0x{pc & 0xffff:04x}u, {value})"
        call = f"{step_name(opcode, wide)}(run, 0x{pc & 0xffff:04x}u, {value})"
        following = (pc & 0xff0000) | ((pc + length) & 0xffff)
        if opcode in CONTROL | SYSTEM or opcode == 0x5c:
            return f"(void){call};\n    return;", None
        if opcode in JUMPS:
            jump = self.goto(pc, self.target(pc, opcode, operand), members)
            if jump == "return;":
                return f"(void){call};\n    return;", None
            return f"if ({call} == CONTINUATION_STOP)\n        return;\n    {jump}", None
        after = self.goto(pc, following, members)
        if OPCODES[opcode][0] in CONDITIONAL:
            taken = self.goto(pc, self.target(pc, opcode, operand), members)
            if taken == "return;" and after == "return;":
                return f"(void){call};\n    return;", None
            if taken == "return;":
                return f"if ({call} != CONTINUATION_NEXT)\n        return;", after
            if after == "return;":
                return f"if ({call} != CONTINUATION_TAKEN)\n        return;\n    {taken}", None
            return (f"switch ({call}) {{\n    case CONTINUATION_TAKEN: {taken}\n"
                    f"    case CONTINUATION_STOP: return;\n    default: break;\n    }}"), after
        if after == "return;":
            return f"(void){call};\n    return;", None
        return f"if ({call} == CONTINUATION_STOP)\n        return;", after

    def region(self, members):
        first, member_set = members[0], set(members)
        lines = [f"static void Continue{first:06X}(Continuation *run, uint16_t address) {{",
                 "    switch (address) {"]
        lines += [f"    case 0x{pc & 0xffff:04x}u: goto L_{pc & 0xffff:04x};" for pc in members]
        lines += ["    default: return;", "    }"]
        for index, pc in enumerate(members):
            opcode, forms = self.forms(pc)
            upcoming = members[index + 1] if index + 1 < len(members) else None
            lines.append(f"L_{pc & 0xffff:04x}:")
            wide, (operand, length) = forms[0]
            if len(forms) == 2:
                flag = "mf" if OPCODES[opcode][1] == IMM_M else "xf"
                wide_operand, wide_length = forms[1][1]
                text, after = self.statement(pc, opcode, True, wide_operand, wide_length, member_set)
                body = [text] + ([after] if after else [])
                lines.append(f"    if (!run->registers->{flag}) {{\n    " + "\n    ".join(body) + "\n    }")
            text, after = self.statement(pc, opcode, wide, operand, length, member_set)
            lines.append("    " + text)
            if after and after != f"goto L_{(upcoming or 0) & 0xffff:04x};":
                lines.append("    " + after)
        lines += ["}", ""]
        return "\n".join(lines)

    def fetch_ends(self):
        """Last operand bytes, which stay on the open bus after a fetch."""
        for pc in {address for address, _, _ in self.code.states}:
            for m, x in MODES:
                decoded = self.code.decode(pc, m, x)
                if decoded:
                    yield pc + decoded[3] - 1
        yield from (RESET_JUMP, RESET_JUMP + 3)

    def dispatch_table(self):
        missing = [pc for pc in sorted({address for address, _, _ in self.code.states})
                   if pc not in self.modes and self.code.rom.byte(pc) != BREAK]
        if missing:
            raise ValueError("No native step for " + ", ".join(f"{pc:06x}" for pc in missing))

        banks = defaultdict(list)
        entries = {pc: self.code.rom.byte(pc) + 1 for pc, _, _ in self.code.states}
        for last in self.fetch_ends():
            entries.setdefault(last, FETCH_END | self.code.rom.byte(last))
        for pc, entry in sorted(entries.items()):
            banks[pc >> 16].append((pc & 0x7fff, entry))

        lines = ["static const uint16_t kDispatch[][0x8000u] = {"]
        for bank in self.code.program.banks:
            lines.append("    {")
            entries = banks[bank]
            for start in range(0, len(entries), 6):
                group = entries[start:start + 6]
                lines.append("        " + ", ".join(
                    f"[0x{address:04x}u] = 0x{code:03x}u" for address, code in group) + ",")
            lines.append("    },")
        return lines + ["};", ""]

    def call_table(self):
        lines = ["static const NativeCall kCalls[] = {"]
        for pc in sorted({address for address, _, _ in self.code.states}):
            opcode = self.code.rom.byte(pc)
            if opcode in (0x20, 0x22):
                operand = self.code.decode(pc, 0, 0)[2]
                target = (pc & 0xff0000) | operand if opcode == 0x20 else operand
                lines.append(f"    {{0x{pc:06x}u, 0x{target:06x}u}},")
        return lines + ["};", ""]

    def address_tables(self):
        program = self.code.program
        lines = []
        if program.code_addresses:
            lines += ["static const NativeAddress kCodeAddresses[] = {"]
            lines += [f"    {{0x{usa:06x}u, 0x{here:06x}u}},"
                      for usa, here in sorted(program.code_addresses.items())] + ["};", ""]
        if program.ram_addresses:
            lines += ["static const NativeRamRange kRamAddresses[] = {"]
            lines += [f"    {{0x{first:05x}u, 0x{last:05x}u, {shift}}},"
                      for first, last, shift in program.ram_addresses] + ["};", ""]
        for name, routines in zip(("kPortRoutines", "kFrueRoutines"), self.code.routines):
            lines += [f"static const NativeCall {name}[] = {{"]
            lines += [f"    {{0x{site:06x}u, 0x{start:06x}u}}," for site, start in routines] + ["};", ""]
        return lines

    def program_table(self):
        program = self.code.program

        def pointer(name, present):
            return [f"    {name}, sizeof {name} / sizeof {name}[0],"] if present else ["    NULL, 0u,"]

        banks = ", ".join(f"[0x{bank & 0x7f:02x}u] = {index}u" for index, bank in enumerate(program.banks, 1))
        return [f"const NativeProgram lufia2_{program.name}_program = {{",
                *pointer("kRanges", True), "    kDispatch,", f"    {{{banks}}},", *pointer("kCalls", True),
                *pointer("kCodeAddresses", program.code_addresses),
                *pointer("kRamAddresses", program.ram_addresses),
                *pointer("kPortRoutines", True), *pointer("kFrueRoutines", True),
                f"    {self.code.frue81_count}u,", "};", ""]

    def generate(self):
        regions = list(self.regions())
        bodies = [self.region(members) for members in regions]
        lines = ['#include "decomp_bridge/native_continuation_steps.h"', ""]
        for opcode, wide in sorted(self.used, key=lambda item: (item[0], item[1] is True)):
            name = step_name(opcode, wide)
            if wide is None:
                lines.append(f"CONTINUATION_STEP({name}, {core(opcode)}, 0x{opcode:02x}u)")
            else:
                lines.append(f"CONTINUATION_IMMEDIATE({name}, 0x{opcode:02x}u, {str(wide).lower()})")
        lines += [""] + bodies
        lines.append("static const ContinuationRange kRanges[] = {")
        for members in regions:
            lines.append(f"    {{0x{members[0]:06x}u, 0x{members[-1]:06x}u, Continue{members[0]:06X}}},")
        lines += ["};", ""]
        lines += self.dispatch_table()
        lines += self.call_table()
        lines += self.address_tables()
        lines += self.program_table()
        return "\n".join(lines)


def write(path, text):
    if not path.is_file() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


def usa_code(rom, manifest, functions):
    entries = [node["key"]["pc24"] for node in manifest["nodes"].values()]
    entries += [int(function.address.replace(":", ""), 16) for function in functions]
    return Code(rom, entries)


def main():
    from decomp_manifest import load_functions

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("rom", type=Path)
    parser.add_argument("functions", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("bridges", type=Path, nargs="+", help="hand-written sources and directories")
    args = parser.parse_args()
    manifest = json.loads(args.manifest.read_text(encoding="utf-8"))
    code = usa_code(PortRom(args.rom.read_bytes()), manifest, load_functions(args.functions))
    code.explore()
    code.add_port_routines()
    write(args.output, Emitter(code, bridge_addresses(args.bridges)).generate())


if __name__ == "__main__":
    main()
