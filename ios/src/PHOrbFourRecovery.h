#pragma once
#include "PHOrbModel.h"
#include <algorithm>
#include <cstring>

// Eligibility predicts only inventory, never a route or random skyfall.
static inline bool PHOrbFourEffectKnown(const PHOrbFourEffect &e) {
    const auto &p=e.params;
    auto tail=[&](unsigned i) { for (;i<8;++i) if (p[i]) return false; return true; };
    if (e.type==71) {
        unsigned mask=0; bool end=false;
        for (int c:p) {
            if (c==-1) { end=true; continue; }
            if (end) { if (c) return false; continue; }
            if (c<0 || c>=6 || (mask&(1u<<c))) return false;
            mask|=1u<<c;
        }
        return end && mask;
    }
    for (int v:p) if (v<0) return false;
    auto conversion=[&](unsigned i) { return p[i]<6 && p[i+1]<6 && p[i]!=p[i+1]; };
    switch (e.type) {
        case 9: return tail(2) && conversion(0);
        case 20: return tail(4) && conversion(0) && conversion(2);
        case 154: return tail(2) && p[0]>0 && p[0]<=63 && p[1]>0 && p[1]<=32 && !(p[1]&(p[1]-1));
        case 127: case 128: {
            bool any=false;
            for (unsigned i=0;i<8;i+=2) {
                if (!p[i] && !p[i+1]) continue;
                if (!p[i] || p[i]>(e.type==127 ? 63 : 31) || !p[i+1] || p[i+1]>32 || (p[i+1]&(p[i+1]-1))) return false;
                any=true;
            }
            return any; // Multicolour random rows remain unsupported.
        }
        case 141: return tail(3) && p[0]>0 && p[0]<=30 && p[1]>0 && p[1]<=63 && p[2]<=63;
        case 172: return tail(0);
        case 117: return tail(4) && !p[0] && !p[1] && !p[2] && p[3]<=100; // HP heal only
        case 146: return tail(2) && p[0]<=p[1] && p[1]<=99; // Haste on other local members
        case 173: return tail(4) && p[0]>0 && p[0]<=99 && p[1]<=1 && p[2]<=1 && p[3]<=1;
        case 160: return tail(2) && p[0]>0 && p[0]<=99 && p[1]>0 && p[1]<=20;
        default: return false;
    }
}
static inline bool PHOrbFourCounts(const PHOrbBoard &b,unsigned (&counts)[6]) {
    std::fill_n(counts,6,0);
    if (b.width!=6 || b.height!=5 || b.spinnerMask || b.unmatchableColors ||
        (b.minErase && b.minErase!=3) || b.minMatch>3) return false;
    for (unsigned i=0;i<30;++i) {
        if (b.types[i]>=6 || (b.flags[i]&(PHOrbFlagThorn|PHOrbFlagNail|PHOrbFlagCombo))) return false;
        ++counts[b.types[i]];
    }
    return true;
}
// Minimum inventory capacity across every distribution consistent with these
// lower counts and the remaining colours. This is not a spatial route proof.
static inline unsigned PHOrbFourComboCapacity(const unsigned (&counts)[6],unsigned colors) {
    unsigned dp[31]; std::fill_n(dp,31,100u); dp[0]=0;
    for (unsigned c=0;c<6;++c) {
        unsigned next[31]; std::fill_n(next,31,100u);
        for (unsigned used=0;used<=30;++used) if (dp[used]<100)
            for (unsigned n=counts[c];n<=((colors&(1u<<c)) ? 30-used : counts[c]);++n) {
                if (used+n>30) break;
                next[used+n]=std::min(next[used+n],dp[used]+n/3);
            }
        std::copy_n(next,31,dp);
    }
    return dp[30]<100 ? dp[30] : 0;
}
static inline unsigned PHOrbFourSkillCombo(const PHOrbFourMember &skill) {
    unsigned combo=0;
    for (unsigned i=0;i<skill.effectCount && i<16;++i)
        if (skill.effects[i].type==160) combo=unsigned(skill.effects[i].params[1]);
    return combo; // Native type160 replaces the active adjustment; it does not stack.
}
static inline bool PHOrbFourProjectedCounts(const PHOrbBoard &board,const PHOrbFourMember &skill,unsigned (&counts)[6],
    unsigned *comboCapacity=nullptr) {
    if (!skill.known || !skill.effectCount || skill.effectCount>16 || !PHOrbFourCounts(board,counts)) return false;
    uint8_t cells[30]; bool locked[30];
    for (unsigned i=0;i<30;++i) { cells[i]=board.types[i]; locked[i]=board.flags[i]&PHOrbFlagLocked; }
    bool exact=true,changed=false; unsigned possibleColors=0;
    auto recount=[&] { std::fill_n(counts,6,0); for (uint8_t c:cells) ++counts[c]; };
    auto convert=[&](unsigned from,unsigned to) {
        if (from==to) return;
        if (exact) {
            for (unsigned i=0;i<30;++i) if (!locked[i] && cells[i]==from) { cells[i]=uint8_t(to); changed=true; }
            recount();
        } else {
            changed|=counts[from]!=0; counts[to]+=counts[from]; counts[from]=0;
            if (possibleColors&(1u<<from)) { possibleColors&=~(1u<<from); possibleColors|=1u<<to; }
        }
    };
    for (unsigned n=0;n<skill.effectCount;++n) {
        const auto &e=skill.effects[n]; const auto &p=e.params;
        if (!PHOrbFourEffectKnown(e)) return false;
        if (e.type==172) { std::fill_n(locked,30,false); continue; }
        if (e.type==9 || e.type==20) { convert(p[0],p[1]); if (e.type==20) convert(p[2],p[3]); }
        else if (e.type==154) { for (unsigned c=0;c<6;++c) if (p[0]&(1u<<c)) convert(c,__builtin_ctz(unsigned(p[1]))); }
        else if (e.type==127 || e.type==128) {
            if (!exact) return false;
            for (unsigned k=0;k<8;k+=2) if (p[k]) for (unsigned i=0;i<30;++i) {
                // Native column bit0=left; row bit0=top on the normalized board.
                const unsigned line=e.type==127 ? i%6 : i/6;
                if ((unsigned(p[k])&(1u<<line)) && !locked[i]) {
                    const uint8_t to=uint8_t(__builtin_ctz(unsigned(p[k+1])));
                    changed|=cells[i]!=to; cells[i]=to;
                }
            }
            recount();
        } else if (e.type==71 || e.type==141) {
            for (bool lock:locked) if (lock) return false;
            // Do not invent positions. Subsequent deterministic conversions
            // can use lower counts; a second random/row effect cannot.
            if (!exact) return false;
            if (e.type==71) {
                unsigned mask=0; for (int c:p) { if (c<0) break; mask|=1u<<c; }
                std::fill_n(counts,6,0);
                for (unsigned c=0;c<6;++c) if (mask&(1u<<c)) counts[c]=(mask&(mask-1)) ? 3 : 30;
                possibleColors=mask;
            } else {
                unsigned available=0,generated[6]{},total=0;
                for (unsigned c=0;c<6;++c) if (!(p[2]&(1u<<c))) available+=counts[c];
                // Native 0x10055D7F0 fills each colour in ascending order,
                // truncating at the number of eligible positions (12+12+6).
                for (unsigned c=0;c<6;++c) if (p[1]&(1u<<c)) {
                    generated[c]=std::min(unsigned(p[0]),available-total); total+=generated[c];
                }
                if (!total) return false;
                possibleColors=0;
                for (unsigned c=0;c<6;++c) if (counts[c] || generated[c]) possibleColors|=1u<<c;
                if (total==available) possibleColors&=unsigned(p[2]|p[1]);
                for (unsigned c=0;c<6;++c)
                    counts[c]=((p[2]&(1u<<c)) ? counts[c] : counts[c]>total ? counts[c]-total : 0)+generated[c];
            }
            exact=false; changed=true;
        }
    }
    if (comboCapacity) {
        *comboCapacity=0;
        if (exact) for (unsigned c:counts) *comboCapacity+=c/3;
        else *comboCapacity=PHOrbFourComboCapacity(counts,possibleColors);
    }
    return changed;
}
static inline bool PHOrbFourInventoryFits(const unsigned (&counts)[6],const PHOrbGoalSet &goals,unsigned combo,
    unsigned capacity=UINT32_MAX) {
    if (goals.count>PHOrbMaxGoals) return false;
    unsigned combos=capacity; if (capacity==UINT32_MAX) { combos=0; for (unsigned c:counts) combos+=c/3; }
    if (combos<combo) return false;
    for (unsigned i=0;i<goals.count;++i) {
        const auto &g=goals.items[i]; unsigned hits=0,need=0;
        if (g.kind==PHOrbGoalCombo) { if (combos<g.count) return false; continue; }
        switch (g.kind) {
            case PHOrbGoalColors: need=3; break;
            case PHOrbGoalMatch: case PHOrbGoalExact: need=g.length; break;
            case PHOrbGoalL: case PHOrbGoalT: case PHOrbGoalCross: case PHOrbGoalColumn: case PHOrbGoalPureColumn: need=5; break;
            case PHOrbGoalSquare: need=9; break;
            case PHOrbGoalRow: need=6; break;
            case PHOrbGoalFour: need=4; break;
            default: return false;
        }
        if (need<3) return false;
        for (unsigned c=0;c<6;++c) if (g.colors&(1u<<c)) hits+=g.kind==PHOrbGoalColors ? counts[c]>=need : counts[c]/need;
        if (hits<g.count) return false;
    }
    return true;
}
static inline unsigned PHOrbFourRequiredCombo(const PHOrbSnapshot &s,const PHOrbGoalSet &goals,unsigned target,
    unsigned replacement=0) {
    if (!target) return 0;
    const auto &c=s.enemyCombo;
    if (!c.valid || !c.bonus.valid) return UINT32_MAX;
    const bool active=int16_t(uint16_t(c.adjustmentTurns<<6))>0;
    const unsigned bonus=PHOrbGuaranteedComboBonuses(&c.bonus,&goals,s.board.width,s.board.height,nullptr)+
        (replacement ? replacement : active && c.adjustment>0 ? unsigned(c.adjustment) : 0);
    const unsigned debit=(!replacement && active && c.adjustment<0 ? unsigned(-int(c.adjustment)) : 0)+
        (int16_t(uint16_t(c.subtractTurns<<6))>0 ? c.subtract : 0);
    return target+debit>bonus ? target+debit-bonus : 1;
}
static inline unsigned PHOrbFourInventoryTier(const PHOrbSnapshot &s,const unsigned (&counts)[6],
    unsigned capacity=UINT32_MAX,unsigned replacement=0) {
    const auto &e=s.assistRecovery;
    if (!e.valid || !e.leaderGoalsKnown || !e.leaderSignature) return 0;
    const unsigned full=PHOrbFourRequiredCombo(s,e.leaderGoals,e.leaderMinimumTotalCombo,replacement);
    const unsigned attack=PHOrbFourRequiredCombo(s,e.leaderAttackGoals,e.leaderAttackMinimumCombo,replacement);
    const bool attacking=!e.leaderAttackGoalsKnown || PHOrbFourInventoryFits(counts,e.leaderAttackGoals,0,capacity);
    if (!e.leaderShieldUnavailable && !e.leaderAttackUnavailable &&
        attacking && PHOrbFourInventoryFits(counts,e.leaderGoals,full,capacity)) return 2;
    if (e.leaderAttackGoalsKnown && !e.leaderAttackUnavailable &&
        PHOrbFourInventoryFits(counts,e.leaderAttackGoals,attack,capacity)) return 1;
    return 0;
}
static inline unsigned PHOrbFourConversionBenefit(const PHOrbSnapshot &s,unsigned slot,bool afterSearchFailure=false) {
    if (slot<1 || slot>4 || !s.fourSkills.valid || !s.automation.valid) return 0;
    const auto &m=s.fourSkills.members[slot]; const auto &a=s.automation.members[slot];
    unsigned before[6]{},after[6]{},capacity=0;
    if (!m.rootSkill || m.activeSkill!=m.rootSkill || !m.signature ||
        !a.active || a.bound || a.state || a.assistCatalogID || a.temporaryTurns || a.charge<m.cooldown ||
        m.sourceSlot!=slot || m.catalogID!=a.nativeCatalogIDs[0] ||
        !PHOrbFourCounts(s.board,before) || !PHOrbFourProjectedCounts(s.board,m,after,&capacity)) return 0;
    const unsigned oldTier=PHOrbFourInventoryTier(s,before),newTier=PHOrbFourInventoryTier(s,after,capacity,PHOrbFourSkillCombo(m));
    if (newTier>oldTier) return newTier;
    // A compound can lower the actual-Combo requirement. A plain conversion
    // needs a failed search on this exact board and a strictly better lower
    // bound on inventory capacity; neither condition proves a spatial route.
    const unsigned bonus=PHOrbFourSkillCombo(m);
    const auto &e=s.assistRecovery;
    const auto &goals=newTier==2 ? e.leaderGoals : e.leaderAttackGoals;
    const unsigned target=newTier==2 ? e.leaderMinimumTotalCombo : e.leaderAttackMinimumCombo;
    if (!newTier || newTier<oldTier) return 0;
    const unsigned required=PHOrbFourRequiredCombo(s,goals,target);
    const unsigned replaced=PHOrbFourRequiredCombo(s,goals,target,bonus);
    if (bonus && replaced<required) return newTier;
    unsigned beforeCapacity=0; for (unsigned n:before) beforeCapacity+=n/3;
    return afterSearchFailure && target && replaced<=required && capacity>beforeCapacity ? newTier : 0;
}
static inline bool PHOrbSameFourSkills(const PHOrbFourSkills &a,const PHOrbFourSkills &b) {
    return a.valid && b.valid && !std::memcmp(&a,&b,sizeof(a));
}
