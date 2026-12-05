include_guard(GLOBAL)

function(lufia2_compose_native_call_owner output source)
    if(source MATCHES "lufia2_native_call_owner =")
        message(FATAL_ERROR "Native call owner context was already composed")
    endif()
    string(PREPEND source [=[
#include "decomp_bridge/native_call_owner.h"
#include "decomp_bridge/native_call_owner_context.h"

static NativeCallOwnerContext s_native_call_owner;
const NativeCallOwnerContext *const lufia2_native_call_owner = &s_native_call_owner;

]=])
    set(${output} "${source}" PARENT_SCOPE)
endfunction()
