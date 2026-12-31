#pragma once
#include "PHOrbModel.h"
#include <algorithm>
#include <iterator>

// searchTrace for 7854/1 stopped before solving. Token identities and screen
// coordinates are not in the capture and must come from the Session fixture.
inline PHOrbBoard RecordedLowHeartG52() {
    // 0.5.113-rust, B19 turn 27, 609afa706e04 line 643.
    PHOrbBoard board{};
    board.width = 5; board.height = 4; board.minErase = 3;
    board.spinnerMask = UINT64_C(1) << 9; board.spinnerColors = 63;
    const uint8_t types[] = {2,2,2,3,3, 2,2,2,2,1, 2,3,5,3,3, 3,5,5,3,3};
    std::copy(std::begin(types),std::end(types),board.types);
    for (unsigned i : {2u,3u,4u,6u,8u,9u,10u,11u,12u,13u,14u,16u,17u,18u,19u})
        board.enhancement[i] = 1031127695u;
    for (unsigned i : {6u,16u}) {
        board.flags[i] = PHOrbFlagThorn;
        board.thornDamage[i] = 4;
    }
    return board;
}

inline PHOrbBoard RecordedLowHeartG95() {
    // 0.5.112-rust, B6 turn 10, 7c7889b5a635 line 591.
    PHOrbBoard board{};
    board.width = 6; board.height = 5; board.minErase = 3;
    board.spinnerMask = UINT64_C(1) << 25; board.spinnerColors = 63;
    const uint8_t types[] = {2,2,2,2,3,2, 2,3,2,3,2,5, 3,2,3,3,2,2, 3,2,3,2,3,2, 2,1,3,2,2,5};
    std::copy(std::begin(types),std::end(types),board.types);
    for (unsigned i : {0u,1u,2u,3u,4u,6u,9u,11u,13u,15u,17u,18u,24u,25u,29u})
        board.enhancement[i] = 1031127695u;
    for (unsigned i : {0u,16u,18u,27u,29u}) {
        board.flags[i] = PHOrbFlagThorn;
        board.thornDamage[i] = 4;
    }
    return board;
}
