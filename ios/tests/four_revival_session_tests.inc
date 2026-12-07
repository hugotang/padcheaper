static void FourRevivalSessionTests() {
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
    e->live.page=PHFourBattle; b->live=Board(); b->completed=20; Tick(owner,e,12);
    double time=13;
    for (unsigned board=1;board<=15;++board) {
        ++b->completed; b->busy=false; b->phase=@"complete"; Tick(owner,e,time++);
        b->live.phase=3; Tick(owner,e,time++);
        b->live.phase=board==15 ? 28 : 2; Tick(owner,e,time++);
    }
    Check(!owner.active && [owner.snapshot[@"phase"] isEqual:@"complete"] &&
        [owner.snapshot[@"boards"] unsignedIntegerValue]==15 && b->starts==15 && b->completed==35 && e->sends==9,
        "successful reference completes fifteen owned boards and results without rematching or counting previous gestures");
}
