#ifndef PH_ORB_MAGNARD_ASSIST_FIXTURE_H
#define PH_ORB_MAGNARD_ASSIST_FIXTURE_H
#include "PHOrbModel.h"
#include <string.h>
// Sanitized 0.5.74 capture: dungeon 7833-1, wave 4, Auto turn 10.
// No account, container, native address or previous-battle history is stored.
static inline void SetMagnardAssistLayout(PHOrbBoard *board) {
    static const uint8_t types[30] = {5,0,4,5,5,1,8,2,3,1,5,1,0,0,0,5,1,1,0,5,0,4,1,8,5,4,0,1,0,4};
    board->width = 6; board->height = 5; board->minErase = 3;
    board->spinnerMask = UINT64_C(536870913); board->spinnerColors = 50;
    for (unsigned i = 0; i < 30; ++i) board->types[i] = types[i];
    for (unsigned i = 0; i < 30; ++i) board->enhancement[i] =
        (UINT32_C(338843013) & (UINT32_C(1) << i)) ? UINT32_C(1031127695) : 0;
}
static inline void SetMagnardAssistProof(PHOrbAssistRecoveryState *evidence) {
    evidence->valid = true; evidence->turns = 5; evidence->fresh = false;
    evidence->turnEndTickKnown = evidence->heartFourKnown = true;
    evidence->leaderGoalsKnown = true; evidence->leaderSignature = 123;
    evidence->leaderGoals.count = 2;
    evidence->leaderGoals.items[0] = (PHOrbGoal){PHOrbGoalMatch,1,1,3};
    evidence->leaderGoals.items[1] = (PHOrbGoal){PHOrbGoalMatch,2,1,3};
    evidence->heartFourProviders = 4;
    evidence->perColor[1] = evidence->perColor[3] = 4;
    evidence->providers[1] = evidence->providers[3] = 2;
}
#endif
