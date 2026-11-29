static void StageLightSearchTests() {
    for (unsigned scenario=0;scenario<10;++scenario) {
        auto *engine=[FakeOrbEngine new]; auto *session=[[PHOrbSession alloc] initWithEngine:engine];
        NSDictionary *guide=PHStageGuideProfile(NO); NSString *reason=nil;
        Check([guide[@"settings"][@"rules"][3][@"unmatchableColors"] unsignedIntValue]==40 &&
            [guide[@"settings"][@"rules"][3][@"required"] boolValue],
            "Stage light r3 requires cleansing light/heart while preserving all native color restrictions");
        if (scenario==5) {
            NSMutableDictionary *custom=[guide mutableCopy]; custom[@"name"]=@"Customized same-ID guide"; guide=custom;
        }
        const uint32_t skills[]={56814,38610,56842,654,56827,56827};
        for (unsigned slot=0;slot<6;++slot) {
            engine->live.automation.members[slot].number=[guide[@"team"][slot] unsignedIntValue];
            engine->chosenSource[slot]=PHOrbSkillBody; engine->chosenSkill[slot]=skills[slot];
        }
        auto &board=engine->live.board;
        const uint8_t palette[]={0,1,2,4};
        for (unsigned i=0;i<30;++i) board.types[i]=palette[(i%6+2*(i/6))%4];
        for (unsigned i : {0u,6u,12u,13u,14u}) board.types[i]=3;
        board.tapeMask=((UINT64_C(1)<<30)-1)&~((UINT64_C(1)<<28)|(UINT64_C(1)<<29));
        for (unsigned i=0;i<30;++i) board.flags[i]=board.tapeMask&(UINT64_C(1)<<i) ? PHOrbFlagTape : 0;
        board.fixedStart=30;
        engine->stageEvolvedSkill[2]=56846; engine->stageSkillConsumes=YES;
        auto state=engine->live;
        if (scenario==6) {
            Check([session configureProfiles:@{@"schema":@1,@"selected":guide[@"id"],@"autoSelect":@NO,@"profiles":@[guide]}] &&
                [session startStageBattle:&state frame:Frame() reason:&reason],"saved ordinary Stage profile starts without the built-in fast scope");
        } else Check([session startStageBattle:&state frame:Frame() profile:guide skillsOnly:NO reason:&reason],
            "scoped Stage light fixture binds its full profile and opening");
        now=NSProcessInfo.processInfo.systemUptime;
        for (unsigned tick=0;tick<200 && [session stageAutomatic] &&
            ![[session snapshot][@"opening"][@"completed"] unsignedIntValue];++tick) Tick(session,engine,Frame());
        Check(engine->skillOrder==std::vector<NSUInteger>({2}) && [session stageAutomatic],
            "evolved cleanse source receives an opening acknowledgement before color decisions");
        engine->live.automation.members[2].charge=2; engine->minimumSkillCharge[2]=4;
        board.unmatchableColors=scenario==1 ? 8 : scenario==2 ? 32 : 1;
        engine->live.unmatchableKnown=scenario!=3;
        if (scenario==4 || scenario==9) {
            engine->live.enemyCombo.turns[0]=3; engine->live.enemyCombo.thresholds[0]=scenario==4 ? 1 : 8;
            engine->live.automation.enemyEffects=PHOrbEnemyComboAbsorb;
            if (scenario==9) { engine->live.enemyCombo.adjustmentTurns=1; engine->live.enemyCombo.adjustment=8; }
        }
        if (scenario==7) engine->failEnemyCombo=YES;
        if (scenario==1 || scenario==2 || scenario==3 || scenario==7) {
            Check(UntilPhase(session,engine,@"stopped") && !engine->stages,
                "unavailable required light/heart cleanse or unknown color/enemy state stops before any puzzle");
        } else {
            Check(UntilSolveStarts(session,engine),"irrelevant fire-only block reaches planning despite cleanse CD2/4");
            NSDictionary *search=[session snapshot][@"searchTrace"];
            Check([search[@"stageLightSearch"][@"scoped"] boolValue]==(scenario!=5 && scenario!=6) &&
                [search[@"stageLightSearch"][@"stopAtFirstSolution"] boolValue]==(scenario==0 || scenario==8 || scenario==9),
                "only the exact built-in light guide with at most one required actual Combo opts into first solution");
            Check(std::count(engine->skillOrder.begin(),engine->skillOrder.end(),NSUInteger(2))==1,
                "fire-only unmatchable never retries the cooling evolved cleanse after its opening");
            if (scenario==4) Check([search[@"enemyCountermeasure"][@"minimumCombo"] intValue]==2,
                "higher Combo absorption keeps its additional first-wave goal and ordinary search");
            if (scenario==9) Check([search[@"enemyCountermeasure"][@"minimumCombo"] intValue]==1,
                "native verified added Combo may lower the actual matching requirement to one");
            if (scenario==0 || scenario==8) {
                Check(UntilPhase(session,engine,@"arming") && !engine->stages,
                    "valid short light route waits at the normal input boundary");
                if (scenario==8) {
                    engine->live.enemyCombo.turns[0]=3; engine->live.enemyCombo.thresholds[0]=9;
                    engine->live.automation.enemyEffects=PHOrbEnemyComboAbsorb;
                    Check(UntilPhase(session,engine,@"stopped") && !engine->stages,
                        "new Combo absorption before touch revokes the previously valid short route");
                } else Check(UntilPhase(session,engine,@"turnWaiting") && engine->releases==1 &&
                    [[session snapshot][@"path"] count]==2,
                    "fire-only unmatchable continues with the single harmless swap light L");
            }
        }
        [session queueStop:@"end Stage light regression"];
        Check(![[session valueForKey:@"stageLightQuick"] boolValue],"Stop clears the built-in fast scope");
        for (unsigned drain=0;drain<3;++drain) Tick(session,engine,Frame());
    }
    std::printf("Stage light search cases exercised: 10 scoped, required-cleanse, Combo and cancellation scenarios\n");
}
