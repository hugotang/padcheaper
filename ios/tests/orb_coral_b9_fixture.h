#pragma once
#include "PHOrbModel.h"
#include <string.h>

static inline void SetCoralB9Layout(PHOrbBoard *board) {
    const uint8_t types[] = {3,1,5,4,3,0,3, 2,3,1,2,0,5,0, 5,4,3,2,1,3,4,
        2,0,2,1,5,0,8, 5,3,4,2,4,5,5, 8,4,1,2,5,2,2};
    memcpy(board->types,types,sizeof(types));
    board->spinnerMask = UINT64_C(1) << 31; board->spinnerColors = 63; board->minErase = 3;
    board->enhancement[2] = board->enhancement[18] = UINT32_C(1031127695);
    board->enhancement[32] = board->enhancement[33] = UINT32_C(3204448256);
}
