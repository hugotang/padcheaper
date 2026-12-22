#import <Foundation/Foundation.h>
#include <cstdio>
#include <vector>
#define PH_FOUR_TESTS 1
#include "../src/PHFourNative.mm"

static std::vector<uint8_t> guest(0x3000000),menu(3169336),objects(100000),input(PHOrbInputBytes);
static const uintptr_t Header=reinterpret_cast<uintptr_t>(guest.data()),Menu=reinterpret_cast<uintptr_t>(menu.data()),
    Objects=reinterpret_cast<uintptr_t>(objects.data()),Input=reinterpret_cast<uintptr_t>(input.data());
static unsigned failures,writes;
static bool failWrite,codeValid=true,changeOwner;
static void Check(bool ok,const char *why) { if (!ok) { ++failures; std::fprintf(stderr,"FAIL: %s\n",why); } }
template<class T> static void Put(uintptr_t p,T value) { std::memcpy(reinterpret_cast<void *>(p),&value,sizeof(value)); }
static bool Mapped(uintptr_t p,size_t n) {
    for (auto *bytes:{&guest,&menu,&objects,&input}) {
        uintptr_t base=reinterpret_cast<uintptr_t>(bytes->data());
        if (p>=base && p-base<=bytes->size() && n<=bytes->size()-(p-base)) return true;
    }
    return false;
}
BOOL PHReadMemory(uintptr_t p,void *out,size_t n) {
    if (!Mapped(p,n)) return NO;
    std::memcpy(out,reinterpret_cast<void *>(p),n);
    if (changeOwner && p==Header+PHOrbTransformEnabledRVA) {
        changeOwner=false; Put<uintptr_t>(Objects+256+192,Menu+8);
    }
    return YES;
}
BOOL PHMemoryHasProtection(uintptr_t p,size_t n,vm_prot_t required,vm_prot_t forbidden) { return Mapped(p,n); }
BOOL PHWriteData(uintptr_t p,const void *bytes,size_t n) {
    ++writes;
    Check(p==Header+PHBattleInputRVA && n==sizeof(uintptr_t),"only the native input pointer is ever published/restored");
    if (failWrite || p!=Header+PHBattleInputRVA || n!=sizeof(uintptr_t)) return NO;
    std::memcpy(reinterpret_cast<void *>(p),bytes,n); return YES;
}
BOOL PHValidateGuest(const mach_header_64 *header,NSString **reason) { return codeValid; }
BOOL PHAddressIsGuestCode(uintptr_t p,const mach_header_64 *header) { return Mapped(p,64); }
static int FourFixtureRectangle(uintptr_t window,uintptr_t part,int16_t *rect,int margin) {
    float g[4]{}; uintptr_t owner=0;
    if (!Read(part+64,owner) || owner!=window || !PHReadMemory(part+24,g,sizeof(g))) return 0;
    const int16_t bounds[]={int16_t(g[2]-g[0]/2),int16_t(g[3]-g[1]/2),int16_t(g[0]),int16_t(g[1])};
    std::memcpy(rect,bounds,sizeof(bounds)); return 1;
}
static PHBattleFrame Frame() { PHBattleFrame f{}; f.header=Header; f.player=42; f.epoch=7; f.ready=f.enabled=true; return f; }
static void ButtonSeed(uintptr_t w,uintptr_t part,uint16_t action,float y,uintptr_t next=0) {
    Put<uintptr_t>(part,Header+PHStageButtonVtableRVA); Put<uintptr_t>(part+8,next);
    Put<uint16_t>(part+42,action); Put<uintptr_t>(part+64,w); Put<int8_t>(part+79,-1);
    const float geometry[]={540,80,318,y}; std::memcpy(reinterpret_cast<void *>(part+24),geometry,sizeof(geometry));
}
static void WindowSeed(uintptr_t w,uintptr_t callback,uint16_t action,uintptr_t part) {
    Put<int32_t>(w,-1); Put<uintptr_t>(w+192,Menu); Put<uint32_t>(w+344,1);
    Put<float>(w+364,1); Put<float>(w+368,1); Put<uintptr_t>(w+480,callback);
    Put<uintptr_t>(w+416,part); ButtonSeed(w,part,action,740);
}
static void Seed(uint32_t page=260) {
    for (auto *v:{&guest,&menu,&objects,&input}) std::fill(v->begin(),v->end(),0);
    writes=0; failWrite=changeOwner=false; codeValid=true; FourTestRectangle=FourFixtureRectangle;
    for (const auto &g:PHFourTextGuards) std::memcpy(guest.data()+g.rva,g.bytes,64);
    const uintptr_t save=Header+PHSaveRVA,object=Header+PHStageMenuObjectRVA,w=Objects+256;
    Put<uint32_t>(save+PHPlayerIDOffset,42); Put<uint32_t>(save+0x88c0,page==267 ? 23 : 16);
    Put<uintptr_t>(Header+PHBattleInputRVA,Input); Put<float>(Input+2648,-1); Put<float>(Input+2652,-1);
    Put<uintptr_t>(Header+PHSceneTableRVA+8,object); Put<uintptr_t>(object+88,Menu);
    Put<uintptr_t>(Header+PHStageMenuImplRVA,Menu); Put<uintptr_t>(Menu,object);
    Put<uint16_t>(Menu+3790,18); Put<uint32_t>(Menu+7644,page); Put<uint32_t>(Menu+7648,page);
    Put<uint16_t>(Menu+7756,page==260 ? 5 : 11); Put<uint16_t>(Menu+7760,777); Put<uint16_t>(Menu+7762,1);
    Put<int16_t>(Menu+10184,-1); Put<uintptr_t>(Menu+3704,Objects); Put<uintptr_t>(Objects+16,w);
    Put<uint16_t>(Header+PHStageViewportRVA,640); Put<uint16_t>(Header+PHStageViewportRVA+2,960);
    // Independent native dispatch entries: 266 is Room Match, 267 Auto Match.
    Put<uintptr_t>(Header+PHFourDispatchTableRVA+8u*260,Header+PHFourLobbyHandlerRVA);
    Put<uintptr_t>(Header+PHFourDispatchTableRVA+8u*261,Header+PHFourDraftHandlerRVA);
    Put<uintptr_t>(Header+PHFourDispatchTableRVA+8u*262,Header+PHFourDraftHandlerRVA);
    Put<uintptr_t>(Header+PHFourDispatchTableRVA+8u*266,Header+PHFourRoomHandlerRVA);
    Put<uintptr_t>(Header+PHFourDispatchTableRVA+8u*267,Header+PHFourOverviewHandlerRVA);
    const uintptr_t handler=Header+(page==260 ? PHFourLobbyHandlerRVA : page==266 ? PHFourRoomHandlerRVA : PHFourOverviewHandlerRVA);
    Put<uintptr_t>(Objects+24,handler);
    Put<uintptr_t>(handler,Header+(page==260 ? PHFourLobbyVtableRVA : page==266 ? PHFourRoomVtableRVA : PHFourOverviewVtableRVA));
    if (page==260) {
        Put<uintptr_t>(handler+32,w); Put<uint8_t>(handler+40,1);
        WindowSeed(w,Header+PHFourLobbyCallbackRVA,9627,Objects+1024);
        ButtonSeed(w,Objects+1024,9627,500,Objects+1536);
        ButtonSeed(w,Objects+1280,9625,640,Objects+1024);
        ButtonSeed(w,Objects+1536,9628,780);
        Put<uintptr_t>(w+416,Objects+1280); // List order must not choose Room Match.
    } else if (page==266) {
        Put<uint8_t>(handler+20,1); WindowSeed(w,Header+PHFourRoomCallbackRVA,9625,Objects+1024);
    } else {
        Put<uintptr_t>(handler+40,w); Put<uintptr_t>(handler+24,Objects+2048);
        WindowSeed(w,Header+PHFourOverviewCallbackRVA,41,Objects+1024);
    }
}
static void DraftSeed(uint32_t page=261) {
    Seed(); const uintptr_t save=Header+PHSaveRVA,h=Header+PHFourDraftHandlerRVA,data=Menu+60000,shared=Header+PHFourSharedRVA;
    Put<uint16_t>(Menu+7756,11);
    Put<uint32_t>(save+0x88c0,23);
    // Recorded extra-skill selection; it is independent of floor 4vslc.
    Put<uint32_t>(save+PHOrbLeaderExtraSelectionOffset,10000051);
    Put<uint32_t>(Menu+7644,page); Put<uint32_t>(Menu+7648,page); Put<uintptr_t>(Objects+24,h);
    Put<uintptr_t>(h,Header+PHFourDraftVtableRVA); Put<uintptr_t>(h+32,data); Put<uintptr_t>(Objects+256+480,Header+PHFourDraftCallbackRVA);
    Put<uint8_t>(Header+PHFourSeatRVA,1); Put<uint16_t>(Header+PHFourDraftPhaseRVA,7); Put<uint16_t>(Header+PHFourDraftStepRVA,0);
    Put<uint16_t>(data+81456,page==261 ? 3 : 1); Put<int16_t>(data+81444,-1); Put<int32_t>(data+81388,-1);
    Put<float>(Header+PHFourDraftFadeRVA,1); Put<uint8_t>(data+80768,1); Put<uint64_t>(data+80760,mach_absolute_time());
    mach_timebase_info_data_t tb{}; mach_timebase_info(&tb);
    Put<uint32_t>(Header+PHOrbMultiClockNumeratorRVA,tb.numer); Put<uint32_t>(Header+PHOrbMultiClockDenominatorRVA,tb.denom);
    Put<uint16_t>(save+PHStageEventBucketsOffset+22,UINT16_MAX);
    Put<uint32_t>(save+PHStageParentCountOffset,1); Put<uint32_t>(save+PHStageParentBucketsOffset+4u*(777&511),0);
    Put<uint16_t>(save+PHStageParentsOffset+30,777); Put<uint16_t>(save+PHStageParentsOffset+36,1); Put<uint16_t>(save+PHStageParentsOffset+38,0);
    Put<uint16_t>(save+0x88ca,777); Put<uint32_t>(shared+0x14bf8,777); Put<uint32_t>(shared+0x14bf4,123);
    Put<uintptr_t>(shared+0x14c40,Objects+5500); Put<uint32_t>(Objects+5524,1); Put<uint16_t>(Objects+5500,1);
    Put<uint16_t>(save+PHStageFloorsOffset+18,1); Put<uint32_t>(save+PHStageFloorsOffset+124,1);
    // Keep the string object away from the native window at +256..+743;
    // its pointer would otherwise overwrite the window's alpha/target fields.
    Put<uintptr_t>(save+PHFourFloorStringsOffset,Objects+3000); Put<uintptr_t>(Objects+3016,Objects+3200);
    const char option[]="|4vslc:9000100"; std::memcpy(reinterpret_cast<void *>(Objects+3201),option,sizeof(option));
    Put<uint32_t>(save+PHBattleCatalogCountOffset,110); Put<uint32_t>(save+PHOrbLeaderCatalogRecordsOffset,110); Put<uintptr_t>(save+PHBattleCatalogPointerOffset,Objects+6000);
    for (unsigned i=0;i<6;++i) {
        const uintptr_t row=Objects+6000+840u*(100+i);
        Put<uint32_t>(row,9000100+i); Put<int8_t>(row+12,i%5); Put<int8_t>(row+204,-1); Put<int8_t>(row+216,-1);
        if (i) {
            const uintptr_t c=shared+85720+140u*(i-1);
            Put<float>(c,96+200*((i-1)%3)); Put<float>(c+4,i<=3 ? 660 : 800); Put<uint32_t>(c+8,9000100+i);
        }
    }
}
static void IntroSeed(uint32_t kind=25,uint16_t phase=0,uint32_t page=261) {
    DraftSeed(page); const uintptr_t data=Menu+60000;
    Put<uint16_t>(data+81456,page==261 ? 2 : 0); // Constructor: input flag is not set yet.
    Put<uint16_t>(Header+PHFourDraftPhaseRVA,phase);
    Put<uint8_t>(data+80768,0); Put<uint64_t>(data+80760,0);
    Put<uint32_t>(Header+PHOrbMultiClockDenominatorRVA,0);
    // Before the roulette finishes, the queued floor differs from list[0].
    Put<uint16_t>(Header+PHSaveRVA+PHStageParentsOffset+36,3);
    Put<uint32_t>(Objects+5524,3); Put<uint16_t>(Objects+5500,3);
    Put<uint32_t>(data+81428,kind); Put<uintptr_t>(data+81432,kind ? Objects+4096 : 0);
    if (kind) {
        WindowSeed(Objects+4096,Header+PHFourDraftCallbackRVA,0,Objects+5000);
        Put<float>(Objects+4096+364,.25f); // Fading wait overlay is not an input target.
    }
    Put<float>(Objects+256+364,.5f); Put<float>(Header+PHFourDraftFadeRVA,0);
    for (unsigned i=0;i<5;++i) Put<uint32_t>(Header+PHFourSharedRVA+85720+140u*i+8,0);
}
static void ReadySeed(uint32_t page=261,uint32_t layout=2,uint32_t display=0) {
    DraftSeed(page); const uintptr_t data=Menu+60000,shared=Header+PHFourSharedRVA;
    Put<uint16_t>(Header+PHFourDraftPhaseRVA,9); Put<uint32_t>(Menu+46036,0x811);
    Put<float>(Header+PHFourStartTargetRVA,1); Put<float>(Header+PHFourStartCurrentRVA,1);
    Put<uint32_t>(Header+PHStageLayoutRVA,layout); Put<uint32_t>(Header+PHFourDisplayModeRVA,display);
    Put<uint16_t>(Header+PHStageViewportRVA+2,1200);
    // Runtime sprite table: native 1209 height, independent of button fixtures.
    Put<uintptr_t>(Header+PHFourResourcesRVA,Menu+200000); Put<uintptr_t>(Menu+200016,Menu+210000);
    Put<uint16_t>(Menu+210000+16*1209+10,24);
    for (unsigned seat=0;seat<4;++seat) {
        Put<uint32_t>(shared+9408u*seat+28,seat+1);
        for (unsigned i=0;i<4;++i) Put<uint32_t>(shared+85064+16u*seat+4u*i,9000101+i);
    }
    Put<uint64_t>(data+80760,mach_absolute_time());
}
int main() { @autoreleasepool {
    for (uint32_t page:{261u,262u}) for (uint32_t modal:{39u,40u}) {
        DraftSeed(page); const uintptr_t data=Menu+60000,shared=Header+PHFourSharedRVA;
        Put<uint32_t>(Header+PHStageLayoutRVA,2); Put<uint16_t>(Header+PHStageViewportRVA+2,1200);
        Put<uint32_t>(Menu+46036,0x800);
        for (unsigned i=0;i<4;++i) Put<uint32_t>(shared+85064+16+4*i,9000101+i);
        auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && s.canFinishDraft && !s.canRefresh &&
            [engine perform:PHFourFinishDraft candidate:0 expected:&s reason:nil] && [engine finishInput:nil],
            "native full roster exposes OK on the custom 9720 hitbox");
        Put<int32_t>(Objects+256,9720);
        Check([engine continueInput:Frame() reason:nil] && [engine finishInput:nil],"OK releases through the native tracked button");
        Put<int32_t>(Objects+256,-1);
        Put<uint32_t>(data+81428,modal); Put<uintptr_t>(data+81432,Objects+4096);
        Put<uint16_t>(data+81456,page==261 ? 2 : 0);
        WindowSeed(Objects+4096,Header+PHFourDraftCallbackRVA,modal==39 ? 9721 : 9722,Objects+5000);
        Check([engine read:&s frame:Frame() reason:nil] && !s.blocked && s.canAcceptDraft &&
            !s.canFinishDraft && !s.canRefresh && [engine perform:PHFourAcceptDraft candidate:0 expected:&s reason:nil] &&
            [engine finishInput:nil],"owned native dialog remains usable after main host input flag is cleared");
        Put<int32_t>(Objects+4096,modal==39 ? 9721 : 9722);
        Check([engine continueInput:Frame() reason:nil] && [engine finishInput:nil],"confirmation releases using its own window tracking");
        Put<uintptr_t>(Objects+4096+192,Menu+8);
        const unsigned before=writes;
        Check([engine read:&s frame:Frame() reason:nil] && s.blocked && !s.canAcceptDraft &&
            ![engine perform:PHFourAcceptDraft candidate:0 expected:&s reason:nil] && writes==before,
            "foreign confirmation owner cannot receive a draft tap");
    }
    for (uint16_t category:{0u,5u,11u}) {
        Seed(); Put<uint16_t>(Menu+7756,category); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && s.page==PHFourLobby && s.interactive &&
            PHFourButtonID(PHFourOpen,s)==9627,"verified lobby accepts a retained category before native Auto Match assigns 11");
    }
    for (uint32_t page:{267u,261u,262u}) {
        if (page==267) Seed(page); else DraftSeed(page);
        Put<uint16_t>(Menu+7756,5); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && s.page==PHFourOther && !s.interactive &&
            !PHFourRoute(s) && ![engine perform:PHFourOpen candidate:0 expected:&s reason:nil] && !writes,
            "category11 remains mandatory after the lobby, including both draft roles");
    }
    {
        Seed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && [engine perform:PHFourOpen candidate:0 expected:&s reason:nil] &&
            [engine finishInput:nil],"category5 lobby begins a paired native Auto Match touch");
        Put<int32_t>(Objects+256,9627); Put<uint16_t>(Menu+7756,11);
        const unsigned before=writes;
        Check(![engine continueInput:Frame() reason:nil] && writes==before,
            "inherited category is still frozen during an input lease; an unexpected change revokes release");
        [engine cancelInput];
    }
    {
        DraftSeed(); auto engine=PHCreateFourEngine(); PHFourState s{}; NSString *reason=nil;
        Put<uint32_t>(Header+PHFourSharedRVA+85720+4*140+8,0);
        Check(![engine read:&s frame:Frame() reason:&reason] && !std::strcmp(s.readStage,"draft-candidate") &&
            s.readIndex==4 && s.candidates[0].id==9000101 && s.candidates[4].id==0 &&
            [reason containsString:@"draft-candidate"] && !writes,
            "partial candidate failure preserves exact checkpoint, row and preceding observed cards");
        DraftSeed(); Put<uint16_t>(Objects+5500,2);
        Check(![engine read:&s frame:Frame() reason:&reason] && !std::strcmp(s.readStage,"draft-source") && s.readIndex==-1,
            "floor provenance failure is distinguishable from a candidate read failure");
        Seed(); codeValid=false;
        Check(![engine read:&s frame:Frame() reason:&reason] && !std::strcmp(s.readStage,"code") && !s.valid,
            "code refusal clears stale native state before capture");
    }
    for (uint32_t page:{261u,262u}) for (uint32_t kind:{24u,25u,26u}) {
        IntroSeed(kind,0,page); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && s.blocked && s.wait==PHFourWaitPlayers &&
            s.hostKnown && s.modalOwned && s.eventSourceKnown && !s.draftSourceKnown && !s.interactive,
            "native matching layout is passively identified despite fading windows and unfinished floor");
        Check(![engine perform:PHFourPick candidate:0 expected:&s reason:nil] && !writes,
            "recognized wait dialog never authorizes any touch");
    }
    for (uint32_t page:{261u,262u}) for (uint16_t phase=1;phase<=6;++phase) {
        IntroSeed(0,phase,page); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && !s.blocked && s.wait!=PHFourWaitNone &&
            !s.interactive && !s.leader && !s.candidates[0].id && !writes,
            "intro animation waits without reading an unavailable leader, candidates or active timer");
    }
    for (uint32_t page:{261u,262u}) for (unsigned failure=0;failure<16;++failure) {
        IntroSeed(25,0,page); auto engine=PHCreateFourEngine(); PHFourState s{}; const uintptr_t data=Menu+60000;
        if (failure==0) Put<uint32_t>(data+81428,19); // native network error
        if (failure==1) Put<uint32_t>(data+81428,43); // user-opened details
        if (failure==2) Put<uintptr_t>(Objects+4096+192,Menu+8);
        if (failure==3) Put<uintptr_t>(Objects+4096+480,Header+PHFourOverviewCallbackRVA);
        if (failure==4) Put<uintptr_t>(Menu+10128,Objects+4096);
        if (failure==5) Put<int16_t>(Menu+10184,0);
        if (failure==6) Put<uint16_t>(data+81456,0x103);
        if (failure==7) Put<uint32_t>(Menu+46036,0x40);
        if (failure==8) Put<uintptr_t>(data+81432,0);
        if (failure==9) Put<uint8_t>(Header+PHFourSharedRVA+0x14c30,1);
        if (failure==10) Put<uint8_t>(Input+214,1);
        if (failure==11) Put<uint32_t>(Header+PHFourSharedRVA+85064+16,9000101);
        if (failure==12) Put<uintptr_t>(Objects+256+192,Menu+8);
        if (failure==13) Put<uint16_t>(Header+PHFourDraftPhaseRVA,2); // wait modal must be gone before roulette
        if (failure==14) Put<uint16_t>(data+81456,page==261 ? 0 : 2);
        if (failure==15) Put<uintptr_t>(Header+PHFourDispatchTableRVA+8u*page,Header+PHFourRoomHandlerRVA);
        const bool ok=[engine read:&s frame:Frame() reason:nil];
        Check((!ok || s.wait==PHFourWaitNone) && !writes,
            "error, foreign modal, context change, user touch and unknown host cannot borrow passive waiting");
    }
    for (uint32_t page:{260u,267u}) {
        Seed(page); auto engine=PHCreateFourEngine(); PHFourState state{};
        Check([engine read:&state frame:Frame() reason:nil] && state.interactive,"native lobby/overview is independently readable");
        Check([engine perform:page==260 ? PHFourOpen : PHFourFind candidate:0 expected:&state reason:nil],"native button stages a down");
        uintptr_t privateManager=0; Read(Header+PHBattleInputRVA,privateManager);
        Check(privateManager!=Input && reinterpret_cast<uint8_t *>(privateManager)[214],"private down manager published");
        float x=0,y=0;
        if (privateManager && privateManager!=Input) {
            std::memcpy(&x,reinterpret_cast<const void *>(privateManager+4),sizeof(x));
            std::memcpy(&y,reinterpret_cast<const void *>(privateManager+8),sizeof(y));
        }
        Check(x==318 && y==(page==260 ? 500 : 740),"native point hits Auto Match, outside adjacent Room Match and practice buttons");
        Check([engine finishInput:nil] && [engine inputPending],"down pointer restored while paired up remains pending");
        Put<int32_t>(Objects+256,page==260 ? 9627 : 41);
        Check([engine continueInput:Frame() reason:nil],"matching tracked button permits paired release");
        Check([engine finishInput:nil] && ![engine inputPending],"release clears the gesture lease");
        uintptr_t restored=0; Read(Header+PHBattleInputRVA,restored); Check(restored==Input,"original pointer restored");
        for (size_t i=0;i<2664;++i) Check(input[i]==0 || (i>=2648 && i<2656),"real manager untouched");
    }
    {
        Seed(267); auto engine=PHCreateFourEngine(); PHFourState s{};
        Put<uint32_t>(Objects+2048,3); Put<uintptr_t>(Objects+2056,Objects+4096);
        WindowSeed(Objects+4096,Header+PHFourOverviewCallbackRVA,42,Objects+5000);
        Check([engine read:&s frame:Frame() reason:nil] && s.page==PHFourQueueConfirm && s.interactive,"only kind-3 queue modal accepted");
        Put<uint32_t>(Objects+2048,2);
        Check([engine read:&s frame:Frame() reason:nil] && s.blocked,"information dialog is never queue confirmation");
    }
    {
        Seed(266); auto engine=PHCreateFourEngine(); PHFourState s{}; NSString *reason=nil;
        Check([engine read:&s frame:Frame() reason:&reason] && s.page==PHFourOther && !s.interactive &&
            [reason containsString:@"ルームマッチ"],"Room Match is identified and rejected before inspecting its controls");
        Check(![engine perform:PHFourFind candidate:0 expected:&s reason:nil] && !writes,"Room Match never emits find-opponents input");
        Seed(267); Put<uint32_t>(Header+PHSaveRVA+0x88c0,16);
        Check([engine read:&s frame:Frame() reason:nil] && !s.interactive,"Auto Match page with stale lobby variant cannot act");
        Seed(267); Put<uintptr_t>(Header+PHFourDispatchTableRVA+8u*267,Header+PHFourRoomHandlerRVA);
        Check(![engine read:&s frame:Frame() reason:nil] && !writes,"wrong native dispatch table is not accepted as Auto Match");
    }
    {
        Seed(); auto engine=PHCreateFourEngine(); PHFourState s{}; [engine read:&s frame:Frame() reason:nil];
        Put<uint16_t>(Objects+1024+42,9650);
        Check(![engine perform:PHFourOpen candidate:0 expected:&s reason:nil] && !writes,
            "missing Auto Match never falls back to the visible Room Match button");
        Seed(); [engine read:&s frame:Frame() reason:nil];
        Check([engine perform:PHFourOpen candidate:0 expected:&s reason:nil] && [engine finishInput:nil],"Auto Match down staged");
        Put<int32_t>(Objects+256,9625); unsigned before=writes;
        Check(![engine continueInput:Frame() reason:nil] && writes==before,"Room Match tracking cannot acknowledge Auto Match down");
        [engine cancelInput];
    }
    {
        Seed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Put<uint32_t>(Header+PHSaveRVA+0x88c0,23); Put<uint32_t>(Menu+7648,267); Put<uint16_t>(Menu+3790,17);
        Put<uint16_t>(Menu+7756,11);
        Check([engine read:&s frame:Frame() reason:nil] && s.page==PHFourTransition && !s.interactive,
            "lobby16 to Auto Match23 transition waits without reading a stale handler");
    }
    for (uint32_t page:{261u,262u}) {
        Seed(267); auto engine=PHCreateFourEngine(); PHFourState s{};
        Put<uint32_t>(Menu+7648,page); Put<uint16_t>(Menu+3790,17);
        Check([engine read:&s frame:Frame() reason:nil] && s.page==PHFourTransition &&
            !s.interactive && PHFourRoute(s) && !writes,
            "recorded native request to either draft entry waits with the overview host still installed");
        Put<uint16_t>(Menu+3790,18);
        Check([engine read:&s frame:Frame() reason:nil] && !PHFourRoute(s) && !writes,
            "draft destination is only accepted at the native menu transition phase");
    }
    for (unsigned failure=0;failure<5;++failure) {
        Seed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil],"failure fixture captured");
        if (failure==0) Put<uint32_t>(Header+PHSaveRVA+0x88c0,23);
        if (failure==1) Put<uintptr_t>(Objects+1024+8,Objects+1024);
        if (failure==2) Put<uint8_t>(Input+214,1);
        if (failure==3) changeOwner=true;
        if (failure==4) guest[PHFourTextGuards[0].rva]^=1;
        Check(![engine perform:PHFourOpen candidate:0 expected:&s reason:nil] && writes==0,
            "wrong variant, cyclic button list, real touch, changed owner and code mismatch reject before write");
    }
    {
        Seed(); auto engine=PHCreateFourEngine(); PHFourState s{}; [engine read:&s frame:Frame() reason:nil];
        Check([engine perform:PHFourOpen candidate:0 expected:&s reason:nil],"restore fixture stages down");
        uintptr_t manager=0; Read(Header+PHBattleInputRVA,manager); failWrite=true;
        Check(![engine finishInput:nil] && [engine inputStaged] && ![engine inputPending],"restore failure retains allocation but revokes intent");
        const uint8_t *bytes=reinterpret_cast<const uint8_t *>(manager);
        Check(!bytes[213] && !bytes[214] && !bytes[215] && !bytes[219] && !bytes[1336+214],"both banks cleared while restore is retried");
        failWrite=false; Check([engine finishInput:nil],"later frame restores without replay");
    }
    for (uint32_t page:{261u,262u}) {
        DraftSeed(page); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check(Window(Objects+256,Menu,Header+PHFourDraftCallbackRVA),"draft metadata does not overlap the native window fixture");
        Check([engine read:&s frame:Frame() reason:nil] && s.page==PHFourDraft && s.interactive && s.leader==9000100 &&
            s.candidates[4].id==9000105 && s.candidates[4].selectable,"draft uses fixed leader, native candidate centres and live timer");
        Check([engine perform:PHFourPick candidate:4 expected:&s reason:nil] && [engine inputStaged] &&
            [engine finishInput:nil] && [engine inputPending],"candidate uses private native down");
        Put<int32_t>(Menu+60000+81388,800);
        Check([engine continueInput:Frame() reason:nil] && [engine finishInput:nil],"draft drag origin permits only its paired short release");
        Put<uint32_t>(Header+PHFourSharedRVA+85064+16,9000105);
        Check([engine read:&s frame:Frame() reason:nil] && !s.candidates[4].selectable,"selected card can never be tapped again");
        Put<uint8_t>(Menu+60000+80768,0);
        Check([engine read:&s frame:Frame() reason:nil] && !s.interactive,"retired timer closes selection window");
        Put<uint16_t>(Menu+60000+81456,page==261 ? 0x103 : 0x101);
        Check([engine read:&s frame:Frame() reason:nil] && s.blocked,"native host overlay blocks draft");
    }
    for (uint32_t page:{261u,262u}) for (uint32_t extra:{0u,10000051u}) {
        DraftSeed(page); auto engine=PHCreateFourEngine(); PHFourState s{};
        const uintptr_t save=Header+PHSaveRVA,skills=Menu+310000;
        Put<uint32_t>(save+PHOrbLeaderExtraSelectionOffset,extra);
        Put<uintptr_t>(save+PHFourSkillTableOffset,skills); Put<uint32_t>(save+PHFourSkillCountOffset,3);
        FourSkillRecord r{}; r.type=169; r.p[0]=8; r.p[1]=2000; r.p[2]=25;
        Put(skills+52*2,r); Put<uint32_t>(Objects+6000+840*100+92,2);
        Put<uint16_t>(Header+PHFourDraftPhaseRVA,6); Put<uint16_t>(Header+PHFourDraftStepRVA,5);
        Check([engine read:&s frame:Frame() reason:nil] && s.wait==PHFourWaitIntro && !s.leader && !writes,
            "last intro phase does not bind the extra-skill selection as leader");
        Put<uint16_t>(Header+PHFourDraftPhaseRVA,7); Put<uint16_t>(Header+PHFourDraftStepRVA,3);
        Check([engine read:&s frame:Frame() reason:nil] && s.interactive && s.draftSourceKnown &&
            s.leader==9000100 && s.leaderCard.known && s.preference.known && s.preference.combo==8 && !writes,
            "first draft read uses floor leader and its skill when extra-skill selection differs or is absent");
        Check([engine perform:PHFourPick candidate:0 expected:&s reason:nil] && [engine finishInput:nil],
            "independent extra-skill ID does not reject the first member down");
        Put<int32_t>(Menu+60000+81388,660);
        Check([engine continueInput:Frame() reason:nil] && [engine finishInput:nil],
            "independent extra-skill ID permits the verified paired member release");
    }
    for (const char *option:{"", "|4vslc:9000100|4vslc:9000101", "|4vslc:9000999"}) {
        DraftSeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Put<uint32_t>(Header+PHSaveRVA+PHOrbLeaderExtraSelectionOffset,9000100);
        std::strcpy(reinterpret_cast<char *>(Objects+3201),option);
        Check(![engine read:&s frame:Frame() reason:nil] && !std::strcmp(s.readStage,"draft-leader") && !writes,
            "missing, ambiguous or uncatalogued floor leader cannot fall back to the extra-skill selection");
    }
    for (unsigned failure=0;failure<4;++failure) {
        DraftSeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        if (failure==0) Put<uint16_t>(Objects+5500,2);
        if (failure==1) Put<uint8_t>(Header+PHFourSharedRVA+0x14c30,1);
        if (failure==2) Put<uint32_t>(Header+PHFourSharedRVA+0x14bf8,778);
        if (failure==3) Put<uint32_t>(Objects+5524,13);
        Check(![engine read:&s frame:Frame() reason:nil] && !writes,"native floor list and event origin are required before selecting");
    }
    {
        DraftSeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Put<int32_t>(Header+PHFourSharedRVA+85720+16,1);
        Check([engine read:&s frame:Frame() reason:nil] && !s.interactive,
            "unsettled candidate waits before ranking any offered card");
        Put<uint16_t>(Header+PHFourDraftPhaseRVA,8); Put<uint8_t>(Menu+60000+80768,0);
        Put<uint64_t>(Menu+60000+80760,0);
        Put<uint32_t>(Header+PHOrbMultiClockDenominatorRVA,0);
        for (unsigned i=0;i<5;++i) Put<uint32_t>(Header+PHFourSharedRVA+85720+140u*i+8,0);
        for (unsigned i=0;i<4;++i) Put<uint32_t>(Header+PHFourSharedRVA+85064+16+4u*i,9000101+i);
        Check([engine read:&s frame:Frame() reason:nil] && s.page==PHFourWaiting && !s.interactive &&
            PHFourSelected(s)==4 && s.leader==9000100 && !s.candidates[0].id,
            "waiting reads bound roster without requiring retired candidates or timer conversion");
    }
    {
        double lower=20;
        Check(DurationText("other=\"x,y\",v4mp=8.6\nnext=1",lower) && lower==9,"native duration syntax lowers conservative deadline");
        Check(DurationText("v4mp=30",lower) && lower==9,"larger override cannot lengthen lower bound");
        Check(!DurationText("v4mp=0",lower) && !DurationText("v4mp=nan",lower),"invalid duration never authorizes late input");
        lower=10;
        Check(DurationText("v4mp=2,v4as=6",lower,"v4as=") && lower==6,"host timer uses v4as independently of member-pick duration");
        Seed(); const uintptr_t save=Header+PHSaveRVA;
        Put<uint16_t>(save+PHStageEventBucketsOffset+22,UINT16_MAX);
        Check(DurationLower(save,lower) && lower==20,"verified absent overrides preserve native default");
        Put<uint16_t>(save+PHStageEventBucketsOffset+22,0); Put<uint32_t>(save+PHFourEventCountOffset,1); Put<uintptr_t>(save+PHStageEventsOffset,Objects+6000);
        Check(!DurationLower(save,lower),"event list cycle is bounded and rejected");
        unsigned budget=0; PHFourPreference p{};
        Check(!Preference(save,1,p,budget) && budget==0,"exhausted leader tree budget never underflows");
    }
    for (uint32_t layout:{0u,2u}) for (uint32_t display:{0u,3u}) {
        DraftSeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Put<uint32_t>(Header+PHStageLayoutRVA,layout); Put<uint32_t>(Header+PHFourDisplayModeRVA,display);
        Put<uint16_t>(Header+PHStageViewportRVA+2,1200);
        Check([engine read:&s frame:Frame() reason:nil] && s.canRefresh && PHFourButtonID(PHFourRefresh,s)==9720,
            "initial offer has a native custom refresh target without a cWP button");
        Check([engine perform:PHFourRefresh candidate:0 expected:&s reason:nil],"refresh uses paired custom-hitbox down");
        uintptr_t manager=0; Read(Header+PHBattleInputRVA,manager); float x=0,y=0;
        if (manager!=Input) {
            std::memcpy(&x,reinterpret_cast<const void *>(manager+4),4);
            std::memcpy(&y,reinterpret_cast<const void *>(manager+8),4);
        }
        Check(x==320 && y==(layout==2 ? 850 : display==3 ? 1052 : 1023),"refresh follows each native layout geometry");
        Check([engine finishInput:nil],"refresh down restores input");
        Put<int32_t>(Objects+256,9720);
        Check([engine continueInput:Frame() reason:nil] && [engine finishInput:nil],"only tracked refresh permits release");
    }
    for (unsigned fault=0;fault<7;++fault) {
        DraftSeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Put<uint32_t>(Header+PHStageLayoutRVA,2);
        Check([engine read:&s frame:Frame() reason:nil] && s.canRefresh,"refresh lease fixture is valid");
        Check([engine perform:PHFourRefresh candidate:0 expected:&s reason:nil] && [engine finishInput:nil],"refresh stages down once");
        Put<int32_t>(Objects+256,9720);
        if (fault==0) Put<int32_t>(Objects+256,9890); // adjacent extra-skill info control
        if (fault==1) Put<uint32_t>(Header+PHFourSharedRVA+0x14d88,1);
        if (fault==2) Put<uint32_t>(Header+PHFourSharedRVA+85064+16,9000101);
        if (fault==3) Put<uint32_t>(Menu+46036,0x800);
        if (fault==4) Put<uint8_t>(Menu+60000+80768,0);
        if (fault==5) std::strcpy(reinterpret_cast<char *>(Objects+3201),"|4vslc:9000102");
        if (fault==6) Put<uint16_t>(Objects+6000+840*101+748,43);
        const unsigned before=writes;
        Check(![engine continueInput:Frame() reason:nil] && writes==before,"changed control, offer, HOLD, clock or scoring source revokes release");
        [engine cancelInput];
    }
    {
        DraftSeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        const uintptr_t shared=Header+PHFourSharedRVA;
        Put<uint32_t>(shared+0x14d88,1); Put<uint16_t>(Header+PHFourDraftStepRVA,2);
        Put<float>(Header+PHFourOfferPositionRVA,1.5); Put<float>(Header+PHFourOfferTargetRVA,2);
        for (unsigned i=0;i<5;++i) Put<int32_t>(shared+85720+140u*i+16,1);
        Check([engine read:&s frame:Frame() reason:nil] && !s.interactive,"refresh step2 waits for the slide animation");
        Put<uint16_t>(Header+PHFourDraftStepRVA,0); Put<float>(Header+PHFourOfferPositionRVA,2);
        Check([engine read:&s frame:Frame() reason:nil] && s.interactive && s.candidates[0].selectable,
            "settled refreshed row remains state1 and is still selectable");
        Check([engine perform:PHFourPick candidate:0 expected:&s reason:nil] && [engine finishInput:nil],"refreshed state1 card accepts down");
        Put<int32_t>(Menu+60000+81388,660);
        Check([engine continueInput:Frame() reason:nil] && [engine finishInput:nil],"refreshed state1 card accepts its paired release");
        Put<uint32_t>(shared+0x14d88,2);
        Check([engine read:&s frame:Frame() reason:nil] && s.interactive && !s.canRefresh,"third offer cannot refresh again");
        Put<uint32_t>(shared+0x14d88,3);
        Check(![engine read:&s frame:Frame() reason:nil],"out-of-contract offer counter is rejected");
    }
    for (uint32_t layout:{0u,2u}) for (uint32_t display:{0u,3u}) {
        ReadySeed(261,layout,display); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && s.readyToStart && s.canStart && !s.interactive && s.durationLowerBound==10,
            "host Start has its own readiness, timer and geometry");
        Check(s.startY==(display==3 ? 1012 : layout==2 ? 828 : 947),"Start uses runtime viewport or sprite height");
        Check([engine perform:PHFourStart candidate:0 expected:&s reason:nil] && [engine finishInput:nil],"ready host stages Start");
        Put<int32_t>(Objects+256,9708);
        Check([engine continueInput:Frame() reason:nil] && [engine finishInput:nil],"host Start releases its own native tracked action");
    }
    for (unsigned fault=0;fault<9;++fault) {
        ReadySeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        if (fault==0) ReadySeed(262);
        if (fault==1) Put<uint32_t>(Header+PHFourSharedRVA+85064+16*2,0);
        if (fault==2) Put<uint16_t>(Header+PHFourSharedRVA+9408+24,0x2000);
        if (fault==3) Put<uint16_t>(Menu+60000+81456,7);
        if (fault==4) Put<float>(Header+PHFourStartTargetRVA,.5);
        if (fault==5) Put<uint8_t>(Menu+60000+80768,0);
        if (fault==6) Put<uint32_t>(Menu+46036,0x810);
        if (fault==7) for (unsigned i:{0u,2u,3u}) Put<uint32_t>(Header+PHFourSharedRVA+9408u*i+28,0);
        if (fault==8) Put<uintptr_t>(Header+PHFourResourcesRVA,0);
        Check([engine read:&s frame:Frame() reason:nil] && !s.canStart &&
            ![engine perform:PHFourStart candidate:0 expected:&s reason:nil] && !writes,
            "client, incomplete rosters, departed host, started match, animation, clock, hidden button or unknown geometry waits without input");
    }
    {
        ReadySeed(); auto engine=PHCreateFourEngine(); PHFourState s{};
        Check([engine read:&s frame:Frame() reason:nil] && [engine perform:PHFourStart candidate:0 expected:&s reason:nil] &&
            [engine finishInput:nil],"host readiness lease down");
        Put<int32_t>(Objects+256,9708); Put<uint32_t>(Header+PHFourSharedRVA+9408*2+28,999);
        const unsigned before=writes;
        Check(![engine continueInput:Frame() reason:nil] && writes==before,"participant identity change revokes Start even if all slots remain filled");
        [engine cancelInput];
    }
    {
        Seed(); const uintptr_t save=Header+PHSaveRVA,table=Objects+6000;
        Put<uintptr_t>(save+PHFourSkillTableOffset,table); Put<uint32_t>(save+PHFourSkillCountOffset,20);
        FourSkillRecord r{}; r.type=138; r.p[0]=2; r.p[1]=3; Put(table+52,r);
        r={}; r.type=169; r.p[0]=8; r.p[1]=2000; r.p[2]=25; Put(table+104,r);
        r={}; r.type=999; Put(table+156,r);
        PHFourPreference p{}; unsigned budget=32;
        Check(!Preference(save,1,p,budget) && p.combo==8,"unknown composite child preserves the known eight-Combo requirement");
        r={}; r.type=235; r.p[0]=1; r.p[1]=6; r.p[3]=2000; Put(table+156,r);
        p={}; budget=32;
        Check(Preference(save,1,p,budget) && p.combo==8 && p.length==6 && p.lengthColors==1,"leader length retains its required color mask");
        r={}; r.type=182; r.p[0]=1023; r.p[1]=8; r.p[2]=2000; Put(table+104,r);
        p={}; budget=32;
        Check(Preference(save,1,p,budget) && p.lengthColors==63 && p.requiredColorCounts[1]==1 && p.requiredColorCounts[63]==1,
            "compound leader parsing keeps a mandatory fire group alongside a separate any-colour group");
        r={}; r.type=116; r.cooldown=8; r.p[0]=5; r.p[1]=6; Put(table+208,r);
        r={}; r.type=160; r.p[0]=2; r.p[1]=4; Put(table+260,r);
        r={}; r.type=71; r.p[0]=0; r.p[1]=1; r.p[2]=2; r.p[3]=3; r.p[4]=4; r.p[5]=5; r.p[6]=-1; Put(table+312,r);
        PHFourSkill k{}; budget=32;
        Check(SkillPreference(save,4,k,budget) && k.combos==4 && k.boardColors==63 && k.cooldown==8 && k.signature,
            "native composite reads combo and six-color board compatibility");
        Check(k.converts && k.recoveryCompatible,"draft conversion plus Combo shares the Auto recovery effect allowlist");
        const auto signature=k.signature; r.p[5]=-1; r.p[6]=0; Put(table+312,r); k={}; budget=32;
        Check(SkillPreference(save,4,k,budget) && k.signature!=signature,"skill parameter changes alter the selection lease signature");
        r={}; r.type=146; r.p[0]=r.p[1]=1; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,4,k,budget) && k.converts && k.recoveryCompatible,
            "native board plus haste uses the same effect allowlist as actual Auto conversion recovery");
        r={}; r.type=116; r.p[0]=5; r.p[1]=6; r.p[2]=7; Put(table+208,r);
        r={}; r.type=160; r.p[0]=1; r.p[1]=4; Put(table+260,r);
        r.p[1]=2; Put(table+364,r); k={}; budget=32;
        Check(SkillPreference(save,4,k,budget) && k.converts && k.recoveryCompatible && k.combos==2,
            "draft compound Combo metadata uses the final replacement instead of its maximum or sum");
        r={}; r.type=116; r.p[0]=5; r.p[2]=6; Put(table+208,r); k={}; budget=32;
        Check(SkillPreference(save,4,k,budget) && !k.recoveryCompatible,
            "a gapped composite can retain manual metadata but cannot claim Auto recovery eligibility");
        r={}; r.type=116; r.p[0]=6; r.p[1]=5; Put(table+208,r);
        r={}; r.type=128; r.p[0]=1; r.p[1]=16; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,4,k,budget) && !k.recoveryCompatible,
            "random board followed by position-dependent rows cannot claim supported Auto projection");
        r={}; r.type=116; r.p[0]=4; Put(table+208,r); k={}; budget=32;
        Check(!SkillPreference(save,4,k,budget),"recursive skill tree terminates without a native invocation");
        r={}; r.type=117; r.p[3]=100; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.healPercent==100 && k.recoveryCompatible,
            "max-HP healing is retained as usable recovery metadata before composing a candidate");
        r={}; r.type=8; r.p[0]=5000; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.healFixed==5000 && k.recoveryCompatible,
            "fixed HP skills retain their own fully decoded healing metadata");
        r={}; r.type=117; r.p[1]=100; r.p[3]=50; Put(table+260,r); k={}; budget=32;
        Check(!SkillPreference(save,5,k,budget) && !k.recoveryCompatible,
            "RCV-scaled or mixed unknown healing cannot claim Auto eligibility");
        r={}; r.type=141; r.p[0]=3; r.p[1]=31; r.p[2]=32; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.generatedColors==31,
            "generation metadata preserves the native excluded-colour mask");
        r.p[0]=9; r.p[1]=r.p[2]=24; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.generationSlots[3]==9 && k.generationSlots[4]==9 && !k.consumedColors,
            "46319 can supply nine light and dark even though its native exclusion mask preserves both colours");
        r.p[0]=12; r.p[1]=44; r.p[2]=0; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.consumedColors==19 && k.generationSlots[2]==12 &&
            k.generationSlots[3]==12 && k.generationSlots[5]==6,
            "12+12+6 generation records the dark colour it consumes and caps the last colour at six");
        r.p[0]=15; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.generatedColors==12 && k.consumedColors==51 &&
            k.generationSlots[2]==15 && k.generationSlots[3]==15 && !k.generationSlots[5],
            "15 wood and 15 light fill every slot and consume hearts requested after the board fills");
        r.p[2]=32; Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.generatedColors==12 && k.consumedColors==19 && !k.generationSlots[5],
            "excluded hearts remain possible even when the final generation request has zero slots");
        r={}; r.type=176; r.p[0]=r.p[4]=63; r.p[1]=r.p[2]=r.p[3]=33; r.p[5]=3;
        Put(table+260,r); k={}; budget=32;
        Check(SkillPreference(save,5,k,budget) && k.recoveryCompatible && k.converts &&
            k.generatedColors==8 && k.generationSlots[3]==18 && !k.consumedColors,
            "46322 has eighteen light targets on an ordinary unlocked board");
        r.p[5]=6; Put(table+260,r); k={}; budget=32;
        Check(!SkillPreference(save,5,k,budget) && !k.recoveryCompatible,
            "a non-basic pattern colour cannot claim conversion credit");
        for (unsigned type:{127u,128u}) {
            r={}; r.type=type;
            for (unsigned pair=0;pair<4;++pair) { r.p[pair*2]=1u<<pair; r.p[pair*2+1]=1u<<(pair+1); }
            Put(table+260,r); k={}; budget=32;
            Check(SkillPreference(save,5,k,budget) && k.generatedColors==30,
                "all four native row or column pairs contribute to candidate skill metadata");
        }
    }
    std::printf("four native failures: %u\n",failures); return failures ? 1 : 0;
} }
