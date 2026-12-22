static void MasterNativeTests() {
    // Effective counts reuse the production base/equip/super/sync reader.
    // A selected 142 is never rewritten into 141 on behalf of a template.
    for (unsigned source=0;source<5;++source) {
        AttackNativeFixture(); auto engine=[FixtureSkillEngine new];
        const uintptr_t member=Impl+PHBattleMemberOffset;
        const uintptr_t row=Load<uintptr_t>(reinterpret_cast<uint8_t *>(member+PHBattleCardParamOffset));
        Put<uint8_t>(member+1286,1); Put<uint16_t>(row+748,source==4 ? 142 : 141);
        if (source==1) Protected(member+PHOrbSkillBindOffset,1,0x6a875a8b);
        if (source==2) Put<uint16_t>(Impl+PHBattleAwakeningStateOffset,3);
        if (source==3) Put<uint8_t>(member,0);
        auto state=CaptureAssist(engine);
        Check(state.assistRecovery.attackRoster.known &&
            state.assistRecovery.attackRoster.members[0].masterRainbow==(source==0 ? 1 : 0),
            "141 uses actual effective holders; bind, awoken bind, inactivity and 142 cannot supply it");
    }
    for (unsigned source=0;source<3;++source) {
        AttackNativeFixture(); auto engine=[FixtureSkillEngine new];
        const uintptr_t member=Impl+PHBattleMemberOffset;
        const uintptr_t row=Load<uintptr_t>(reinterpret_cast<uint8_t *>(member+PHBattleCardParamOffset));
        Put<uint8_t>(member+1286,1); Put<uint16_t>(row+748,141);
        if (!source) Protected(member+PHOrbObservationAddedAwakeningsOffset,141,0x6a875a8b);
        if (source==1) {
            const uintptr_t profile=Header+0x1900100;
            Put<uintptr_t>(member+PHOrbObservationProfileOffset,profile);
            Put<uint32_t>(profile+16,141); Put<uint16_t>(member+1296,120);
        }
        if (source==2) Put<uint8_t>(Impl+PHOrbObservationAwakeningGrantsOffset+4,141);
        auto state=CaptureAssist(engine);
        Check(source==2 ? !state.assistRecovery.attackRoster.known :
            state.assistRecovery.attackRoster.known && state.assistRecovery.attackRoster.members[0].masterRainbow==2,
            "effective added/super 141 counts stack; unsupported dynamic grants do not invent output evidence");
    }
    AttackNativeFixture();
    for (const auto &g:MasterGuards) std::memcpy(reinterpret_cast<void *>(Header+g.rva),g.bytes,64);
    PHOrbSnapshot state{}; state.identity.header=Header; state.identity.impl=Impl;
    state.phase=2; state.fps=60; state.remainingFrames=600;
    Put<int16_t>(Impl+603020,600); Put<int16_t>(Impl+603022,0); Put<int16_t>(Impl+603024,600);
    Put<int16_t>(Impl+603030,999); Put<int16_t>(Impl+603032,300);
    Put<int16_t>(Impl+PHOrbMasterSpecialOffset,0); Put<uint8_t>(Impl+600476,0); Put<uint32_t>(Impl+600632,0);
    Check(ReadMasterClock(state) && !state.masterClock.elapsedFrames && state.masterClock.limitFrames==300,
        "before-touch planning ignores the previous finalized elapsed value");
    state.dragged=123; Put<uint8_t>(Impl+600476,1);
    state.remainingFrames=480; Put<int16_t>(Impl+603024,480);
    Check(ReadMasterClock(state) && state.masterClock.elapsedFrames==120,
        "held gesture reads the native HUD clock rather than stale finalized time");
    Put<int16_t>(Impl+603022,-10);
    Check(ReadMasterClock(state) && state.masterClock.elapsedFrames==180,"signed time modifiers follow native rounding");
    Put<int16_t>(Impl+603032,180);
    Check(ReadMasterClock(state) && state.masterClock.limitFrames==180,"short native master limits are not replaced by five seconds");
    state.phase=3; Put<int16_t>(Impl+603030,179);
    Check(ReadMasterClock(state) && state.masterClock.finalized && state.masterClock.elapsedFrames==179,
        "resolution metadata labels finalized native elapsed separately");
    state.phase=2;
    for (unsigned fault=0;fault<6;++fault) {
        Put<int16_t>(Impl+603032,180); Put<int16_t>(Impl+PHOrbMasterSpecialOffset,0); Put<uint32_t>(Impl+600632,0);
        Put<uint8_t>(Impl+600476,1); state.fps=60;
        if (!fault) Put<int16_t>(Impl+603032,-1);
        if (fault==1) Put<int16_t>(Impl+603032,301);
        if (fault==2) Put<int16_t>(Impl+PHOrbMasterSpecialOffset,1);
        if (fault==3) Put<uint32_t>(Impl+600632,525190);
        if (fault==4) Put<uint8_t>(Impl+600476,0);
        if (fault==5) state.fps=0;
        Check(!ReadMasterClock(state) && !state.masterClock.known,"unverified operation clocks remove optional timing evidence");
    }
    state.fps=60; Put<uint8_t>(Impl+600476,1);
    for (const auto &g:MasterGuards) {
        Put<uint8_t>(Header+g.rva,uint8_t(g.bytes[0]^1));
        Check(!ReadMasterClock(state) && !state.masterClock.known,"every master consumer guard is required");
        Put<uint8_t>(Header+g.rva,g.bytes[0]);
    }
    Check(!writes && !canUseCalls && !readinessCalls && !skillStartCalls,"master-clock evidence never invokes or edits the game");
}
