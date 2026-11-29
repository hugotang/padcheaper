// The fake drives only native observations; the real input lease and guards
// are covered by stage_result_animation_native_fixtures.inc.
auto resultPage=[](StageFake *f, uint16_t phase, uint16_t subphase) {
    f->automatic=false; f->page.scene=f->page.requestedScene=0;
    f->page.phase=phase; f->page.result=subphase;
    f->page.resultDungeon=700; f->page.resultFloor=3;
    std::memcpy(f->page.resultEntryHash,f->battle.identity.entryHash,32);
};
auto reveal=[](StageFake *f, unsigned index) {
    f->page.phase=117; f->page.result=1;
    auto &p=f->page.presentation; p={};
    p.known=true; p.returnPhase=87; p.dropCount=2; p.dropIndex=uint16_t(index);
    p.instance=9001+index; p.catalog=uint16_t(193+index); p.revealReady=true;
};
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,15); Tick(s,f,5);
f->page.presentation.rankSkipVisible=true; Tick(s,f,5.7);
Check(f->actions.back()==PHStageRankSkip && [[s snapshot][@"rankSkipTapped"] boolValue],
    "multi-rank sequence prioritizes the visible native Skip");
const auto skipActions=f->actions.size(); Tick(s,f,6.1);
Check(f->actions.size()==skipActions,"Skip does not repeat while its native receipt is pending");
f->page.presentation.rankSkipDone=true; f->page.presentation.rankSkipVisible=false;
f->page.result=20; Tick(s,f,6.5); Tick(s,f,7.7);
Check([[s snapshot][@"rankSkipConfirmed"] boolValue] && f->actions.back()==PHStageResult,
    "native Skip receipt still requires the rank summary acknowledgement");
reveal(f,0); Tick(s,f,8); Tick(s,f,8.6);
Check(f->actions.back()==PHStageMonsterReveal && s.active,"bound first acquisition advances after rank Skip");
const auto revealActions=f->actions.size(); Tick(s,f,9);
Check(f->actions.size()==revealActions,"same first acquisition is tapped at most once");
f->page.presentation.revealStarted=true; f->page.presentation.revealReady=false; Tick(s,f,9.3);
f->page.result=3; f->page.presentation.detailPhase=0; Tick(s,f,9.6); Tick(s,f,10.3);
Check(f->actions.size()==revealActions,"detail entrance is not treated as an interactive close");
f->page.presentation.detailPhase=1; f->page.presentation.detailReady=true; Tick(s,f,10.6); Tick(s,f,11.2);
Check(f->actions.back()==PHStageMonsterDismiss,"first acquisition detail closes once after readiness");
const auto closeActions=f->actions.size(); Tick(s,f,11.6);
Check(f->actions.size()==closeActions,"same detail close is never repeated");
// A short return87 may be missed by the 0.2s observer. The next native drop
// index still identifies a different reveal even if phase/subphase repeat.
reveal(f,1); Tick(s,f,12); Tick(s,f,12.6);
Check(f->actions.back()==PHStageMonsterReveal && f->actions.size()==closeActions+1,
    "second first-time drop has its own single reveal despite skipped intermediate pages");
f->page.result=3; f->page.presentation.revealReady=false; f->page.presentation.detailReady=true;
f->page.presentation.detailPhase=1; Tick(s,f,13); Tick(s,f,13.6);
resultPage(f,81,40); f->page.presentation={}; Tick(s,f,14); Tick(s,f,15.2);
Check(f->actions.back()==PHStageResult && [[s snapshot][@"completed"] intValue]==0,
    "all new-monster pages hand back to Next without counting a clear early");
f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,15.5);
f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,16);
Check([[s snapshot][@"completed"] intValue]==1 && f->actions.back()==PHStageSelectFloor &&
    ![[s snapshot][@"rankSkipTapped"] boolValue] && [[s snapshot][@"revealedDrops"] intValue]==0,
    "fresh Clear alone advances and resets presentation leases for the next entry");

f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,16); f->page.presentation.rankSkipVisible=true;
Tick(s,f,5); Tick(s,f,5.6); const auto missingReceipt=f->actions.size(); Tick(s,f,10.7);
Check(!s.active && f->actions.size()==missingReceipt,"missing Skip receipt stops without resending");

