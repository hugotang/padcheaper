// Shared resultPage/reveal helpers bind these observations to this run's
// result. Native fixtures separately exercise held frames and pointer restore.
auto egg=[](StageFake *f, unsigned index) {
    f->page.phase=117; f->page.result=1;
    auto &p=f->page.presentation; p={};
    p.known=p.revealHoldReady=true; p.returnPhase=87; p.dropCount=2; p.dropIndex=uint16_t(index);
    p.instance=9001+index; p.catalog=uint16_t(193+index); p.actor=8000+index*128;
};
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,10); Tick(s,f,5);
egg(f,0); Tick(s,f,5.3);
Check(f->actions.back()==PHStageMonsterHold && [[s snapshot][@"heldEggs"] intValue]==1 &&
    [[s snapshot][@"revealedDrops"] intValue]==0,"egg long press starts before acknowledgement without claiming a reveal receipt");
const auto firstEggActions=f->actions.size(); Tick(s,f,6); Tick(s,f,9.5);
Check(f->actions.size()==firstEggActions,"same egg never repeats an expired hold");
f->page.presentation.revealHoldReady=false; Tick(s,f,9.8);
Check(f->actions.size()==firstEggActions,"finished cinematic still waits for native acknowledgement readiness");
f->page.presentation.revealReady=true; Tick(s,f,10.1);
Check(f->actions.back()==PHStageMonsterReveal && [[s snapshot][@"revealedDrops"] intValue]==1,
    "egg hold is followed by one separate reveal when ready");
f->page.presentation.revealReady=false; f->page.presentation.revealStarted=true; Tick(s,f,10.4);
f->page.result=3; f->page.presentation.detailPhase=1; f->page.presentation.detailReady=true;
Tick(s,f,10.7); Tick(s,f,11.3);
Check(f->actions.back()==PHStageMonsterDismiss,"accelerated egg still uses the reviewed detail close");
egg(f,1); Tick(s,f,11.6);
Check(f->actions.back()==PHStageMonsterHold && [[s snapshot][@"eggHolds"] intValue]==2 &&
    [[s snapshot][@"heldEggs"] intValue]==3,"each bound new drop gets its own hold even if intermediate return pages were missed");
f->page.presentation.revealHoldReady=false; f->page.presentation.revealReady=true; Tick(s,f,12.2);
f->page.result=3; f->page.presentation.revealReady=false;
f->page.presentation.detailPhase=1; f->page.presentation.detailReady=true; Tick(s,f,12.5); Tick(s,f,13.1);
resultPage(f,81,40); f->page.presentation={}; Tick(s,f,13.4); Tick(s,f,14.5);
Check(f->actions.back()==PHStageResult && [[s snapshot][@"completed"] intValue]==0,
    "two accelerated egg presentations still require Next and fresh Clear");
f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,14.8);
f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,15.1);
Check([[s snapshot][@"completed"] intValue]==1 && [[s snapshot][@"heldEggs"] intValue]==0 &&
    [[s snapshot][@"eggHolds"] intValue]==2,"next entry clears per-drop holds while retaining run diagnostics");

for (unsigned changed=0;changed<6;++changed) {
    f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,10); Tick(s,f,5); egg(f,0); Tick(s,f,5.3);
    const auto count=f->actions.size();
    if (changed==0) [s stop:@"Stop while holding egg"];
    if (changed==1) f->page.inputQuiet=false;
    if (changed==2) f->page.resultEntryHash[0]^=1;
    if (changed==3) ++f->page.presentation.instance;
    if (changed==4) f->page.presentation.returnPhase=18;
    Tick(s,f,changed==5 ? 35.4 : 5.6);
    Check(!s.active && f->actions.size()==count,"Stop/manual/unbound/stalled egg neither repeats hold nor sends acknowledgement");
}
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,10); Tick(s,f,5); egg(f,0);
f->deferred=true; Tick(s,f,5.3);
Check([[s snapshot][@"heldEggs"] intValue]==0,"deferred egg input does not consume its hold");
f->deferred=false; Tick(s,f,5.6);
Check(f->actions.back()==PHStageMonsterHold && [[s snapshot][@"eggHolds"] intValue]==1,"ready egg retries only the deferred action");
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,10); Tick(s,f,5); reveal(f,0); Tick(s,f,5.3); Tick(s,f,5.9);
Check(f->actions.back()==PHStageMonsterReveal && [[s snapshot][@"eggHolds"] intValue]==0,
    "ordinary eggs retain their single ready acknowledgement without a useless long press");
