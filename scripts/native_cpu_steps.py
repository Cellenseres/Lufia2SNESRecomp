#!/usr/bin/env python3
"""Generate fixed 65816 instruction handlers from the pinned cycle model."""

import argparse
import hashlib
from pathlib import Path
import re


CORE_SHA256 = "85d8ea1fad2e9c79c81208312624940ee3b807efe733b37105adf557f7f975ff"
CORE_CASE = re.compile(
    r"^    case 0x([0-9a-f]{2}): \{[^\n]*\n(.*?)^    \}\n", re.MULTILINE | re.DOTALL)


def generate(core):
    if hashlib.sha256(core.encode()).hexdigest() != CORE_SHA256:
        raise ValueError("Native CPU steps require the reviewed 65816 cycle model")
    dispatch = core.split("static void interp816_doOpcode(Interp816* cpu, uint8_t opcode) {", 1)[1]
    instructions = CORE_CASE.findall(dispatch)
    if [int(opcode, 16) for opcode, _ in instructions] != list(range(256)):
        raise ValueError("The 65816 cycle model must define one body for every opcode")

    dispatch_marker = "static void interp816_doOpcode(Interp816* cpu, uint8_t opcode)"
    reference_start = "int interp816_runOpcode(Interp816* cpu) {"
    reference_end = "static uint8_t interp816_readOpcode(Interp816* cpu) {"
    guarded = core.replace(dispatch_marker + ";",
        "#if defined(LUFIA2_HAVE_CPU_REFERENCE)\n" + dispatch_marker + ";\n#endif", 1)
    guarded = guarded.replace(reference_start, "#if defined(LUFIA2_HAVE_CPU_REFERENCE)\n" + reference_start, 1)
    guarded = guarded.replace(reference_end, "#endif\n\n" + reference_end, 1)
    guarded = guarded.replace(dispatch_marker + " {",
        "#if defined(LUFIA2_HAVE_CPU_REFERENCE)\n" + dispatch_marker + " {", 1)
    lines = ['#define LUFIA2_NATIVE_CPU_ONLY 1\n#include "decomp_bridge/cpu_reference.h"',
             guarded, "#endif", ""]
    for opcode, body in instructions:
        if not body.endswith("      break;\n"):
            raise ValueError(f"Incomplete 65816 case {opcode}")
        # A switch exit also ends the specialized handler.
        body = re.sub(r"\bbreak;", "return;", body.removesuffix("      break;\n"))
        lines.append(f"static void RunCpuStep{opcode}(Interp816 *cpu) {{\n{body}}}\n")

    lines.append("static void (*const native_cpu_steps[256])(Interp816 *) = {")
    for start in range(0, 256, 8):
        group = range(start, start + 8)
        lines.append("    " + ", ".join(f"RunCpuStep{opcode:02x}" for opcode in group) + ",")
    lines.extend(("};", ""))

    body = core.split("int interp816_runOpcode(Interp816* cpu) {", 1)[1]
    body = body.split("\nstatic uint8_t interp816_readOpcode(Interp816* cpu) {", 1)[0]
    body = body.replace("  uint8_t opcode = interp816_readOpcode(cpu);", "  (void)interp816_readOpcode(cpu);")
    body = body.replace("  interp816_doOpcode(cpu, opcode);", "  native_cpu_steps[opcode](cpu);")
    lines.append("int Lufia2RunCompiledInstruction(Interp816 *cpu, uint8_t opcode) {" + body)
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("core", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generated = generate(args.core.read_text(encoding="utf-8"))
    args.output.write_text(generated, encoding="utf-8")


if __name__ == "__main__":
    main()
