#import <Foundation/Foundation.h>
#include <cstdio>
#include <vector>
#define PH_STAGE_TESTS 1
#include "../src/PHStageNative.mm"

static std::vector<uint8_t> guest(0x3000000), menu(3169336), objects(40000), input(PHOrbInputBytes);
static const uintptr_t Header=reinterpret_cast<uintptr_t>(guest.data()), Menu=reinterpret_cast<uintptr_t>(menu.data()),
    Objects=reinterpret_cast<uintptr_t>(objects.data()), Input=reinterpret_cast<uintptr_t>(input.data());
static unsigned failures, writes, scrolls, costs;
static bool failWrite, invisible, changeDeckOnTransform, changeEntryOnTransform, changeTipsOnTransform, changeSaleOnTransform, codeValid=true;
static bool saleGeometry, changeStageOnTransform, changeSaleTypeOnTransform;
static uintptr_t unreadableSaleByte, unreadableInputByte;
static unsigned presentationChangeOnTransform;
static void Check(bool condition,const char *why) {
    if (!condition) { ++failures; std::fprintf(stderr,"FAIL: %s\n",why); }
}
static bool Mapped(uintptr_t p,size_t length) {
    for (auto *bytes : {&guest,&menu,&objects,&input}) {
        uintptr_t base=reinterpret_cast<uintptr_t>(bytes->data());
        if (p >= base && p-base <= bytes->size() && length <= bytes->size()-(p-base)) return true;
    }
    return false;
}
template<class T> static void Put(uintptr_t p,T value) { std::memcpy(reinterpret_cast<void *>(p),&value,sizeof(value)); }
BOOL PHReadMemory(uintptr_t p,void *out,size_t length) {
    if (unreadableSaleByte && p <= unreadableSaleByte && unreadableSaleByte-p < length) return NO;
    if (unreadableInputByte && p <= unreadableInputByte && unreadableInputByte-p < length) return NO;
    if (!Mapped(p,length)) return NO;
    std::memcpy(out,reinterpret_cast<void *>(p),length);
    if (changeDeckOnTransform && p == Header+PHOrbTransformEnabledRVA) {
        changeDeckOnTransform=false; Put<uint8_t>(Header+PHSaveRVA+PHPrimaryDecksOffset+10,1);
    }
    if (changeEntryOnTransform && p == Header+PHOrbTransformEnabledRVA) {
        changeEntryOnTransform=false; Put<int16_t>(Header+PHStageEntryHandlerRVA+56,600);
    }
    if (changeTipsOnTransform && p == Header+PHOrbTransformEnabledRVA) {
        changeTipsOnTransform=false; Put<uint16_t>(Objects+256+338,8);
    }
    if (changeSaleOnTransform && p == Header+PHOrbTransformEnabledRVA) {
        changeSaleOnTransform=false; Put<uint32_t>(Header+PHSaveRVA+PHStageDropInstancesOffset,9999);
    }
    if (changeSaleTypeOnTransform && p == Header+PHOrbTransformEnabledRVA) {
        changeSaleTypeOnTransform=false; Put<uint8_t>(Header+0x1000000+840*100+80,0);
    }
    if (changeStageOnTransform && p == Header+PHOrbTransformEnabledRVA) {
        changeStageOnTransform=false; Put<uint16_t>(Header+PHSaveRVA+PHStageParentsOffset+54,5);
    }
    if (presentationChangeOnTransform && p == Header+PHOrbTransformEnabledRVA) {
        const unsigned change=presentationChangeOnTransform; presentationChangeOnTransform=0;
        if (change == 1) Put<uint32_t>(Menu+PHStageDropInstanceOffset,9002);
        if (change == 2) Put<uint32_t>(Menu+9964,0x1007);
        if (change == 3) Put<float>(Menu+PHStageDetailBaseOffset+620,1);
        if (change == 4) Put<uint8_t>(Header+PHBattleEntryHashRVA,2);
        if (change == 5) StageTestInputTime=101.25;
        if (change == 6) Put<uintptr_t>(Header+PHStageRevealOwnerRVA,Objects+8100);
    }
    return YES;
}
BOOL PHMemoryHasProtection(uintptr_t p,size_t length,vm_prot_t required,vm_prot_t forbidden) {
    return Mapped(p,length);
}
BOOL PHWriteData(uintptr_t p,const void *bytes,size_t length) {
    ++writes;
    if (failWrite || p != Header+PHBattleInputRVA || length != sizeof(uintptr_t)) return NO;
    std::memcpy(reinterpret_cast<void *>(p),bytes,length); return YES;
}
BOOL PHValidateGuest(const mach_header_64 *header,NSString **reason) { return codeValid; }
BOOL PHAddressIsGuestCode(uintptr_t p,const mach_header_64 *header) { return Mapped(p,64); }
static int Cost(uintptr_t save,uintptr_t parent,uintptr_t floor) {
    ++costs; Check(save==Header+PHSaveRVA+0x8f80,"effective stamina getter receives native save subobject");
    return 10;
}
static int StageTestRectangle(uintptr_t window,uintptr_t part,int16_t *rect,int margin) {
    if (invisible) return 0;
    if (saleGeometry) {
        float geometry[4]{}; std::memcpy(geometry,reinterpret_cast<void *>(part+24),sizeof(geometry));
        rect[0]=int16_t(geometry[2]-geometry[0]*0.5f); rect[1]=int16_t(geometry[3]-geometry[1]*0.5f);
        rect[2]=int16_t(geometry[0]); rect[3]=int16_t(geometry[1]); return 1;
    }
    int16_t bounds[]={48,400,540,80}; std::memcpy(rect,bounds,sizeof(bounds)); return 1;
}
static void Scroll(uintptr_t window,int bank,int y) {
    ++scrolls; invisible=false;
    if (saleGeometry) {
        int32_t offset=0; float centre=0;
        Read(window+28+32u*unsigned(bank),offset); Read(Objects+1024+36,centre);
        Put<float>(Objects+1024+36,centre+float(y-offset)); Put<int32_t>(window+28+32u*unsigned(bank),y);
    }
}
static PHBattleFrame Frame() {
    PHBattleFrame f{}; f.header=Header; f.player=42; f.epoch=7; f.ready=f.enabled=true; return f;
}
static void Seed() {
    for (auto *v : {&guest,&menu,&objects,&input}) std::fill(v->begin(),v->end(),0);
    writes=scrolls=costs=0; failWrite=invisible=changeDeckOnTransform=changeEntryOnTransform=changeTipsOnTransform=false; codeValid=true;
    changeSaleOnTransform=saleGeometry=changeStageOnTransform=changeSaleTypeOnTransform=false;
    unreadableSaleByte=unreadableInputByte=0;
    presentationChangeOnTransform=0;
    StageTestInputTime=100;
    StageTestCalls={Cost,StageTestRectangle,Scroll};
    const uintptr_t save=Header+PHSaveRVA, parent=save+PHStageParentsOffset;
    Put<uint32_t>(save+PHPlayerIDOffset,42); Put<uint16_t>(save+PHMaxDecksOffset,1);
    Put<uint32_t>(save+PHStageOwnHelperOffset,7001); Put<uint16_t>(save+PHStageStaminaOffset,100);
    Put<uint16_t>(save+PHStageStaminaOffset+2,100);
    Put<uintptr_t>(Header+PHSceneTableRVA+8,Header+PHStageMenuObjectRVA);
    Put<uintptr_t>(Header+PHStageMenuObjectRVA+88,Menu); Put<uintptr_t>(Header+PHStageMenuImplRVA,Menu);
    Put<uintptr_t>(Menu,Header+PHStageMenuObjectRVA); Put<uint16_t>(Menu+3790,18);
    Put<uint32_t>(Menu+7644,30); Put<uint32_t>(Menu+7648,30); Put<uint16_t>(Menu+7760,700);
    Put<uint8_t>(Menu+7713,20); Put<int16_t>(Menu+10184,-1);
    Put<uintptr_t>(Menu+3704,Objects); Put<uintptr_t>(Objects+16,Objects+256);
    Put<uintptr_t>(Objects+24,Header+PHStageFloorsHandlerRVA);
    Put<uintptr_t>(Header+PHStageFloorsHandlerRVA,Header+PHStageFloorsVtableRVA);
    Put<uint32_t>(Objects+256+344,1); Put<float>(Objects+256+364,1);
    Put<uintptr_t>(Objects+256+416,Objects+1024); Put<uint16_t>(Objects+1024+42,9626);
    Put<uintptr_t>(Objects+1024,Header+PHStageButtonVtableRVA);
    Put<uintptr_t>(Objects+1024+64,Objects+256); Put<float>(Objects+1024+28,80);
    Put<float>(Objects+1024+20,-160); Put<int8_t>(Objects+1024+79,0);
    Put<uintptr_t>(Header+PHBattleInputRVA,Input);
    Put<uintptr_t>(Header+PHStageClockRVA,Menu); // Mapped native clock with sync disabled.
    Put<uint16_t>(save+PHStageEventBucketsOffset+2*((7*700+11)&1023),UINT16_MAX);
    Put<uint32_t>(save+PHStageParentCountOffset,1); Put<uint32_t>(save+PHStageParentBucketsOffset+4*(700&511),0);
    Put<uint16_t>(parent+30,700); Put<uint16_t>(parent+36,1);
    Put<uint16_t>(save+PHStageFloorsOffset+18,3); Put<uint16_t>(save+PHStageFloorsOffset+22,1);
    Put<uint16_t>(Menu+43070,1); Put<uint16_t>(Menu+43072,3);
    std::memset(reinterpret_cast<void *>(save+PHMusicClearBucketsOffset),0xff,512);
    for (const auto &guard : PHStageTextGuards)
        std::memcpy(reinterpret_cast<void *>(Header+guard.rva),guard.bytes,64);
    Put<uint16_t>(Header+PHStageViewportRVA,640); Put<uint16_t>(Header+PHStageViewportRVA+2,1136);
}
static PHStageState ReadPage(id<PHStageEngine> engine) {
    PHStageState s{}; NSString *reason=nil;
    Check([engine read:&s frame:Frame() reason:&reason],"native fixture is readable"); return s;
}
#include "stage_parent_native_fixtures.inc"
#include "stage_special_selection_native_fixtures.inc"
#include "stage_special_repeat_native_fixtures.inc"
#include "stage_entry_native_fixtures.inc"
#include "stage_clear_tips_native_fixtures.inc"
#include "stage_sale_native_fixtures.inc"
#include "stage_team_native_fixtures.inc"
#include "stage_result_animation_native_fixtures.inc"
#include "stage_reward_hold_native_fixtures.inc"
#include "stage_egg_hold_native_fixtures.inc"
int main() { @autoreleasepool {
    Seed(); auto engine=PHCreateStageEngine(); PHStageState s=ReadPage(engine); NSString *reason=nil;
    Check(PHStageFloorPage(s) && s.floors[0].stamina==10 && !s.floors[0].cleared && costs==1,
        "native filtered floor list and bounded Clear reader produce an eligible floor");
    const auto originalInput=input;
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionSent && [engine inputStaged],
        "native floor selection stages a private down frame");
    Check(input==originalInput,"real UIKit touch records remain untouched");
    Check([engine finishInput:&reason] && ![engine inputStaged],"private pointer restores after native frame");
    Check([engine continueInput:Frame() reason:&reason] && [engine inputStaged],"same page gets the paired release only");
    Check([engine finishInput:&reason] && writes==4 && input==originalInput,"down and up leases restore without account or real-input writes");
    Put<uint8_t>(Input+213,1);
    Check(![engine continueInput:Frame() reason:&reason] && writes==4,
        "manual input is observed even without a pending synthetic release");

    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine); invisible=true;
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionDeferred && scrolls==1 && !writes,
        "offscreen row uses native scroll without an entry tap");
    s=ReadPage(engine); Put<uint16_t>(Header+PHSaveRVA+PHStageStaminaOffset,9);
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "fresh effective stamina shortage rejects before input");
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine); Put<uint16_t>(Objects+1024+84,2);
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "disabled native button is never bypassed");
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine); Put<int8_t>(Objects+1024+79,20);
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "invalid bank is rejected before calling native button geometry");
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine); Put<uintptr_t>(Menu+10128,Objects+2048);
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "new modal revokes stale button authority");
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine); Put<uint8_t>(Input+213,1);
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "pending real touch blocks navigation");
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine); changeDeckOnTransform=true;
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "deck change during coordinate conversion is caught at final boundary");
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
    Check([engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]==PHStageActionSent,"begin before cancellation fixture");
    [engine finishInput:&reason]; Put<uint16_t>(Menu+3792,1);
    Check([engine continueInput:Frame() reason:&reason] && ![engine inputStaged] && writes==2,
        "page transition discards pending release instead of sending into new page");
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
    [engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason]; failWrite=true;
    Check(![engine finishInput:&reason] && [engine inputStaged],"failed restoration retains allocated manager and lease");
    failWrite=false; Check([engine finishInput:&reason] && ![engine inputStaged],"restoration retries safely"); [engine cancelInput];
    Seed(); engine=PHCreateStageEngine(); s=ReadPage(engine);
    [engine perform:PHStageSelectFloor floor:3 expected:&s reason:&reason];
    Put<uintptr_t>(Header+PHBattleInputRVA,Objects+8000);
    Check(![engine finishInput:&reason] && ![engine inputStaged] && writes==1,"replacement input manager is not overwritten");

    Seed(); engine=PHCreateStageEngine();
    Put<uint32_t>(Menu+7644,40); Put<uint32_t>(Menu+7648,40); Put<uint16_t>(Menu+7762,3);
    Put<uintptr_t>(Objects+24,Header+PHStageHelperHandlerRVA);
    Put<uintptr_t>(Header+PHStageHelperHandlerRVA,Header+PHStageHelperVtableRVA);
    Put<uintptr_t>(Header+PHStageHelperHandlerRVA+16,Objects+3000);
    Put<uint16_t>(Objects+1024+42,6192); Put<uintptr_t>(Objects+1024,Header+PHStageFriendButtonVtableRVA);
    s=ReadPage(engine);
    Check([engine perform:PHStageSelectHelper floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "reviewed helper button selects the saved own helper");
    [engine finishInput:&reason]; [engine cancelInput]; writes=0;
    Put<uint32_t>(Header+PHSaveRVA+PHStageOwnHelperOffset,0); s=ReadPage(engine);
    Check([engine perform:PHStageSelectHelper floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "missing saved helper does not open helper editing or choose a random friend");

    StageEntrySeed(); engine=PHCreateStageEngine();
    Put<uint16_t>(Header+PHStageEntryHandlerRVA+700,999); // Optional boost cost can be stale.
    s=ReadPage(engine);
    Check(s.entryStamina==10 && [engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "entry rechecks effective ordinary cost instead of stale optional boosted cost");
    [engine finishInput:&reason]; [engine cancelInput]; writes=0;
    Put<uint32_t>(Menu+43600,99); s=ReadPage(engine);
    Check([engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "entry does not spend stamina with a substituted friend");
    Put<uint32_t>(Menu+43600,42); Put<uint8_t>(Menu+7778,2); s=ReadPage(engine);
    Check(s.blocked && [engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "boosted stamina option is not toggled or accepted automatically");
    Put<uint8_t>(Menu+7778,0); Put<uint16_t>(Menu+43586,1); s=ReadPage(engine);
    Check(s.entrySource==1 && [engine perform:PHStageEnter floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "nonordinary source refuses Challenge before stamina is consumed");

    Seed(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+3790,81); Put<uint16_t>(Menu+3792,40);
    Put<int16_t>(Menu+10038,-1); Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset,700);
    Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset+2,3); s=ReadPage(engine);
    Check([engine perform:PHStageResult floor:3 expected:&s reason:&reason]==PHStageActionSent,"verified bound result stages safe acknowledgement");
    [engine finishInput:&reason]; [engine cancelInput]; Put<uint16_t>(Menu+3792,81); s=ReadPage(engine); writes=0;
    Check([engine perform:PHStageResult floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,"sell confirmation never receives a tap");
    Seed(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+3790,81); Put<uint16_t>(Menu+3792,40);
    Put<int16_t>(Menu+10038,-1); Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset,700);
    Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset+2,9); s=ReadPage(engine);
    Check([engine perform:PHStageResult floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,"different floor result refuses even when page fields stayed identical");
    Seed(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+3790,81); Put<uint16_t>(Menu+3792,40);
    Put<int16_t>(Menu+10038,-1); Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset,700);
    Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset+2,3); s=ReadPage(engine);
    Put<uint8_t>(Header+PHBattleEntryHashRVA,1);
    Check([engine perform:PHStageResult floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "changed entry hash between session observation and native action cannot rebind a result tap");
    Seed(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+3790,81); Put<uint16_t>(Menu+3792,85);
    Put<int16_t>(Menu+10038,-1); Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset,700);
    Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset+2,3);
    Put<uint16_t>(Header+PHStageViewportRVA+2,728); s=ReadPage(engine);
    Check([engine perform:PHStageResult floor:3 expected:&s reason:&reason]==PHStageActionRejected && !writes,
        "short reward viewport cannot turn a bottom tap into a member-detail selection");
    Seed(); engine=PHCreateStageEngine(); Put<uint16_t>(Menu+3790,81); Put<uint16_t>(Menu+3792,20);
    Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset,700); Put<uint16_t>(Header+PHSaveRVA+PHBattleDungeonOffset+2,3);
    Put<uintptr_t>(Menu+8264,Objects+256); Put<uint16_t>(Objects+1024+42,8193); s=ReadPage(engine);
    Check([engine perform:PHStageResult floor:3 expected:&s reason:&reason]==PHStageActionSent,
        "rank-up acknowledgement targets only the verified result summary window");
    [engine finishInput:&reason]; [engine cancelInput];
    Seed(); engine=PHCreateStageEngine();
    Put<uint16_t>(Header+PHSaveRVA+PHMusicClearBucketsOffset+2*uint8_t(700*3),0);
    Put<uint16_t>(Header+PHSaveRVA+PHMusicClearRecordsOffset,0);
    PHStageState bad{};
    Check(![engine read:&bad frame:Frame() reason:&reason] && !writes,"cyclic clear chain is unknown, never uncleared");
    Seed(); engine=PHCreateStageEngine(); Put<uintptr_t>(Header+PHSaveRVA+PHStageEventsOffset,Objects+8000);
    Put<uint16_t>(Header+PHSaveRVA+PHStageEventBucketsOffset+2*((7*700+11)&1023),0);
    Check(![engine read:&bad frame:Frame() reason:&reason] && !costs,
        "cyclic discount event chain is rejected before the native cost getter");
    Seed(); engine=PHCreateStageEngine(); Put<uintptr_t>(Header+PHStageClockRVA,1);
    Check(![engine read:&bad frame:Frame() reason:&reason] && !costs,
        "unreadable native server clock blocks the cost getter");
    Seed(); engine=PHCreateStageEngine(); Put<uint8_t>(Header+PHStageTextGuards[0].rva,0);
    Check(![engine read:&bad frame:Frame() reason:&reason] && !writes,"independent navigation fingerprint mismatch blocks feature");
    StageParentNativeCases();
    StageSpecialSelectionNativeCases();
    StageSpecialRepeatNativeCases();
    StageEntryNativeCases();
    StageClearTipsNativeCases();
    StageSaleNativeCases();
    StageTeamNativeCases();
    StageResultAnimationNativeCases();
    StageRewardHoldNativeCases();
    StageEggHoldNativeCases();
    std::printf("Stage reward/egg hold native cases exercised: bounded input, readiness, identity, cancellation and restore faults\n");
    std::printf("stage native: %u failures\n",failures); return failures ? 1 : 0;
} }
