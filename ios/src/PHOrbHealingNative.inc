// PAD 23.7.0, optional read-only baseline. See healing-planning-20261201.json.
// Never borrow the last-turn member +924/+928/+932 multiplier caches: those
// are produced during removal and may describe a different board/leader.

bool CheckHealingCode(uintptr_t header) {
    // Coalesce consecutive slices: six bounded reads instead of one native
    // memory operation per slice on every input validation.
    constexpr size_t count=sizeof(HealingGuards)/sizeof(HealingGuards[0]);
    uint8_t bytes[8192];
    for (size_t first=0;first<count;) {
        size_t last=first+1; const uintptr_t begin=HealingGuards[first].rva;
        uintptr_t end=begin+64;
        while (last<count && HealingGuards[last].rva>=begin && HealingGuards[last].rva<=end &&
            HealingGuards[last].rva+64-begin<=sizeof(bytes)) {
            end=std::max(end,HealingGuards[last].rva+64); ++last;
        }
        if (!PHAddressIsGuestCode(header+begin,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHAddressIsGuestCode(header+end-1,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header+begin,bytes,end-begin)) return false;
        for (size_t i=first;i<last;++i)
            if (std::memcmp(bytes+HealingGuards[i].rva-begin,HealingGuards[i].bytes,64)) return false;
        first=last;
    }
    return true;
}

struct HealingLeaderReader {
    const ObservationTables &tables;
    const uint8_t *colors;
    const uint16_t *types;
    double factors[6]{1,1,1,1,1,1};
    uint64_t signature = UINT64_C(14695981039346656037);
    unsigned budget = 32;
    bool conditionalBonus = false;
    double floorScale = 1;
    void mix(uint64_t value) {
        for (unsigned i=0;i<8;++i) { signature ^= uint8_t(value>>(8*i)); signature *= UINT64_C(1099511628211); }
    }
    bool skill(uint32_t id, unsigned depth=0) {
        SkillDiagnosticRecord r{};
        if (!id || depth>=8 || !budget) return false;
        --budget;
        if (!ObservationSkillRecord(tables,id,r)) return false;
        mix(id); mix(r.type); for (int32_t p:r.params) mix(uint32_t(p));
        const auto &p=r.params;
        if (r.type==138) {
            bool ended=false; unsigned children=0;
            for (int32_t child:p) { if (!child) { ended=true; continue; }
                if (ended || child<0 || !skill(uint32_t(child),depth+1)) return false;
                ++children;
            }
            return children!=0;
        }
        // The caller first proves the complete leader syntax with the shared
        // reader. Only unconditional RCV is modelled here; conditional RCV
        // keeps the old shape policy and reports an unavailable estimate.
        unsigned attrs=0, kinds=0, percent=100;
        switch (r.type) {
            case 121: case 129: case 163: case 177: case 186:
                attrs=unsigned(p[0]); kinds=unsigned(p[1]); percent=p[4] ? unsigned(p[4]) : 100; break;
            case 185:
                attrs=unsigned(p[1]); kinds=unsigned(p[2]); percent=p[5] ? unsigned(p[5]) : 100; break;
            case 166: return false; // Scaling RCV needs its own route model.
            case 165: case 193: case 151: case 235: case 271: case 285: case 270: {
                if (r.type==165 && p[5]) return false;
                const int conditional = r.type==165 ? p[3] : r.type==235 ? p[7] :
                    (r.type==271 || r.type==285) ? p[5] : r.type==151 ? p[1] : p[2];
                if (conditional && (conditional<100 || conditional>100000)) return false;
                conditionalBonus |= conditional != 0;
                if (conditional) floorScale *= double(conditional)/100;
                break;
            }
            case 178: case 162: case 197: case 109: case 219: case 200:
            case 182: case 192: case 194: case 199: case 170: case 171:
            case 201: case 206: case 220: case 221: case 209:
            case 66: case 98: case 169: case 223: break; // No RCV multiplier on these Combo thresholds.
            default: return false;
        }
        if (attrs>31 || kinds>65535 || percent>100000) return false;
        for (unsigned i=0;i<6;++i) if ((!attrs&&!kinds) || (colors[i]&attrs) || (types[i]&kinds))
            factors[i]*=double(percent)/100;
        return true;
    }
};

// These are the RCV lanes consumed by 0x1005B6CEC/0x10061C614,
// including dormant conditional lanes. Extra positive multipliers are not
// credited. An unmodelled reduction (even on a currently inactive clause)
// makes the optional baseline unavailable. Do not read member +924/928/932:
// those are previous-removal caches, not current-board evidence.
bool HealingModifierEnvelope(uintptr_t impl, HealingLeaderReader &reader) {
    constexpr unsigned begin=PHOrbHealingEnvelopeBeginOffset, end=PHOrbHealingEnvelopeEndOffset;
    uint8_t bytes[end-begin]{};
    if (!PHReadMemory(impl+begin,bytes,sizeof(bytes))) return false;
    auto factor=[&](unsigned offset, bool zeroInactive=false) {
        uint32_t bits=0; float value=0;
        std::memcpy(&bits,bytes+offset-begin,4); std::memcpy(&value,&bits,4);
        reader.mix(offset); reader.mix(bits);
        if (value>1) {
            // Repeated native RCV triggers raise a factor to a run-time power.
            const bool repeats = offset==begin+3104+332 || offset==begin+3104+352+332 || offset==begin+3804+40;
            reader.floorScale *= repeats ? HUGE_VAL : double(value);
        }
        return std::isfinite(value) && ((zeroInactive && value==0) || (value>=1 && value<=1000));
    };
    auto percent=[&](unsigned offset) {
        int16_t value=0; std::memcpy(&value,bytes+offset-begin,2);
        reader.mix(offset); reader.mix(uint16_t(value));
        if (value>100) reader.floorScale *= double(value)/100;
        return value>=100;
    };
    auto word=[&](unsigned offset) {
        uint16_t value=0; std::memcpy(&value,bytes+offset-begin,2); reader.mix(offset); reader.mix(value); return value;
    };
    // These two lanes multiply even when their value is zero; zero is neutral
    // only if the corresponding descriptor itself is inactive. Other optional
    // lanes below explicitly require a positive factor in the native consumer.
    if (!factor(begin) || !factor(begin+4176,!word(begin+4172)) || !factor(begin+4312) || !factor(begin+4332)) return false;
    for (unsigned i=0;i<16;++i) if (!factor(begin+88+4*i)) return false;
    for (unsigned i=0;i<5;++i) if (!factor(begin+276+4*i)) return false;
    for (unsigned lane=0;lane<2;++lane) {
        for (unsigned i=0;i<5;++i) if (!factor(begin+376+20*lane+4*i)) return false;
        if (!factor(begin+484+8*lane)) return false;
        for (unsigned base:{624u,924u,1224u,1524u,1824u,2124u})
            if (!factor(begin+base+16*lane)) return false;
        for (unsigned base:{2408u,3048u}) if (!factor(begin+base+16*lane+12)) return false;
        for (unsigned i=0;i<2;++i) if (!factor(begin+2440+304*lane+104+16*i)) return false;
        const unsigned leader=begin+3104+352*lane;
        if (!percent(leader+40) || !percent(leader+78) || !percent(begin+3932+40*lane+28) ||
            !factor(leader+228) || !factor(leader+88) || !factor(leader+36) ||
            !factor(begin+3932+40*lane+24) || !factor(begin+4524+20*lane+8)) return false;
        if (!factor(leader+120,!word(leader+116))) return false;
        for (unsigned offset:{276u,304u,332u}) if (!factor(leader+offset,true)) return false;
        if (!factor(begin+4212+16*lane+12,true) || !factor(begin+4244+16*lane+8,true)) return false;
    }
    for (unsigned i=0;i<3;++i) if (!factor(begin+3804+28*i+12,true)) return false;
    return true;
}

// Omit direct badge bonuses only after proving every possible effective
// record has a nonnegative RCV bonus (including prerequisite substitution).
// This avoids borrowing a saved selection or calling the native getter.
bool HealingBadgeEnvelope(uintptr_t header, uint32_t key1, uint32_t key2, HealingLeaderReader &reader) {
    uintptr_t table=0, end=0; uint16_t count=0;
    if (!PHReadPointer(header+PHSaveRVA+0xa0,&table) || !table ||
        !PHReadPointer(header+PHSaveRVA+0xb0,&end) ||
        !PHReadU16(header+PHSaveRVA+0x24e8,&count) || !count || count>256 ||
        table>UINTPTR_MAX-(size_t(count)+1)*180 || end!=table+(size_t(count)+1)*180) return false;
    reader.mix(table); reader.mix(count);
    double maximumFactor=1;
    for (unsigned i=0;i<count;++i) {
        uint32_t kind=0, amount=0;
        if (!Decode(table+180*i,key1,key2,0x6a875a8bu,kind)) return false;
        const unsigned field=kind==4 || kind==17 || kind==20 ? 2 : kind==22 || kind==23 ? 3 :
            kind==27 || kind==28 || kind==30 ? 8 : 0;
        reader.mix(kind);
        if (field && (!Decode(table+180*i+16*field,key1,key2,0x6a875a8bu,amount) || int32_t(amount)<0)) return false;
        if (field) maximumFactor=std::max(maximumFactor,1.0+(field==2 ? amount : amount%1000)/100.0);
        reader.mix(amount);
    }
    reader.floorScale *= maximumFactor;
    return true;
}

bool CollectHealingBaseline(const PHOrbSnapshot &state, uint32_t key1, uint32_t key2,
    const ObservationTables &catalog, const uintptr_t parameters[6],
    const unsigned hearts[6], const unsigned teamCounts[6], PHOrbAssistRecoveryState &out) {
    // Positive orb enhancement/badge bonuses are intentionally not credited.
    // Weakened orbs, dynamic grants, conditional RCV and unusual dungeon
    // modifiers are unknown, not silently treated as ordinary recovery.
    if (!state.automation.hpKnown || !state.automation.hp || state.automation.hp>=state.automation.maximumHP ||
        !out.leaderGoalsKnown || !out.heartFourKnown || !out.leaderSignature ||
        (state.board.minErase && state.board.minErase!=3) || state.board.minMatch>3) return false;
    if (!CheckHealingCode(state.identity.header)) return false;
    const uintptr_t impl=state.identity.impl;
    uint8_t dynamic[24]{};
    if (!PHReadMemory(impl+PHOrbObservationAwakeningGrantsOffset,dynamic,sizeof(dynamic))) return false;
    for (unsigned g=0;g<2;++g) for (unsigned i=0;i<6;++i) if (dynamic[g*12+4+i]) return false;
    ObservationTables tables{};
    if (!ReadObservationTables(state.identity.header,tables) || tables.catalog!=catalog.catalog ||
        tables.catalogCount!=catalog.catalogCount || tables.catalogRecords!=catalog.catalogRecords) return false;
    uint8_t colors[6]{}; uint16_t types[6]{}; int64_t rcv[6]{}; unsigned team=0;
    uint32_t fixed=0, duration=0, multiplier=0; uint16_t delay=0;
    if (!Decode(impl+PHOrbHealingFixedOffset,key1,key2,0x766cfc6du,fixed) || int32_t(fixed)>0 ||
        !Decode(impl+PHOrbHealingBuffDurationOffset,key1,key2,0x6a875a8bu,duration) || int16_t(duration)<0 ||
        !PHReadU16(impl+PHOrbHealingBuffDelayOffset,&delay)) return false;
    double effect=1;
    if (int16_t(duration)>0 && int16_t(uint16_t(delay<<6))<=63) {
        float value=0;
        if (!Decode(impl+PHOrbHealingBuffMultiplierOffset,key1,key2,0x6a875a8bu,multiplier)) return false;
        std::memcpy(&value,&multiplier,4);
        if (!std::isfinite(value) || value<0 || value>1000) return false;
        effect=value;
    }
    bool ordinaryMembers=true;
    for (unsigned slot=0;slot<6;++slot) {
        const auto &m=state.automation.members[slot]; if (!m.active) continue;
        // Bind recovery can change RCV midway through removal; not estimated.
        if (m.bound || m.temporaryTurns || !parameters[slot]) return false;
        const uintptr_t address=impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        uint8_t active=0, protectedStats=0, rawTypes[3]{}; uint16_t addedTypes=0;
        if (!PHReadU8(address,&active) || !PHReadU8(address+1285,&protectedStats) || protectedStats>1 ||
            !ObservationAttributes(address,parameters[slot],colors[slot]) ||
            !PHReadMemory(parameters[slot]+80,rawTypes,2) || !PHReadU8(parameters[slot]+178,&rawTypes[2]) ||
            !PHReadU16(address+1460,&addedTypes)) return false;
        types[slot]=addedTypes;
        for (uint8_t t:rawTypes) { if (int8_t(t)<0) continue; if (t>=16) return false; types[slot]|=uint16_t(1u<<t); }
        if (protectedStats) {
            uint32_t low=0, high=0;
            if (!Decode(address+1368,key1,key2,0x766cfc6du,low) || !Decode(address+1384,key1,key2,0x766cfc6du,high)) return false;
            rcv[slot]=int64_t(uint64_t(low)|(uint64_t(high)<<32));
        } else if (!PHReadMemory(address+1368,&rcv[slot],8)) return false;
        if (rcv[slot]<0 || rcv[slot]>INT32_MAX) return false;
        ordinaryMembers &= active==1;
        team+=teamCounts[slot];
    }
    HealingLeaderReader reader{tables,colors,types};
    if (!HealingModifierEnvelope(impl,reader) || !HealingBadgeEnvelope(state.identity.header,key1,key2,reader)) return false;
    for (unsigned slot:{0u,5u}) {
        uint32_t skill=0;
        if (!parameters[slot] || !PHReadU32(parameters[slot]+PHOrbLeaderSkillOffset,&skill) || !reader.skill(skill)) return false;
    }
    reader.mix(out.leaderSignature); reader.mix(duration); reader.mix(delay); reader.mix(multiplier); reader.mix(team);
    PHOrbHealingState result{};
    for (unsigned i=0;i<6;++i) {
        reader.mix(uint64_t(rcv[i])); reader.mix(hearts[i]); reader.mix(colors[i]); reader.mix(types[i]);
        const double value=double(rcv[i])*reader.factors[i]*(1+.2*team)*effect;
        result.normal+=value; result.four+=value*std::pow(1.5,hearts[i]);
    }
    if (!PHOrbHealingValid({result.normal,result.four,1})) return false;
    // The native group accumulator starts at the protected team RCV, while
    // the Combo recalculation sums the individual members. A single group
    // can credit only the smaller of the two, with no awakening/leader bonus.
    // Both integers are exactly representable in the validated float range.
    uint32_t low=0, high=0, adjustment=0;
    int64_t members=0;
    bool nonreducing=effect>=1;
    for (unsigned i=0;i<6;++i) {
        members+=rcv[i];
        nonreducing &= reader.factors[i]>=1;
    }
    // Leave headroom for orb, group and Combo multiplication on a bounded
    // no-skyfall board. Ignore extreme or repeatedly compounding sources.
    if (ordinaryMembers && nonreducing && members>0 && members<=0x100000 &&
        !(state.board.unmatchableColors&32) && !(PHOrbBoardObstacles(&state)&PHOrbObstacleWeakened) &&
        reader.floorScale*result.four<=double(UINT32_MAX) &&
        Decode(impl+PHOrbHealingTeamRCVLowOffset,key1,key2,0x766cfc6du,low) && low && low<=0x100000 &&
        Decode(impl+PHOrbHealingTeamRCVHighOffset,key1,key2,0x766cfc6du,high) && !high &&
        PHReadU32(impl+PHOrbHealingTeamRCVAdjustOffset,&adjustment) && !adjustment) {
        out.oneHeartHealLower=uint32_t(std::min<int64_t>(low,members));
        reader.mix(low);
        out.heartFloorSignature=reader.signature;
    }
    if (reader.conditionalBonus) return false;
    result.known=true; result.signature=reader.signature; out.healing=result;
    return true;
}
