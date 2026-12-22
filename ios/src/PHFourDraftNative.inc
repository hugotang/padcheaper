// Read-only draft metadata. These preferences never grant battle authority.
bool Text(uintptr_t object, uint32_t offset, std::string &out) {
    uintptr_t base=0; out.clear();
    if (offset>0x1000000 || !Range(object,24) || !Read(object+16,base) || !base ||
        base>UINTPTR_MAX-offset-16384) return false;
    for (unsigned i=0;i<16384;++i) {
        char c=0; if (!Read(base+offset+i,c)) return false;
        if (!c) return true;
        out.push_back(c);
    }
    return false;
}
// A lower bound across default, base config and ALL matching event overrides
// (including inactive events) is never later than the native deadline. This
// avoids guessing 20 s or invoking native event/parser/allocation routines.
bool DurationText(const std::string &text, double &lower,const char *key="v4mp=") {
    bool quoted=false; size_t start=0;
    for (size_t i=0;i<=text.size();++i) {
        if (i<text.size() && text[i]=='"') quoted=!quoted;
        if (i<text.size() && (quoted || (text[i]!=',' && text[i]!='\n'))) continue;
        std::string part=text.substr(start,i-start); start=i+1;
        if (part.compare(0,5,key)!=0) continue;
        std::string value=part.substr(5);
        if (value.size()>=2 && value.front()=='"' && value.back()=='"') value=value.substr(1,value.size()-2);
        char *end=nullptr; const double seconds=std::strtod(value.c_str(),&end);
        if (!end || end==value.c_str() || *end || !std::isfinite(seconds) || seconds<1 || seconds>600) return false;
        lower=std::min(lower,std::floor(seconds+.5));
    }
    return !quoted;
}
bool DurationLower(uintptr_t save,double &lower,bool starting=false) {
    lower=starting ? 10 : 20; const char *durationKey=starting ? "v4as=" : "v4mp=";
    uint32_t offset=0,count=0; uintptr_t strings=0,events=0; std::string text;
    if (!Read(save+PHFourConfigTextOffset,offset)) return false;
    if (offset && (!Read(save+PHFourConfigStringsOffset,strings) || !Text(strings,offset,text) || !DurationText(text,lower,durationKey))) return false;
    if (!Read(save+PHFourEventCountOffset,count) || count>32768 || !Read(save+PHStageEventsOffset,events)) return false;
    uint16_t index=UINT16_MAX;
    if (!Read(save+PHStageEventBucketsOffset+22,index)) return false; // hash(0) = 11
    std::array<uint16_t,512> seen{};
    for (unsigned n=0;index!=UINT16_MAX;++n) {
        if (n>=seen.size() || index>=count || !events || events>UINTPTR_MAX-56u*(index+1u)) return false;
        for (unsigned j=0;j<n;++j) if (seen[j]==index) return false;
        seen[n]=index; const uintptr_t row=events+56u*index; uint16_t key=0,type=0;
        if (!Range(row,56) || !Read(row+32,key) || !Read(row+36,type) || !Read(row+44,offset)) return false;
        if (!key && type==23 && offset && (!Read(save+PHFourEventStringsOffset,strings) || !Text(strings,offset,text) ||
            !DurationText(text,lower,durationKey))) return false;
        if (!Read(row+48,index)) return false;
    }
    return true;
}
uintptr_t Catalog(uintptr_t save,uint32_t id) {
    uintptr_t table=0; uint32_t count=0,records=0,index=id%100000;
    if (!id || id>INT32_MAX || id==10000000 || !Read(save+PHBattleCatalogPointerOffset,table) || !Read(save+PHBattleCatalogCountOffset,count) || !Read(save+PHOrbLeaderCatalogRecordsOffset,records) ||
        !count || count>65536 || records<count || records>0x20000 || !table || table>UINTPTR_MAX-840u*records ||
        (id>=count && id<=100000)) return 0;
    for (unsigned n=0;n<128;++n) {
        if (index>=records) return 0;
        const uintptr_t row=table+840u*index; uint32_t current=0;
        if (!Range(row,840) || !Read(row,current)) return 0;
        if (current==id) return row;
        if (!Read(row+828,index) || !index) return 0;
    }
    return 0;
}
struct FourSkillRecord { uint32_t text[3]; uint16_t type,level,cooldown; int16_t delta; int32_t p[8]; };
static_assert(sizeof(FourSkillRecord)==52,"native skill size");
bool SkillRecord(uintptr_t save,uint32_t id,FourSkillRecord &r,uint64_t &signature) {
    uintptr_t table=0; uint32_t count=0;
    if (!id || !Read(save+PHFourSkillTableOffset,table) || !Read(save+PHFourSkillCountOffset,count) || count>100000 || id>=count ||
        !table || table>UINTPTR_MAX-52u*count || !PHReadMemory(table+52u*id,&r,sizeof(r))) return false;
    if (!signature) signature=UINT64_C(14695981039346656037);
    auto mix=[&](uint32_t v) { for (unsigned i=0;i<4;++i) { signature^=uint8_t(v>>(8*i)); signature*=UINT64_C(1099511628211); } };
    mix(id); mix(r.type); mix(r.level); mix(r.cooldown); mix(uint16_t(r.delta));
    for (int v:r.p) mix(uint32_t(v));
    return true;
}
struct FourSkillRecoveryParse { unsigned effects=0; bool randomized=false; };
bool SkillPreference(uintptr_t save,uint32_t id,PHFourSkill &out,unsigned &budget,unsigned depth=0,FourSkillRecoveryParse *recovery=nullptr) {
    FourSkillRecord r{};
    if (!budget || depth>6) return false;
    --budget;
    if (!SkillRecord(save,id,r,out.signature)) return false;
    if (!depth) { out.cooldown=r.cooldown; out.recoveryCompatible=true; }
    FourSkillRecoveryParse localRecovery{}; if (!recovery) recovery=&localRecovery;
    const auto &p=r.p;
    auto tail=[&](unsigned n) { for (;n<8;++n) if (p[n]) return false; return true; };
    if (r.type==116) {
        bool known=true,ended=false; unsigned children=0;
        for (int child:p) {
            if (!child) { ended=true; continue; }
            ++children; if (ended) out.recoveryCompatible=false;
            known=child>0 && SkillPreference(save,unsigned(child),out,budget,depth+1,recovery) && known;
        }
        return children && known;
    }
    PHOrbFourEffect effect{}; effect.type=r.type; std::memcpy(effect.params,r.p,sizeof(effect.params));
    ++recovery->effects;
    const bool random=r.type==71 || r.type==141;
    const bool needsPositions=random || r.type==127 || r.type==128 || r.type==176;
    out.recoveryCompatible=out.recoveryCompatible && recovery->effects<=16 && PHOrbFourEffectKnown(effect) &&
        !(recovery->randomized && needsPositions);
    recovery->randomized|=random;
    out.converts|=r.type==9 || r.type==20 || r.type==154 || needsPositions;
    if (r.type==71) {
        unsigned colors=0; bool ended=false;
        for (int c:p) {
            if (c==-1) { ended=true; continue; }
            if (ended) { if (c) return false; continue; }
            if (c<0 || c>=6) return false;
            colors|=1u<<c;
        }
        if (!colors) return false;
        out.boardColors=uint8_t(colors); return true;
    }
    for (int v:p) if (v<0) return false;
    auto convert=[&](int from,int to) {
        if (from>=6 || to>=6 || from==to) return false;
        out.generatedColors|=1u<<to; out.consumedColors|=1u<<from; return true;
    };
    switch (r.type) {
        case 9: return tail(2) && convert(p[0],p[1]);
        case 20: return tail(4) && convert(p[0],p[1]) && convert(p[2],p[3]);
        case 154:
            if (!tail(2) || !p[0] || p[0]>63 || !p[1] || p[1]>32 || (p[1]&(p[1]-1))) return false;
            out.generatedColors|=p[1]; out.consumedColors|=p[0]&~p[1]; return true;
        case 176: {
            if (!PHOrbFourEffectKnown(effect)) return false;
            unsigned cells=0;
            for (unsigned row=0;row<5;++row) cells+=__builtin_popcount(unsigned(p[row]));
            out.generatedColors|=1u<<p[5];
            out.generationSlots[p[5]]=uint8_t(cells);
            return true;
        }
        case 141: {
            if (!tail(3) || p[0]<1 || p[0]>30 || !p[1] || p[1]>63 || p[2]>63) return false;
            // Same ascending order as PHOrbFourProjectedCounts. A 12+12+12
            // request fits at most 12+12+6. Later colours get no slots.
            unsigned freeSlots=30,generated=0;
            for (unsigned color=0;color<6 && freeSlots;++color) if (p[1]&(1u<<color)) {
                out.generationSlots[color]=uint8_t(std::min(freeSlots,unsigned(p[0])));
                freeSlots-=out.generationSlots[color];
                generated|=1u<<color;
            }
            if (!freeSlots) {
                out.generatedColors&=p[2];
                out.consumedColors|=63&~p[2]&~generated;
            }
            out.generatedColors|=generated;
            return true;
        }
        case 128: case 127: { // Native accepts up to four row/column pairs.
            unsigned colors=0;
            for (unsigned i=0;i<8;i+=2) {
                if (!p[i] && !p[i+1]) continue;
                if (!p[i] || p[i]>(r.type==128 ? 31 : 63) || !p[i+1] || p[i+1]>63) return false;
                colors|=p[i+1];
            }
            if (!colors) return false;
            out.generatedColors|=colors; return true;
        }
        case 160:
            if (!tail(2) || !p[0] || p[0]>99 || !p[1] || p[1]>20) return false;
            out.combos=uint8_t(p[1]); return true; // Native replacement; last compound child wins.
        case 132:
            if (!tail(3) || !p[0] || p[0]>99 || p[1]>600 || p[2]) return false;
            out.timeTenths=std::max(out.timeTenths,uint16_t(p[1])); return true;
        case 50: case 90:
            if (!tail(r.type==50 ? 3 : 4) || !p[0] || p[0]>99 || p[1]>5 || (r.type==90 && p[2]>4) ||
                p[r.type==50 ? 2 : 3]>10000) return false;
            if (p[1]<5) out.attackColors|=1u<<p[1];
            if (r.type==90) out.attackColors|=1u<<p[2];
            out.attackPercent=std::max(out.attackPercent,uint16_t(p[r.type==50 ? 2 : 3])); return true;
        case 146: return tail(2) && p[0]<=p[1] && p[1]<=99; // haste, no standalone compatibility credit
        case 173: return tail(4) && p[0]>0 && p[0]<=99 && p[1]<=1 && p[2]<=1 && p[3]<=1;
        case 172: return tail(0);
        case 8:
            if (!PHOrbFourEffectKnown(effect)) return false;
            out.healFixed=uint32_t(std::min<uint64_t>(INT32_MAX,uint64_t(out.healFixed)+p[0])); return true;
        case 117:
            if (!PHOrbFourEffectKnown(effect)) return false;
            out.healFixed=uint32_t(std::min<uint64_t>(INT32_MAX,uint64_t(out.healFixed)+p[2]));
            out.healPercent=uint16_t(std::min(100u,unsigned(out.healPercent)+unsigned(p[3]))); return true;
        default: return false;
    }
}
bool Card(uintptr_t save,PHFourCandidate &card) {
    const uintptr_t row=Catalog(save,card.id); if (!row) return false;
    card.colors=card.primaryColor=0;
    for (unsigned offset:{12u,204u,216u}) {
        int8_t color=-1; if (!Read(row+offset,color) || color<-1 || color>4) return false;
        if (color>=0) card.colors|=1u<<color;
        if (offset==12 && color>=0) card.primaryColor=1u<<color;
    }
    if (!PHReadMemory(row+748,card.awakenings,sizeof(card.awakenings))) return false;
    for (unsigned value:card.awakenings) if (value>255) return false;
    card.skill={};
    if (!Read(row+84,card.skill.id)) return false;
    unsigned budget=32;
    card.skill.known=!card.skill.id || SkillPreference(save,card.skill.id,card.skill,budget);
    card.skill.recoveryCompatible=card.skill.known &&
        (card.skill.converts || card.skill.healFixed || card.skill.healPercent) && card.skill.recoveryCompatible;
    card.skill.partial=!card.skill.known && card.skill.signature && (card.skill.boardColors || card.skill.generatedColors ||
        card.skill.consumedColors || card.skill.combos || card.skill.timeTenths || card.skill.attackColors);
    card.known=true; return true;
}
uintptr_t Parent(uintptr_t save,uint16_t dungeon) {
    uint32_t count=0,index=0; uintptr_t parent=0;
    if (!dungeon || !Read(save+PHStageParentCountOffset,count) || !count || count>16384 ||
        !Read(save+PHStageParentBucketsOffset+4u*(dungeon&511),index)) return 0;
    for (unsigned n=0;n<128 && index!=UINT32_MAX;++n) {
        if (index>=count) return 0;
        uintptr_t row=save+PHStageParentsOffset+84u*index; uint16_t id=0;
        if (!Read(row+30,id)) return 0;
        if (id==dungeon) { parent=row; break; }
        if (!Read(row+20,index)) return 0;
    }
    return parent;
}
bool DraftEventSource(uintptr_t save,uintptr_t shared,PHFourState &s) {
    uint16_t savedDungeon=0,floors=0; uint32_t count=0;
    const uintptr_t parent=Parent(save,s.dungeon);
    // 0x100348F9C stores the queued event dungeon; 0x10034FBF4 assigns
    // W+7762 from the native shuffled list. Auto Match variant 23 starts at round 0.
    if (!parent || !Read(parent+36,floors) || !floors || floors>12 ||
        !Read(save+0x88ca,savedDungeon) || savedDungeon!=s.dungeon ||
        !Read(shared+0x14bf4,s.matchSeed) || !Read(shared+0x14bf8,s.matchDungeon) || s.matchDungeon!=s.dungeon ||
        !Read(shared+0x14c30,s.roundIndex) || s.roundIndex!=0 ||
        !Read(shared+0x14c40,s.floorList) || !Range(s.floorList,32) ||
        !Read(s.floorList+24,count) || count!=floors) return false;
    s.eventSourceKnown=true; return true;
}
bool DraftSource(uintptr_t save,uintptr_t shared,PHFourState &s) {
    uint16_t selectedFloor=0;
    if (!DraftEventSource(save,shared,s) ||
        !Read(s.floorList+2u*s.roundIndex,selectedFloor) || !selectedFloor || selectedFloor!=s.floor) return false;
    s.draftSourceKnown=true; return true;
}
bool Leader(uintptr_t save,PHFourState &s) {
    const uintptr_t parent=Parent(save,s.dungeon);
    uint16_t first=0,floors=0; uintptr_t floor=0;
    if (!s.floor || !parent || !Read(parent+36,floors) || !floors || floors>128 || !Read(parent+38,first) || unsigned(first)+floors>20480) return false;
    for (unsigned i=0;i<floors;++i) {
        uintptr_t row=save+PHStageFloorsOffset+220u*(first+i); uint16_t id=0;
        if (!Read(row+18,id)) return false;
        if (id==s.floor) { floor=row; break; }
    }
    uint32_t offset=0; uintptr_t strings=0; std::string text;
    if (!floor || !Read(floor+124,offset) || !Read(save+PHFourFloorStringsOffset,strings) || !Text(strings,offset,text)) return false;
    for (size_t start=0;start<text.size();) {
        size_t end=text.find('|',start); if (end==std::string::npos) end=text.size();
        const std::string part=text.substr(start,end-start); start=end+1;
        if (part.compare(0,6,"4vslc:")!=0) continue;
        char *last=nullptr; const unsigned long id=std::strtoul(part.c_str()+6,&last,10);
        if (s.leader || last==part.c_str()+6 || *last || !id || id>UINT32_MAX) return false;
        s.leader=uint32_t(id);
    }
    s.leaderCard.id=s.leader;
    // 4vslc belongs to the verified shuffled floor. save+0x5cc200 selects
    // the separate extra-skill helper (native 0x10052FE6C / 0x1005A1588),
    // not this fixed leader; comparing those IDs rejects valid drafts.
    return Card(save,s.leaderCard);
}
bool Preference(uintptr_t save,uint32_t skill,PHFourPreference &p,unsigned &budget) {
    if (!budget) return false;
    --budget;
    FourSkillRecord r{};
    if (!SkillRecord(save,skill,r,p.signature)) return false;
    for (int value:r.p) if (value<0) return false;
    if (r.type==138) {
        bool known=true; unsigned children=0;
        for (int child:r.p) if (child) { ++children; known=Preference(save,unsigned(child),p,budget) && known; }
        return children && known;
    }
    const unsigned mask=r.p[0]==1023 ? 63 : unsigned(r.p[0]);
    auto requireColors=[&](unsigned colors,unsigned count=1) {
        p.requiredColorCounts[colors]=std::max(p.requiredColorCounts[colors],uint8_t(count));
    };
    switch (r.type) {
        case 66: case 98: case 166: case 169: case 223:
            if (r.p[0]<1 || r.p[0]>30) return false;
            p.combo=std::max(p.combo,uint8_t(r.p[0])); return true;
        case 109: case 119: case 159: case 182: case 219: case 200:
            if (!mask || mask>63 || r.p[1]<3 || r.p[1]>42) return false;
            requireColors(mask);
            p.length=std::max(p.length,uint8_t(r.p[1])); p.lengthColors|=mask; return true;
        case 235:
            if (!mask || mask>63 || r.p[1]>42 || r.p[2]>42 ||
                (r.p[1]!=0)==(r.p[2]!=0) || std::max(r.p[1],r.p[2])<3) return false;
            requireColors(mask);
            p.length=std::max(p.length,uint8_t(r.p[1])); p.exact=std::max(p.exact,uint8_t(r.p[2]));
            if (r.p[1]) p.lengthColors|=mask; else p.exactColors|=mask;
            return true;
        case 193: case 220: case 221:
            if (!mask || mask>63) return false;
            requireColors(mask);
            p.ellColors|=mask; return true;
        case 151: case 209: requireColors(32); p.crossColors|=32; return true;
        case 61: case 165: case 170: case 194: case 199:
            if (!mask || mask>31 || r.p[1]<1 || r.p[1]>__builtin_popcount(mask)) return false;
            requireColors(mask,unsigned(r.p[1]));
            p.colors|=mask; p.colorCount=std::max(p.colorCount,uint8_t(r.p[1])); return true;
        case 171: case 201: case 206: {
            unsigned colors=0,groups=0,n=r.type==206 ? 5u : 4u;
            for (unsigned i=0;i<n;++i) if (r.p[i]) {
                if (r.p[i]>63 || (r.p[i] & (r.p[i]-1))) return false;
                colors|=r.p[i]; ++groups;
            }
            if (!groups || unsigned(r.p[n])!=groups) return false;
            for (unsigned i=0;i<n;++i) if (r.p[i]) requireColors(unsigned(r.p[i]));
            // Heart matches need no member attribute provider. The battle
            // planner still enforces their actual match count and geometry.
            p.colors|=colors&31;
            p.colorCount=std::max(p.colorCount,uint8_t(__builtin_popcount(colors&31))); return true;
        }
        case 271: case 285: {
            const unsigned ids[]={27,48,60,78,126,22,23,24,25,26,79,80,81,45,50,73,74,75,76,77,20,82,133,134,135};
            unsigned n=r.type==271 ? 25 : 7;
            if (!r.p[0] || unsigned(r.p[0])>>n) return false;
            for (unsigned i=0;i<n;++i) if (unsigned(r.p[0])&(1u<<i)) {
                if (p.awakeningCount>=32) return false;
                p.awakenings[p.awakeningCount++]=r.type==271 ? ids[i] : i<5 ? 149+i : i==5 ? 44 : 59;
            }
            return true;
        }
        default: return false; // Explicitly diagnostic-only partial preferences.
    }
}
