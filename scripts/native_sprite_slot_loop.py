#!/usr/bin/env python3
"""Emit native C for the sprite-slot and roster continuations."""

import argparse
from pathlib import Path

from cfg65816 import LoRom
from native_continuations import Code, Emitter

# Each span uses an existing timed implementation and starts in native M1/X0.
RECORD_SPANS = (
    (0x858B67, 0x858B6C, "RunBattlePartyTilemapSlot"),
    (0x858B6C, 0x858B8D, "RunBattleTilemapLayout"),
    (0x858B8D, 0x858BA4, "RunBattleTilemapLayoutStyle"),
    (0x858BA4, 0x858BA8, None),
    (0x858BA8, 0x858BB0, "RunBattleTilemapCount"),
    (0x858BB0, 0x858BBE, "RunBattlePartyTilemapSlot"),
    (0x858BBE, 0x858BC0, "RunBattleTilemapReturn"),
)


ROSTER_SPANS = (
    (0x858C3B, 0x858C40, "RunBattlePartyTilemapSlot"),
    (0x858C82, 0x858C90, "RunBattlePartyTilemapSlot"),
    (0x858C90, 0x858C98, "RunBattleTilemapReturn"),
)

def emit_loop(code, function_name, spans, branches, *, allow_return_entry=False, max_slots=None, occupied_slot=None):
    first, last_span = spans[0][0], spans[-1][0]
    labels = {target for _, target in branches.values()}
    lines = [f"bool {function_name}(const SpriteLoopRuntime *runtime, CpuState *cpu,",
             "    uint32_t *pc, long *steps,",
             "    long cap, uint64_t *write_epoch, uint64_t *dynamic_epoch, int *result) {"]
    if allow_return_entry:
        labels.add(last_span)
        lines += [f"    if (*pc != 0x{first:06x}u)", f"        goto span_{last_span:06x};"]
    if max_slots is not None:
        lines.append(f"    unsigned remaining = {max_slots}u;")
    for index, (start, end, runner) in enumerate(spans):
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
        lines += ["    if (runtime->finish_wait(cpu, *pc, *steps, cap, result))",
                  "        return true;", f"    if (*pc != 0x{start:06x}u)", "        return false;"]
        if runner is None:
            if count != 1 or name != "JSL" or operand != 0x81BD47:
                raise ValueError(f"Unexpected sprite drawing call at {start:06x}")
            lines += [
                f"    switch (runtime->draw_slot(cpu, pc, 0x{operand:06x}u,",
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
                lines += ["    if (runtime->owner_crossed(cpu->S + 4u))", "        return false;"]
                # Preserve the reviewed budget at the outer return.
                count = 4
            lines += [
                f"    if (!runtime->run_span(cpu, pc, 0x{code.rom.byte(start):02x}u, {end-start}u, {count}u,",
                f"            steps, cap, write_epoch, dynamic_epoch, {runner}))",
                "        return false;",
            ]
        if target is not None:
            budget = " && --remaining" if max_slots is not None and target < start else ""
            lines += [f"    if (*pc == 0x{target:06x}u{budget})", f"        goto span_{target:06x};"]
            if end != spans[index + 1][0]:
                if occupied_slot != end:
                    raise ValueError(f"Unmanaged sprite loop edge at {end:06x}")
                lines += [
                    f"    if (*pc == 0x{end:06x}u &&",
                    "        runtime->run_occupied_roster_slot(cpu, pc, steps, cap, write_epoch, dynamic_epoch, result))",
                    "        return true;",
                ]
    lines += ["    return runtime->finish_wait(cpu, *pc, *steps, cap, result);", "}", ""]
    return "\n".join(lines)


def generate(rom):
    code = Code(rom, ())
    records = emit_loop(code, "Lufia2RunSpriteSlotLoop", RECORD_SPANS,
                        {0x858B67: (0x10, 0x858BB0), 0x858BB0: (0xD0, 0x858B67)},
                        allow_return_entry=True)
    _, name, target, _ = code.decode(0x858C76, 1, 0)
    if name != "JSL" or target != 0x81BD47:
        raise ValueError("Unexpected occupied sprite roster draw target")
    roster = emit_loop(code, "Lufia2RunSpriteRosterLoop", ROSTER_SPANS,
                       {0x858C3B: (0x10, 0x858C82), 0x858C82: (0xD0, 0x858C3B)}, max_slots=5,
                       occupied_slot=0x858C40)
    return ('#include "decomp_bridge/sprite_loop_runtime.h"\n'
            '#include "decomp_bridge/render_timing_spans.h"\n\n' + records + "\n" + roster + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(generate(LoRom(args.rom.read_bytes())), encoding="utf-8")


if __name__ == "__main__":
    main()
