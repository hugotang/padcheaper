#pragma once
#include "PHOrbModel.h"
#include <algorithm>
#include <iterator>

// 0.5.115-rust, 7854/1 B9 (wave 8), turn 15, G30. Lines 820, 821 and 826
// are the same failed search. SHA-256 of the device log:
// df4553e2132459709eee3df462750919f12aaa4256fe42bffb462881074d8496
// 30 fps, spinner period 30, countdown 17. First swap debits 30 of 210
// frames. Token identities and screen coordinates belong to the test engine.
inline PHOrbBoard RecordedG30HazardBoard() {
    PHOrbBoard board{};
    board.width = 6; board.height = 5; board.minErase = 3;
    board.spinnerMask = UINT64_C(1) << 17; board.spinnerColors = 63;
    const uint8_t types[] = {
        9,2,5,6,2,2,
        2,5,4,2,2,2,
        5,3,2,2,4,5,
        4,3,5,5,3,5,
        2,3,3,2,2,3
    };
    std::copy(std::begin(types),std::end(types),board.types);
    for (unsigned i : {4u,6u,7u,9u,10u,16u,18u,22u,25u,27u}) board.enhancement[i] = 1031127695u;
    return board;
}
