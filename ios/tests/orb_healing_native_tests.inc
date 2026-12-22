static void HealingNativeFixture() {
    AssistLeaderFixture();
    // HP encoding is shared with the ordinary native survival fixture.
    SetSurvivalHP(500,1000);
    for (const auto &g:HealingGuards) std::memcpy(reinterpret_cast<void *>(Header+g.rva),g.bytes,64);
    constexpr unsigned begin=PHOrbHealingEnvelopeBeginOffset;
    auto f=[](unsigned offset) { Put<float>(Impl+offset,1); };
    for (unsigned x:{0u,4176u,4312u,4332u}) f(begin+x);
    for (unsigned i=0;i<16;++i) f(begin+88+4*i);
    for (unsigned i=0;i<5;++i) f(begin+276+4*i);
    for (unsigned lane=0;lane<2;++lane) {
        for (unsigned i=0;i<5;++i) f(begin+376+20*lane+4*i);
        f(begin+484+8*lane);
        for (unsigned base:{624u,924u,1224u,1524u,1824u,2124u}) f(begin+base+16*lane);
        for (unsigned base:{2408u,3048u}) f(begin+base+16*lane+12);
        for (unsigned i=0;i<2;++i) f(begin+2440+304*lane+104+16*i);
        const unsigned leader=begin+3104+352*lane;
        Put<int16_t>(Impl+leader+40,100); Put<int16_t>(Impl+leader+78,100);
        Put<int16_t>(Impl+begin+3932+40*lane+28,100);
        for (unsigned offset:{228u,88u,36u,120u,276u,304u,332u}) f(leader+offset);
        f(begin+3932+40*lane+24); f(begin+4524+20*lane+8); f(begin+4212+16*lane+12); f(begin+4244+16*lane+8);
    }
    for (unsigned i=0;i<3;++i) f(begin+3804+28*i+12);
    const uintptr_t badge=Header+0x1a00000;
    Put<uintptr_t>(Header+PHSaveRVA+0xa0,badge); Put<uintptr_t>(Header+PHSaveRVA+0xb0,badge+360);
    Put<uint16_t>(Header+PHSaveRVA+0x24e8,1); Protected(badge,4,0x6a875a8b); Protected(badge+32,25,0x6a875a8b);
    Protected(Impl+PHOrbHealingFixedOffset,0,0x766cfc6d); Protected(Impl+PHOrbHealingBuffDurationOffset,0,0x6a875a8b); Put<uint16_t>(Impl+PHOrbHealingBuffDelayOffset,0);
    Protected(Impl+PHOrbHealingTeamRCVLowOffset,550,0x766cfc6d); Protected(Impl+PHOrbHealingTeamRCVHighOffset,0,0x766cfc6d);
    for (unsigned slot=0;slot<6;++slot) {
        const uintptr_t m=Impl+PHBattleMemberOffset+slot*PHBattleMemberStride;
        Put<uint8_t>(m+1285,0); Put<int64_t>(m+1368,slot ? 100 : 200);
    }
}
static void HealingNativeTests() {
    HealingNativeFixture(); FixtureSkillEngine *engine=[FixtureSkillEngine new];
    auto state=CaptureAssist(engine); const auto normal=state.assistRecovery.healing;
    Check(normal.known && normal.signature && normal.normal>0 && normal.four>normal.normal && !writes,
        "native RCV and effective owner heart-plus yield an optional read-only baseline");
    Check(state.assistRecovery.oneHeartHealLower==550 && state.assistRecovery.heartFloorSignature,
        "one-heart-group lower bound takes the smaller verified team and member RCV");
    const uintptr_t member=Impl+PHBattleMemberOffset;
    Put<uint8_t>(member+1285,1); Protected(member+1368,200,0x766cfc6d); Protected(member+1384,0,0x766cfc6d);
    state=CaptureAssist(engine);
    Check(state.assistRecovery.healing.known && state.assistRecovery.healing.normal==normal.normal &&
        state.assistRecovery.healing.four==normal.four,"protected and raw native 64-bit RCV decode identically");
    constexpr unsigned begin=PHOrbHealingEnvelopeBeginOffset;
    Protected(Impl+PHOrbHealingBuffDurationOffset,2,0x6a875a8b); Protected(Impl+PHOrbHealingBuffMultiplierOffset,UINT32_C(0x3f000000),0x6a875a8b);
    state=CaptureAssist(engine);
    Check(state.assistRecovery.healing.known && state.assistRecovery.healing.normal==normal.normal/2 &&
        !state.assistRecovery.oneHeartHealLower,
        "active recovery debuff scales both ordinary and owner-specific heart coefficients");
    HealingNativeFixture(); engine=[FixtureSkillEngine new];
    Put<uint16_t>(Impl+begin+4172,0); Put<float>(Impl+begin+4176,0);
    for (unsigned lane=0;lane<2;++lane) {
        Put<uint16_t>(Impl+begin+3104+352*lane+116,0); Put<float>(Impl+begin+3104+352*lane+120,0);
    }
    state=CaptureAssist(engine);
    Check(state.assistRecovery.healing.known && state.assistRecovery.healing.normal==normal.normal &&
        state.assistRecovery.healing.four==normal.four,
        "zero factors with inactive native descriptors leave the optional healing baseline available");
    for (unsigned fault=0;fault<9;++fault) {
        HealingNativeFixture(); engine=[FixtureSkillEngine new]; const auto before=CaptureAssist(engine);
        if (!fault) Put<float>(Impl+begin,.5f);
        if (fault==1) Put<float>(Impl+begin+4332,.5f);
        if (fault==2) SetSkillRecord(902,193,{3,100,200,0});
        if (fault==3) Put<uint8_t>(Impl+PHOrbObservationAwakeningGrantsOffset+4,29);
        if (fault==4) Put<uint8_t>(Header+HealingGuards[0].rva,0);
        if (fault==5) Protected(Header+0x1a00000+32,UINT32_MAX,0x6a875a8b);
        if (fault==6) Put<int64_t>(member+1368,-1);
        if (fault==7) { Put<uint16_t>(Impl+begin+4172,1); Put<float>(Impl+begin+4176,0); }
        if (fault==8) { Put<uint16_t>(Impl+begin+3104+116,1); Put<float>(Impl+begin+3104+120,0); }
        state=CaptureAssist(engine);
        Check(state.assistRecovery.valid && !state.assistRecovery.healing.known &&
            !PHOrbSameAssistRecovery(&before.assistRecovery,&state.assistRecovery),
            "unmodelled reductions, conditional leaders, dynamic grants and corrupt sources disable estimates and revoke prior evidence");
        Check(state.assistRecovery.oneHeartHealLower==(fault==2 ? 550u : 0u),
            "positive conditional RCV preserves only the base floor, while unverified reductions remove it");
        Check(![engine stageCell:0 down:YES beginning:YES expected:&before frame:Frame() reason:nil] && !writes,
            "optional healing source changes still fail the last native input boundary");
    }
    for (unsigned fault=0;fault<6;++fault) {
        HealingNativeFixture(); engine=[FixtureSkillEngine new];
        if (!fault) Protected(Impl+PHOrbHealingTeamRCVLowOffset,800,0x766cfc6d);
        if (fault==1) Protected(Impl+PHOrbHealingTeamRCVHighOffset,1,0x766cfc6d);
        if (fault==2) Put<int32_t>(Impl+PHOrbHealingTeamRCVAdjustOffset,-1);
        if (fault==3) Put<int64_t>(member+1368,INT32_MAX);
        if (fault==4) Put<float>(Impl+begin+3104+332,3);
        if (fault==5) {
            const auto token=Load<uintptr_t>(reinterpret_cast<const uint8_t *>(Impl+PHOrbTableOffset));
            Put<float>(token+8,-1);
        }
        state=CaptureAssist(engine);
        Check(state.assistRecovery.oneHeartHealLower==(fault ? 0u : 700u),
            "member RCV caps the floor, while large values, reductions or weakened orbs revoke heal credit");
    }
    // The same profile pointer supplies leader providers, heart/output
    // awakenings and latents. A read between those consumers must not hide
    // the disappearing profile from the second whole capture.
    HealingNativeFixture(); engine=[FixtureSkillEngine new]; state=CaptureAssist(engine);
    observationMutation=6;
    Check(![engine readAssistRecovery:&state frame:Frame() reason:nil] && !state.assistRecovery.valid &&
        !observationMutation && !writes,"shared leader/healing/latent source rejects a mid-capture profile replacement");
    for (unsigned scenario=0;scenario<6;++scenario) {
        HealingNativeFixture(); engine=[FixtureSkillEngine new];
        const uintptr_t row=Load<uintptr_t>(reinterpret_cast<uint8_t *>(member+PHBattleCardParamOffset));
        Put<uint8_t>(member+1286,5); Put<uint16_t>(row+754,96); Put<uint16_t>(row+756,150);
        if (scenario==1) Protected(member+PHOrbSkillBindOffset,1,0x6a875a8b);
        if (scenario==2) Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,3);
        if (scenario==3) Put<uint8_t>(SurvivalDungeon+33,4);
        if (scenario==4) Put<uint8_t>(Impl+PHOrbObservationAwakeningGrantsOffset+4,96);
        if (scenario==5) { Put<int8_t>(member+1287,3); Put<int8_t>(member+1288,-1); }
        state=CaptureAssist(engine); const auto &e=state.assistRecovery;
        if (!scenario) Check(e.attackAwakeningsKnown && e.attackFour[0]==2 && e.attackFour[1]==2 &&
            e.attackFour[2]==2 && e.attackColumn[1]==1 && !e.attackColumn[0],
            "TPA+ weights every current attack attribute while water-column applies only to water");
        else if (scenario<=3) Check(e.attackAwakeningsKnown && !e.attackFour[0] && !e.attackColumn[1],
            "bind, awoken bind and dungeon suppression remove optional output providers");
        else if (scenario==4) Check(!e.attackAwakeningsKnown && !e.healing.known,
            "unmodelled dynamic grants retain original planning instead of claiming complete awakening weights");
        else Check(e.attackAwakeningsKnown && !e.attackFour[0] && !e.attackFour[1] && e.attackFour[3]==2 &&
            !e.attackColumn[1],"current attribute overrides govern optional output weights");
        Check(!writes && !canUseCalls && !readinessCalls && !skillStartCalls,"optional weights invoke no native getters or actions");
    }
}
