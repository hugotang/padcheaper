#import "PHStageTeams.h"
// Exercise the real OrbSession bridge separately from the outer fake driver.
static void StageBattleStartTests() {
    FakeOrbEngine *engine=[FakeOrbEngine new];
    PHOrbSession *session=[[PHOrbSession alloc] initWithEngine:engine];
    PHBattleFrame frame=Frame(); NSString *reason=nil;
    PHOrbSnapshot state=engine->live;
    Check(![session startStageBattle:&state frame:frame reason:&reason] && ![session stageAutomatic],
        "stage bridge rejects the empty generic profile");
    NSDictionary *profile=@{@"id":@"stage",@"name":@"Stage bridge",@"team":@[@100,@101,@102,@103,@104,@105],
        @"dungeon":@(state.identity.dungeon),@"floor":@(state.identity.floor),
        @"settings":PHOrbCanonicalSettings(@{@"quality":@"balanced",@"mode":@"combo",@"goals":@[]})};
    NSDictionary *library=@{@"schema":@1,@"selected":@"stage",@"autoSelect":@NO,@"profiles":@[profile]};
    Check([session configureProfiles:library],"stage bridge installs a real profile");
    engine->live.automation.members[2].number=999;
    Check(![session startStageBattle:&state frame:frame reason:&reason],"stage bridge rejects actual member mismatch");
    engine->live=state;
    PHBattleFrame changedFrame=frame; ++changedFrame.epoch;
    Check(![session startStageBattle:&state frame:changedFrame reason:&reason],"stage bridge validates current account epoch");
    engine->live.automation.busy=true;
    Check(![session startStageBattle:&state frame:frame reason:&reason],"stage bridge waits for native skill animation");
    engine->live=state;
    Check([session startStageBattle:&state frame:frame reason:&reason] && [session stageAutomatic],
        "matching stage strategy starts existing single-player Auto");
    Check(![session startStageBattle:&state frame:frame reason:&reason],"stage bridge rejects a duplicate start");
    [session queueStop:@"test stop"];
    engine->live.identity.entryHash[0]^=1;
    Check(![session startStageBattle:&state frame:frame reason:&reason],"stage bridge rechecks exact native entry");
    engine->live=state; engine->live.identity.entryMode=7; engine->live.identity.multiplayer=1;
    state=engine->live;
    Check(![session startStageBattle:&state frame:frame reason:&reason],"stage bridge never starts multiplayer Auto");

    for (bool mismatch : {false,true}) {
        engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
        engine->live.identity.entryMode=1;
        NSMutableDictionary *current=[profile mutableCopy]; current[@"id"]=@"special-current"; current[@"dungeon"]=current[@"floor"]=@0;
        NSMutableDictionary *alternative=[profile mutableCopy]; alternative[@"team"]=@[@0,@0,@0,@0,@0,@0];
        NSDictionary *automaticLibrary=@{@"schema":@1,@"selected":current[@"id"],@"autoSelect":@YES,@"profiles":@[alternative,current]};
        Check([session configureProfiles:automaticLibrary],"install a saved more-specific alternative beside the selected Special strategy");
        if (mismatch) engine->live.automation.members[2].number=999;
        state=engine->live;
        Check([PHOrbResolveProfile(automaticLibrary,&state)[@"profile"][@"id"] isEqual:alternative[@"id"]],
            "ordinary auto-selection would choose the other plan on both boards");
        const BOOL started=[session startStageBattle:&state frame:frame selectedProfile:current reason:&reason];
        Check(started==!mismatch && [session stageAutomatic]==started && [[session valueForKey:@"profileLibrary"] isEqual:automaticLibrary] &&
            (!started || [[session snapshot][@"activeProfile"][@"id"] isEqual:@"special-current"]),
            "fresh Special team binding ignores automatic reselection without changing the saved library or falling back on mismatch");
        [session queueStop:@"end Special"];
    }
    for (bool wrongSource : {false,true}) {
        FixedTestEngine *fixed=[FixedTestEngine new]; NSDictionary *selected=FixedSessionProfile(fixed);
        session=[[PHOrbSession alloc] initWithEngine:fixed]; fixed->live.identity.entryMode=1;
        if (wrongSource) ++fixed->live.automation.members[1].sourceCatalogIDs[0];
        state=fixed->live;
        Check([session startStageBattle:&state frame:frame selectedProfile:selected reason:&reason]==!wrongSource,
            "Special fixed-team strategy requires its actual native member sources");
        [session queueStop:@"end Special fixed"];
    }
    {
        // Re-enter the same dungeon/subfloor through the real Special bridge.
        // A fresh entry resets opening receipts even when native pointers and
        // the selected strategy are unchanged.
        engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
        engine->live.identity.entryMode=1;
        NSDictionary *light=PHStageGuideProfile(NO);
        const uint32_t skillIDs[]={56814,38610,56842,654,56827,56827};
        for (unsigned slot=0;slot<6;++slot) {
            engine->live.automation.members[slot].number=[light[@"team"][slot] unsignedIntValue];
            engine->chosenSource[slot]=PHOrbSkillBody; engine->chosenSkill[slot]=skillIDs[slot];
        }
        engine->stageEvolvedSkill[2]=56846;
        const PHOrbSnapshot initial=engine->live;
        for (unsigned run=0;run<2;++run) {
            engine->live=initial; engine->live.identity.entryHash[0]=uint8_t(run+1); engine->chosenSkill[2]=56842;
            state=engine->live;
            Check([session startStageBattle:&state frame:frame selectedProfile:light reason:&reason] &&
                ![[session snapshot][@"opening"][@"completed"] unsignedIntValue],
                "a new Special entry in the same subfloor begins with no prior opening receipt");
            now=NSProcessInfo.processInfo.systemUptime;
            for (unsigned tick=0;tick<200 && [session stageAutomatic] &&
                ![[session snapshot][@"opening"][@"completed"] unsignedIntValue];++tick) Tick(session,engine,frame);
            Check(engine->skillOrder.size()==run+1 && engine->skillOrder.back()==2 &&
                [[session snapshot][@"opening"][@"completed"] unsignedIntValue]==1 && !engine->stages,
                "each independent Special run performs and confirms its own opening exactly once");
            [session queueStop:@"between repeat entries"];
        }
    }

    // The ordinary automation read has no dedicated assist-void evidence.
    // Use the same full-plan fixture as ordinary Auto and require the bridge
    // to obtain fresh retained-source evidence before deciding compatibility.
    for (unsigned scenario=0;scenario<4;++scenario) {
        engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
        NSMutableDictionary *plan=[PlanSessionProfile() mutableCopy];
        plan[@"settings"]=PHOrbCanonicalSettings(AssistSettings(YES));
        for (unsigned slot=0;slot<6;++slot) {
            auto &member=engine->live.automation.members[slot];
            member.number=[plan[@"team"][slot] unsignedIntValue];
            PHBattleCatalogIDForNumber([plan[@"formation"][@"slots"][slot][@"assist"][@"id"] unsignedIntValue],&member.assistCatalogID);
            member.sourceCatalogIDs[1]=member.assistCatalogID; member.assistState=172;
        }
        engine->live.automation.members[0].assistCatalogID=0;
        engine->live.assistRecovery={}; engine->live.assistRecovery.valid=true; engine->live.assistRecovery.turns=3;
        if (scenario==2) engine->failAssist=YES;
        if (scenario==3) ++engine->live.automation.members[0].sourceCatalogIDs[1];
        NSDictionary *plans=@{@"schema":@1,@"selected":plan[@"id"],@"autoSelect":@(scenario==1),@"profiles":@[plan]};
        Check([session configureProfiles:plans],"stage retained-weapon fixture uses a real full plan");
        state=engine->live;
        Check(![PHOrbResolveProfile(plans,&state)[@"ok"] boolValue],
            "raw team read alone cannot prove a missing weapon was temporarily voided");
        const bool started=[session startStageBattle:&state frame:frame reason:&reason];
        Check(started==(scenario<2) && [session stageAutomatic]==started && engine->assistReads==1,
            "selected and auto-matched stage plans bind only after fresh exact retained-weapon evidence");
        Check(!engine->stages && engine->skillOrder.empty(),"stage binding cannot cast or drag before team evidence is accepted");
        [session queueStop:@"end stage retained-weapon fixture"];
    }
    for (unsigned scenario=0;scenario<7;++scenario) {
        engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *guide=PHStageGuideProfile(YES);
        Check(PHOrbProfilesValid(@{@"schema":@1,@"selected":guide[@"id"],@"autoSelect":@NO,@"profiles":@[guide]}),
            "built-in breath recipe is a complete valid profile");
        Check([session configureProfiles:library],"ordinary saved selection is installed before scoped Stage start");
        for (unsigned slot=0;slot<6;++slot) {
            engine->live.automation.members[slot].number=4070;
            engine->chosenSource[slot]=PHOrbSkillBody; engine->chosenSkill[slot]=9533;
        }
        engine->stageSkillConsumes=scenario<5;
        engine->stageSkillWaveAdvance=(scenario==1 || scenario==5) ? 0 : scenario==2 ? 2 : 1;
        engine->failSkillAck=scenario==3;
        if (scenario==4) for (unsigned slot=0;slot<6;++slot) engine->unavailableSkills[slot]=YES;
        state=engine->live;
        Check([session startStageBattle:&state frame:frame profile:guide skillsOnly:YES reason:&reason],
            "scoped Stage full plan binds without changing saved profile selection");
        Check([[session valueForKey:@"profileLibrary"] isEqual:library] &&
            [[session snapshot][@"activeProfile"][@"id"] isEqual:guide[@"id"]],
            "active Stage profile and saved ordinary library are independent");
        now=NSProcessInfo.processInfo.systemUptime;
        for (unsigned tick=0;tick<900 && [session stageAutomatic];++tick) Tick(session,engine,frame);
        Check(![session stageAutomatic] && !engine->stages && !engine->live.moves,
            "skill-only Stage run never falls through to a puzzle after failure or exhausted native-ready skills");
        if (!scenario || scenario==6) Check(engine->skillOrder==std::vector<NSUInteger>({0,1,2,3,4,5}) && engine->live.wave==6,
            "each acknowledged skill clear rotates once to a fresh next-wave source without replay");
        else if (scenario==1 || scenario==5) Check(engine->skillOrder==std::vector<NSUInteger>({0,1,2,3,4,5}) && !engine->live.wave,
            "same-floor confirmed breaths use each body once then stop even if native cooldowns stay ready");
        else Check(engine->skillOrder.size()==(scenario==4 ? 0u : 1u),
            "skipped wave, missing use receipt and unavailable skills stop before another cast");
        Check([[session valueForKey:@"profileLibrary"] isEqual:library],"Stop retains the unchanged ordinary profile library");
    }
    // Replay the supplied Stage 2-10-5 / 3-1-5 traces: four clears, then a confirmed
    // fifth cast on B5 with the sixth body still at native CD6. Source/receipt
    // faults after that cast must never grant authority to the remaining body.
    for (unsigned scenario=0;scenario<16;++scenario) {
        engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
        engine->live.identity.dungeon=scenario%2 ? 3120 : 3119; engine->live.identity.floor=5;
        for (unsigned slot=0;slot<6;++slot) {
            engine->live.automation.members[slot].number=4070;
            engine->live.automation.members[slot].charge=6; engine->minimumSkillCharge[slot]=6;
            engine->chosenSource[slot]=PHOrbSkillBody; engine->chosenSkill[slot]=9533;
        }
        engine->stageSkillConsumes=YES; engine->stageSkillWaveSequence={1,2,3,4,4,5};
        if (scenario==12) engine->stageSkillWaveSequence[4]=3;
        state=engine->live;
        Check([session startStageBattle:&state frame:frame profile:PHStageGuideProfile(YES) skillsOnly:YES reason:&reason],
            "recorded Stage B5 remainder binds the complete guide");
        now=NSProcessInfo.processInfo.systemUptime;
        BOOL changed=NO; unsigned heldTicks=0;
        for (unsigned tick=0;tick<900;++tick) {
            Tick(session,engine,frame);
            if (!changed && engine->skillOrder.size()==5 && engine->skillFrames &&
                (scenario==1 || scenario==3)) {
                changed=YES;
                if (scenario==1) engine->failSkillAck=YES;
                else [session queueStop:@"manual Stop during fifth breath"];
            }
            if (!changed && engine->skillOrder.size()==5 && !engine->skillFrames && engine->live.phase==2 && scenario!=13) {
                changed=YES;
                if (scenario==2) engine->live.automation.members[5].charge=5;
                if (scenario==4) engine->live.identity.entryHash[0]^=1;
                if (scenario==5) engine->live.automation.members[5].number=999;
                if (scenario==6) {
                    engine->live.input.rawFlags=1;
                    engine->live.input.rawActiveMask=1; // Native decoder marks a began/held slot active.
                }
                if (scenario==7) engine->live.automation.busy=true;
                if (scenario==8) engine->live.boardTransition=true;
                if (scenario==9) {
                    engine->live.automation.window=false;
                    engine->live.automation.windowBlocks=PHOrbSkillWindowInput;
                }
                if (scenario==10) engine->chosenSkill[5]=999;
                if (scenario==11) ++engine->live.automation.skillUses;
                if (scenario==14) engine->live.ordinary=false;
                if (scenario==15) engine->live.phase=29;
            }
            if (scenario==13 && !changed && engine->skillOrder.size()==5 &&
                [[session snapshot][@"phase"] isEqual:@"skillArming"]) {
                // A fresh arming snapshot does not authorize a later frame
                // whose bound input owner has already changed.
                changed=YES; ++engine->live.inputManager;
            }
            if (changed && scenario>=7 && scenario<=9 && heldTicks<20) {
                Check(engine->skillOrder.size()==5 && [session stageAutomatic],
                    "follow-up breath waits through busy, board transition and transient closed window");
                if (++heldTicks==20) {
                    engine->live.automation.busy=false; engine->live.boardTransition=false;
                    engine->live.automation.window=true; engine->live.automation.windowBlocks=0;
                }
            }
            if (changed && ![session stageAutomatic] && !engine->skillFrames) break;
        }
        const bool follows=scenario==0 || (scenario>=7 && scenario<=9);
        const bool expectedOrder=engine->skillOrder==(follows ? std::vector<NSUInteger>({0,1,2,3,4,5}) :
            std::vector<NSUInteger>({0,1,2,3,4}));
        std::printf("Stage B5 case %u: expected=%u actual=%lu order=%s message=%s\n",scenario,follows ? 6u : 5u,
            (unsigned long)engine->skillOrder.size(),expectedOrder ? "matched" : "MISMATCH",
            [[session snapshot][@"message"] UTF8String]);
        Check(changed && ![session stageAutomatic] && !engine->stages && !engine->live.moves,
            "recorded remainder completes or stops without any orb gesture");
        Check(expectedOrder,
            "sixth breath requires a confirmed fifth receipt and fresh valid native source/window");
        if (follows) {
            NSArray *history=[session snapshot][@"skillUseHistory"];
            Check(history.count==6 && [history[4][@"before"][@"wave"] unsignedIntValue]==4 &&
                [history[4][@"after"][@"wave"] unsignedIntValue]==4 &&
                [history[5][@"before"][@"wave"] unsignedIntValue]==4 &&
                [history[5][@"after"][@"wave"] unsignedIntValue]==5,
                "B5 sixth-skill continuation records the same-floor receipt then its confirmed clear");
            Check([[session snapshot][@"ruleTiming"][@"observedTurn"] unsignedIntValue]==1,
                "skill-only follow-up never invents an orb turn");
        }
    }
    std::printf("Stage breath follow-up regressions exercised: recorded B5, receipts, bounded sources, window and cancellation\n");
    for (BOOL missingReceipt : {NO,YES}) {
        engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *light=PHStageGuideProfile(NO);
        const uint32_t skillIDs[]={56814,38610,56842,654,56827,56827};
        for (unsigned slot=0;slot<6;++slot) {
            engine->live.automation.members[slot].number=[light[@"team"][slot] unsignedIntValue];
            engine->chosenSource[slot]=PHOrbSkillBody; engine->chosenSkill[slot]=skillIDs[slot];
        }
        engine->stageEvolvedSkill[2]=56846; engine->failSkillAck=missingReceipt; state=engine->live;
        Check([session startStageBattle:&state frame:frame profile:light skillsOnly:NO reason:&reason],
            "light guide full formation binds its explicit native opening");
        now=NSProcessInfo.processInfo.systemUptime;
        for (unsigned tick=0;tick<200 && [session stageAutomatic] &&
            ![[session snapshot][@"opening"][@"completed"] unsignedIntValue];++tick) Tick(session,engine,frame);
        Check(engine->skillOrder==std::vector<NSUInteger>({2}) && !engine->stages &&
            [[session snapshot][@"opening"][@"completed"] unsignedIntValue]==(missingReceipt ? 0u : 1u) &&
            [session stageAutomatic]==!missingReceipt,
            "Kikoru opening evolution must receive a real use-count acknowledgement before the loop or puzzle");
        [session queueStop:@"end light opening case"];
    }
    engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
    Check([session configureProfiles:library],"saved profile survives rejected scoped profile start");
    state=engine->live;
    Check(![session startStageBattle:&state frame:frame profile:PHStageGuideProfile(NO) skillsOnly:NO reason:&reason] &&
        [[session valueForKey:@"profileLibrary"] isEqual:library],"failed guide binding restores saved library in every path");
    Check([session startStageBattle:&state frame:frame reason:&reason] &&
        [[session snapshot][@"activeProfile"][@"id"] isEqual:@"stage"],
        "ordinary Stage bridge still selects the saved profile after a scoped failure");
    [session queueStop:@"end scoped Stage cases"];
}
