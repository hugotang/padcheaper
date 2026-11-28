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
}
