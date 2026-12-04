#!/usr/bin/env python3
"""Emit the sprite-slot continuation from the ROM and its reviewed native spans."""

import argparse
from pathlib import Path

from native_continuations import Code, Emitter, LoRom

# Each span uses an existing timed implementation and starts in native M1/X0.
SPANS = (
    (0x858B67, 0x858B6C, "RunBattlePartyTilemapSlot"),
    (0x858B6C, 0x858B8D, "RunBattleTilemapLayout"),
    (0x858B8D, 0x858BA4, "RunBattleTilemapLayoutStyle"),
    (0x858BA4, 0x858BA8, None),
    (0x858BA8, 0x858BB0, "RunBattleTilemapCount"),
    (0x858BB0, 0x858BBE, "RunBattlePartyTilemapSlot"),
    (0x858BBE, 0x858BC0, "RunBattleTilemapReturn"),
)


def generate(rom):
    code = Code(rom, {"nodes": {}}, ())
    branches = {0x858B67: (0x10, 0x858BB0), 0x858BB0: (0xD0, 0x858B67)}
    first, last_span = SPANS[0][0], SPANS[-1][0]
    labels = {last_span} | {target for _, target in branches.values()}
    lines = ["static bool RunGeneratedSpriteSlotLoop(CpuState *cpu, uint32_t *pc, long *steps,",
             "    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {",
             f"    if (*pc != 0x{first:06x}u)",
             f"        goto span_{last_span:06x};"]
    for start, end, runner in SPANS:
        pc, m, x, count = start, 1, 0, 0
        while pc < end:
            last = pc
            opcode, name, operand, length = code.decode(pc, m, x)
            pc += length
            count += 1
            if name in ("REP", "SEP"):
                if operand & 0x20:
                    m = int(name == "SEP")
                if operand & 0x10:
                    x = int(name == "SEP")
        if pc != end or (m, x) != (1, 0):
            raise ValueError(f"Unexpected sprite span boundary at {start:06x}")
        target = None
        if start in branches:
            target = Emitter.target(last, opcode, operand)
            if (opcode, target) != branches[start]:
                raise ValueError(f"Unexpected sprite loop branch at {last:06x}")

        if start in labels:
            lines.append(f"span_{start:06x}:")
        lines += ["    if (FinishDirectWait(cpu, *pc, *steps, cap, result))",
                  "        return true;", f"    if (*pc != 0x{start:06x}u)", "        return false;"]
        if runner is None:
            if count != 1 or name != "JSL" or operand != 0x81BD47:
                raise ValueError(f"Unexpected sprite drawing call at {start:06x}")
            lines += [
                f"    switch (RunDirectSpriteSlotDraw(cpu, pc, 0x{operand:06x}u,",
                "            steps, cap, write_epoch, dynamic_epoch, result)) {",
                "    case DIRECT_FIELD_CALL_FINISHED: return true;",
                "    case DIRECT_FIELD_CALL_NEXT: break;",
                "    default: return false;",
                "    }",
            ]
        else:
            if start == last_span:
                if name != "RTL":
                    raise ValueError(f"Expected a long return at {last:06x}")
                lines += ["    if (interp_owner_crossed(cpu->S + 4u))", "        return false;"]
                # Preserve the reviewed budget at the outer return.
                count = 4
            lines += [
                f"    if (!RunDirectSpriteSlotSpan(cpu, pc, 0x{rom.byte(start):02x}u, {end-start}u, {count}u,",
                f"            steps, cap, write_epoch, dynamic_epoch, {runner}))",
                "        return false;",
            ]
        if target is not None:
            lines += [f"    if (*pc == 0x{target:06x}u)", f"        goto span_{target:06x};"]
    lines += ["    return FinishDirectWait(cpu, *pc, *steps, cap, result);", "}", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(LoRom(args.rom.read_bytes())), encoding="utf-8")


if __name__ == "__main__":
    main()
