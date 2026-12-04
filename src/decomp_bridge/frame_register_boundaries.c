#include "frame_register_boundaries.h"

#include "buffer_span_bus.h"
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
#include "lufia2/battle_target_name_setup.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
#include "lufia2/nmi_upload_control_steps.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
#include "lufia2/field_region_control_steps.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
#include "lufia2/battle_target_control_steps.h"
#endif
#include "lufia2/frame_wait.h"
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
#include "lufia2/nmi_control_steps.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
#include "lufia2/battle_control_steps.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_CONTROL_STEPS)
#include "lufia2/field_control_steps.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
#include "lufia2/world_frame_control_steps.h"
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS)
#include "lufia2/frame_exit_steps.h"
#endif

#include "lufia2/system.h"


extern uint32_t g_interp816_cur_pc;

static bool FrameBoundaryReady(const Interp816 *registers, uint32_t pc) {
    return !registers->e && registers->k == pc >> 16 &&
        registers->pc == (uint16_t)pc && !registers->waiting &&
        !registers->stopped && !registers->nmiWanted && !registers->irqWanted;
}

#if defined(LUFIA2_FRAME_REGISTER_BOUNDARIES)
int Lufia2DecompRunFrameRegisterBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    if (!FrameBoundaryReady(registers, pc))
        return 0;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP) || defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
    switch (opcode) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
    case 0xa0u: case 0x7bu:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
    case 0xa9u: case 0x8du:
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    case 0xabu:
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
    case 0xa2u:
#endif
    case 0x48u: case 0x08u: case 0xe2u: case 0x28u: case 0x68u:
    case 0x5au: case 0xdau: case 0xc2u: case 0xfau: case 0x7au:
    case 0x6bu: case 0x20u: case 0x80u: case 0x60u: case 0x22u:
        break;
    default: return 0;
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
    if (pc == 0x80876du && registers->xf)
        return 0;
    bool nmi_control = false;
#endif
    uint8_t expected_opcode;
    Lufia2ExecutionResult (*execute)(const Lufia2Memory *, Lufia2CpuState *, uint32_t) = NULL;
    switch (pc) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
    case 0x81d589u: case 0x81d7c1u: case 0x81d8c8u:
        execute = Lufia2BattleTargetNameSetupStep;
        expected_opcode = 0xa0u;
        break;
    case 0x81d58cu: case 0x81d7c4u: case 0x81d8cbu:
        execute = Lufia2BattleTargetNameSetupStep;
        expected_opcode = 0x7bu;
        break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
    case 0x808731u: case 0x808760u:
        execute = Lufia2NmiUploadControlStep;
        expected_opcode = 0xa9u;
        break;
    case 0x808733u: case 0x808762u:
        execute = Lufia2NmiUploadControlStep;
        expected_opcode = 0x8du;
        break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    case 0x83827du:
        execute = Lufia2FieldRegionControlStep;
        expected_opcode = 0xabu;
        break;
    case 0x838265u:
    case 0x838268u:
    case 0x83827au:
    case 0x83827eu:
    case 0x838289u:
    case 0x838292u:
    case 0x83829bu:
        execute = Lufia2FieldRegionControlStep;
        expected_opcode = 0x20u;
        break;
    case 0x838281u:
        execute = Lufia2FieldRegionControlStep;
        expected_opcode = 0x22u;
        break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    case 0x81ccacu:
    case 0x81ccd8u:
    case 0x81ccdfu:
    case 0x81d5afu:
    case 0x81d5b4u:
    case 0x81d618u:
    case 0x81d635u:
        execute = Lufia2BattleTargetControlStep;
        expected_opcode = 0x20u;
        break;
    case 0x81ccdbu:
    case 0x81cce8u:
    case 0x81d581u:
    case 0x81d5e3u:
    case 0x81d640u:
    case 0x81d644u:
    case 0x81d64au:
        execute = Lufia2BattleTargetControlStep;
        expected_opcode = 0x22u;
        break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
    case 0x808703u:
        execute = Lufia2NmiControlStep;
        expected_opcode = 0x08u;
        break;
    case 0x808704u: case 0x80876bu:
        execute = Lufia2NmiControlStep;
        expected_opcode = 0xc2u;
        break;
    case 0x80876du:
        execute = Lufia2NmiControlStep;
        expected_opcode = 0xa2u;
        break;
    case 0x8087a5u:
        execute = Lufia2NmiControlStep;
        expected_opcode = 0x28u;
        break;
    case 0x8087a6u:
        execute = Lufia2NmiControlStep;
        expected_opcode = 0x60u;
        break;
    case 0x808826u:
        execute = Lufia2NmiControlStep;
        expected_opcode = 0x20u;
        break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS)
    case 0x81de9eu:
        execute = Lufia2BattleControlStep;
        expected_opcode = 0x22u;
        break;
    case 0x858e97u: case 0x859c7au: case 0x859cd6u:
        execute = Lufia2BattleControlStep;
        expected_opcode = 0x6bu;
        break;
    case 0x858f49u: case 0x85aa7eu:
        execute = Lufia2BattleControlStep;
        expected_opcode = 0x60u;
        break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_CONTROL_STEPS)
    case 0x8381cbu: case 0x83c1feu: case 0x83c20fu: case 0x83c213u:
        execute = Lufia2FieldControlStep;
        expected_opcode = 0x22u;
        break;
    case 0x83c0f9u: case 0x83bc27u: case 0x83c245u:
        execute = Lufia2FieldControlStep;
        expected_opcode = 0x60u;
        break;
    case 0x83bc25u:
        execute = Lufia2FieldControlStep;
        expected_opcode = 0xe2u;
        break;
