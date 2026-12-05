#!/usr/bin/env python3
"""Lower reviewed SPC700 resume addresses to fixed instruction bodies."""

import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
from textwrap import dedent, indent


DISPATCH = "static void spc_doOpcode(Spc* spc, uint8_t opcode)"
CORE_CASE = re.compile(
    r"((?:^    case 0x[0-9a-f]{2}:\n)*^    case 0x[0-9a-f]{2}: \{[^\n]*\n)"
    r"(.*?)^    \}\n?", re.MULTILINE | re.DOTALL
)


def resume_addresses(regions):
    addresses = defaultdict(list)
    previous_end = 0
    for region in regions:
        base = int(region["base"], 16)
        opcodes = bytes.fromhex("".join(region["opcodes"]))
        end = base + len(opcodes)
        if not opcodes or not previous_end <= base < end <= 0x10000:
            raise ValueError(f'Invalid SPC region {region["region"]}')
        previous_end = end
        for address, opcode in enumerate(opcodes, base):
            # Zero denotes an unreviewed address.
            if opcode:
                addresses[opcode].append(address)
    return addresses


def core_instructions(dispatch):
    prefix, cases = dispatch.split("  switch(opcode) {\n", 1)
    if prefix or not cases.endswith("\n  }\n}\n"):
        raise ValueError("Unexpected SPC700 opcode dispatch")
    cases = cases.removesuffix("\n  }\n}\n")
    if CORE_CASE.sub("", cases).strip():
        raise ValueError("Unrecognized SPC700 opcode case")
    instructions = {}
    for labels, body in CORE_CASE.findall(cases):
        if not body.endswith("      break;\n") or body.count("break;") != 1:
            raise ValueError("Unexpected control flow in SPC700 opcode case")
        for label in re.findall(r"case 0x([0-9a-f]{2})", labels):
            opcode = int(label, 16)
            if opcode in instructions:
                raise ValueError(f"Duplicate SPC700 opcode {label}")
            instructions[opcode] = re.sub(
                r"\bopcode\b", f"0x{opcode:02x}u", body.removesuffix("      break;\n")
            )
    if set(instructions) != set(range(256)):
        raise ValueError("Incomplete SPC700 cycle model")
    return instructions


def generate(core, regions):
    prefix, dispatch = core.rstrip().split(DISPATCH + " {\n", 1)
    instructions = core_instructions(dispatch + "\n")
    addresses = resume_addresses(regions)

    # Keep the cycle model's decoder reachable only from the reference entry.
    prefix = prefix.replace(
        DISPATCH + ";",
        "#ifdef LUFIA2_ENABLE_SPC_REFERENCE\n" + DISPATCH + ";\n#endif",
        1,
    )
    lines = [prefix, "#ifdef LUFIA2_ENABLE_SPC_REFERENCE", DISPATCH + " {",
             dispatch, "#endif", "",
             "static bool BeginResumeInstruction(Spc *spc, uint8_t expectedOpcode) {",
             "    const Apu *apu = spc->apu;",
             "    if (spc->pc >= 0xffc0u ? !apu->romReadable : apu->ram[spc->pc] != expectedOpcode)",
             "        return false;",
             "    spc->cyclesUsed = 0u;",
             "    (void)spc_readOpcode(spc);",
             "    SpcTraceBefore(spc, expectedOpcode);",
             "    spc->cyclesUsed = cyclesPerOpcode[expectedOpcode];",
             "    return true;",
             "}", "",
             "unsigned Lufia2SpcResumeInstruction(Spc *spc) {",
             "    if (spc->stopped) {",
             "        spc->cyclesUsed = 0u;",
             "        return 1u;",
             "    }",
             "    switch (spc->pc) {"]
    for opcode, locations in sorted(addresses.items()):
        for address in locations[:-1]:
            lines.append(f"    case 0x{address:04x}u:")
        lines += [f"    case 0x{locations[-1]:04x}u: {{",
                  f"        if (!BeginResumeInstruction(spc, 0x{opcode:02x}u))",
                  "            return 0u;",
                  indent(dedent(instructions[opcode]).rstrip(), "        "),
                  f"        SpcTraceAfter(spc, 0x{opcode:02x}u);",
                  "        return spc->cyclesUsed;",
                  "    }"]
    lines += ["    default:", "        return 0u;", "    }", "}", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("core", type=Path)
    parser.add_argument("resume_map", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_text(
        generate(args.core.read_text(), json.loads(args.resume_map.read_text())), encoding="utf-8"
    )


if __name__ == "__main__":
    main()
