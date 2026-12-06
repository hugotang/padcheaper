// Optional awakening 141 clock, JP23.6.1. The HUD uses a live derived elapsed
// time; +603030 is finalized on release and must not be treated as a live timer.
// See master-rainbow-20261206.json. No native getter or timer write is used.
#include "PHOrbMasterGuards.h"
bool ReadMasterClock(PHOrbSnapshot &state) {
    state.masterClock={};
    if (state.fps<15 || state.fps>120) return false;
    const uintptr_t header=state.identity.header, impl=state.identity.impl;
    for (const auto &guard:MasterGuards) {
        uint8_t bytes[64];
        if (!PHAddressIsGuestCode(header+guard.rva,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header+guard.rva,bytes,sizeof(bytes)) || std::memcmp(bytes,guard.bytes,sizeof(bytes))) return false;
    }
    int16_t clocks[7]{}, special=0; uint8_t started=0; uint32_t mode=0;
    if (!PHReadMemory(impl+603020,clocks,sizeof(clocks)) ||
        !PHReadMemory(impl+753334,&special,sizeof(special)) ||
        !PHReadU8(impl+600476,&started) || !PHReadU32(impl+600632,&mode) ||
        started>1 || special>0 || mode==525190 || clocks[0]<=0 || clocks[0]>30000 ||
        clocks[2]<0 || clocks[2]!=state.remainingFrames || clocks[6]<=0 || clocks[6]>5*state.fps) return false;
    const bool finalized=state.phase>=3 && state.phase<=6;
    if (!finalized && (state.phase!=2 || bool(state.dragged)!=bool(started))) return false;
    // Match the HUD's signed rounding, retaining its extra conservative frame
    // rather than subtracting the release consumer's one-frame adjustment.
    const float adjustment=(float(clocks[1])*100.0f/10.0f)/100.0f;
    const int adjusted=int(adjustment*state.fps+(adjustment>=0 ? .5f : -.5f));
    const int elapsed=finalized ? int(clocks[5]) : started ? std::max(0,int(clocks[0])-clocks[2]-adjusted) : 0;
    if (elapsed<0 || elapsed>30000) return false;
    state.masterClock={uint16_t(clocks[6]),uint16_t(elapsed),true,finalized};
    return true;
}
