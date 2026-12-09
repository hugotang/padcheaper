#pragma once
#include "PHOrbSolver.h"
#include <algorithm>

// Attachment 1f972f73, 0.5.93 run 2, boards 10-12. Fixed catalog 9014198
// is Dain (display 14098), with native skill 52001; ordinary skill 65153
// is a different contract. No recorded route is supplied to PHOrbSolve.
struct FourDainRecord {
    unsigned board,generation,hp,steps,combos,heartOrbs,heartGroups;
    uint8_t types[30],path[49];
};
static constexpr FourDainRecord FourDainRecords[]{
    {10,51,6837,24,5,3,1,
        {5,5,3,4,3,5, 0,3,4,4,1,2, 3,2,4,1,5,3, 1,0,1,5,5,4, 0,2,3,3,1,2},
        {21,28,22,15,10,9,14,13,18,19,26,27,20,13,12,6,1,8,2,9,4,10,11,16,17}},
    {11,53,2370,40,7,6,2,
        {4,1,0,4,1,2, 1,3,1,5,2,3, 0,5,2,0,2,5, 5,0,2,4,3,4, 5,2,3,0,5,2},
        {22,21,27,20,19,12,13,20,15,10,3,8,1,6,7,2,8,9,10,17,16,9,10,11,16,22,28,23,16,22,15,10,16,15,22,16,17,23,28,22,27}},
    {12,55,1256,30,7,3,1,
        {0,3,2,4,0,0, 5,5,0,1,4,4, 1,2,5,0,4,4, 4,3,1,1,5,2, 3,3,5,0,2,2},
        {15,20,13,14,21,27,20,26,19,20,21,22,23,16,9,2,3,8,15,16,9,15,20,13,8,15,9,2,7,0,6}}
};
static inline PHOrbBoard FourDainBoard(const FourDainRecord &r) {
    PHOrbBoard b{}; b.width=6; b.height=5; b.minErase=3;
    std::copy_n(r.types,30,b.types);
    for (unsigned i=0;i<30;++i) b.tokens[i]=i+1;
    return b;
}
static inline PHOrbGoalSet FourDainGoals() {
    PHOrbGoalSet g{}; g.count=2;
    g.items[0]={PHOrbGoalExact,63,1,5}; g.items[1]={PHOrbGoalColors,31,3,0};
    return g;
}
static inline PHOrbAttackObjective FourDainAttack() {
    PHOrbAttackObjective a{}; auto &r=a.roster;
    r.known=true; r.signature=4812276429065071358ULL; r.colors=31;
    const unsigned numbers[]{14098,5991,812,12681,1829}, primary[]{3,0,3,2,1};
    for (unsigned i=0;i<5;++i) {
        auto &m=r.members[i]; m.number=numbers[i]; m.attribute[primary[i]]=i ? 1000 : 1150;
        if (i==1 || i==2 || i==4) m.attribute[i==1 ? 4 : i==2 ? 1 : 3]=1000.0/3;
        m.four=m.ell=m.tee=m.cross=m.square=m.link12=1;
        m.combo7=m.combo10=m.combo14=m.combo15=1;
        std::fill_n(m.rainbow,3,1); std::fill_n(m.paired,3,1); std::fill_n(m.column,5,1);
    }
    r.members[0].cross=r.members[2].cross=r.members[4].cross=3;
    r.members[0].ell=r.members[1].ell=r.members[2].ell=2.2;
    r.members[0].tee=r.members[3].tee=8; r.members[4].four=1.7;
    a.four[1]=a.four[3]=1;
    return a;
}