#endif
    case 0x8293c2u: case 0x868b48u: case 0x86974fu: case 0x84a5a8u:
        expected_opcode = 0x48u;
        break;
    case 0x8293c3u: case 0x868b49u: case 0x809378u: case 0x84a5a9u:
    case 0x868b57u:
        expected_opcode = 0x08u;
        break;
    case 0x8293c4u: case 0x868b4au: case 0x809379u: case 0x84a5aau:
    case 0x868b58u:
        expected_opcode = 0xe2u;
        break;
    case 0x8293ccu: case 0x868b52u: case 0x809381u: case 0x84a5b2u:
    case 0x868b6fu:
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS)
    case 0x83829eu:
#endif
        expected_opcode = 0x28u;
        break;
    case 0x8293cdu: case 0x868b53u: case 0x869756u: case 0x84a5b3u:
        expected_opcode = 0x68u;
        break;
    case 0x868b55u: expected_opcode = 0x5au; break;
    case 0x868b56u: expected_opcode = 0xdau; break;
    case 0x868b5au: expected_opcode = 0xc2u; break;
    case 0x868b70u: expected_opcode = 0xfau; break;
    case 0x868b71u: expected_opcode = 0x7au; break;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS)
    case 0x85ecdau: case 0x85ecefu:
#endif
    case 0x868b72u: expected_opcode = 0x6bu; break;
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
    case 0x869282u: case 0x86929cu: expected_opcode = 0x20u; break;
    case 0x86929fu: expected_opcode = 0x80u; break;
#endif
    default: return 0;
    }
    if (opcode != expected_opcode)
        return 0;
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
    if (execute == Lufia2NmiUploadControlStep && !registers->mf)
        return 0;
#endif
    Lufia2CpuState state = BufferSpanLoadState(registers);
    const Lufia2Memory memory = {
        registers->read, registers->write, registers->mem, NULL, NULL};
    (void)registers->read(registers->mem, pc);
    g_interp816_cur_pc = pc;
    const bool width_change = opcode == 0xe2u || opcode == 0xc2u;
    if (width_change)
        (void)registers->read(registers->mem, pc + 1u);
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
    else if (opcode == 0x20u) {
        (void)registers->read(registers->mem, pc + 1u);
        (void)registers->read(registers->mem, pc + 2u);
    } else if (opcode == 0x80u)
        (void)registers->read(registers->mem, pc + 1u);
