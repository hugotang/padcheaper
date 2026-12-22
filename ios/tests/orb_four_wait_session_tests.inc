// The retained 0.5.88 run submitted a board then stopped in native phase 8.
// Exercise the actual puzzle driver at both observation and pre-input edges.
static void FourWaitSessionTests() {
    {
        auto e=[FourConversionEngine new]; FourShortageBoard(e,5);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        Tick(session,e,Frame()); PHOrbSnapshot initial{};
        Check([session readFourBattle:&initial frame:Frame() reason:nil] &&
            [session prepareFourBoard:&initial frame:Frame() reason:nil]==0,"the first preview needs no skill");
        const auto ready=e->live;
        e->live.phase=8; e->live.ordinary=e->live.settled=false; e->live.automation={};
        Check([session startFourBoard:&initial frame:Frame() reason:nil] && !e->multiplayerArmed &&
            [session.snapshot[@"fourBoardProgress"][@"waiting"] boolValue],
            "an enemy animation on the paired read submits a passive board without arming a gesture");
        now=NSProcessInfo.processInfo.systemUptime;
        e->live=ready; e->live.automation.hpKnown=true; e->live.automation.hp=200; e->live.automation.maximumHP=1000;
        std::fill_n(e->live.board.types,30,uint8_t(1)); Tick(session,e,Frame());
        PHOrbSnapshot fresh{};
        Check([session fourBoardRecoveryRequested] && [session readFourBattle:&fresh frame:Frame() reason:nil] &&
            [session prepareFourBoard:&fresh frame:Frame() reason:nil]==0 && !e->stages && !e->conversionCalls,
            "the enemy may change both the board and HP before the first puzzle handoff");
        NSDictionary *trace=session.snapshot[@"fourSkillRecovery"];
        Check([trace[@"enemyWait"][@"sawPhase8"] boolValue] && [trace[@"enemyWait"][@"boardChanged"] boolValue] &&
            [trace[@"hpBefore"] intValue]==200,"paired-read waiting records the interruption and fresh HP");
        [session queueStop:@"paired wait fixture complete"];
    }
    for (unsigned boundary=0;boundary<3;++boundary) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        Check([session configureSettings:CommonTurnSettings()],"4P wait fixture configures goals");
        Tick(session,e,Frame()); PHOrbSnapshot current{};
        Check([session readFourBattle:&current frame:Frame() reason:nil] &&
            [session startFourBoard:&current frame:Frame() reason:nil],"4P accepts one board before enemy animation");
        // startFourBoard uses the real uptime, like production. Continue this
        // fixture on that same clock rather than its earlier synthetic ticks.
        now=NSProcessInfo.processInfo.systemUptime;
        if (boundary==1) Check(UntilSolveStarts(session,e),"wait test catches a worker before publishing");
        if (boundary==2) Check(UntilPhase(session,e,@"arming") && !e->stages,"wait test reaches arming before its first input");
        const auto before=e->live;
        e->live.phase=8; e->live.ordinary=e->live.settled=false; e->live.automation={};
        Tick(session,e,Frame());
        Check([session.snapshot[@"fourBoardProgress"][@"waiting"] boolValue] && !e->stages && [session stageBusy],
            "phase8 after submission suspends the real driver without input or terminal stop");
        const auto generation=[session.snapshot[@"generation"] unsignedIntegerValue];
        for (uint32_t phase:{8u,10u,11u,0u}) { e->live.phase=phase; Tick(session,e,Frame(),.1); }
        Check([session.snapshot[@"generation"] unsignedIntegerValue]==generation && !e->stages,
            "waiting does not renew intent, restart workers or emit touches");
        e->live=before; std::swap(e->live.board.types[0],e->live.board.types[1]);
        Tick(session,e,Frame());
        Check(![session.snapshot[@"fourBoardProgress"][@"waiting"] boolValue] && !e->stages,
            "restored window queues a fresh read instead of executing the old route");
        Check(UntilPhase(session,e,@"complete") && e->releases==1 && [session.snapshot[@"completed"] unsignedIntegerValue]==1,
            "freshly planned board completes exactly once after the animation");
        NSArray *events=session.snapshot[@"fourBoardProgress"][@"events"];
        Check([[events valueForKey:@"event"] containsObject:@"resumed-fresh-board"] &&
            [[events valueForKey:@"event"] containsObject:@"first-input"] &&
            [[events valueForKey:@"event"] containsObject:@"first-input-acknowledged"] &&
            [[events valueForKey:@"event"] containsObject:@"released"],"board progress distinguishes acceptance, resumption and actual input/release");
        NSDictionary *search = [events lastObject][@"search"], *trace = session.snapshot[@"searchTrace"];
        Check([search[@"generation"] isEqual:trace[@"generation"]] &&
            [search[@"solveWindow"] isEqual:trace[@"solveWindow"]] && [search[@"beamExpansion"] isEqual:trace[@"beamExpansion"]] &&
            [search[@"steps"] unsignedIntegerValue] + 1 == [trace[@"path"] count] &&
            [search[@"firstWaveCombos"] isEqual:trace[@"evaluation"][@"firstWaveCombos"]],
            "4P records the fresh released generation and its worker measurements after animation and replanning");
    }
    for (unsigned fault=0;fault<16;++fault) {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        [session configureSettings:CommonTurnSettings()]; Tick(session,e,Frame());
        auto board=e->live; Check([session startFourBoard:&board frame:Frame() reason:nil],"wait revocation fixture starts");
        now=NSProcessInfo.processInfo.systemUptime;
        if (fault==0) [session limitFourBoardWaitUntil:now+.1];
        e->live.phase=8; e->live.ordinary=e->live.settled=false; e->live.automation={};
        Tick(session,e,Frame());
        if (fault==0) now+=.2;
        if (fault==1) ++e->live.multiplayer.turnSerial;
        if (fault==2) ++e->live.multiplayer.clockStart;
        if (fault==3) e->live.fourWaitReady=false;
        if (fault==4) e->live.dragged=123;
        if (fault==5) e->live.moves=1;
        if (fault==6) e->failRead=YES;
        if (fault==7) [session stopByUser];
        if (fault==8) { e->live=board; ++e->live.automation.members[1].nativeCatalogIDs[0]; }
        if (fault==9) { e->live=board; ++e->live.automation.skillUses; }
        if (fault==10) e->live.phase=22;
        if (fault==11) e->live.input.rawActiveMask=1;
        if (fault==12) ++e->live.multiplayer.localSeat;
        if (fault==13) e->live.multiplayer.remainingSeconds=1;
        if (fault==14) e->live.multiplayer.networkFlags=0;
        auto frame=Frame(); if (fault==15) frame.enabled=false;
        Tick(session,e,frame);
        Check([session.snapshot[@"phase"] isEqual:@"stopped"] && ![session stageBusy] && !e->stages,
            "deadline, owner, blockers, input, network, foreground, Stop, roster/skill or unknown phase revokes waiting");
        e->failRead=NO; e->live=board; Tick(session,e,Frame());
        Check(!e->stages && ![session stageBusy],"a later ready window cannot rearm a stopped 4P board");
    }
    {
        auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
        auto session=[[PHOrbSession alloc] initWithEngine:e];
        [session configureSettings:CommonTurnSettings()]; Tick(session,e,Frame());
        const auto board=e->live; [session startFourBoard:&board frame:Frame() reason:nil];
        now=NSProcessInfo.processInfo.systemUptime; const double deadline=now+.5;
        [session limitFourBoardWaitUntil:deadline];
        for (unsigned cycle=0;cycle<3;++cycle) {
            e->live.phase=8; e->live.ordinary=e->live.settled=false; e->live.automation={}; Tick(session,e,Frame());
            e->live=board; Tick(session,e,Frame());
        }
        e->live.phase=8; now=deadline;
        Tick(session,e,Frame());
        Check([session.snapshot[@"phase"] isEqual:@"stopped"] && !e->stages,
            "repeated suspend/resume edges never renew the original board deadline");
    }
    // A manual multiplayer intent still cancels when its initial window ends.
    auto e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
    auto session=[[PHOrbSession alloc] initWithEngine:e];
    NSMutableDictionary *library=[PHOrbDefaultProfiles() mutableCopy]; library[@"onceSmartPlanning"]=@YES;
    [session configureProfiles:library]; Tick(session,e,Frame()); [session queueOnce];
    e->live.phase=8; Tick(session,e,Frame());
    Check([session.snapshot[@"phase"] isEqual:@"stopped"] && !e->stages,
        "manual 4P one-shot never inherits the one-match Auto wait policy");

    e=[SmartOnceTestEngine new]; SmartMultiplayerBoard(e,4);
    session=[[PHOrbSession alloc] initWithEngine:e];
    [session configureSettings:CommonTurnSettings()]; Tick(session,e,Frame());
    auto board=e->live; [session startFourBoard:&board frame:Frame() reason:nil];
    now=NSProcessInfo.processInfo.systemUptime;
    for (unsigned i=0;i<2000 && !e->stages;++i) Tick(session,e,Frame());
    Check(e->stages>0,"post-input revocation fixture actually stages an input");
    e->live.phase=8; Tick(session,e,Frame());
    const auto sent=e->stages; e->live=board;
    for (unsigned i=0;i<10;++i) Tick(session,e,Frame());
    Check(![session.snapshot[@"fourBoardProgress"][@"waiting"] boolValue] && e->stages==sent,
        "an interrupted gesture after its first input is never replayed by window recovery");
}
