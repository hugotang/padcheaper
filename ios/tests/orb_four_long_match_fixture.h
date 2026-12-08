#pragma once
#include "PHOrbSolver.h"
#include <algorithm>
#include <iterator>

// 0.5.92 attachment 8c4e61f0, generation147: eleven water orbs, an
// eight-plus leader and four required Combo. No native damage receipt.
static PHOrbAttackRoster FourLongMatchRoster() {
    PHOrbAttackRoster r{}; r.known=true; r.signature=1132879272258830191ULL; r.colors=31;
    const unsigned numbers[]{6657,1346,2393,1947,2392};
    const unsigned main[]{2,2,1,0,0},sub[]{3,3,4,3,1};
    for (unsigned i=0;i<5;++i) {
        auto &m=r.members[i]; m.number=numbers[i]; m.attribute[main[i]]=i ? 1000 : 1050;
        m.attribute[sub[i]]=1000.0/3;
        m.four=m.ell=m.tee=m.cross=m.square=1;
        m.combo7=m.combo10=m.combo14=m.combo15=m.link12=1;
        for (auto &v:m.rainbow) v=1;
        for (auto &v:m.paired) v=1;
        for (auto &v:m.column) v=1;
        if (i!=3) m.square=12.25;
    }
    r.members[0].combo7=r.members[0].combo14=4;
    r.members[3].four=1.7; r.members[3].ell=2.2; r.members[3].rainbow[1]=4.5;
    r.rowBonus[0]=r.rowBonus[1]=r.rowBonus[2]=.6;
    return r;
}
static PHOrbGoalSet FourLongMatchGoals() {
    PHOrbGoalSet g{}; g.count=2; g.comboFirstWave=true;
    g.items[0]={PHOrbGoalMatch,63,1,8}; g.items[1]={PHOrbGoalCombo,0,4,0}; return g;
}
static PHOrbBoard FourLongMatchLayout(bool square) {
    PHOrbBoard b{}; b.width=6; b.height=5; b.minErase=3;
    // The alternative is a deliberately constructed layout with the same
    // inventory, NOT a claimed reachable route from the recorded start.
    const uint8_t recorded[]{4,3,3,3,2,0, 1,1,1,1,2,5, 1,1,1,1,2,3, 5,5,4,4,4,4, 0,0,0,1,1,1};
    const uint8_t shaped[]{1,1,1,0,0,0, 1,1,1,0,5,5, 1,1,1,3,3,3, 4,4,4,3,5,1, 2,2,2,4,4,1};
    std::copy_n(square ? shaped : recorded,30,b.types);
    for (unsigned i=0;i<30;++i) b.tokens[i]=i+1;
    return b;
}
