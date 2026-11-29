// The engine fixture pairs input immediately; multi-frame timing, raw/frame
// banks and every-frame cancellation are covered in the native fixture.
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,8); Tick(s,f,5);
Check(f->actions.back()==PHStageRewardHold && [[s snapshot][@"rewardHolds"] intValue]==1,
    "reward entrance starts one hold without the ordinary one-second tap delay");
const auto heldActions=f->actions.size(); Tick(s,f,5.3); Tick(s,f,6.5);
Check(f->actions.size()==heldActions,"same count subpage never resends an expired hold");
f->page.result=9; Tick(s,f,7); f->page.result=10; Tick(s,f,7.3);
Check(f->actions.size()==heldActions+2 && [[s snapshot][@"rewardHolds"] intValue]==3,
    "each freshly observed reward/EXP count has a separately bound hold");
f->page.result=15; f->page.presentation.rankSkipVisible=true; Tick(s,f,7.6); Tick(s,f,8.2);
Check(f->actions.back()==PHStageRankSkip,"counting hands the later rank animation to its existing Skip action");
f->page.presentation.rankSkipDone=true; f->page.presentation.rankSkipVisible=false;
f->page.result=40; Tick(s,f,8.5); Tick(s,f,9.6);
Check(f->actions.back()==PHStageResult && [[s snapshot][@"completed"] intValue]==0,
    "holding EXP never substitutes for Next or fresh Clear receipt");

for (unsigned changed=0;changed<5;++changed) {
    f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,10); Tick(s,f,5);
    const auto actions=f->actions.size();
    if (changed==0) [s stop:@"Stop during reward count"];
    if (changed==1) f->page.inputQuiet=false;
    if (changed==2) f->page.resultEntryHash[0]^=1;
    if (changed==3) f->page.deckBytes[10]^=1;
    Tick(s,f,changed==4 ? 35.1 : 5.3);
    Check(!s.active && f->actions.size()==actions,"Stop, user touch, changed entry/deck or stalled counting never repeats a hold");
}
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,10); f->page.resultFloor=9; Tick(s,f,5);
Check(!s.active && f->actions.size()==3,"wrong result cannot start a reward hold");
f=Fixture(); s=Start(f); Enter(s,f); resultPage(f,81,10); f->deferred=true; Tick(s,f,5);
Check(s.active && f->actions.size()==3 && ![[s snapshot][@"rewardHeld"] boolValue],"deferred count input does not consume its lease");
f->deferred=false; Tick(s,f,5.3);
Check(f->actions.back()==PHStageRewardHold && [[s snapshot][@"rewardHeld"] boolValue],"ready count starts after deferral");
// A staged input frame cannot suppress the overall result deadline.
f->inputStaged=true; Tick(s,f,185.1);
Check(!s.active,"result deadline is checked before ongoing input work");
