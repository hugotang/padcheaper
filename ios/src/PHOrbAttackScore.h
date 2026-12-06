#pragma once
#include "PHOrbAttack.h"
#include <algorithm>
#include <cmath>

enum { PHOrbAttackPlain, PHOrbAttackFour, PHOrbAttackL, PHOrbAttackT,
    PHOrbAttackCross, PHOrbAttackSquare, PHOrbAttackShapes };
struct PHOrbAttackMatches {
    double groups[5][PHOrbAttackShapes]{};
    unsigned columns[5]{}, rows[5]{}, largest[5]{}, combos=0, colors=0;
};

// Saturate each operation, including zero times a saturated factor. An extreme
// valid awakening count must never wrap a better candidate back to zero.
inline double PHOrbAttackProduct(double a, double b) {
    if (a<=0 || b<=0) return 0;
    return a>=1e60/b ? 1e60 : a*b;
}

inline bool PHOrbAttackRosterValid(const PHOrbAttackRoster &roster) {
    if (!roster.known || !roster.signature || !roster.colors || roster.colors>31 || roster.scaleCount>4) return false;
    unsigned actualColors=0;
    for (double value:roster.rowBonus)
        if (!std::isfinite(value) || value<0 || value>1e6) return false;
    for (const auto &m:roster.members) {
        bool active=false;
        for (double value:m.attribute) {
            if (!std::isfinite(value) || value<0 || value>4e9) return false;
            active|=value>0;
        }
        if (!active) continue;
        for (unsigned c=0;c<5;++c) if (m.attribute[c]>0) actualColors|=1u<<c;
        const double factors[]{m.four,m.ell,m.tee,m.cross,m.square,m.combo7,m.combo10,m.combo14,m.combo15,m.link12,
            m.rainbow[0],m.rainbow[1],m.rainbow[2],m.paired[0],m.paired[1],m.paired[2],
            m.column[0],m.column[1],m.column[2],m.column[3],m.column[4]};
        for (double value:factors) if (!std::isfinite(value) || value<1 || value>1e50) return false;
    }
    for (unsigned i=0;i<roster.scaleCount;++i) {
        const auto &s=roster.scales[i];
        if (s.colors>63 || !s.minimum || s.maximum<s.minimum || s.maximum>100 ||
            !std::isfinite(s.base) || s.base<1 || s.base>1e6 ||
            !std::isfinite(s.step) || s.step<0 || s.step>1e6) return false;
    }
    return actualColors==roster.colors;
}

// Only actual first-removal groups participate. Do not credit hoped-for
// skyfall, a saved Combo target, or a leader bonus without its own proof.
// masterRainbow is the caller's separate accumulated-color qualification;
// this hypothetical value still needs route timing before use in ranking.
inline double PHOrbAttackBaseline(const PHOrbAttackRoster &roster, const PHOrbAttackMatches &matches, int comboAdjustment=0,
    bool masterRainbow=false) {
    if (!roster.known || !matches.combos) return 0;
    const unsigned colors=matches.colors&roster.colors;
    const unsigned combos=unsigned(std::max(0,std::min(100,int(matches.combos)+comboAdjustment)));
    if (!combos) return 0;
    unsigned colorCount=0;
    for (unsigned c=0;c<5;++c) colorCount+=(colors>>c)&1u;
    double total=0;
    for (const auto &m:roster.members) {
        bool active=false;
        for (double value:m.attribute) active|=value>0;
        if (!active) continue;
        double factor=1;
        if (masterRainbow) for (unsigned n=0;n<m.masterRainbow;++n) factor=PHOrbAttackProduct(factor,50);
        if (combos>=7) factor=PHOrbAttackProduct(factor,combos>=14 ? m.combo14 : m.combo7);
        if (combos>=10) factor=PHOrbAttackProduct(factor,m.combo10);
        if (combos>=15) factor=PHOrbAttackProduct(factor,m.combo15);
        for (unsigned i=0;i<3;++i) {
            if (colorCount>=i+3) factor=PHOrbAttackProduct(factor,m.rainbow[i]);
            const unsigned mask=i==0 ? 3u : i==1 ? 6u : 5u;
            if ((colors&mask)==mask) factor=PHOrbAttackProduct(factor,m.paired[i]);
        }
        // Native column awakenings multiply the holder, including its other
        // attacking attributes. Each independent column triggers once.
        for (unsigned c=0;c<5;++c)
            for (unsigned n=0;n<matches.columns[c];++n) factor=PHOrbAttackProduct(factor,m.column[c]);
        bool linked=false;
        for (unsigned c=0;c<5;++c) linked|=m.attribute[c]>0 && matches.largest[c]>=12;
        if (linked) factor=PHOrbAttackProduct(factor,m.link12);
        double member=0;
        const double shape[]{1,m.four,m.ell,m.tee,m.cross,m.square};
        for (unsigned c=0;c<5;++c) {
            double attribute=0;
            for (unsigned s=0;s<PHOrbAttackShapes;++s)
                attribute=std::min(1e60,attribute+PHOrbAttackProduct(PHOrbAttackProduct(m.attribute[c],matches.groups[c][s]),shape[s]));
            // Team rows boost this attribute, including its non-row groups.
            // They do not boost the holder's other attacking attributes.
            member=std::min(1e60,member+PHOrbAttackProduct(attribute,1+roster.rowBonus[c]*matches.rows[c]));
        }
        total=std::min(1e60,total+PHOrbAttackProduct(member,factor));
    }
    for (unsigned i=0;i<roster.scaleCount;++i) {
        const auto &s=roster.scales[i];
        const unsigned count=s.colors ? unsigned(__builtin_popcount((colors|(matches.colors&32u))&s.colors)) : combos;
        if (count>=s.minimum) total=PHOrbAttackProduct(total,s.base+s.step*(std::min(count,unsigned(s.maximum))-s.minimum));
    }
    return PHOrbAttackProduct(total,1+.25*(combos-1));
}
