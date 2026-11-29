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
    for (unsigned scenario=0;scenario<5;++scenario) {
        engine=[FakeOrbEngine new]; session=[[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *guide=PHStageGuideProfile(YES);
        Check(PHOrbProfilesValid(@{@"schema":@1,@"selected":guide[@"id"],@"autoSelect":@NO,@"profiles":@[guide]}),
            "built-in breath recipe is a complete valid profile");
        Check([session configureProfiles:library],"ordinary saved selection is installed before scoped Stage start");
        for (unsigned slot=0;slot<6;++slot) {
            engine->live.automation.members[slot].number=4070;
            engine->chosenSource[slot]=PHOrbSkillBody; engine->chosenSkill[slot]=9533;
        }
        engine->stageSkillConsumes=YES;
        engine->stageSkillWaveAdvance=scenario==1 ? 0 : scenario==2 ? 2 : 1;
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
        if (!scenario) Check(engine->skillOrder==std::vector<NSUInteger>({0,1,2,3,4,5}) && engine->live.wave==6,
            "each acknowledged skill clear rotates once to a fresh next-wave source without replay");
        else Check(engine->skillOrder.size()==(scenario==4 ? 0u : 1u),
            "missing clear, skipped wave, missing use receipt and unavailable skills stop before another cast");
        Check([[session valueForKey:@"profileLibrary"] isEqual:library],"Stop retains the unchanged ordinary profile library");
    }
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
