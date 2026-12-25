#include "lufia2_program.h"

#include "decomp_bridge/native_program.h"

void Lufia2SelectJapaneseProgram(bool japanese) {
    lufia2_native_program = japanese ? &lufia2_japan_program : &lufia2_usa_program;
}

bool Lufia2ProgramIsJapanese(void) {
    return lufia2_native_program == &lufia2_japan_program;
}

uint32_t Lufia2CodeAddress(uint32_t usa) {
    if (!Lufia2ProgramIsJapanese())
        return usa;
    const NativeProgram *program = lufia2_native_program;
    for (size_t i = 0; i < program->code_address_count; ++i)
        if (program->code_addresses[i].usa == usa)
            return program->code_addresses[i].here;
    return 0u;
}

uint32_t Lufia2RamAddress(uint32_t usa) {
    const NativeProgram *program = lufia2_native_program;
    for (size_t i = 0; i < program->ram_range_count; ++i)
        if (usa >= program->ram_ranges[i].first && usa <= program->ram_ranges[i].last)
            return usa + (uint32_t)program->ram_ranges[i].shift;
    return usa;
}
