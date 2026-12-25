/* The sound chip's boot loader: clears the zero page, announces itself with
 * AA/BB, receives blocks from the CPU and jumps to the uploaded driver.
 * Stages keep the boot ROM's addresses because savestates store them. */

#include "lufia2_spc_boot.h"

#include "snes/apu.h"

enum {
    PORT_INDEX = 0xf4,
    PORT_DATA = 0xf5,
    PORT_ADDRESS = 0xf6,
    READY_LOW = 0xaa,
    READY_HIGH = 0xbb,
    START_REQUEST = 0xcc,
    STACK_TOP = 0xef,
    TAKEN_BRANCH = 2,
};

typedef enum BootStage {
    BOOT_SET_STACK_VALUE = LUFIA2_SPC_BOOT_ENTRY,
    BOOT_SET_STACK = 0xffc2,
    BOOT_CLEAR_VALUE = 0xffc3,
    BOOT_CLEAR_BYTE = 0xffc5,
    BOOT_CLEAR_NEXT = 0xffc6,
    BOOT_CLEAR_LOOP = 0xffc7,
    BOOT_READY_LOW = 0xffc9,
    BOOT_READY_HIGH = 0xffcc,
    BOOT_POLL_REQUEST = 0xffcf,
    BOOT_REQUEST_LOOP = 0xffd2,
    BOOT_REQUEST_SEEN = 0xffd4,
    BLOCK_POLL_FIRST = 0xffd6,
    BLOCK_FIRST_LOOP = 0xffd8,
    BLOCK_POLL_INDEX = 0xffda,
    BLOCK_INDEX_LOOP = 0xffdc,
    BLOCK_READ_BYTE = 0xffde,
    BLOCK_ACKNOWLEDGE = 0xffe0,
    BLOCK_STORE_BYTE = 0xffe2,
    BLOCK_NEXT_INDEX = 0xffe4,
    BLOCK_PAGE_LOOP = 0xffe5,
    BLOCK_NEXT_PAGE = 0xffe7,
    BLOCK_NEXT_PAGE_LOOP = 0xffe9,
    BLOCK_POLL_END = 0xffeb,
    BLOCK_END_LOOP = 0xffed,
    COMMAND_READ_ADDRESS = 0xffef,
    COMMAND_STORE_ADDRESS = 0xfff1,
    COMMAND_READ_KIND = 0xfff3,
    COMMAND_ACKNOWLEDGE = 0xfff5,
    COMMAND_KIND_TO_A = 0xfff7,
    COMMAND_KIND_TO_X = 0xfff8,
    COMMAND_BLOCK_FOLLOWS = 0xfff9,
    COMMAND_START_PROGRAM = 0xfffb,
} BootStage;

static uint8_t SetFlags(Spc *spc, uint8_t value) {
    spc->z = value == 0;
    spc->n = (value & 0x80) != 0;
    return value;
}

static void Compare(Spc *spc, uint8_t value, uint8_t expected) {
    spc->c = value >= expected;
    SetFlags(spc, (uint8_t)(value - expected));
}

static void ReadPortPair(Apu *apu, uint16_t port) {
    Spc *spc = apu->spc;
    spc->a = apu_cpuRead(apu, port);
    spc->y = apu_cpuRead(apu, port + 1);
    spc->z = !spc->a && !spc->y;
    spc->n = (spc->y & 0x80) != 0;
}

/* Stores read their target first, which matters for ports and timers. */
static void Store(Apu *apu, uint16_t address, uint8_t value) {
    (void)apu_cpuRead(apu, address);
    apu_cpuWrite(apu, address, value);
}

static uint16_t BlockAddress(const Apu *apu) {
    return apu->ram[0] | (uint16_t)apu->ram[1] << 8;
}

static unsigned Next(Spc *spc, BootStage stage, unsigned cycles) {
    spc->pc = (uint16_t)stage;
    return cycles;
}

static unsigned Branch(Spc *spc, bool taken, BootStage target, BootStage otherwise) {
    return Next(spc, taken ? target : otherwise, taken ? 2 + TAKEN_BRANCH : 2);
}

