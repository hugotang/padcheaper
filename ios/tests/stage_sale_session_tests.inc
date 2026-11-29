// Source-only cases until the next explicitly requested build/test run.
auto saleStart = [](StageFake *fake, bool materials=false) {
    PHStageSession *session=[[PHStageSession alloc] initWithEngine:fake battle:fake teams:fake];
    NSMutableDictionary *config=[Config() mutableCopy];
    config[@"stageProgression"]=@{@"sellDrops":@YES};
    [session configure:config]; [session start:Frame() time:1]; Tick(session,fake,1.3);
    fake->page.sale.known=true; fake->page.sale.openReady=true;
    fake->page.sale.count=3; fake->page.sale.eligible=5;
    fake->page.sale.drops[0]={1001,100,0,false};
    fake->page.sale.drops[1]={1002,101,0,!materials};
    if (materials) fake->page.sale.keptEvolution=fake->page.sale.keptStackable=2;
    fake->page.sale.drops[2]={1003,102,0,false};
    Enter(session,fake); Result(session,fake); return session;
};
auto saleDialog = [](PHStageSession *session, StageFake *fake) {
    fake->page.result=81; fake->page.sale.dialog=true; fake->page.sale.serial=2;
    fake->page.sale.openReady=false; Tick(session,fake,8); Tick(session,fake,9.2);
};
auto saleSubmit = [&](PHStageSession *session, StageFake *fake) {
    saleDialog(session,fake);
    fake->page.sale.selected=1; Tick(session,fake,9.6);
    fake->page.sale.selected=5; Tick(session,fake,10);
};
f=Fixture(); s=saleStart(f,true);
Check(f->actions.back()==PHStageSaleOpen && f->actions.size()==4,"enabled sale intercepts final Next once");
Tick(s,f,7.6); Check(f->actions.size()==4,"opening sale cannot resend the open tap");
saleDialog(s,f); Check(f->actions.back()==PHStageSaleSelect,"native dialog selects first eligible drop");
f->page.sale.selected=1; Tick(s,f,9.6);
Check(f->actions.back()==PHStageSaleSelect && f->actions.size()==6,"selection receipt advances over retained material");
f->page.sale.selected=5; Tick(s,f,10);
Check(f->actions.back()==PHStageSaleConfirm && f->actions.size()==7,"exact eligible basket permits one native submission");
Tick(s,f,10.4); Check(f->actions.size()==7,"pending server reply never resubmits sale");
f->page.phase=25; Tick(s,f,11); Check(s.active && f->actions.size()==7,"sale waits through native network phase");
f->page.phase=81; f->page.result=40; f->page.sale.dialog=false; f->page.sale.serial=0;
f->page.sale.selected=0; f->page.sale.eligible=0; f->page.sale.sold=5;
f->page.sale.drops[0].flags=f->page.sale.drops[2].flags=1; Tick(s,f,12);
Check(s.active && f->actions.size()==7 && [[s snapshot][@"soldDrops"] intValue]==2 &&
    [[s snapshot][@"saleKeptEvolution"] unsignedIntValue]==2 && [[s snapshot][@"saleKeptStackable"] unsignedIntValue]==2,
    "only ordinary drops need sold receipts; retained materials are diagnosed without being counted as sold");
