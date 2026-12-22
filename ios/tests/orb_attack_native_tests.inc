static void AttackNativeFixture() {
    HealingNativeFixture();
    for (const auto &g:AttackGuards) std::memcpy(reinterpret_cast<void *>(Header+g.rva),g.bytes,64);
    Protected(Impl+PHOrbAttackFixedOffset,0,0x766cfc6d);
    for (unsigned slot=0;slot<6;++slot) {
        const uintptr_t m=Impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        Put<uint8_t>(m+1285,0); Put<uint64_t>(m+1304,slot ? 100 : 1200);
    }
    const uintptr_t m=Impl+PHBattleMemberOffset;
    const uintptr_t row=Load<uintptr_t>(reinterpret_cast<uint8_t *>(m+PHBattleCardParamOffset));
    Put<uint8_t>(m+1286,9);
    const uint16_t ids[]={108,133,104,96,107,111,126,149,144};
    for (unsigned i=0;i<9;++i) Put<uint16_t>(row+748+2*i,ids[i]);
}
static void AttackNativeTests() {
    AttackNativeFixture(); auto engine=[FixtureSkillEngine new];
    auto state=CaptureAssist(engine); const auto original=state;
    const auto &r=state.assistRecovery.attackRoster; const auto &m=r.members[0];
    Check(PHOrbAttackRosterValid(r) && m.attribute[0]==1200 && m.attribute[1]==400 && m.attribute[2]==60 &&
        m.four==std::pow(2.2,2) && m.combo7==4 && m.combo14==9 && m.combo10==25 && m.combo15==100,
        "native ATK, sub/third fractions and effective plus awakenings retain each holder");
    const uintptr_t member=Impl+PHBattleMemberOffset;
    Put<uint64_t>(member+1336,999999); state=CaptureAssist(engine);
    Check(PHOrbSameAssistRecovery(&original.assistRecovery,&state.assistRecovery),
        "the HP field is not mistaken for ATK or included in its signature");
    Put<uint8_t>(member+1285,1);
    Protected(member+1304,1200,0x766cfc6d); Protected(member+1320,0,0x766cfc6d);
    Protected(member+1368,200,0x766cfc6d); Protected(member+1384,0,0x766cfc6d);
    state=CaptureAssist(engine);
    Check(state.assistRecovery.attackRoster.members[0].attribute[0]==1200,
        "protected 64-bit ATK uses +1304/+1320 with the proper stat selector");
    Protected(Impl+PHOrbAttackFixedOffset,300,0x766cfc6d); state=CaptureAssist(engine);
    Check(state.assistRecovery.attackRoster.members[0].attribute[0]==300 &&
        state.assistRecovery.attackRoster.members[0].attribute[1]==100,
        "native fixed ATK overrides the captured member value before attribute fractions");
    for (unsigned change=0;change<6;++change) {
        AttackNativeFixture(); engine=[FixtureSkillEngine new]; const auto before=CaptureAssist(engine);
        if (!change) Put<uint64_t>(member+1304,1201);
        if (change==1) Put<uint8_t>(Header+AttackGuards[0].rva,uint8_t(AttackGuards[0].bytes[0]^1));
        if (change==2) Put<uint8_t>(Impl+PHOrbObservationAwakeningGrantsOffset+4,96);
        if (change==3) Protected(member+PHOrbSkillBindOffset,1,0x6a875a8b);
        if (change==4) Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,3);
        if (change==5) Put<int8_t>(member+1288,4);
        state=CaptureAssist(engine);
        Check(!PHOrbSameAssistRecovery(&before.assistRecovery,&state.assistRecovery) &&
            ![engine stageCell:0 down:YES beginning:YES expected:&before frame:Frame() reason:nil] && !writes,
            "changed ATK, code, grants, binds or attributes revoke old output evidence before input");
        if (change==1 || change==2) Check(!state.assistRecovery.attackRoster.known,
            "unverified code or dynamic awakenings disables the optional baseline");
        if (change==3) Check(!state.assistRecovery.attackRoster.members[0].number,"bound members contribute no output");
        if (change==4) Check(state.assistRecovery.attackRoster.members[0].four==1,
            "awoken bind retains base ATK while removing awakening factors");
    }
    for (unsigned kind=0;kind<5;++kind) {
        AttackNativeFixture(); engine=[FixtureSkillEngine new];
        if (kind==0) SetSkillRecord(900,98,{4,200,100,8});
        if (kind==1) SetSkillRecord(900,166,{4,200,100,100,0,8});
        if (kind==2) SetSkillRecord(900,169,{4,200,25,100,8});
        if (kind==3) SetSkillRecord(900,165,{7,2,200,100,100,0,1});
        if (kind==4) SetSkillRecord(900,170,{7,2,200,25,100,1});
        state=CaptureAssist(engine); const auto &a=state.assistRecovery;
        Check(a.leaderGoalsKnown && a.leaderAttackScaleCount==2 && a.attackRoster.known &&
            a.leaderAttackScales[0].base==2 && a.leaderAttackScales[0].step==1 &&
            a.leaderAttackScales[0].minimum==(kind<3 ? 4 : 2) &&
            a.leaderAttackScales[0].maximum==(kind<3 ? 8 : 3),
            "native Combo/color ramp layouts preserve both leaders and the exact supported cap");
    }
    AttackNativeFixture(); engine=[FixtureSkillEngine new]; SetSkillRecord(900,166,{4,200,100,100,0,0});
    state=CaptureAssist(engine);
    Check(!state.assistRecovery.leaderGoalsKnown && !state.assistRecovery.leaderAttackScaleCount,
        "a zero Combo ramp cap is not promoted into a supported multiplier");
    for (bool rampFirst : {false,true}) {
        AttackNativeFixture(); engine=[FixtureSkillEngine new];
        SetSkillRecord(900,138,{901,902});
        SetSkillRecord(rampFirst ? 901 : 902,169,{4,200,25,100,8});
        SetSkillRecord(rampFirst ? 902 : 901,169,{4,200,25});
        state=CaptureAssist(engine);
        Check(state.assistRecovery.leaderGoalsKnown && !state.assistRecovery.leaderAttackScaleCount &&
            state.assistRecovery.attackRoster.known && !state.assistRecovery.attackRoster.scaleCount,
            "duplicate native ramp storage never combines a constant sibling with a scaling sibling");
    }
    Check(!writes && !canUseCalls && !readinessCalls && !skillStartCalls,"attack evidence never invokes native getters or actions");
    for (unsigned fault=0;fault<6;++fault) {
        AttackNativeFixture(); engine=[FixtureSkillEngine new];
        SetSkillRecord(900,169,{6,2000,25});
        for (unsigned slot=0;slot<6;++slot) {
            const uintptr_t address=Impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
            Put<uint8_t>(address+1286,0);
        }
        const uintptr_t provider=Impl+PHBattleMemberOffset+PHBattleMemberStride;
        const uintptr_t row=Load<uintptr_t>(reinterpret_cast<uint8_t *>(provider+PHBattleCardParamOffset));
        Put<uint8_t>(provider+1286,2);
        Put<uint16_t>(row+748,22); Put<uint16_t>(row+750,116);
        Put<uint8_t>(row+12,4); Put<int8_t>(row+204,-1); Put<int8_t>(row+216,-1);
        if (fault==1) Protected(provider+PHOrbSkillBindOffset,1,0x6a875a8b);
        if (fault==2) Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,3);
        if (fault==3) Put<uint8_t>(Impl+PHOrbObservationAwakeningGrantsOffset+4,116);
        if (fault==4) Protected(provider+PHOrbObservationAddedAwakeningsOffset,116,0x6a875a8b);
        if (fault==5) {
            const uintptr_t profile=Header+0x1900100;
            Put<uintptr_t>(provider+PHOrbObservationProfileOffset,profile);
            Put<uint32_t>(profile+16,116); Put<uint16_t>(provider+1296,120);
        }
        state=CaptureAssist(engine);
        if (fault==3) Check(!state.assistRecovery.attackRoster.known,
            "unsupported dynamic row grants disable the baseline rather than estimating their count");
        else Check(state.assistRecovery.attackRoster.known &&
            std::abs(state.assistRecovery.attackRoster.rowBonus[0]-(fault==1 || fault==2 ? 0 : fault>=4 ? 2.7 : 1.8))<1e-8,
            "row equivalents count once across the effective team, including a non-fire provider, with binds respected");
    }
}
