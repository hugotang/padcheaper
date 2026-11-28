// Kept inside the existing session target; these exercise the coordinator,
// while stage_clear_tips_native_fixtures.inc exercises actual capture/input.
auto showTips=[](StageFake *f) {
    f->battle.phase=29;
    f->page.battleKnown=f->page.clearTips=true;
    f->page.battleIdentity=f->battle.identity;
    f->page.battlePhase=29; f->page.battleResult=14;
    f->page.window=100; f->page.clearWindowSerial=7;
};
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); Tick(s,f,5);
Check(s.active && !f->automatic && f->actions.size()==3 && [[s snapshot][@"clearSeen"] boolValue],
    "battle clear transfers control from Auto before TIPS OK");
Tick(s,f,6.2);
Check(s.active && f->actions.size()==4 && f->actions.back()==PHStageClearTips &&
    [[s snapshot][@"clearTipsTapped"] boolValue] && [[s snapshot][@"nativeBattleResult"] intValue]==14 &&
    [[s snapshot][@"completed"] intValue]==0,"scene1 TIPS receives one acknowledgement without counting completion");
Tick(s,f,7); Tick(s,f,8);
Check(f->actions.size()==4,"persistent TIPS cannot be clicked repeatedly");
f->battle.phase=30; f->page.battlePhase=30; f->page.clearTips=false; Tick(s,f,9);
f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40;
f->page.resultDungeon=700; f->page.resultFloor=3;
std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32); Tick(s,f,10); Tick(s,f,11.2);
Check(f->actions.size()==5 && f->actions.back()==PHStageResult,"TIPS hands off to ordinary result acknowledgement");
f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,12);
Check(f->actions.size()==5 && [[s snapshot][@"completed"] intValue]==0,"TIPS and results still require fresh Clear");
f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,13);
Check(f->actions.size()==6 && [[s snapshot][@"completed"] intValue]==1 && ![[s snapshot][@"clearTipsTapped"] boolValue],
    "new Clear unlocks next floor and resets the once-per-entry TIPS latch");
f->page.floor=9; f->page.menu=f->page.requestedMenu=40; Tick(s,f,14);
f->page.menu=f->page.requestedMenu=77; Tick(s,f,15);
f->page.scene=f->page.requestedScene=1; f->battle.phase=2; f->battle.identity.floor=9; f->battle.identity.entryHash[0]=2;
Tick(s,f,16); showTips(f); Tick(s,f,17); Tick(s,f,18.2);
Check(s.active && f->starts==2 && f->actions.size()==9 && f->actions.back()==PHStageClearTips,
    "second independently entered floor receives its own single TIPS acknowledgement");

f=Fixture(); s=Start(f); Enter(s,f); showTips(f); f->page.interactive=false; Tick(s,f,5); Tick(s,f,6.2);
Check(f->actions.size()==3,"TIPS opening animation gets no tap");
f->page.interactive=true; f->busy=true; Tick(s,f,7);
Check(f->actions.size()==3,"TIPS waits for battle input cleanup");
f->busy=false; Tick(s,f,8);
Check(f->actions.size()==4 && f->actions.back()==PHStageClearTips,"settled TIPS starts after battle relinquishes input");

for (unsigned variant=0;variant<5;++variant) {
    f=Fixture(); s=Start(f); Enter(s,f); showTips(f); Tick(s,f,5);
    switch (variant) {
        case 0: f->page.battleIdentity.entryHash[0]^=1; break;
        case 1: f->page.battleIdentity.floor=9; break;
        case 2: f->page.clearTips=false; break;
        case 3: ++f->page.clearWindowSerial; break;
        case 4: f->page.blocked=true; break;
    }
    Tick(s,f,6.2);
    Check(!s.active && f->actions.size()==3,"entry/window mismatch or unknown prompt stops without TIPS input");
}
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); f->page.battleResult=13; Tick(s,f,5); Tick(s,f,7);
Check(s.active && f->actions.size()==3,"other battle-result prompts do not reuse TIPS action authority");
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); Tick(s,f,5); Tick(s,f,6.2); Tick(s,f,36);
Check(!s.active && f->actions.size()==4,"TIPS missing native acknowledgement stops at 30 seconds without repeat");
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); f->page.window=0; f->page.clearTips=false;
Tick(s,f,5); Tick(s,f,36);
Check(!s.active && f->actions.size()==3,"missing TIPS creation cannot restart the page deadline");
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); f->deferred=true; Tick(s,f,5); Tick(s,f,6.2); Tick(s,f,36);
Check(!s.active && f->actions.size()==3,"deferred TIPS geometry cannot reset the original page deadline");
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); Tick(s,f,5); [s stop:@"manual"]; Tick(s,f,6.2);
Check(!s.active && f->actions.size()==3,"manual Stop before TIPS prevents any late OK");
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); Tick(s,f,5); f->page.inputQuiet=false; Tick(s,f,5.01);
Check(!s.active && f->actions.size()==3,"manual touch cancels TIPS between observation polls");
f=Fixture(); s=Start(f); Enter(s,f); showTips(f); f->battle.identity.multiplayer=1; Tick(s,f,5);
Check(!s.active && f->actions.size()==3,"multiplayer terminal state cannot start a TIPS acknowledgement");