#endif
#if (defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)) && !defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
    else if (opcode == 0x20u) {
        (void)registers->read(registers->mem, pc + 1u);
        (void)registers->read(registers->mem, pc + 2u);
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
    if (opcode == 0xa2u) {
        (void)registers->read(registers->mem, pc + 1u);
        (void)registers->read(registers->mem, pc + 2u);
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    if (opcode == 0x22u) {
        (void)registers->read(registers->mem, pc + 1u);
        (void)registers->read(registers->mem, pc + 2u);
        (void)registers->read(registers->mem, pc + 3u);
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
    if (opcode == 0xa9u)
        (void)registers->read(registers->mem, pc + 1u);
    else if (opcode == 0x8du) {
        (void)registers->read(registers->mem, pc + 1u);
        (void)registers->read(registers->mem, pc + 2u);
    }
#endif
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
    if (opcode == 0xa0u) {
        (void)registers->read(registers->mem, pc + 1u);
        if (!registers->xf)
            (void)registers->read(registers->mem, pc + 2u);
    }
#endif
    unsigned cycles;
    switch (opcode) {
#if defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_NAME_SETUP)
    case 0xa0u: cycles = 2u + !registers->xf; break;
    case 0x7bu: cycles = 2u; break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS)
    case 0xa9u: cycles = 2u; break;
    case 0x8du: cycles = 4u; break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS)
    case 0x22u: cycles = 8u; break;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FIELD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_NMI_UPLOAD_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS)
    case 0x60u: cycles = 6u; break;
#endif
    case 0x48u: cycles = 3u + !registers->mf; break;
    case 0x68u: cycles = 4u + !registers->mf; break;
    case 0x5au: case 0xdau: cycles = 3u + !registers->xf; break;
    case 0x7au: case 0xfau: cycles = 4u + !registers->xf; break;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    case 0xabu:
#endif
    case 0x28u: cycles = 4u; break;
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_NMI_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_BATTLE_TARGET_CONTROL_STEPS) || defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    case 0x20u:
#endif
    case 0x6bu: cycles = 6u; break;
    default: cycles = 3u; break;
    }
    if (!execute) {
#if defined(LUFIA2_HAVE_NATIVE_WORLD_FRAME_CONTROL_STEPS)
        if (pc == 0x869282u || pc == 0x86929cu || pc == 0x86929fu)
            execute = Lufia2WorldFrameControlStep;
#endif
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS)
        if (pc == 0x83829eu || pc == 0x85ecdau || pc == 0x85ecefu)
            execute = Lufia2FrameExitStep;
#endif
        if (!execute)
            execute = pc >= 0x868b55u && pc <= 0x868b72u
                ? Lufia2SpriteFrameRegisterStep : Lufia2FrameWaitRegisterStep;
    }
    const Lufia2ExecutionResult result = execute(&memory, &state, pc);
    registers->a = state.accumulator;
    registers->x = state.x;
    registers->y = state.y;
    registers->sp = state.stack;
#if defined(LUFIA2_HAVE_NATIVE_FIELD_REGION_CONTROL_STEPS)
    if (opcode == 0xabu)
        registers->db = state.data_bank;
#endif
    registers->k = state.program_bank;
    registers->pc = (uint16_t)result.pc;
    registers->mf = state.accumulator_is_8_bit;
    registers->xf = state.index_is_8_bit;
    registers->c = state.carry;
    registers->z = state.zero;
    registers->n = state.negative;
    registers->v = state.overflow;
    registers->d = state.decimal;
    registers->i = state.irq_disable;
    registers->cyclesUsed = (uint8_t)cycles;
    return (int)cycles;
}
#endif

#if defined(LUFIA2_FRAME_WAIT_BOUNDARIES)
typedef struct FrameWaitBoundaryBus {
    Interp816 *registers;
    uint32_t word_low;
    uint32_t word_high;
    uint8_t high_byte;
    bool high_pending;
} FrameWaitBoundaryBus;

