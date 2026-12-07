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
static inline bool PHOrbFourProjectedCounts(const PHOrbBoard &board,const PHOrbFourMember &skill,unsigned (&counts)[6]) {
    if (!skill.known || !skill.effectCount || skill.effectCount>16 || !PHOrbFourCounts(board,counts)) return false;
    uint8_t cells[30]; bool locked[30];
    for (unsigned i=0;i<30;++i) { cells[i]=board.types[i]; locked[i]=board.flags[i]&PHOrbFlagLocked; }
    bool exact=true,changed=false;
    auto recount=[&] { std::fill_n(counts,6,0); for (uint8_t c:cells) ++counts[c]; };
    auto convert=[&](unsigned from,unsigned to) {
        if (from==to) return;
        if (exact) {
            for (unsigned i=0;i<30;++i) if (!locked[i] && cells[i]==from) { cells[i]=uint8_t(to); changed=true; }
            recount();
        } else { changed|=counts[from]!=0; counts[to]+=counts[from]; counts[from]=0; }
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
            } else {
                unsigned available=0,generated[6]{},total=0;
                for (unsigned c=0;c<6;++c) if (!(p[2]&(1u<<c))) available+=counts[c];
                // Native 0x10055D7F0 fills each colour in ascending order,
                // truncating at the number of eligible positions (12+12+6).
                for (unsigned c=0;c<6;++c) if (p[1]&(1u<<c)) {
                    generated[c]=std::min(unsigned(p[0]),available-total); total+=generated[c];
                }
                if (!total) return false;
                for (unsigned c=0;c<6;++c)
                    counts[c]=((p[2]&(1u<<c)) ? counts[c] : counts[c]>total ? counts[c]-total : 0)+generated[c];
            }
            exact=false; changed=true;
        }
    }
    return changed;
}
static inline bool PHOrbFourInventoryFits(const unsigned (&counts)[6],const PHOrbGoalSet &goals,unsigned combo) {
    if (goals.count>PHOrbMaxGoals) return false;
    unsigned combos=0; for (unsigned c:counts) combos+=c/3;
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
static inline unsigned PHOrbFourInventoryTier(const PHOrbAssistRecoveryState &e,const unsigned (&counts)[6]) {
    if (!e.valid || !e.leaderGoalsKnown || !e.leaderSignature) return 0;
    // This is orb inventory only. Native Combo bonuses/debits and actual
    // routes are evaluated after the skill on the freshly read board.
    if (!e.leaderShieldUnavailable && !e.leaderAttackUnavailable &&
        PHOrbFourInventoryFits(counts,e.leaderGoals,0)) return 2;
    if (e.leaderAttackGoalsKnown && !e.leaderAttackUnavailable &&
        PHOrbFourInventoryFits(counts,e.leaderAttackGoals,0)) return 1;
    return 0;
}
static inline unsigned PHOrbFourConversionBenefit(const PHOrbSnapshot &s,unsigned slot) {
    if (slot<1 || slot>4 || !s.fourSkills.valid || !s.automation.valid) return 0;
    const auto &m=s.fourSkills.members[slot]; const auto &a=s.automation.members[slot];
    unsigned before[6]{},after[6]{};
    if (!m.rootSkill || m.activeSkill!=m.rootSkill || !m.signature ||
        !a.active || a.bound || a.state || a.assistCatalogID || a.temporaryTurns || a.charge<m.cooldown ||
        m.sourceSlot!=slot || m.catalogID!=a.nativeCatalogIDs[0] ||
        !PHOrbFourCounts(s.board,before) || !PHOrbFourProjectedCounts(s.board,m,after)) return 0;
    const unsigned oldTier=PHOrbFourInventoryTier(s.assistRecovery,before),newTier=PHOrbFourInventoryTier(s.assistRecovery,after);
    return newTier>oldTier ? newTier : 0;
}
static inline bool PHOrbSameFourSkills(const PHOrbFourSkills &a,const PHOrbFourSkills &b) {
    return a.valid && b.valid && !std::memcmp(&a,&b,sizeof(a));
}
