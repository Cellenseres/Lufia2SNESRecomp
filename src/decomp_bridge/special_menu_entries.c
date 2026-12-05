#include "special_menu_entries.h"

#include <stddef.h>

#include "lufia2/board_game.h"
#include "lufia2/card_game.h"
#include "lufia2/poker.h"
#include "lufia2/special_menu.h"

static RecompReturn RunSpecialMenuLeaf(CpuState *cpu, uint32_t entry,
    Lufia2ExecutionResult (*function)(const Lufia2Memory *, Lufia2CpuState *),
    BattleBridgeWidth width) {
    return Lufia2RunSpecialMenuBridge(cpu, entry, function, NULL, width);
}
RecompReturn Lufia2DecompBridge_84A4DD(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84a4ddu,
        Lufia2SpecialMenuClearTilemaps, BATTLE_BRIDGE_M1X0);
}

RecompReturn Lufia2DecompBridge_84A4FD(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84a4fdu,
        Lufia2SpecialMenuHideSprites, BATTLE_BRIDGE_M1X0);
}

RecompReturn Lufia2DecompBridge_84A5DF(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84a5dfu,
        Lufia2SpecialMenuMultiplyWords, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B4A7(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b4a7u,
        Lufia2CardGameBuildDeck, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AF1C(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84af1cu,
        Lufia2CardGameDealCard, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AE5E(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84ae5eu,
        Lufia2CardGameScoreHand, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AB61(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84ab61u,
        Lufia2CardGameRankHand, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B16D(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b16du,
        Lufia2CardGameSwapSpriteBlocks, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B274(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b274u,
        Lufia2CardGameHideCardSprites, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B295(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b295u,
        Lufia2CardGameLocateCardTilemap, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B2BC(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b2bcu,
        Lufia2CardGameBuildCardTiles, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B387(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b387u,
        Lufia2CardGameDrawCardTilemap, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B429(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b429u,
        Lufia2CardGameEmitCardSprite, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B45B(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b45bu,
        Lufia2CardGameMoveCardSprite, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B49B(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84b49bu,
        Lufia2CardGameRetileCardSprite, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AE30(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84ae30u,
        Lufia2CardGameDrawScoreDigit, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BA40(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84ba40u,
        Lufia2PokerSumStakes, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C3B4(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84c3b4u,
        Lufia2PokerPrepareHandRanks, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C55B(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84c55bu,
        Lufia2PokerCountCardMatches, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BB2F(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84bb2fu,
        Lufia2PokerClassifyHand, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C6E8(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84c6e8u,
        Lufia2PokerDrawSeatResult, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BBDA(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84bbdau,
        Lufia2PokerLocateResultText, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BD83(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84bd83u,
        Lufia2PokerAcceptOpponentStake, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BEE4(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84bee4u,
        Lufia2PokerLocateStakeSprites, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C22C(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84c22cu,
        Lufia2CardGameClearStakeSprites, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C299(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84c299u,
        Lufia2CardGameDrawStakeTiles, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C2CE(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84c2ceu,
        Lufia2CardGameDrawStakeSprites, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84CBE2(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84cbe2u,
        Lufia2BoardGameCountCompletedLines, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84CD95(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84cd95u,
        Lufia2BoardGameDrawDigitTiles, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D09B(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84d09bu,
        Lufia2BoardGameLiftCellTiles, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D0CB(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84d0cbu,
        Lufia2BoardGamePlaceCellTiles, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D0EF(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84d0efu,
        Lufia2BoardGameRotateSelectedGroup, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D17A(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84d17au,
        Lufia2BoardGameDrawCells, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D414(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84d414u,
        Lufia2BoardGameDrawStakeDigitSprites, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D538(CpuState *cpu) {
    return RunSpecialMenuLeaf(cpu, 0x84d538u,
        Lufia2BoardGameRebuildCellLocations, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

static RecompReturn RunSpecialMenuParent(CpuState *cpu, uint32_t entry,
    Lufia2ExecutionResult (*function)(const Lufia2Memory *, Lufia2CpuState *, Lufia2PushedChildCall, void *),
    BattleBridgeWidth width) {
    return Lufia2RunSpecialMenuBridge(cpu, entry, NULL, function, width);
}
RecompReturn Lufia2DecompBridge_84A455(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84a455u,
        Lufia2SpecialMenuInitializeVideo, BATTLE_BRIDGE_M1X0);
}

RecompReturn Lufia2DecompBridge_84B4D9(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84b4d9u,
        Lufia2CardGameShuffleDeck, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AAB5(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84aab5u,
        Lufia2CardGameShowHandResult, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AB01(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84ab01u,
        Lufia2CardGamePrepareResultSprites, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AD9D(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84ad9du,
        Lufia2CardGamePreparePayout, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C350(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c350u,
        Lufia2CardGameReadStakeCommand, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B3C9(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84b3c9u,
        Lufia2CardGameEmitCardSprites, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B43B(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84b43bu,
        Lufia2CardGameMoveCardSprites, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B472(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84b472u,
        Lufia2CardGameRetileCardSprites, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84B523(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84b523u,
        Lufia2CardGameLoadSceneTilemap, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84AEE1(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84aee1u,
        Lufia2CardGameDrawRoundValues, BATTLE_BRIDGE_M1X0);
}

RecompReturn Lufia2DecompBridge_84AF11(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84af11u,
        Lufia2CardGameDrawBalance, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C1E8(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c1e8u,
        Lufia2CardGameRefundStake, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C20A(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c20au,
        Lufia2CardGameChargeStake, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C26F(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c26fu,
        Lufia2CardGameDrawAcceptedStake, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C578(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c578u,
        Lufia2PokerDrawStakes, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C69C(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c69cu,
        Lufia2PokerResetRound, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C819(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c819u,
        Lufia2PokerDrawCarryover, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84C42A(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84c42au,
        Lufia2PokerMeasureHand, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BBF1(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84bbf1u,
        Lufia2PokerRankHands, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BA1F(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84ba1fu,
        Lufia2PokerRefreshSeatSprites, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BAF1(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84baf1u,
        Lufia2PokerDrawHandResult, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BDC2(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84bdc2u,
        Lufia2PokerChooseOpponentAction, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84BD96(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84bd96u,
        Lufia2PokerDrawOpponentStake, BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D684(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84d684u,
        Lufia2BoardGameResetRound, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D70A(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84d70au,
        Lufia2BoardGameLoadTilemaps, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D765(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84d765u,
        Lufia2BoardGameInitialize, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D860(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84d860u,
        Lufia2BoardGameShuffleCells, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D892(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84d892u,
        Lufia2BoardGameShuffleDrawOrder, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84CCD3(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84ccd3u,
        Lufia2BoardGameDrawNextCell, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84CDA8(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84cda8u,
        Lufia2BoardGameUpdateDrawAnimation, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84CD5F(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84cd5fu,
        Lufia2BoardGameDrawRemainingCount, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84D558(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84d558u,
        Lufia2BoardGameAnimateParticles, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}

RecompReturn Lufia2DecompBridge_84A421(CpuState *cpu) {
    return RunSpecialMenuParent(cpu, 0x84a421u,
        Lufia2BoardGameCreditPayoutStep, cpu->m_flag ? BATTLE_BRIDGE_M1X0 : BATTLE_BRIDGE_M0X0);
}
