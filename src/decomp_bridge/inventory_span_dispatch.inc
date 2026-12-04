#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static bool Lufia2DecompIsInventorySpritePc(uint32_t pc) {
    switch (pc >> 16) {
    case 0x80u:
        if (pc == 0x808bb1u) return true;
        if (pc >= 0x80ed9cu && pc <= 0x80ef8du) return true;
        if ((pc >= 0x808b09u && pc <= 0x808ba6u) || (pc >= 0x808bb2u && pc <= 0x808bc9u)) return true;
        if ((pc >= 0x80e844u && pc <= 0x80e897u) || (pc >= 0x80f6aau && pc <= 0x80f6c5u)) return true;
        return (pc >= 0x808cfcu && pc <= 0x808d03u) || (pc >= 0x808d1cu && pc <= 0x808d21u) ||
            (pc >= 0x808d2bu && pc <= 0x808d5cu) || (pc >= 0x808d91u && pc <= 0x808dafu) ||
            (pc >= 0x808af7u && pc <= 0x808b08u);
    case 0x81u: return (pc >= 0x819af7u && pc <= 0x81a039u) || (pc >= 0x81e5c1u && pc <= 0x81e73au) ||
            (pc >= 0x81e835u && pc <= 0x81e871u);
    case 0x82u: return (pc >= 0x828028u && pc <= 0x828068u) || (pc >= 0x828704u && pc <= 0x82889bu) ||
            (pc >= 0x82898du && pc <= 0x828a74u) || (pc >= 0x828a9du && pc <= 0x828aa5u) ||
            (pc >= 0x8293cfu && pc <= 0x829448u) || (pc >= 0x829971u && pc <= 0x8299f2u) ||
            (pc >= 0x82831au && pc <= 0x828344u) || (pc >= 0x82895bu && pc <= 0x82897cu) ||
            (pc >= 0x82810eu && pc <= 0x8281e5u) || (pc >= 0x82bd48u && pc <= 0x82be03u) ||
            (pc >= 0x8284d5u && pc <= 0x828578u) || (pc >= 0x8286c4u && pc <= 0x828703u) ||
            (pc >= 0x82889cu && pc <= 0x82891du) || (pc >= 0x82fc3fu && pc <= 0x82fc7cu) ||
            (pc >= 0x82ce52u && pc <= 0x82cf71u) || (pc >= 0x8294c0u && pc <= 0x82950du);
    case 0x83u:
        if (pc == 0x83057du || pc == 0x830580u) return true;
        if (pc >= 0x83aeedu && pc <= 0x83af53u) return true;
        return (pc >= 0x83a295u && pc <= 0x83a29au) || (pc >= 0x83a2a2u && pc <= 0x83a318u) || (pc >= 0x83a9bau && pc <= 0x83a9cfu) || (pc >= 0x83a9e5u && pc <= 0x83aa2fu) ||
            (pc >= 0x83aa50u && pc <= 0x83aaaeu) || (pc >= 0x83abe9u && pc <= 0x83abf3u) ||
            (pc >= 0x83aae5u && pc <= 0x83ab4eu) || (pc >= 0x83fcd1u && pc <= 0x83fd0au) ||
            (pc >= 0x83a4a2u && pc <= 0x83a588u) || (pc >= 0x83a591u && pc <= 0x83a685u) ||
            (pc >= 0x83a321u && pc <= 0x83a489u) ||
            (pc >= 0x83b007u && pc <= 0x83b076u) || (pc >= 0x83b07au && pc <= 0x83b082u) ||
            (pc >= 0x83b086u && pc <= 0x83b15du);
    case 0x84u: return pc >= 0x848193u && pc <= 0x848203u;
    case 0x85u:
        return (pc >= 0x858a2fu && pc <= 0x858a38u) ||
            (pc >= 0x858a83u && pc <= 0x858a94u) ||
            (pc >= 0x858a9eu && pc <= 0x858aaeu) || (pc >= 0x858c18u && pc <= 0x858c1bu) ||
            (pc >= 0x858c1eu && pc <= 0x858c21u) || (pc >= 0x85972eu && pc <= 0x8597d0u);
    case 0x86u: return pc == 0x86057du || pc == 0x860580u || (pc >= 0x868cdau && pc <= 0x868cf4u) || (pc >= 0x868f6fu && pc <= 0x868ff5u);
    case 0x8eu: return pc >= 0x8eba81u && pc <= 0x8ebae6u;
    default: return false;
    }
}

