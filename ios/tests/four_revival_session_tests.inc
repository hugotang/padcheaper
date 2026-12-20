static void FourBetweenBoardRevivalTests() {
    for (unsigned fault=0;fault<10;++fault) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
        e->live.page=PHFourBattle; b->live=Board(); b->completed=20; Tick(owner,e,12);
        const auto ready=b->live;
        b->completed=21; b->busy=false; b->phase=@"complete"; b->live.phase=3; b->live.moves=21;
        Tick(owner,e,13);
        b->live.phase=2; b->live.moves=0; b->live.automation.valid=false; Tick(owner,e,14);
        Check(owner.active && ![owner.snapshot[@"submittedBoard"] boolValue] && [owner.snapshot[@"betweenBoards"] boolValue] &&
            [owner.snapshot[@"releasedCompleted"] unsignedIntegerValue]==21 && [owner.snapshot[@"boardHistory"] count]==1 && b->starts==1,
            "new-board observation archives release while retaining its independent completion receipt");
        // A rejected first-start window must not rewrite the old completion base.
        if (fault==9) { b->live.automation=ready.automation; b->startWait=true; Tick(owner,e,14.1); }
        b->live.phase=33; b->live.multiplayer.clockFlags=21; b->live.multiplayer.remainingSeconds=44.9;
        if (fault==1) ++b->completed;
        if (fault==2) b->phase=@"stopped";
        if (fault==3) b->live.input.rawActiveMask=1;
        if (fault==4) ++b->live.multiplayer.clockStart;
        if (fault==5) b->live.moves=1;
        if (fault==6) b->preparing=true;
        Tick(owner,e,15);
        if (fault>=1 && fault<=6) {
            Check(!owner.active && b->starts==1,"between-board receipt cannot hide extra completion, stopped driver, input, new clock or pending skill");
            continue;
        }
        Check(owner.active && [owner.snapshot[@"revivalWaiting"] boolValue] &&
            [owner.snapshot[@"boardHistory"] count]==1 && b->starts==1,
            "phase33 between boards admits native revival without duplicating the archived board");
        if (fault==7) [owner stop:@"manual stop between boards"];
        b->live.phase=27; b->live.fourRevivalSerial=5; Tick(owner,e,15.1);
        b->live=ready; b->live.phase=0; b->live.fourRevivalSerial=5;
        b->live.multiplayer.clockStart+=100; b->live.multiplayer.clockFlags=5; b->live.multiplayer.remainingSeconds=14.7;
        Tick(owner,e,15.2); b->live.phase=2; b->startWait=false;
        if (fault==8) b->roster=false;
        Tick(owner,e,15.25); Tick(owner,e,15.3);
        if (!fault || fault==9) {
            Check(owner.active && b->starts==2 && [owner.snapshot[@"boards"] unsignedIntegerValue]==1 &&
                ![owner.snapshot[@"betweenBoards"] boolValue] && [owner.snapshot[@"boardHistory"] count]==1,
                "verified revival consumes the between-board receipt and submits exactly one fresh board");
            b->live.phase=28; Tick(owner,e,16);
            Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"complete"],"between-board recovery still stops at results");
        } else Check(!owner.active && b->starts==1,"manual Stop and a changed revived roster never resume the archived intent");
    }
}
static void FourExpiredRevivalTests() {
    for (unsigned fault=0;fault<7;++fault) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
        e->live.page=PHFourBattle; b->live=Board(); Tick(owner,e,12);
        b->completed=1; b->busy=false; b->phase=@"complete"; b->live.moves=21;
        b->live.phase=33; b->live.multiplayer.clockFlags=21;
        b->live.multiplayer.remainingSeconds=fault==1 ? 43.47 : 11.34; Tick(owner,e,13);
        b->live.phase=26; Tick(owner,e,14);
        b->live.phase=27; b->live.fourRevivalSerial=5; Tick(owner,e,14.05);
        b->live.phase=0; b->live.moves=0; b->live.multiplayer.clockStart=680;
        b->live.multiplayer.clockFlags=5; b->live.multiplayer.remainingSeconds=0;
        if (fault==2) b->live.fourRevivalSerial=4;
        if (fault==3) b->live.input.rawActiveMask=1;
        if (fault==4) ++b->live.multiplayer.localSeat;
        if (fault==5) ++b->completed;
        if (fault==6) b->fault=true;
        Tick(owner,e,15); Tick(owner,e,15.1);
        NSArray *history=owner.snapshot[@"revivalHistory"];
        Check(!owner.active && b->starts==1 &&
            [history.lastObject[@"event"] isEqual:@"revival-clock-exhausted"]==(!fault),
            "recorded 11.34-second revival gets an exhausted-clock diagnosis only with its serial, local source and quiet input");
        Check(![owner.snapshot[@"phase"] isEqual:@"complete"],
            "zero clock stops the match intent without claiming a native results receipt or submitting another puzzle");
    }
}
static void FourShortRevivalClockTests() {
    for (unsigned fault=0;fault<9;++fault) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
        e->live.page=PHFourBattle; b->live=Board(); b->completed=21; Tick(owner,e,12);
        b->completed=22; b->busy=false; b->phase=@"complete"; b->live.phase=3; b->live.moves=23; Tick(owner,e,13);
        b->live.phase=2; b->live.moves=0; b->live.automation.valid=false; Tick(owner,e,14);
        b->live.phase=33; b->live.multiplayer.clockFlags=21;
        b->live.multiplayer.remainingSeconds=fault==7 ? 31.0 : 30.399993896484375; Tick(owner,e,15);
        b->live.phase=26; Tick(owner,e,19.13);
        b->live.phase=27; b->live.fourRevivalSerial=5; Tick(owner,e,19.17);
        b->live.phase=0; b->live.multiplayer.clockStart+=100; b->live.multiplayer.clockFlags=5;
        b->live.multiplayer.remainingSeconds=fault==7 ? 1 : 0.37115478515625;
        if (fault==1) b->live.multiplayer.remainingSeconds=.8; // Outside the recorded +.15 tolerance.
        if (fault==2) b->live.fourRevivalSerial=4;
        if (fault==3) b->live.input.rawActiveMask=1;
        if (fault==4) ++b->completed;
        if (fault==5) ++b->live.multiplayer.turnSerial;
        if (fault==6) b->live.multiplayer.remainingSeconds=0; // Keep the existing independently proved zero-time case.
        if (fault==8) b->live.multiplayer.clockFlags=21;
        Tick(owner,e,20.23);
        NSString *event=[owner.snapshot[@"revivalHistory"] lastObject][@"event"];
        Check(!owner.active && b->starts==1 && [owner.snapshot[@"boards"] unsignedIntegerValue]==1 &&
            [owner.snapshot[@"boardHistory"] count]==1 && [owner.snapshot[@"phase"] isEqual:@"stopped"] &&
            [event isEqual:@"revival-insufficient-time"]==(fault==0 || fault==7) && ![event isEqual:@"revival-clock-exhausted"],
            "a verified positive post-penalty clock up to one second stops between boards with its own reason and no new input");
    }
}
static void FourRevivalSessionTests() {
    FourShortRevivalClockTests();
    FourExpiredRevivalTests();
    FourBetweenBoardRevivalTests();
    for (unsigned fault=0;fault<16;++fault) {
        auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
        auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
        e->live.page=PHFourBattle; b->live=Board(); Tick(owner,e,12);
        b->completed=1; b->busy=false; b->phase=@"complete";
        b->live.moves=21; b->live.phase=33; b->live.multiplayer.clockFlags=21;
        b->live.multiplayer.remainingSeconds=47.84;
        if (fault==1) b->live.fourRevivalKnown=false;
        if (fault==2) ++b->live.multiplayer.clockStart;
        if (fault==3) b->unsafeRevival=true;
        if (fault==4) b->preparing=true;
        Tick(owner,e,13);
        if (fault && fault<=4) {
            Check(!owner.active && b->starts==1,"unconfirmed defeat, clock replacement, pending gesture or skill cannot enter revival"); continue;
        }
        Check(owner.active && [owner.snapshot[@"revivalWaiting"] boolValue] && !b->busy && b->starts==1,
            "acknowledged release enters bounded native revival without replaying its route");
        if (fault==5) [owner stop:@"manual stop"];
        if (fault==6) { Tick(owner,e,33.01); }
        b->live.phase=27; b->live.fourRevivalSerial=5;
        if (fault==7) b->live.fourRevivalSerial=6;
        if (fault==8) ++b->live.multiplayer.localSeat;
        Tick(owner,e,14);
        b->live.phase=0; b->live.moves=0; b->live.multiplayer.clockStart=680;
        b->live.multiplayer.clockFlags=5; b->live.multiplayer.remainingSeconds=fault==9 ? 47.5 : 17.5;
        if (fault==10) b->live.fourRevivalSerial=4;
        if (fault==11) b->live.identity.entryHash[0]^=1;
        Tick(owner,e,15);
        b->live.phase=2; b->live.multiplayer.remainingSeconds=17;
        if (fault==12) b->roster=false;
        if (fault==13) b->live.fourWaitReady=false;
        if (fault==14) ++b->live.multiplayer.clockStart;
        if (fault==15) ++b->live.automation.skillUses;
        Tick(owner,e,15.5); Tick(owner,e,15.6);
        if (!fault) {
            Check(owner.active && b->starts==2 && [owner.snapshot[@"boards"] unsignedIntegerValue]==1 &&
                ![owner.snapshot[@"revivalWaiting"] boolValue],"verified thirty-second revival rebinds once and submits a fresh board");
            b->live.phase=28; Tick(owner,e,16);
            Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"complete"],"native Dungeon Clear remains terminal after revival");
        } else Check(!owner.active && b->starts==1,"stop, timeout, serial, identity, clock, roster and manual-use mismatches revoke revival");
    }
    // Successful 0.5.89 reference: fifteen boards then phase28. The existing
    // real-driver tests cover phase8 waits. Cumulative counters are not boards.
    auto e=[FourEngine new]; auto b=[FourBattle new]; e->live=Menu(); b->roster=true;
    auto owner=[[PHFourSession alloc] initWithEngine:e battle:b]; Draft(owner,e); Picks(owner,e);
    e->live.page=PHFourBattle; b->live=Board(); b->completed=20;
    b->skillTrace=@{@"attemptID":@7,@"nativeAttempt":@{@"nativeCanUseCalled":@YES},@"receipt":@YES};
    Tick(owner,e,12); b->skillTrace=@{};
    double time=13;
    for (unsigned board=1;board<=15;++board) {
        ++b->completed; b->busy=false; b->phase=@"complete"; Tick(owner,e,time++);
        b->live.phase=3; Tick(owner,e,time++);
        b->live.phase=board==15 ? 28 : 2; Tick(owner,e,time++);
    }
    Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"complete"] &&
        [owner.snapshot[@"boards"] unsignedIntegerValue]==15 && b->starts==15 && b->completed==35 && e->sends==9,
        "successful reference completes fifteen owned boards and results without rematching or counting previous gestures");
    Check([owner.snapshot[@"boardHistory"] count]==15 &&
        [owner.snapshot[@"boardHistory"][0][@"board"] unsignedIntegerValue]==1 &&
        [[owner.snapshot[@"boardHistory"] lastObject][@"board"] unsignedIntegerValue]==15 &&
        [owner.snapshot[@"nativeSkillAttempts"] unsignedIntegerValue]==1 && [owner.snapshot[@"confirmedSkills"] unsignedIntegerValue]==1,
        "a fifteen-board reference retains every board including the final clear and preserves its first-board skill receipt");
    e->live=Menu(); [owner start:Frame() time:time];
    Check(owner.active && [owner.snapshot[@"runID"] unsignedIntegerValue]==2 &&
        ![owner.snapshot[@"nativeSkillAttempts"] unsignedIntegerValue] && ![owner.snapshot[@"confirmedSkills"] unsignedIntegerValue],
        "an explicitly started second match begins with fresh skill counters");
    [owner stop:@"second fixture match complete"];
}
