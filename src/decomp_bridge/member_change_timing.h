#ifndef LUFIA2_MEMBER_CHANGE_TIMING_H
#define LUFIA2_MEMBER_CHANGE_TIMING_H

#include "cpu_state.h"

typedef enum MemberChangeOperation {
    LUFIA2_ADD_MEMBER_STATUS,
    LUFIA2_CLEAR_MEMBER_STATUS,
    LUFIA2_ADD_RECORD_STATUS,
    LUFIA2_CLEAR_RECORD_STATUS,
    LUFIA2_ADD_MEMBER_HP,
    LUFIA2_SUBTRACT_MEMBER_HP,
    LUFIA2_ADD_MEMBER_MP,
    LUFIA2_SUBTRACT_MEMBER_MP,
} MemberChangeOperation;

RecompReturn Lufia2TimedMemberChange(CpuState *cpu, MemberChangeOperation operation);

#endif
