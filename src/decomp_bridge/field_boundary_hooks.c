#include "field_boundary_hooks.h"

FieldBoundaryHook Lufia2FieldBoundaryHookFor(uint32_t site) {
    switch (site) {
    case 0x83a692u: case 0x83a6a6u:
        return FIELD_BOUNDARY_SCENE_SLOT_RESET;
    case 0x83a6c7u: case 0x83a6d5u:
        return FIELD_BOUNDARY_SCENE_SLOT_CLAIM;
    case 0x81e308u: case 0x81e310u: case 0x81e339u: case 0x81e33du:
    case 0x81e352u: case 0x81e369u: case 0x81e380u: case 0x81e7ecu:
        return FIELD_BOUNDARY_BATTLE_TURN_SUPPORT;
    case 0x8188e9u:
        return FIELD_BOUNDARY_BATTLE_TILEMAP;
    case 0x808922u:
        return FIELD_BOUNDARY_MENU_NUMBER;
    case 0x81b680u:
        return FIELD_BOUNDARY_SPRITE_OVERLAY;
    case 0x838007u:
        return FIELD_BOUNDARY_FIELD_FRAME;
    case 0x83a746u:
        return FIELD_BOUNDARY_ACTOR_FINE_POSITION;
    case 0x83a7cau: case 0x83a804u:
        return FIELD_BOUNDARY_FIELD_REBUILD;
    case 0x83b580u:
        return FIELD_BOUNDARY_MAP_LOAD_COMMIT;
    case 0x859ddau: case 0x859df0u:
        return FIELD_BOUNDARY_TURN_DISPLAY;
    case 0x85ecdbu: case 0x85ecdeu: case 0x85ece3u:
        return FIELD_BOUNDARY_BATTLE_QUEUE;
    case 0x85ec85u: case 0x85ec8fu: case 0x869288u:
        return FIELD_BOUNDARY_FRAME_DECISION;
    case 0x859c68u: case 0x859cc4u:
        return FIELD_BOUNDARY_BATTLE_DISPLAY;
    case 0x81d60eu:
        return FIELD_BOUNDARY_TARGET_MARKER;
    case 0x809cb8u: case 0x809cd9u: case 0x809d00u: case 0x809d35u:
    case 0x80bce4u: case 0x80bcf5u: case 0x80bd02u: case 0x80bd08u:
    case 0x80bd3cu:
        return FIELD_BOUNDARY_FIELD_TEXT;
    case 0x83823bu:
        return FIELD_BOUNDARY_FIELD_REGION;
    case 0x8381cfu: case 0x8381dbu: case 0x8381fau:
        return FIELD_BOUNDARY_FIELD_TRIGGER;
    case 0x80834cu:
        return FIELD_BOUNDARY_BATTLE_MULTIPLY;
    case 0x848c91u:
        return FIELD_BOUNDARY_SWIRL_RIM;
    case 0x848cddu: case 0x848ce7u: case 0x848cf3u:
        return FIELD_BOUNDARY_SWIRL_HDMA;
    case 0x848d4du:
        return FIELD_BOUNDARY_COUNTER_WAIT;
    case 0x81d593u: case 0x81d5b2u: case 0x81d5b7u: case 0x81d5e7u:
    case 0x81d603u: case 0x81d623u:
        return FIELD_BOUNDARY_TARGET_CURSOR;
    case 0x80cbaeu: case 0x80cbbdu: case 0x80cbf6u: case 0x80cbf9u:
    case 0x80cc09u:
        return FIELD_BOUNDARY_EVENT_TIMER;
    case 0x81ccecu:
        return FIELD_BOUNDARY_BATTLE_PARTY_INPUT;
    case 0x81d638u: case 0x81d648u: case 0x81d64eu:
        return FIELD_BOUNDARY_BATTLE_TARGET_INPUT;
    case 0x81d58du:
        return FIELD_BOUNDARY_TARGET_NAME;
    case 0x818a8cu: case 0x818acfu:
        return FIELD_BOUNDARY_BEGIN_EFFECT_SLOT;
    case 0x818b69u: case 0x818b95u:
        return FIELD_BOUNDARY_EFFECT_BACKGROUND;
    case 0x818a76u: case 0x818ab9u: case 0x818b2du: case 0x818b3cu:
    case 0x818b4bu: case 0x818b5au: case 0x818bc1u: case 0x818bcbu:
        return FIELD_BOUNDARY_EFFECT_RETURN;
    case 0x818bfbu:
        return FIELD_BOUNDARY_EFFECT_CLEAR;
    case 0x81de88u: case 0x81de8eu: case 0x81de93u: case 0x81de95u:
    case 0x81dea2u:
        return FIELD_BOUNDARY_BATTLE_RESULT;
    case 0x83bb93u: case 0x83bba1u: case 0x83bba5u: case 0x83bbcfu:
    case 0x83bbd1u: case 0x83bbdau:
        return FIELD_BOUNDARY_ACTOR_SLOT;
    case 0x85ec9au:
        return FIELD_BOUNDARY_BATTLE_INPUT;
    case 0x818a7eu: case 0x818aaau: case 0x818ab4u: case 0x818ac1u:
    case 0x818b1bu: case 0x818b25u:
        return FIELD_BOUNDARY_EFFECT_SLOT;
    case 0x83ab4fu:
        return FIELD_BOUNDARY_ACTOR_RECORD;
    case 0x83c0efu:
        return FIELD_BOUNDARY_PLAYER_STEP;
    case 0x828b0cu:
        return FIELD_BOUNDARY_MENU_CURSOR_POLL;
    case 0x8293ccu: case 0x868b52u: case 0x868b6fu: case 0x869756u:
        return FIELD_BOUNDARY_FRAME_RESTORE;
    case 0x818a95u: case 0x818b08u:
        return FIELD_BOUNDARY_EFFECT_DISPATCH;
    case 0x81cb99u: case 0x81cbb8u: case 0x81cc93u: case 0x81ccafu:
        return FIELD_BOUNDARY_COMMAND_TILE;
    case 0x81cbb2u:
        return FIELD_BOUNDARY_BATTLE_COMMAND_LOOP;
    case 0x818b34u: case 0x818b3au: case 0x81cbf1u: case 0x81cc07u:
        return FIELD_BOUNDARY_BATTLE_COMMAND_INPUT;
    default:
        break;
    }
    if (site >= 0x8293c2u && site <= 0x8293c4u)
        return FIELD_BOUNDARY_MENU_SAVE_WAIT;
    if (site >= 0x80837eu && site < 0x80844eu && (site - 0x80837eu) % 13u == 0u)
        return FIELD_BOUNDARY_BATTLE_TURN_SUPPORT;
    if ((site >= 0x8093feu && site <= 0x809553u) ||
        (site >= 0x809911u && site <= 0x8099b1u) ||
        (site >= 0x8099fdu && site <= 0x809a33u))
        return FIELD_BOUNDARY_SOUND;
    if (site >= 0x808eefu && site <= 0x808f92u)
        return FIELD_BOUNDARY_DECOMPRESSION;
    if (site >= 0x8087fcu && site < 0x80882eu)
        return FIELD_BOUNDARY_FIELD_TILEMAP;
    return FIELD_BOUNDARY_UNOWNED;
}
