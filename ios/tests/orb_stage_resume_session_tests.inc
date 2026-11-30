// Real OrbSession coverage: stopped temporary Stage profile, common-settings
// reload, manual turn, then an explicit resume with no opening replay.
static void StageBattleResumeTests() {
    for (unsigned scenario=0;scenario<16;++scenario) {
        auto *engine=[FakeOrbEngine new]; auto *session=[[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *guide=PHStageGuideProfile(NO), *library=PHOrbDefaultProfiles();
        Check([session configureProfiles:library],"resume fixture preserves an ordinary saved library");
        const uint32_t skills[]={56814,38610,56842,654,56827,56827};
        for (unsigned slot=0;slot<6;++slot) {
            auto &m=engine->live.automation.members[slot];
            m.number=[guide[@"team"][slot] unsignedIntValue];
            Check(PHBattleCatalogIDForNumber(m.number,&m.sourceCatalogIDs[0]),"resume fixture binds actual body sources");
            engine->chosenSource[slot]=PHOrbSkillBody; engine->chosenSkill[slot]=skills[slot];
        }
        engine->stageEvolvedSkill[2]=56846; engine->stageSkillConsumes=YES;
        auto state=engine->live; NSString *reason=nil;
        Check([session startStageBattle:&state frame:Frame() profile:guide skillsOnly:NO reason:&reason],
            "resume fixture starts a scoped Stage profile");
        now=NSProcessInfo.processInfo.systemUptime;
        // Stop after opening plus first supply, before planning or dragging.
        for (unsigned tick=0;tick<350 && [session stageAutomatic] &&
            !([session.snapshot[@"phase"] isEqual:@"autoWaiting"] && engine->skillOrder.size()==3);++tick)
            Tick(session,engine,Frame());
        Check(engine->skillOrder==std::vector<NSUInteger>({2,0,4}) && !engine->stages &&
            [session.snapshot[@"opening"][@"completed"] unsignedIntValue]==1,
            "opening and first light-supply cycle are acknowledged before the stop");
        [session queueStop:@"recorded spinner search stopped"];
        Check([session configureSettings:@{@"quality":@"balanced",@"mode":@"combo",@"goals":@[],@"rules":@[]}],
            "idle common-settings reload is accepted without replacing Stage history");
        PHBattleIdentity otherEntry=state.identity; ++otherEntry.entryHash[0];
        Check([session.snapshot[@"phase"] isEqual:@"stopped"] && [session.snapshot[@"message"] containsString:@"recorded spinner search stopped"] &&
            [[session stageStopReasonForEntry:&state.identity] isEqual:session.snapshot[@"message"]] && ![session stageStopReasonForEntry:&otherEntry],
            "settings reload keeps the exact stopped cause without attributing it to another entry");
        engine->live.phase=3; engine->live.moves=2; engine->live.settled=false;
        Tick(session,engine,Frame(),0.2);
        engine->live.phase=2; engine->live.moves=0; engine->live.wave=4; engine->live.settled=true;
        Tick(session,engine,Frame(),0.2);
        Check(![session stageAutomatic] && !engine->stages && engine->skillOrder.size()==3 &&
            [session.snapshot[@"ruleTiming"][@"observedTurn"] unsignedIntValue]==2,
            "manual resolve and next floor update timing while stopped, without creating action intent");
        PHBattleFrame frame=Frame(); NSDictionary *requested=guide;
        if (scenario==1) ++engine->live.identity.entryHash[0];
        if (scenario==2) ++frame.epoch;
        if (scenario==3) ++engine->live.inputManager;
        if (scenario==4) ++engine->live.automation.members[0].sourceCatalogIDs[0];
        if (scenario==5) ++engine->live.automation.members[0].number;
        if (scenario==6) [[session valueForKey:@"openingLog"] removeAllObjects];
        if (scenario==7) [session setValue:@0 forKey:@"openingStep"];
        if (scenario==8) engine->live.automation.busy=true;
        if (scenario==9) engine->live.input.rawActiveMask=1;
        if (scenario==10) engine->live.phase=28;
        if (scenario==11) engine->live.identity.multiplayer=1;
        if (scenario==12) { NSMutableDictionary *changed=[guide mutableCopy]; changed[@"name"]=@"Changed guide"; requested=changed; }
        if (scenario==14) { engine->live.automation.members[0].temporaryTurns=1; engine->live.automation.members[0].temporaryID=500; }
        if (scenario==15) engine->live.wave=3;
        state=engine->live;
        const bool ready=scenario==0 || scenario==13;
        Check([session canResumeStageBattle:&state frame:frame profile:requested skillsOnly:NO reason:&reason]==ready,
            "resume requires exact entry, source, strategy, receipt, wave and local input context");
        if (scenario==13) engine->failRead=YES; // Fresh read fails after the preview accepted.
        const bool resumed=[session resumeStageBattle:&state frame:frame profile:requested skillsOnly:NO reason:&reason];
        Check(resumed==(scenario==0) && !engine->stages && engine->skillOrder.size()==3,
            "explicit resume rechecks live context and only binds; it does not cast or drag inline");
        Check([[session valueForKey:@"profileLibrary"] isEqual:library],"resume never saves the temporary guide in the profile library");
        if (resumed) {
            Check([session.snapshot[@"ruleTiming"][@"observedTurn"] unsignedIntValue]==2 &&
                [session.snapshot[@"opening"][@"completed"] unsignedIntValue]==1 &&
                [[session valueForKey:@"stageLightQuick"] boolValue],
                "resume retains observed turn/opening progress and reinstates Stage quick-search scope");
            now=NSProcessInfo.processInfo.systemUptime;
            for (unsigned tick=0;tick<200 && engine->skillOrder.size()==3 && [session stageAutomatic];++tick)
                Tick(session,engine,Frame());
            Check(engine->skillOrder==std::vector<NSUInteger>({2,0,4,5}) && !engine->stages,
                "next floor advances to the second light supplier without replaying the opening or resetting rotation");
            for (unsigned tick=0;tick<80 && engine->skillFrames;++tick) Tick(session,engine,Frame());
            [session queueStop:@"second explicit stop"];
            for (unsigned tick=0;tick<3;++tick) Tick(session,engine,Frame(),0.2);
            state=engine->live;
            Check([session canResumeStageBattle:&state frame:Frame() profile:guide skillsOnly:NO reason:&reason],
                "another stop keeps the same completed opening available for an explicit resume");
        }
        [session queueStop:@"end resume regression"]; engine->failRead=NO;
        for (unsigned tick=0;tick<3;++tick) Tick(session,engine,Frame(),0.2);
    }
    std::puts("Stage resume OrbSession cases exercised: 16 opening, manual-turn, rotation, identity and explicit-resume scenarios");
}