for (unsigned invalid=0;invalid<5;++invalid) {
    f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,1); Tick(s,f,5); reveal(f,0);
    if (invalid==0) f->page.resultEntryHash[0]^=2;
    if (invalid==1) f->page.presentation.returnPhase=18;
    if (invalid==2) f->page.presentation.dropCount=33;
    if (invalid==3) f->page.presentation.known=false;
    if (invalid==4) f->page.resultFloor=9;
    Tick(s,f,6); Tick(s,f,6.6);
    Check(!s.active && f->actions.size()==3,"unbound acquisition cannot authorize a session gesture");
}
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,1); Tick(s,f,5); reveal(f,0); Tick(s,f,6); Tick(s,f,6.6);
f->page.presentation.instance=9003; Tick(s,f,7);
Check(!s.active && f->actions.size()==4,"same drop index cannot silently bind a new instance");
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,1); Tick(s,f,5); reveal(f,0); Tick(s,f,6);
f->page.presentation.dropCount=3; Tick(s,f,6.6);
Check(!s.active && f->actions.size()==3,"result drop count cannot change between first-acquisition pages");

f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,1); Tick(s,f,5); reveal(f,0); Tick(s,f,6);
[s stop:@"manual Stop"]; Tick(s,f,7);
Check(!s.active && f->actions.size()==3,"Stop during the acquisition wait sends no later gesture");
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,1); Tick(s,f,5); reveal(f,0); Tick(s,f,6);
f->page.inputQuiet=false; Tick(s,f,6.3);
Check(!s.active && f->actions.size()==3,"manual input during acquisition preserves Stop semantics");
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,1); Tick(s,f,5); reveal(f,0);
f->page.presentation.revealReady=false; Tick(s,f,6); Tick(s,f,36.1);
Check(!s.active && f->actions.size()==3,"unfinished acquisition has a bounded wait");

f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,1); Tick(s,f,5);
for (unsigned i=0;i<6 && s.active;++i) {
    reveal(f,i%2); f->page.presentation.revealReady=false;
    Tick(s,f,6+29*i);
}
// Changing native subpages cannot reset the original 180-second result deadline.
resultPage(f,83,1); Tick(s,f,185.1);
Check(!s.active,"result presentation transitions retain the overall result deadline");

// Both presentation fixes must still feed the existing opt-in sale receipt.
f=Fixture();
s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
NSMutableDictionary *presentationConfig=[Config() mutableCopy];
presentationConfig[@"stageProgression"]=@{@"sellDrops":@YES};
[s configure:presentationConfig]; [s start:Frame() time:1]; Tick(s,f,1.3); Enter(s,f);
resultPage(f,81,15); f->page.presentation.rankSkipVisible=true; Tick(s,f,5); Tick(s,f,5.6);
f->page.presentation.rankSkipDone=true; f->page.presentation.rankSkipVisible=false;
f->page.result=20; Tick(s,f,6); Tick(s,f,7.1);
reveal(f,0); Tick(s,f,7.4); Tick(s,f,8);
f->page.result=3; f->page.presentation.revealReady=false; f->page.presentation.detailReady=true;
f->page.presentation.detailPhase=1; Tick(s,f,8.4); Tick(s,f,9);
resultPage(f,81,40); f->page.presentation={}; f->page.sale={};
f->page.sale.known=f->page.sale.openReady=true; f->page.sale.count=1; f->page.sale.eligible=1;
f->page.sale.drops[0]={9001,193,0,false}; Tick(s,f,9.4); Tick(s,f,10.5);
Check(f->actions.back()==PHStageSaleOpen && [[s snapshot][@"completed"] intValue]==0,
    "rank Skip and acquisition completion hand the same result to opt-in sale");
f->page.result=81; f->page.sale.openReady=false; f->page.sale.dialog=true; f->page.sale.serial=1;
Tick(s,f,11); Tick(s,f,12.2);
Check(f->actions.back()==PHStageSaleSelect,"only this result drop is selected after its first acquisition");
f->page.sale.selected=1; Tick(s,f,12.5);
Check(f->actions.back()==PHStageSaleConfirm,"presentation does not bypass sale submission");
f->page.result=40; f->page.sale.dialog=false; f->page.sale.serial=0; f->page.sale.selected=0;
f->page.sale.eligible=0; f->page.sale.sold=1; f->page.sale.drops[0].flags=1;
Tick(s,f,13); Tick(s,f,14.2);
Check(f->actions.back()==PHStageResult && [[s snapshot][@"soldDrops"] intValue]==1,
    "only sold-mask receipt permits Next after presentation");
f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,14.6);
Check([[s snapshot][@"completed"] intValue]==0,"sale and presentation still wait for fresh Clear");
f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,15);
Check(s.active && f->actions.back()==PHStageSelectFloor && [[s snapshot][@"completed"] intValue]==1,
    "Skip to new monster to sale to Next to Clear advances exactly one floor");
