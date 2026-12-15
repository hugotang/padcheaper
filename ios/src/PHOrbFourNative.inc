// Read-only evidence for dedicated 4P conversion and HP recovery.
#include "PHOrbFourGuards.h"
#include "PHOrbFourRevivalGuards.h"
void ReadFourRevivalFields(PHOrbSnapshot &state) {
    state.fourRevivalKnown=false; state.fourRevivalSerial=0;
    if (state.multiplayer.kind!=PHOrbMultiplayerFour || !state.valid || !state.present ||
        state.identity.entryMode!=11 || !CheckEnemyPolicyCode(state.identity.header,FourRevivalGuards)) return;
    uint32_t before=0,after=0; PHInputState input{};
    if (!PHReadU32(state.identity.header+FourRevivalSerialRVA,&before) ||
        !ConfirmMultiplayerIdentity(state) ||
        !PHInputIsQuiet(&state.input) || !PHReadGameInput(state.identity.header,&input) || !PHInputIsQuiet(&input) ||
        !PHReadU32(state.identity.header+FourRevivalSerialRVA,&after) || before!=after) return;
    state.fourRevivalSerial=before^FourRevivalSerialKey;
    state.fourRevivalKnown=state.fourRevivalSerial<INT32_MAX;
}
bool CheckFourConversionCode(uintptr_t header) {
    for (const auto &guard:FourConversionGuards) {
        uint8_t bytes[64];
        if (!PHAddressIsGuestCode(header+guard.rva,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header+guard.rva,bytes,sizeof(bytes)) || std::memcmp(bytes,guard.bytes,sizeof(bytes))) return false;
    }
    return true;
}
bool FourEffects(const ObservationTables &tables,uint32_t id,PHOrbFourMember &out,unsigned &budget,unsigned depth=0) {
    if (!id || !budget || depth>6) return false;
    --budget; SkillDiagnosticRecord r{};
    if (!ObservationSkillRecord(tables,id,r)) return false;
    if (!out.signature) out.signature=UINT64_C(14695981039346656037);
    auto mix=[&](uint32_t v) { for (unsigned i=0;i<4;++i) { out.signature^=uint8_t(v>>(8*i)); out.signature*=UINT64_C(1099511628211); } };
    mix(id); mix(r.type); mix(r.maxLevel); mix(r.cooldown); mix(uint16_t(r.levelCooldownDelta));
    for (int v:r.params) mix(uint32_t(v));
    if (r.type==116) {
        bool ended=false; unsigned children=0;
        for (int child:r.params) {
            if (!child) { ended=true; continue; }
            if (ended || child<0 || !FourEffects(tables,unsigned(child),out,budget,depth+1)) return false;
            ++children;
        }
        return children>0;
    }
    if (out.effectCount>=16) return false;
    PHOrbFourEffect e{}; e.type=r.type; std::memcpy(e.params,r.params,sizeof(e.params));
    if (!PHOrbFourEffectKnown(e)) { out.unsupportedEffect=e.type; return false; }
    out.effects[out.effectCount++]=e; return true;
}
bool ReadFourHealRate(const PHOrbSnapshot &state,PHOrbFourSkills &out) {
    // Native 0x1002404B0 reads the first regendn: option (index122), default
    // 10000. This read-only counterpart rejects malformed/unknown values.
    uintptr_t dungeon=0; uint32_t offset=0;
    if (!PHReadPointer(state.identity.impl+PHOrbSkillDungeonRulesOffset,&dungeon) || !dungeon ||
        !PHReadU32(dungeon+PHBattleDungeonRulesOffset,&offset)) return false;
    uint64_t signature=UINT64_C(14695981039346656037);
    auto mix=[&](uint64_t value) { for (unsigned i=0;i<8;++i) { signature^=uint8_t(value>>(8*i)); signature*=UINT64_C(1099511628211); } };
    mix(dungeon); mix(offset); uint32_t rate=10000;
    if (offset) {
        uintptr_t object=0,pool=0;
        if (!PHReadPointer(state.identity.header+PHSaveRVA+PHBattleDungeonRulePoolOffset,&object) || !object ||
            object>UINTPTR_MAX-24 || !PHReadPointer(object+16,&pool) || !pool ||
            pool>UINTPTR_MAX-offset || pool+offset>UINTPTR_MAX-8192) return false;
        std::array<char,8192> text{}; size_t length=0; bool ended=false;
        while (length<text.size() && !ended) {
            size_t count=std::min(size_t(64),text.size()-length);
            if (!PHReadMemory(pool+offset+length,text.data()+length,count)) {
                count=1; if (!PHReadMemory(pool+offset+length,text.data()+length,count)) return false;
            }
            const void *end=std::memchr(text.data()+length,0,count);
            if (end) { length=static_cast<const char *>(end)-text.data(); ended=true; } else length+=count;
        }
        if (!ended) return false;
        mix(object); mix(pool); for (size_t i=0;i<length;++i) mix(uint8_t(text[i]));
        NSString *options=[[NSString alloc] initWithBytes:text.data() length:length encoding:NSASCIIStringEncoding];
        if (!options) return false;
        for (NSString *option in [options componentsSeparatedByString:@"|"]) {
            NSRange colon=[option rangeOfString:@":"];
            if (colon.location==NSNotFound || ![[[option substringToIndex:colon.location] lowercaseString] isEqual:@"regendn"]) continue;
            NSScanner *scanner=[NSScanner scannerWithString:[option substringFromIndex:colon.location+1]];
            long long value=0;
            if (![scanner scanLongLong:&value] || !scanner.isAtEnd || value<0 || value>100000) return false;
            rate=uint32_t(value); break;
        }
    }
    out.healRateKnown=true; out.healRate=rate; out.healRateSignature=signature; return true;
}
bool CollectFourSkills(const PHOrbSnapshot &state,PHOrbFourSkills &out) {
    out={}; ObservationTables tables{}; uint32_t key1=0,key2=0;
    const uintptr_t h=state.identity.header,save=h+PHSaveRVA;
    if (!state.automation.valid || state.multiplayer.kind!=PHOrbMultiplayerFour ||
        !ReadObservationTables(h,tables) || !PHReadU32(h+PHBattleKey1RVA,&key1) || !PHReadU32(h+PHBattleKey2RVA,&key2) ||
        !PHReadU32(save+PHOrbLeaderCatalogRecordsOffset,&out.catalogRecords) || out.catalogRecords<tables.catalogCount ||
        out.catalogRecords>0x20000 || tables.catalog>UINTPTR_MAX-size_t(out.catalogRecords)*PHBattleCatalogStride) return false;
    out.catalog=tables.catalog; out.skills=tables.skills; out.catalogCount=tables.catalogCount; out.skillCount=tables.skillCount;
    const bool effectsVerified=CheckFourConversionCode(h);
    if (effectsVerified) ReadFourHealRate(state,out); // Unknown rate disables healing, not conversion.
    for (unsigned slot=0;slot<PHOrbFourSkillSlots;++slot) {
        const auto &a=state.automation.members[slot]; auto &m=out.members[slot];
        const bool extra=slot==PHOrbFourExtraSlot;
        const uintptr_t address=state.identity.impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        uint32_t source=0,shadow=0; PHOrbLeaderReadDiagnostics d{};
        if (a.active!=(slot<PHOrbFourExtraSlot) || a.temporaryTurns ||
            !SmallProtected(address+PHBattleSourceSlotOffset,key1,key2,PHOrbFourExtraSlot,source) || source!=slot ||
            !PHReadPointer(address+PHBattleCardParamOffset,&m.parameter)) return false;
        m.catalogID=a.nativeCatalogIDs[0]; m.sourceSlot=uint8_t(source);
        const auto &c=state.leaderContext;
        if (extra) {
            if (!c.extraHelper || m.parameter!=c.parameters[1]) return false;
            if (!m.catalogID) {
                // Preserve the verified ID for diagnostics. No skill-state
                // evidence was published, so this source cannot be ready.
                m.catalogID=c.catalogIDs[1]; m.activeSkill=m.rootSkill=c.extraSkill;
                continue;
            }
            if (m.catalogID!=c.catalogIDs[1]) return false;
        } else if (!LeaderParameterMatches(tables.catalog,tables.catalogCount,out.catalogRecords,m.catalogID,m.parameter,d) ||
            (!slot && (m.catalogID!=c.catalogIDs[0] || m.parameter!=c.parameters[0]))) return false;
        if (!PHReadU32(address+PHBattleChargeShadowOffset,&shadow) || (shadow^0x68fb65ceu)!=a.charge) return false;
        if (a.assistCatalogID || a.sourceCatalogIDs[1]) {
            if (extra) continue;
            return false;
        }
        bool cooldownKnown=false;
        if (!PHReadU32(m.parameter+PHOrbLeaderExtraSkillOffset,&m.rootSkill) || (extra && m.rootSkill!=c.extraSkill)) return false;
        if (!m.rootSkill) continue; // A fixed leader without an active does not hide usable members.
        const uint32_t root=m.rootSkill;
        if (!ObservationSkill(tables,m.parameter,a.skillStage[0],a.skillLevel[0],m.rootSkill,m.activeSkill,m.cooldown,cooldownKnown)) {
            if (extra && m.rootSkill==root) continue;
            return false;
        }
        if (m.rootSkill!=root) return false;
        unsigned budget=32;
        m.known=effectsVerified && cooldownKnown && m.cooldown && m.rootSkill==m.activeSkill && !a.skillStage[0] &&
            FourEffects(tables,m.activeSkill,m,budget);
    }
    ObservationTables last{}; uint32_t last1=0,last2=0,records=0;
    if (!ReadObservationTables(h,last) || last.catalog!=out.catalog || last.skills!=out.skills ||
        last.catalogCount!=out.catalogCount || last.skillCount!=out.skillCount ||
        !PHReadU32(save+PHOrbLeaderCatalogRecordsOffset,&records) || records!=out.catalogRecords ||
        !PHReadU32(h+PHBattleKey1RVA,&last1) || last1!=key1 || !PHReadU32(h+PHBattleKey2RVA,&last2) || last2!=key2) return false;
    out.valid=true; return true;
}
bool ReadFourReceipt(PHOrbSnapshot &state) {
    auto &r=state.fourReceipt; r={}; const uintptr_t impl=state.identity.impl;
    if (!PHReadU32(impl+PHOrbEightReceiptSkillOffset,&r.skill) ||
        !PHReadU32(impl+PHOrbEightReceiptCatalogOffset,&r.catalogID) ||
        !PHReadU16(impl+PHOrbEightReceiptSlotOffset,&r.slot) ||
        !PHReadU8(impl+PHOrbSkillSelectedSourceOffset,&r.source)) return false;
    r.valid=r.skill && r.skill<state.fourSkills.skillCount && r.catalogID && r.catalogID<=INT32_MAX &&
        r.slot<PHOrbFourSkillSlots && r.source==0;
    return true;
}