static uint8_t FrameWaitBoundaryRead(void *context, uint32_t address) {
    FrameWaitBoundaryBus *bus = context;
    Interp816 *registers = bus->registers;
    if (bus->high_pending && address == bus->word_high) {
        bus->high_pending = false;
        return bus->high_byte;
    }
    if (address == bus->word_low && registers->read_word) {
        uint16_t value;
        if (registers->read_word(registers->mem, address, bus->word_high, &value)) {
            bus->high_byte = (uint8_t)(value >> 8);
            bus->high_pending = true;
            return (uint8_t)value;
        }
    }
    return registers->read(registers->mem, address);
}

static bool FrameWaitBoundarySite(uint32_t pc, uint8_t opcode) {
    switch (opcode) {
    case 0xa5u:
        break;
    case 0xc5u:
        pc -= 2u;
        break;
    case 0xf0u:
        pc -= 4u;
        break;
    case 0x60u:
        switch (pc) {
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS)
        case 0x83829fu:
#endif
        case 0x809382u:
        case 0x80bf11u:
        case 0x8293ceu:
        case 0x839012u:
        case 0x848369u:
        case 0x848d53u:
        case 0x84a5b4u:
        case 0x858522u:
        case 0x868b54u:
        case 0x869757u:
        case 0x8eb28eu:
        case 0x8eb556u:
            return true;
        default:
            return false;
        }
    default:
        return false;
    }

    switch (pc) {
    case 0x80937bu:
    case 0x80bf0bu:
    case 0x8293c6u:
    case 0x83900cu:
    case 0x848363u:
    case 0x848d4du:
    case 0x84a5acu:
    case 0x85851cu:
    case 0x85ec94u:
    case 0x85ecb7u:
    case 0x868b4cu:
    case 0x869750u:
    case 0x8eb288u:
    case 0x8eb550u:
    case 0x8ec2c4u:
        return true;
    default:
        return false;
    }
}

int Lufia2DecompRunFrameWaitBoundary(
    Interp816 *registers, uint32_t pc, uint8_t opcode) {
    if (!FrameWaitBoundarySite(pc, opcode) || !FrameBoundaryReady(registers, pc))
        return 0;

    const bool returning = opcode == 0x60u;
    Lufia2CpuState state = {0};
    state.accumulator = registers->a;
    state.stack = registers->sp;
    state.direct_page = registers->dp;
    state.program_bank = registers->k;
    state.accumulator_is_8_bit = registers->mf;
    state.index_is_8_bit = registers->xf;
    state.carry = registers->c;
    state.zero = registers->z;
    state.negative = registers->n;
    FrameWaitBoundaryBus bus = {registers, UINT32_MAX, UINT32_MAX, 0u, false};
    if (!returning && opcode != 0xf0u && !registers->mf) {
        bus.word_low = (uint16_t)(registers->dp + 0x40u);
        bus.word_high = (uint16_t)(bus.word_low + 1u);
    }
    const Lufia2Memory memory = {FrameWaitBoundaryRead, NULL, &bus, NULL, NULL};
    (void)registers->read(registers->mem, pc);
    g_interp816_cur_pc = pc;
    if (!returning)
        (void)registers->read(registers->mem, pc + 1u);
    unsigned cycles;
    Lufia2ExecutionResult result;
    if (returning) {
        cycles = 6u;
#if defined(LUFIA2_HAVE_NATIVE_FRAME_EXIT_STEPS)
        result = pc == 0x83829fu ? Lufia2FrameExitStep(&memory, &state, pc)
            : Lufia2FrameWaitReturnStep(&memory, &state, pc);
#else
        result = Lufia2FrameWaitReturnStep(&memory, &state, pc);
#endif
    } else {
        cycles = opcode == 0xf0u ? 2u + registers->z
            : 3u + !registers->mf + ((registers->dp & 0xffu) != 0u);
        result = Lufia2FrameWaitAdditionalStep(&memory, &state, pc);
    }
    registers->a = state.accumulator;
    registers->sp = state.stack;
    registers->k = state.program_bank;
    registers->pc = (uint16_t)result.pc;
    registers->c = state.carry;
    registers->z = state.zero;
    registers->n = state.negative;
    registers->cyclesUsed = (uint8_t)cycles;
    return (int)cycles;
}
#endif
