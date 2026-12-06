#pragma once
#include <stdbool.h>
#include <stdint.h>

// A current-member baseline, not final damage or a kill/survival proof.
// Includes supported global leader scaling; other leader/skill ATK, orb
// enhancement, enemy modifiers and caps are excluded.
// Factors are captured once, never recomputed from native memory by a worker.
typedef struct {
    uint32_t number;
    double attribute[5];
    double four, ell, tee, cross, square;
    double combo7, combo10, combo14, combo15, link12;
    double rainbow[3], paired[3], column[5];
    uint8_t masterRainbow; // Effective awakening 141 count on this holder.
} PHOrbAttackMember;

// Native operation frames. Planning time before grabbing is not charged.
// All wait bounds are phase-independent; zero/unknown evidence earns no bonus.
typedef struct {
    uint16_t limitFrames, elapsedFrames, framesPerMove, releaseFrames;
    uint16_t singleWaitFrames, multiWaitFrames, settleFrames;
    bool known;
} PHOrbMasterTiming;

typedef struct {
    uint16_t limitFrames, elapsedFrames;
    bool known, finalized;
} PHOrbMasterClock;

typedef struct {
    double base, step;
    uint8_t colors, minimum, maximum; // colors=0: total Combo; otherwise attack colors + hearts.
} PHOrbAttackScale;

typedef struct {
    PHOrbAttackMember members[6];
    PHOrbAttackScale scales[4]; // At most one color and one Combo descriptor per leader.
    double rowBonus[5]; // Additive team bonus per row-containing removed group, by attack attribute.
    uint64_t signature;
    uint8_t colors, scaleCount;
    bool known;
} PHOrbAttackRoster;