static unsigned RunStage(Apu *apu) {
    Spc *spc = apu->spc;
    switch ((BootStage)spc->pc) {
    case BOOT_SET_STACK_VALUE:
        spc->x = SetFlags(spc, STACK_TOP);
        return Next(spc, BOOT_SET_STACK, 2);
    case BOOT_SET_STACK:
        spc->sp = spc->x;
        return Next(spc, BOOT_CLEAR_VALUE, 2);
    case BOOT_CLEAR_VALUE:
        spc->a = SetFlags(spc, 0);
        return Next(spc, BOOT_CLEAR_BYTE, 2);
    case BOOT_CLEAR_BYTE:
        Store(apu, spc->x, spc->a);
        return Next(spc, BOOT_CLEAR_NEXT, 4);
    case BOOT_CLEAR_NEXT:
        SetFlags(spc, --spc->x);
        return Next(spc, BOOT_CLEAR_LOOP, 2);
    case BOOT_CLEAR_LOOP:
        return Branch(spc, !spc->z, BOOT_CLEAR_BYTE, BOOT_READY_LOW);

    case BOOT_READY_LOW:
        Store(apu, PORT_INDEX, READY_LOW);
        return Next(spc, BOOT_READY_HIGH, 5);
    case BOOT_READY_HIGH:
        Store(apu, PORT_DATA, READY_HIGH);
        return Next(spc, BOOT_POLL_REQUEST, 5);
    case BOOT_POLL_REQUEST:
        Compare(spc, apu_cpuRead(apu, PORT_INDEX), START_REQUEST);
        return Next(spc, BOOT_REQUEST_LOOP, 5);
    case BOOT_REQUEST_LOOP:
        return Branch(spc, !spc->z, BOOT_POLL_REQUEST, BOOT_REQUEST_SEEN);
    case BOOT_REQUEST_SEEN:
        return Next(spc, COMMAND_READ_ADDRESS, 4);

    case BLOCK_POLL_FIRST:
        spc->y = SetFlags(spc, apu_cpuRead(apu, PORT_INDEX));
        return Next(spc, BLOCK_FIRST_LOOP, 3);
    case BLOCK_FIRST_LOOP:
        return Branch(spc, !spc->z, BLOCK_POLL_FIRST, BLOCK_POLL_INDEX);
    case BLOCK_POLL_INDEX:
        Compare(spc, spc->y, apu_cpuRead(apu, PORT_INDEX));
        return Next(spc, BLOCK_INDEX_LOOP, 3);
    case BLOCK_INDEX_LOOP:
        return Branch(spc, !spc->z, BLOCK_NEXT_PAGE_LOOP, BLOCK_READ_BYTE);
    case BLOCK_READ_BYTE:
        spc->a = SetFlags(spc, apu_cpuRead(apu, PORT_DATA));
        return Next(spc, BLOCK_ACKNOWLEDGE, 3);
    case BLOCK_ACKNOWLEDGE:
        Store(apu, PORT_INDEX, spc->y);
        return Next(spc, BLOCK_STORE_BYTE, 4);
    case BLOCK_STORE_BYTE:
        Store(apu, (uint16_t)(BlockAddress(apu) + spc->y), spc->a);
        return Next(spc, BLOCK_NEXT_INDEX, 7);
    case BLOCK_NEXT_INDEX:
        SetFlags(spc, ++spc->y);
        return Next(spc, BLOCK_PAGE_LOOP, 2);
    case BLOCK_PAGE_LOOP:
        return Branch(spc, !spc->z, BLOCK_POLL_INDEX, BLOCK_NEXT_PAGE);
    case BLOCK_NEXT_PAGE:
        apu_cpuWrite(apu, 1, SetFlags(spc, (uint8_t)(apu->ram[1] + 1)));
        return Next(spc, BLOCK_NEXT_PAGE_LOOP, 4);
    case BLOCK_NEXT_PAGE_LOOP:
        return Branch(spc, !spc->n, BLOCK_POLL_INDEX, BLOCK_POLL_END);
    case BLOCK_POLL_END:
        Compare(spc, spc->y, apu_cpuRead(apu, PORT_INDEX));
        return Next(spc, BLOCK_END_LOOP, 3);
    case BLOCK_END_LOOP:
        return Branch(spc, !spc->n, BLOCK_POLL_INDEX, COMMAND_READ_ADDRESS);

    case COMMAND_READ_ADDRESS:
        ReadPortPair(apu, PORT_ADDRESS);
        return Next(spc, COMMAND_STORE_ADDRESS, 5);
    case COMMAND_STORE_ADDRESS:
        apu_cpuWrite(apu, 0, spc->a);
        apu_cpuWrite(apu, 1, spc->y);
        return Next(spc, COMMAND_READ_KIND, 5);
    case COMMAND_READ_KIND:
        ReadPortPair(apu, PORT_INDEX);
        return Next(spc, COMMAND_ACKNOWLEDGE, 5);
    case COMMAND_ACKNOWLEDGE:
        Store(apu, PORT_INDEX, spc->a);
        return Next(spc, COMMAND_KIND_TO_A, 4);
    case COMMAND_KIND_TO_A:
        spc->a = SetFlags(spc, spc->y);
        return Next(spc, COMMAND_KIND_TO_X, 2);
    case COMMAND_KIND_TO_X:
        spc->x = SetFlags(spc, spc->a);
        return Next(spc, COMMAND_BLOCK_FOLLOWS, 2);
    case COMMAND_BLOCK_FOLLOWS:
        return Branch(spc, !spc->z, BLOCK_POLL_FIRST, COMMAND_START_PROGRAM);
    case COMMAND_START_PROGRAM:
        /* X is zero here, so the last block address is the entry point. */
        spc->pc = BlockAddress(apu);
        return 6;
    }
    return 0;
}

unsigned Lufia2SpcBootStep(Apu *apu) {
    if (!apu->romReadable || apu->spc->stopped)
        return 0;
    const unsigned cycles = RunStage(apu);
    if (cycles)
        apu->spc->cyclesUsed = (uint8_t)cycles;
    return cycles;
}
