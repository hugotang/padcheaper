#pragma once
#include "PHOrbModel.h"

static inline void SetRecordedFourHeartLayout(PHOrbBoard &board) {
    const uint8_t cells[] = {3,3,3,3,3,3,2,5,1,3,2,3,3,1,3,1,2,4,0,3,3,2,4,3,2,3,0,0,3,4};
    for (unsigned cell = 0; cell < sizeof(cells); ++cell) {
        board.types[cell] = cells[cell]; board.enhancement[cell] = 1031127695u;
    }
    board.spinnerMask = (UINT64_C(1) << 7) | (UINT64_C(1) << 20); board.spinnerColors = 63;
    board.minErase = 3;
}
