#pragma once
#include "PHOrbAttack.h"
static PHOrbAttackRoster AttackRosterFixture() {
    PHOrbAttackRoster r{}; r.known=true; r.signature=77; r.colors=3;
    for (unsigned i=0;i<2;++i) {
        auto &m=r.members[i]; m.number=uint32_t(i+1); m.attribute[i]=i ? 100 : 1000;
        m.four=m.ell=m.tee=m.cross=m.square=1;
        m.combo7=m.combo10=m.combo14=m.combo15=m.link12=1;
        for (auto &v:m.rainbow) v=1;
        for (auto &v:m.paired) v=1;
        for (auto &v:m.column) v=1;
    }
    return r;
}
