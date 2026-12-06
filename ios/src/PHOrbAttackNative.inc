// Read-only JP23.6.1 baseline. See attack-planning-20261204.json and
// attack-shapes-20261205.json for native
// consumers; no previous-removal +924/+928/+932 caches or native getters.
#include "PHOrbAttackGuards.h"
#include "PHOrbAttackScore.h"
bool CheckAttackCode(uintptr_t header) {
    const size_t count=sizeof(AttackGuards)/sizeof(*AttackGuards);
    for (size_t first=0;first<count;) {
        uint8_t bytes[4096]; size_t last=first+1;
        const uintptr_t begin=AttackGuards[first].rva; uintptr_t end=begin+64;
        while (last<count && AttackGuards[last].rva>=begin && AttackGuards[last].rva<=end &&
            AttackGuards[last].rva+64-begin<=sizeof(bytes)) { end=std::max(end,AttackGuards[last].rva+64); ++last; }
        if (!PHAddressIsGuestCode(header+begin,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHAddressIsGuestCode(header+end-1,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header+begin,bytes,end-begin)) return false;
        for (size_t i=first;i<last;++i)
            if (std::memcmp(bytes+AttackGuards[i].rva-begin,AttackGuards[i].bytes,64)) return false;
        first=last;
    }
    return true;
}
bool CollectAttackRoster(const PHOrbSnapshot &state, uint32_t key1, uint32_t key2,
    const ObservationTables &tables, const uintptr_t parameters[6], const uintptr_t profiles[6],
    unsigned profilesKnown, PHOrbAssistRecoveryState &out) {
    // Caller validates the common attack/leader guards once per capture pass.
    if (!out.attackAwakeningsKnown ||
        (state.board.minErase && state.board.minErase!=3) || state.board.minMatch>3) return false;
    PHOrbAttackRoster result{};
    unsigned rowCounts[5]{};
    const bool four=state.multiplayer.kind==PHOrbMultiplayerFour;
    uint64_t signature=UINT64_C(14695981039346656037);
    auto mix=[&](uint64_t value) { for (unsigned i=0;i<8;++i) { signature^=uint8_t(value>>(8*i)); signature*=UINT64_C(1099511628211); } };
    uint32_t fixed=0;
    if (!Decode(state.identity.impl+753360,key1,key2,0x766cfc6du,fixed) || fixed>INT32_MAX) return false;
    mix(fixed);
    for (unsigned slot=0;slot<6;++slot) {
        const auto &member=state.automation.members[slot];
        if (!member.active || member.bound) continue;
        const uintptr_t address=state.identity.impl+PHBattleMemberOffset+slot*PHBattleMemberStride, parameter=parameters[slot];
        uint8_t active=0, protectedStats=0, raw[3]{}, overrides[2]{};
        if (!parameter || !(profilesKnown&(1u<<slot)) || member.temporaryTurns ||
            !PHReadU8(address,&active) || active!=1 || !PHReadU8(address+1285,&protectedStats) || protectedStats>1 ||
            !PHReadU8(parameter+12,&raw[0]) || !PHReadU8(parameter+204,&raw[1]) || !PHReadU8(parameter+216,&raw[2]) ||
            !PHReadMemory(address+1287,overrides,2)) return false;
        uint64_t attack=0;
        if (protectedStats) {
            uint32_t low=0,high=0;
            if (!Decode(address+1304,key1,key2,0x766cfc6du,low) || !Decode(address+1320,key1,key2,0x766cfc6du,high)) return false;
            attack=uint64_t(low)|(uint64_t(high)<<32);
        } else if (!PHReadMemory(address+1304,&attack,8)) return false;
        if (fixed) attack=fixed;
        if (attack>INT32_MAX) return false;
        const int main=int8_t(overrides[0]), sub=int8_t(overrides[1]);
        const int attrs[]{main<0 ? int8_t(raw[0]) : main,
            sub>=0 ? sub : int8_t(raw[1])<0 ? -1 : main>=0 ? main : int8_t(raw[1]),
            int8_t(raw[2])<0 ? -1 : main>=0 ? main : int8_t(raw[2])};
        if (attrs[0]<0 || attrs[0]>=5 || attrs[1]>=5 || attrs[2]>=5) return false;
        auto &m=result.members[slot]; m.number=member.number;
        m.attribute[attrs[0]]=double(attack);
        if (attrs[1]>=0) m.attribute[attrs[1]]+=double(attack)*(sub>=0 ? .15 : attrs[0]==attrs[1] ? .1 : 1.0/3);
        if (attrs[2]>=0) m.attribute[attrs[2]]+=double(attack)*.05;
        uint8_t counts[154]{}; unsigned count=0;
        if (!(out.dungeonFlags&PHBattleDungeonAwakeningsDisabled) && !(state.automation.playerEffects&PHOrbPlayerAwokenBind) &&
            !ObservationAwakenings(address,parameter,profiles[slot],tables,member,key1,key2,count,
                ObservationTPAWeight,nullptr,nullptr,nullptr,nullptr,counts)) return false;
        auto equivalent=[&](unsigned normal,unsigned plus) { return unsigned(counts[normal])+2u*counts[plus]; };
        auto power=[](double base,unsigned n) { return std::pow(base,n); };
        m.masterRainbow=counts[141];
        m.four=power(four ? 1.7 : 2.2,equivalent(27,96)); m.ell=power(2.2,equivalent(60,108));
        m.tee=power(8,counts[126]); m.cross=power(3,equivalent(78,110)); m.square=power(3.5,equivalent(48,109));
        const unsigned combo=equivalent(43,107);
        m.combo7=power(2,combo); m.combo14=power(four ? 2 : 3,combo);
        m.combo10=power(5,equivalent(61,111)); m.combo15=power(100,counts[144]); m.link12=power(12,counts[82]);
        const double rainbow[]{3.5,4.5,5};
        for (unsigned i=0;i<3;++i) { m.rainbow[i]=power(rainbow[i],equivalent(79+i,112+i)); m.paired[i]=power(50,counts[133+i]); }
        for (unsigned c=0;c<5;++c) {
            m.column[c]=power(7,counts[149+c]);
            // Native 0x10000A004/0x100481C78: each 116..120 is ONE
            // equivalent 22..26, including base/equip and super/sync sources.
            rowCounts[c]+=unsigned(counts[22+c])+counts[116+c];
        }
        mix(slot); mix(member.number); mix(attack); mix(protectedStats);
        for (unsigned c=0;c<3;++c) { mix(raw[c]); mix(uint32_t(attrs[c])); }
        for (uint8_t value:overrides) mix(value);
        for (uint8_t value:counts) mix(value);
        for (unsigned c=0;c<5;++c) if (m.attribute[c]>0) result.colors|=uint8_t(1u<<c);
    }
    if (!result.colors) return false;
    for (unsigned c=0;c<5;++c) result.rowBonus[c]=rowCounts[c]*(four ? .6 : .9);
    result.scaleCount=out.leaderAttackScaleCount;
    std::memcpy(result.scales,out.leaderAttackScales,sizeof(result.scales));
    mix(out.leaderSignature); mix(four);
    result.signature=signature; result.known=true;
    if (!PHOrbAttackRosterValid(result)) return false;
    out.attackRoster=result;
    return true;
}
