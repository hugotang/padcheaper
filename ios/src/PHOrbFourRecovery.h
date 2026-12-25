#pragma once
#include "PHOrbModel.h"
#include "PHOrbInventory.h"
#include <algorithm>
#include <cstring>
#include <cmath>
#include <numeric>
#include <tuple>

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
        case 8: return tail(1) && p[0]>0; // Fixed HP, no RCV-dependent estimate.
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
        case 176: { // Five 6-bit row masks followed by a colour index.
            if (!tail(6) || p[5]>=6) return false;
            unsigned mask=0;
            for (unsigned row=0;row<5;++row) {
                if (p[row]>63) return false;
                mask|=p[row];
            }
            return mask!=0;
        }
        case 172: return tail(0);
        case 117: return tail(4) && !p[0] && !p[1] && p[3]<=100; // Fixed/max-HP healing only.
        case 146: return tail(2) && p[0]<=p[1] && p[1]<=99; // Haste on other local members
        case 173: return tail(4) && p[0]>0 && p[0]<=99 && p[1]<=1 && p[2]<=1 && p[3]<=1;
        case 160: return tail(2) && p[0]>0 && p[0]<=99 && p[1]>0 && p[1]<=20;
        default: return false;
    }
}
static inline bool PHOrbFourCounts(const PHOrbBoard &b,unsigned (&counts)[6]) {
    std::fill_n(counts,6,0);
    if (!PHOrbStandardSixByFive(b)) return false;
    for (unsigned i=0;i<30;++i) ++counts[b.types[i]];
    return true;
}
// Apply geometry to a known split. With unresolved colours keep the minimum
// inventory capacity across distributions, without assuming any positions.
static inline unsigned PHOrbFourComboCapacity(const unsigned (&counts)[6],unsigned colors) {
    if (std::accumulate(std::begin(counts),std::end(counts),0u)==30) return PHOrbSixByFiveFirstWaveUpper(counts);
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
    unsigned *comboCapacity=nullptr,bool requireChange=true,unsigned *remainingColors=nullptr) {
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
        } else if (e.type==176) {
            if (!exact) return false;
            // The dispatcher reverses the rows for native Y. The snapshot
            // already has the original top-first order, with bit 0 at left.
            for (unsigned i=0;i<30;++i) if ((p[i/6]&(1u<<(i%6))) && !locked[i]) {
                changed|=cells[i]!=p[5];
                cells[i]=uint8_t(p[5]);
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
    if (comboCapacity) *comboCapacity=PHOrbFourComboCapacity(counts,possibleColors);
    if (remainingColors) *remainingColors=possibleColors;
    return changed || !requireChange;
}
static inline bool PHOrbFourLowHP(const PHOrbSnapshot &s,unsigned percent=50) {
    const auto &a=s.automation;
    return a.valid && a.hpKnown && a.hp && a.maximumHP && a.hp<=a.maximumHP &&
        uint64_t(a.hp)*100<=uint64_t(a.maximumHP)*percent;
}
// First-removal preferences on the current board. Three ordinary hearts do
// not need an awakening. Only an effective holder justifies an exact four.
static inline unsigned PHOrbFourPreferredHeartCount(const PHOrbSnapshot &s) {
    unsigned counts[6]{};
    if (!PHOrbFourLowHP(s) || !PHOrbFourCounts(s.board,counts)) return 0;
    if (counts[5]==3) return 3;
    if (counts[5]>=4 && s.assistRecovery.valid && s.assistRecovery.heartFourKnown &&
        (s.assistRecovery.heartFourProviders&31)) return 4;
    return 0;
}
static inline bool PHOrbFourSkillSourceMatches(const PHOrbSnapshot &s,unsigned slot) {
    if (slot>=PHOrbFourSkillSlots || !s.fourSkills.valid || !s.automation.valid) return false;
    const auto &m=s.fourSkills.members[slot]; const auto &a=s.automation.members[slot];
    if (!m.rootSkill || m.activeSkill!=m.rootSkill || !m.signature || m.sourceSlot!=slot ||
        !m.catalogID || m.catalogID!=a.nativeCatalogIDs[0] || a.temporaryTurns || a.skillStage[0] ||
        a.assistCatalogID || a.sourceCatalogIDs[1] || a.nativeCatalogIDs[1]) return false;
    if (slot>0 && slot<PHOrbFourExtraSlot) return a.active;
    const auto &c=s.leaderContext;
    const unsigned side=slot==PHOrbFourExtraSlot ? 1 : 0;
    if (!PHOrbLeaderContextReady(&s) || !c.extraHelper || c.sourceSlots[side]!=slot ||
        c.catalogIDs[side]!=m.catalogID || c.parameters[side]!=m.parameter ||
        c.sourceCatalogIDs[side]!=a.sourceCatalogIDs[0]) return false;
    if (!side) return a.active;
    return !a.active && c.extraSkill==m.activeSkill && !c.skillIDs[1];
}
static inline bool PHOrbFourReadyMember(const PHOrbSnapshot &s,unsigned slot) {
    if (!PHOrbFourSkillSourceMatches(s,slot)) return false;
    const auto &m=s.fourSkills.members[slot]; const auto &a=s.automation.members[slot];
    return m.known && m.cooldown && !a.bound && !a.state && a.charge>=m.cooldown;
}
// Match the native fixed/max-HP sources conservatively, including regendn.
// RCV-scaled healing, binds, HP cuts and unknown compound effects are excluded.
static inline uint32_t PHOrbFourHealAmount(const PHOrbSnapshot &s,const PHOrbFourMember &m) {
    if (!s.automation.hpKnown || !s.automation.hp || s.automation.hp>=s.automation.maximumHP ||
        !s.fourSkills.healRateKnown || !s.fourSkills.healRateSignature || !s.fourSkills.healRate ||
        s.fourSkills.healRate>100000 || !m.known || !m.effectCount || m.effectCount>16) return 0;
    const uint32_t missing=s.automation.maximumHP-s.automation.hp;
    uint64_t total=0;
    for (unsigned i=0;i<m.effectCount;++i) {
        const auto &e=m.effects[i]; if (!PHOrbFourEffectKnown(e)) return 0;
        double amount=e.type==8 ? e.params[0] : e.type==117 ?
            double(e.params[2])+double(s.automation.maximumHP)*(float(e.params[3])/100.0f) : 0;
        if (amount<=0) continue;
        if (!std::isfinite(amount) || amount>INT32_MAX) return 0;
        // Native rounds each effect; floor is a lower estimate. Never use it
        // as a poison/thorn budget, and require actual HP readback afterward.
        amount=std::floor(amount)*s.fourSkills.healRate/10000.0;
        if (!std::isfinite(amount) || amount>INT32_MAX) return 0;
        total+=uint64_t(std::max(1.0,std::floor(amount)));
    }
    return uint32_t(std::min<uint64_t>(missing,total));
}
static inline unsigned PHOrbFourGoalComboCapacity(const unsigned (&counts)[6],const PHOrbGoalSet &goals,
    unsigned capacity=UINT32_MAX,unsigned remainingColors=0) {
    if (goals.count>PHOrbMaxGoals || PHOrbRowColumnConflict(&goals)<PHOrbMaxGoals) return 0;
    const bool complete=std::accumulate(std::begin(counts),std::end(counts),0u)==30;
    if (complete) capacity=std::min(capacity,PHOrbSixByFiveFirstWaveUpper(counts));
    if (complete || !remainingColors) return std::min(capacity,PHOrbInventoryComboUpper(counts,goals,6,5,3));
    // The actual split is unknown. After reserving one qualifying group for
    // each hit, at most ceil(length/3)-1 triples per hit can be lost. Sum the
    // losses for potentially disjoint groups. Nested minimum links can share
    // the confirmed larger group's colour and size in every distribution.
    if (capacity==UINT32_MAX) capacity=PHOrbFourComboCapacity(counts,remainingColors);
    unsigned loss=0;
    for (unsigned i=0;i<goals.count;++i) {
        const auto &g=goals.items[i];
        const unsigned length=PHOrbGoalGroupLength(&g,6,5);
        if (length<=3) continue;
        if (g.kind==PHOrbGoalMatch || (g.colors&(g.colors-1))) {
            bool covered=false;
            for (unsigned j=0;j<goals.count;++j) if (j!=i) {
                const auto &other=goals.items[j];
                const unsigned size=PHOrbGoalGroupLength(&other,6,5);
                if ((other.colors&~g.colors) || other.count<g.count) continue;
                if ((g.kind==PHOrbGoalMatch && size>=length) || (g.kind==other.kind && size==length)) {
                    covered=true; break;
                }
            }
            if (covered) continue;
        }
        loss+=(length-1)/3*g.count;
    }
    return capacity>loss ? capacity-loss : 0;
}
static inline bool PHOrbFourInventoryFits(const unsigned (&counts)[6],const PHOrbGoalSet &goals,unsigned combo,
    unsigned capacity=UINT32_MAX,unsigned remainingColors=0) {
    if (!PHOrbGoalsValid(&goals) || PHOrbRowColumnConflict(&goals)<PHOrbMaxGoals) return false;
    if (goals.count>1) for (unsigned c=0;c<6;++c) {
        const auto demand=PHOrbFixedGroupDemand(&goals,c,5,3);
        // A single link on a random split can also be proved below.
        if (demand.groups>1 && demand.orbs>counts[c]) return false;
    }
    for (unsigned i=0;i<goals.count;++i) {
        const auto &g=goals.items[i]; unsigned hits=0;
        if (g.kind==PHOrbGoalCombo) { combo=std::max(combo,unsigned(g.count)); continue; }
        const unsigned need=g.kind==PHOrbGoalColors ? 3u : PHOrbGoalGroupLength(&g,6,5);
        if (need<3) return false;
        for (unsigned c=0;c<6;++c) if (g.colors&(1u<<c)) hits+=g.kind==PHOrbGoalColors ? counts[c]>=need : counts[c]/need;
        // For a random projection, remainingColors covers every possible
        // cell colour. Thirty fire/heart cells guarantee 15 in one colour.
        if (!hits && g.kind==PHOrbGoalMatch && g.count==1 && remainingColors && !(remainingColors&~unsigned(g.colors)) &&
            30u>(need-1)*unsigned(__builtin_popcount(remainingColors)))
            hits=1;
        if (hits<g.count) return false;
    }
    return !combo || PHOrbFourGoalComboCapacity(counts,goals,capacity,remainingColors)>=combo;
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
static inline bool PHOrbFourCanReserveHeartFour(const PHOrbGoalSet &goals,const unsigned (&counts)[6],unsigned combo=0) {
    if (counts[5]<4 || !PHOrbGoalsValid(&goals)) return false;
    unsigned spare[6]; std::copy_n(counts,6,spare); spare[5]-=4;
    PHOrbGoalSet rest{};
    rest.bonusFirstWave=goals.bonusFirstWave;
    for (unsigned i=0;i<goals.count;++i) {
        auto g=goals.items[i];
        if (g.kind==PHOrbGoalCombo) { combo=std::max(combo,unsigned(g.count)); continue; }
        const bool shares=(g.colors&32) && (g.kind==PHOrbGoalFour || g.kind==PHOrbGoalColors ||
            (g.kind==PHOrbGoalMatch && g.length<=4) || (g.kind==PHOrbGoalExact && g.length==4));
        if (shares) {
            if (g.count<=1) continue;
            --g.count;
            if (g.kind==PHOrbGoalColors) g.colors&=~32u; // Further hits must be distinct colours.
        }
        // Removing the heart alternative can turn two distinct colour clauses
        // into the same mask. Keep the stronger residual count in either order.
        if (g.kind==PHOrbGoalColors) {
            auto same=std::find_if(rest.items,rest.items+rest.count,[&](const auto &other) {
                return other.kind==g.kind && other.colors==g.colors;
            });
            if (same!=rest.items+rest.count) { same->count=std::max(same->count,g.count); continue; }
        }
        rest.items[rest.count++]=g;
    }
    // The reserved heart group is part of the original 30-cell geometry.
    // Only charge its four-orb cost against the remaining supply.
    if (combo && combo>PHOrbSixByFiveFirstWaveUpper(counts)) return false;
    return PHOrbFourInventoryFits(spare,rest,combo ? combo-1 : 0);
}
// Evaluate all three inventories against the same leader and effective
// providers. Only a confirmed/reliably projected Combo effect replaces a buff.
struct PHOrbFourSupply {
    unsigned hearts, largest, firstWaveUpper, leaderUpper;
    bool fourCompatible, effectiveFour;
};
static inline PHOrbFourSupply PHOrbFourSupplyFor(const PHOrbSnapshot &s, const unsigned (&counts)[6],
                                               unsigned replacement = 0) {
    const auto &leader = s.assistRecovery;
    const auto fits = [&](const PHOrbGoalSet &goals, unsigned target) {
        return PHOrbFourCanReserveHeartFour(goals, counts, PHOrbFourRequiredCombo(s, goals, target, replacement));
    };
    const bool compatible = fits(leader.leaderGoals, leader.leaderMinimumTotalCombo) &&
        (!leader.leaderAttackGoalsKnown || fits(leader.leaderAttackGoals, leader.leaderAttackMinimumCombo));
    return {counts[5], *std::max_element(std::begin(counts), std::end(counts)),
        PHOrbSixByFiveFirstWaveUpper(counts), PHOrbFourGoalComboCapacity(counts, leader.leaderGoals),
        compatible, compatible && leader.heartFourKnown && (leader.heartFourProviders & 31)};
}

// Only break ties between otherwise equally beneficial heals. A random
// conversion cannot claim retained hearts or an exact spatial ceiling.
static inline auto PHOrbFourSkillRank(bool critical, unsigned benefit, uint32_t heal,
                                      const PHOrbFourSupply *projected, unsigned cooldown) {
    const bool compare = heal && projected;
    return std::make_tuple(critical && heal, benefit, heal, compare && projected->hearts >= 3,
        compare && projected->effectiveFour, compare ? projected->leaderUpper : 0u,
        compare ? 30u - projected->largest : 0u, -int(cooldown));
}
static inline bool PHOrbFourOrdinaryHeartRecoveryPreferred(const PHOrbSnapshot &s,const PHOrbGoalSet *goals=nullptr) {
    unsigned counts[6]{};
    if (!PHOrbFourLowHP(s) || !PHOrbFourCounts(s.board,counts) || counts[5]<4) return false;
    const bool holder=s.assistRecovery.valid && s.assistRecovery.heartFourKnown && (s.assistRecovery.heartFourProviders&31);
    return !holder || (goals && !PHOrbFourCanReserveHeartFour(*goals,counts));
}
static inline unsigned PHOrbFourInventoryTier(const PHOrbSnapshot &s,const unsigned (&counts)[6],
    unsigned capacity=UINT32_MAX,unsigned replacement=0,unsigned remainingColors=0) {
    const auto &e=s.assistRecovery;
    if (!e.valid || !e.leaderGoalsKnown || !e.leaderSignature || e.leaderGoalOverflow) return 0;
    const unsigned full=PHOrbFourRequiredCombo(s,e.leaderGoals,e.leaderMinimumTotalCombo,replacement);
    const unsigned attack=PHOrbFourRequiredCombo(s,e.leaderAttackGoals,e.leaderAttackMinimumCombo,replacement);
    const bool attacking=!e.leaderAttackGoalsKnown || PHOrbFourInventoryFits(counts,e.leaderAttackGoals,0,capacity,remainingColors);
    if (!e.leaderShieldUnavailable && !e.leaderAttackUnavailable &&
        attacking && PHOrbFourInventoryFits(counts,e.leaderGoals,full,capacity,remainingColors)) return 2;
    if (e.leaderAttackGoalsKnown && !e.leaderAttackUnavailable &&
        PHOrbFourInventoryFits(counts,e.leaderAttackGoals,attack,capacity,remainingColors)) return 1;
    return 0;
}
static inline uint32_t PHOrbFourHealingBenefit(const PHOrbSnapshot &s,unsigned slot) {
    if (!PHOrbFourLowHP(s) || !PHOrbFourReadyMember(s,slot)) return 0;
    if (!s.assistRecovery.valid || !s.assistRecovery.leaderGoalsKnown || !s.assistRecovery.leaderSignature ||
        s.assistRecovery.leaderGoalOverflow) return 0;
    const auto &m=s.fourSkills.members[slot];
    const uint32_t amount=PHOrbFourHealAmount(s,m);
    if (!amount || uint64_t(amount)*10<s.automation.maximumHP) return 0;
    unsigned before[6]{},after[6]{},capacity=0,remainingColors=0;
    if (!PHOrbFourCounts(s.board,before) || !PHOrbFourProjectedCounts(s.board,m,after,&capacity,false,&remainingColors)) return 0;
    const unsigned oldTier=PHOrbFourInventoryTier(s,before);
    const unsigned newTier=PHOrbFourInventoryTier(s,after,capacity,PHOrbFourSkillCombo(m),remainingColors);
    if (newTier<oldTier) return 0;
    // Even at tier0, healing cannot discard an already met individual clause.
    const auto &leader=s.assistRecovery;
    for (const auto *goals:{&leader.leaderGoals,&leader.leaderAttackGoals}) {
        if (goals->count>PHOrbMaxGoals) return 0;
        for (unsigned i=0;i<goals->count;++i) {
            PHOrbGoalSet one{}; one.count=1; one.items[0]=goals->items[i];
            if (PHOrbFourInventoryFits(before,one,0) && !PHOrbFourInventoryFits(after,one,0,capacity,remainingColors)) return 0;
        }
    }
    if (PHOrbFourSkillCombo(m)) {
        for (bool attack:{false,true}) {
            const auto &goals=attack ? leader.leaderAttackGoals : leader.leaderGoals;
            const unsigned target=attack ? leader.leaderAttackMinimumCombo : leader.leaderMinimumTotalCombo;
            if (PHOrbFourRequiredCombo(s,goals,target,PHOrbFourSkillCombo(m))>PHOrbFourRequiredCombo(s,goals,target)) return 0;
        }
    }
    return amount;
}
// Count only distinct, usable attack colours with a guaranteed supply for
// the same minimum link. A random projection cannot promise an exact shape.
static inline bool PHOrbFourAddsAttackLinks(const PHOrbGoalSet &goals,const PHOrbAttackRoster &roster,
    const unsigned (&before)[6],const unsigned (&after)[6]) {
    if (!roster.known || !roster.signature || goals.count>PHOrbMaxGoals) return false;
    for (unsigned i=0;i<goals.count;++i) {
        const auto &goal=goals.items[i];
        if (goal.kind!=PHOrbGoalMatch || goal.length<8 || goal.count!=1) continue;
        unsigned previous=0,projected=0;
        for (unsigned c=0;c<5;++c) if (goal.colors&roster.colors&(1u<<c)) {
            previous+=before[c]>=goal.length;
            projected+=after[c]>=goal.length;
        }
        if (projected>previous) return true;
    }
    return false;
}
static inline unsigned PHOrbFourConversionBenefit(const PHOrbSnapshot &s,unsigned slot,bool afterSearchFailure=false,
    bool *capacityRecovery=nullptr,bool *linkRecovery=nullptr,bool *linkBlockedByHeartLoss=nullptr) {
    if (capacityRecovery) *capacityRecovery=false;
    if (linkRecovery) *linkRecovery=false;
    if (linkBlockedByHeartLoss) *linkBlockedByHeartLoss=false;
    if (!PHOrbFourReadyMember(s,slot)) return 0;
    const auto &m=s.fourSkills.members[slot];
    unsigned before[6]{},after[6]{},capacity=0,remainingColors=0;
    if (!PHOrbFourCounts(s.board,before)) return 0;
    const unsigned oldTier=PHOrbFourInventoryTier(s,before);
    if (oldTier==2 && !afterSearchFailure) return 0;
    if (!PHOrbFourProjectedCounts(s.board,m,after,&capacity,true,&remainingColors)) return 0;
    const unsigned newTier=PHOrbFourInventoryTier(s,after,capacity,PHOrbFourSkillCombo(m),remainingColors);
    if (newTier>oldTier) return newTier;
    if (!newTier || newTier<oldTier) return 0;
    const unsigned bonus=PHOrbFourSkillCombo(m);
    const auto &e=s.assistRecovery;
    const auto &goals=newTier==2 ? e.leaderGoals : e.leaderAttackGoals;
    const unsigned target=newTier==2 ? e.leaderMinimumTotalCombo : e.leaderAttackMinimumCombo;
    const unsigned required=PHOrbFourRequiredCombo(s,goals,target);
    const unsigned replaced=PHOrbFourRequiredCombo(s,goals,target,bonus);
    if (bonus && replaced<required) return newTier;
    if (!afterSearchFailure || !target || replaced>required) return 0;
    const unsigned previous=PHOrbFourGoalComboCapacity(before,goals);
    const unsigned projected=PHOrbFourGoalComboCapacity(after,goals,capacity,remainingColors);
    if (projected>previous) {
        if (capacityRecovery) *capacityRecovery=true;
        return newTier;
    }
    // At equal Combo capacity an additional attack colour can rescue a failed
    // eight-link search. Protect an existing low-HP heal on this optional path.
    if (projected<previous || !PHOrbFourAddsAttackLinks(goals,e.attackRoster,before,after)) return 0;
    if (PHOrbFourLowHP(s) && before[5]>=3) {
        const bool protectFour=e.heartFourKnown && (e.heartFourProviders&31) &&
            PHOrbFourCanReserveHeartFour(goals,before,required);
        const bool losesHearts=after[5]<3 || (protectFour && !PHOrbFourCanReserveHeartFour(goals,after,replaced));
        // A compound that spends the hearts can still qualify through the
        // separate healing setting, with its mandatory HP readback.
        if (losesHearts) {
            if (linkBlockedByHeartLoss) *linkBlockedByHeartLoss=true;
            return 0;
        }
    }
    if (linkRecovery) *linkRecovery=true;
    return newTier;
}
static inline bool PHOrbSameFourSkills(const PHOrbFourSkills &a,const PHOrbFourSkills &b) {
    return a.valid && b.valid && !std::memcmp(&a,&b,sizeof(a));
}