#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__)
__attribute__((noinline))
#endif
static int Lufia2DecompRunInventorySpriteSpan(Interp816 *registers, CpuState *cpu, uint32_t pc,
                                              uint8_t opcode, uint64_t dynamic_epoch, uint64_t write_epoch,
                                              unsigned step_budget, long *step_count) {
    if (pc == 0x83057du || pc == 0x830580u || pc == 0x86057du || pc == 0x860580u)
        return Lufia2DecompRunRamTransferSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count);
    if (pc >= 0x82810eu && pc <= 0x8281e5u)
        return Lufia2DecompRunMenuWindowParentSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if ((pc >> 16) == 0x82u) {
        if (pc >= 0x828028u && pc <= 0x828068u)
            return Lufia2DecompRunMenuInlineVideoSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x828704u && pc <= 0x82889bu) || (pc >= 0x82898du && pc <= 0x828aa5u))
            return Lufia2DecompRunMenuCursorParentSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x8293cfu && pc <= 0x829448u) || (pc >= 0x829971u && pc <= 0x8299f2u))
            return Lufia2DecompRunMenuPortraitSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x82831au && pc <= 0x828344u) || (pc >= 0x82895bu && pc <= 0x82897cu))
            return Lufia2DecompRunMenuStyleBlockSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if (pc >= 0x8294c0u && pc <= 0x82950du)
            return Lufia2DecompRunMenuPointerSummarySpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if (pc >= 0x82ce52u && pc <= 0x82cf71u)
            return Lufia2DecompRunCapsuleExperienceSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count);
        if (pc >= 0x82889cu && pc <= 0x8288cau)
            return Lufia2DecompRunMenuIndexTailSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if (pc >= 0x8288cbu && pc <= 0x82891du)
            return Lufia2DecompRunMenuItemPositionSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x8284d5u && pc <= 0x828578u) || (pc >= 0x8286c4u && pc <= 0x828703u) ||
            (pc >= 0x82fc3fu && pc <= 0x82fc7cu))
            return Lufia2DecompRunMenuSelectionRowsSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        return Lufia2DecompRunMenuEquipmentSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    }
    if (pc >= 0x808af7u && pc <= 0x808b08u)
        return Lufia2DecompRunMenuPointerSummarySpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if ((pc >> 16) == 0x80u) {
        if (pc >= 0x80ed9cu && pc <= 0x80ef8du)
            return Lufia2DecompRunFieldAttributesSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x808b09u && pc <= 0x808ba6u) || (pc >= 0x808bb2u && pc <= 0x808bc9u))
            return Lufia2DecompRunMenuNameSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x80e844u && pc <= 0x80e897u) || (pc >= 0x80f6aau && pc <= 0x80f6c5u))
            return Lufia2DecompRunFieldEventSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if (pc == 0x808bb1u)
            return Lufia2DecompRunGaugeReturnSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        return Lufia2DecompRunMenuVmControlSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    }
    if ((pc >> 16) == 0x81u) {
        if (pc >= 0x81e835u && pc <= 0x81e871u)
            return Lufia2DecompRunBattleGlyphSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count);
        if (pc >= 0x81e5c1u && pc <= 0x81e639u)
            return Lufia2DecompRunGaugeReturnSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if (pc >= 0x81e63au && pc <= 0x81e73au)
            return Lufia2DecompRunBattlePartyStatusSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x819af7u && pc <= 0x819b55u) || (pc >= 0x819d1fu && pc <= 0x819dc8u))
            return Lufia2DecompRunBattleTargetMotionSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if (pc >= 0x819bbeu && pc <= 0x819ccbu)
            return Lufia2DecompRunBattleTargetStateSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x819b56u && pc <= 0x819bbdu) || (pc >= 0x819cccu && pc <= 0x819d1eu))
            return Lufia2DecompRunBattleEffectCallersSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        if ((pc >= 0x819dc9u && pc <= 0x819df5u) || (pc >= 0x819e13u && pc <= 0x81a039u))
            return Lufia2DecompRunBattleEffectPopupSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        return Lufia2DecompRunBattleSpriteControlSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    }
    if ((pc >> 16) == 0x85u)
        return Lufia2DecompRunBattleSpriteControlSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if (pc >= 0x83aeedu && pc <= 0x83af53u)
        return Lufia2DecompRunFieldEventSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if ((pc >= 0x83a295u && pc <= 0x83a29au) || (pc >= 0x83a2a2u && pc <= 0x83a318u))
        return Lufia2DecompRunFieldSortVisibleSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if ((pc >> 16) == 0x86u) {
        if (pc >= 0x868f6fu && pc <= 0x868ff5u)
            return Lufia2DecompRunMenuImageSetSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                step_budget, step_count, &s_lle_master_deadline);
        return Lufia2DecompRunSpriteSetTableSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count);
    }
    if ((pc >= 0x83b062u && pc <= 0x83b15du) || (pc >= 0x8eba81u && pc <= 0x8ebae6u))
        return Lufia2DecompRunFieldRestoreSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if (pc >= 0x83b007u && pc <= 0x83b061u)
        return Lufia2DecompRunFieldFixedGraphicsSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count);
    if (pc >= 0x83a321u && pc <= 0x83a489u)
        return Lufia2DecompRunFieldOamParentSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if ((pc >= 0x83a534u && pc <= 0x83a588u) || (pc >= 0x83a591u && pc <= 0x83a668u))
        return Lufia2DecompRunFieldOamSquareSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if (pc >= 0x83a4a2u && pc <= 0x83a685u)
        return Lufia2DecompRunFieldOamPairSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if ((pc >> 16) == 0x84u)
        return Lufia2DecompRunSpriteDmaSetupSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count);
    if ((pc >= 0x83aae5u && pc <= 0x83ab4eu) || pc >= 0x83fcd1u)
        return Lufia2DecompRunSpriteUploadSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count, &s_lle_master_deadline);
    if (pc >= 0x83aa50u)
        return Lufia2DecompRunActorSpriteAllocateSpan(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
            step_budget, step_count);
    if (pc < 0x83a9e5u)
        return Lufia2DecompRunActorLoadSprite(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                              step_budget, step_count);
    return Lufia2DecompRunActorSpriteDescriptor(registers, cpu, pc, opcode, dynamic_epoch, write_epoch,
                                                step_budget, step_count);
}