Tick(s,f,13.2); Check(f->actions.back()==PHStageResult,"successful sale hands back to native Next");
f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,14);
Check(f->actions.size()==8 && [[s snapshot][@"completed"] intValue]==0,"sale success still waits for fresh Clear");
f->page.floors[1].cleared=true; f->page.floors[2].available=true; Tick(s,f,15);
Check(f->actions.back()==PHStageSelectFloor && [[s snapshot][@"floor"] intValue]==9,"fresh Clear advances to next floor after sale");
f->page.floor=9; f->page.menu=f->page.requestedMenu=40; Tick(s,f,16);
f->page.menu=f->page.requestedMenu=77; Tick(s,f,17);
f->page.scene=f->page.requestedScene=1; f->battle.phase=2; f->battle.identity.floor=9; f->battle.identity.entryHash[0]=2; Tick(s,f,18);
f->battle.phase=28; Tick(s,f,19);
f->page.scene=f->page.requestedScene=0; f->page.phase=81; f->page.result=40; f->page.resultFloor=9;
f->page.resultEntryHash[0]=2; f->page.sale={}; f->page.sale.known=f->page.sale.openReady=true;
f->page.sale.count=1; f->page.sale.eligible=1; f->page.sale.drops[0]={2001,100,0,false};
Tick(s,f,20); Tick(s,f,21.2);
Check(s.active && f->actions.back()==PHStageSaleOpen,"second independent entry has a fresh one-sale transaction");

for (int scenario=0;scenario<9;++scenario) {
    f=Fixture(); s=saleStart(f);
    if (scenario<=3) {
        saleDialog(s,f);
        if (scenario==0) f->page.sale.selected=0; // Down was not acknowledged.
        if (scenario==1) f->page.sale.selected=5; // Unrequested selection.
        if (scenario==2) { f->page.sale.selected=1; ++f->page.sale.serial; }
        if (scenario==3) { f->page.sale.selected=1; ++f->page.sale.drops[0].instance; }
        Tick(s,f,9.6);
    } else if (scenario==4) {
        saleSubmit(s,f); f->page.result=40; f->page.sale.selected=0; Tick(s,f,11);
    } else if (scenario==5) {
        saleSubmit(s,f); f->page.phase=25; Tick(s,f,68);
    } else if (scenario==6) {
        saleDialog(s,f); [s stop:@"manual"]; Tick(s,f,10);
    } else if (scenario==7) {
        f->page.resultEntryHash[0]^=1; Tick(s,f,8);
    } else {
        f->page.phase=18; f->page.menu=f->page.requestedMenu=30; Tick(s,f,8);
    }
    const auto count=f->actions.size(); Tick(s,f,70);
    Check(!s.active && f->actions.size()==count,"sale identity, basket, missing receipt, timeout and stop failures never retry");
}
for (unsigned scenario=0;scenario<4;++scenario) {
    f=Fixture(); s=[[PHStageSession alloc] initWithEngine:f battle:f teams:f];
    NSMutableDictionary *config=[Config() mutableCopy]; config[@"stageProgression"]=@{@"sellDrops":@YES};
    [s configure:config]; [s start:Frame() time:1]; Tick(s,f,1.3); Enter(s,f);
    f->page.sale.known=true; f->page.sale.count=scenario==0 ? 0 : 1;
    f->page.sale.drops[0]={1001,100,0,scenario==1};
    if (scenario==2) f->page.sale.keptEvolution=1;
    if (scenario==3) f->page.sale.keptStackable=1;
    Result(s,f);
    Check(s.active && f->actions.back()==PHStageResult && f->actions.size()==4 && ![[s snapshot][@"soldDrops"] unsignedIntValue],
        "zero, locked, evolution-only and stackable-only results go directly to Next without a sale");
}
for (bool stackable : {false,true}) {
    f=Fixture(); s=saleStart(f,true);
    if (stackable) f->page.sale.keptStackable=0; else f->page.sale.keptEvolution=0;
    Tick(s,f,8);
    Check(!s.active && f->actions.size()==4,"changed preservation classification cancels an open transaction");
}
f=Fixture(); s=Start(f); Enter(s,f); Result(s,f);
Check(![[s snapshot][@"sellDrops"] boolValue] && f->actions.back()==PHStageResult,"legacy/default-off run never reads or sells drops");
f=Fixture(); s=saleStart(f); [s configure:Config()];
Check(!s.active && f->actions.back()==PHStageSaleOpen,"turning sale off revokes the pending transaction");
