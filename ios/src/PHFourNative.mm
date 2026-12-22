#import "PHFourSession.h"
#import "PHTarget.h"
#import "PHInput.h"
#import <CoreFoundation/CoreFoundation.h>
#include <mach/mach_time.h>
#include "PHFourPolicy.h"
#include "PHOrbFourRecovery.h"
#include "PHFourGenerated.h"
#include "PHBattleGenerated.h"
#include "PHStageGenerated.h"
#include "PHOrbGenerated.h"
#include <array>
#include <string>
#include <cstdlib>

namespace {
#if PH_FOUR_TESTS
int (*FourTestRectangle)(uintptr_t,uintptr_t,int16_t *,int)=nullptr;
#endif
int Rectangle(uintptr_t header,uintptr_t window,uintptr_t part,int16_t *rect) {
#if PH_FOUR_TESTS
    (void)header; return FourTestRectangle ? FourTestRectangle(window,part,rect,0) : 0;
#else
    return reinterpret_cast<int (*)(uintptr_t,uintptr_t,int16_t *,int)>(header+PHStageButtonRectRVA)(window,part,rect,0);
#endif
}
template<class T> bool Read(uintptr_t p,T &v) { return PHReadMemory(p,&v,sizeof(v)); }
template<class T> void Store(uint8_t *p,T v) { std::memcpy(p,&v,sizeof(v)); }
bool Range(uintptr_t p,size_t n) {
    return p && p<=UINTPTR_MAX-n && PHMemoryHasProtection(p,n,VM_PROT_READ|VM_PROT_WRITE,VM_PROT_EXECUTE);
}
bool Code(uintptr_t header,NSString **reason) {
    if (!PHValidateGuest(reinterpret_cast<const mach_header_64 *>(header),reason)) return false;
    for (const auto &g:PHFourTextGuards) {
        uint8_t bytes[64]{};
        if (!PHAddressIsGuestCode(header+g.rva,reinterpret_cast<const mach_header_64 *>(header)) ||
            !PHReadMemory(header+g.rva,bytes,sizeof(bytes)) || std::memcmp(bytes,g.bytes,sizeof(bytes))) {
            if (reason) *reason=@"本版 4P 原生程式校驗不符"; return false;
        }
    }
    return true;
}
bool WindowSource(uintptr_t w,uintptr_t impl,uintptr_t callback) {
    uintptr_t owner=0,cb=0;
    return Range(w,488) && Read(w+192,owner) && owner==impl && Read(w+480,cb) && cb==callback;
}
bool Window(uintptr_t w,uintptr_t impl,uintptr_t callback) {
    uint32_t flags=0; float alpha=0,target=0;
    return WindowSource(w,impl,callback) && Read(w+344,flags) && (flags&1u) && !(flags&(2u|0x80u|0x4000000u)) &&
        Read(w+364,alpha) && Read(w+368,target) && alpha==1 && target==1;
}
bool Viewport(uintptr_t header,uint16_t (&size)[2]) {
    return PHReadMemory(header+PHStageViewportRVA,size,sizeof(size)) &&
        size[0]>=320 && size[0]<=2048 && size[1]>=640 && size[1]<=4096;
}
uintptr_t Button(uintptr_t header,uintptr_t w,uint16_t id) {
    uintptr_t part=0,found=0; std::array<uintptr_t,512> seen{};
    if (!Read(w+416,part)) return 0;
    for (unsigned n=0;part;++n) {
        if (n>=seen.size() || !Range(part,200)) return 0;
        for (unsigned j=0;j<n;++j) if (seen[j]==part) return 0;
        seen[n]=part; uintptr_t owner=0,vt=0; uint16_t action=0,flags=0;
        if (!Read(part+64,owner) || owner!=w || !Read(part+42,action)) return 0;
        if (action==id) {
            float geometry[4]{}; int8_t bank=0;
            if (found || !Read(part,vt) || vt!=header+PHStageButtonVtableRVA || !Read(part+84,flags) || (flags&2u) ||
                !Read(part+79,bank) || bank<-1 || bank>7 || !PHReadMemory(part+24,geometry,sizeof(geometry))) return 0;
            for (float v:geometry) if (!std::isfinite(v) || std::fabs(v)>8192) return 0;
            found=part;
        }
        if (!Read(part+8,part)) return 0;
    }
    return found;
}
#include "PHFourDraftNative.inc"

bool Draft(PHFourState &s) {
    s.readStage="draft-header";
    uintptr_t h=s.frame.header,save=h+PHSaveRVA,shared=h+PHFourSharedRVA;
    float fade=0,offset=0,target=0,offerPosition=0,offerTarget=0; int32_t velocity=0;
    uint8_t active=0;
    if (!Read(s.handler+32,s.data) || !Range(s.data,81600) || !Read(h+PHFourSeatRVA,s.seat) || s.seat>=4 ||
        !Read(h+PHFourDraftPhaseRVA,s.draftPhase) || !Read(h+PHFourDraftStepRVA,s.draftStep) ||
        !Read(s.data+81428,s.modalKind) || !Read(s.data+81432,s.modal) ||
        !Read(s.data+81456,s.hostFlags) || !Read(s.data+81444,s.request) || !Read(s.impl+46036,s.implFlags) ||
        !Read(s.data+81260,offset) || !Read(s.data+81264,target) || !Read(s.data+81392,velocity) ||
        !Read(h+PHFourDraftFadeRVA,fade) || !Read(s.data+80760,s.clock) || !Read(s.data+80768,active) || active>1 ||
        !PHReadMemory(shared+85064+16u*s.seat,s.selected,sizeof(s.selected))) return false;
    s.timerActive=active;
    s.readStage="draft-event";
    s.hostKnown=WindowSource(s.window,s.impl,h+PHFourDraftCallbackRVA);
    if (!s.hostKnown || !PHFourDraftRole(s) || !DraftEventSource(save,shared,s)) return false;
    s.modalOwned=s.modal && WindowSource(s.modal,s.impl,h+PHFourDraftCallbackRVA);
    const bool draftDialog=s.draftPhase==7 && s.draftStep==0 && PHFourSelected(s)==4 &&
        (s.implFlags&0x800u) && s.modalOwned && (s.modalKind==39 || s.modalKind==40);
    s.blocked|=((s.modal || s.modalKind) && !draftDialog) || (s.hostFlags&0x100u) || s.draftPhase>9;
    s.page=s.draftPhase==7 ? PHFourDraft : s.draftPhase==8 || s.draftPhase==9 ? PHFourWaiting : PHFourMatching;
    s.wait=PHFourPassiveWait(s);
    // Native modal39/40 deliberately clears hostFlags bit1 while its own
    // window receives input (0x10034A100). Keep every other control gate.
    const bool controls=s.interactive && !s.blocked && ((s.hostFlags&1u) || draftDialog) && s.request==-1 &&
        !(s.hostFlags&(0x20u|0x40u|0x100u|0x200u|0x400u)) && !(s.implFlags&0x340u) &&
        std::isfinite(offset) && offset==target && velocity==0;
    s.interactive=false;
    if (s.draftPhase!=7 && s.draftPhase!=8 && s.draftPhase!=9) return true;
    s.readStage="draft-source";
    if (!DraftSource(save,shared,s)) return false;
    s.readStage="draft-leader";
    if (!Leader(save,s)) return false;
    s.readStage="draft-offer";
    if (!Read(shared+0x14d88,s.offerIndex) || s.offerIndex>2) return false;
    uint32_t skill=0; unsigned budget=32;
    if (Read(Catalog(save,s.leader)+92,skill)) s.preference.known=Preference(save,skill,s.preference,budget);
    // Keep independently decoded clauses even if another child is unsupported.
    // They guide the draft only; battle activation still needs complete evidence.
    for (unsigned i=0;i<4;++i) if (s.selected[i]) {
        s.readStage="draft-held"; s.readIndex=int8_t(i);
        s.held[i].id=s.selected[i];
        if (!Card(save,s.held[i])) return false;
        for (unsigned j=0;j<i;++j) if (s.selected[j]==s.selected[i]) return false;
    }
    s.readIndex=-1;
    if (s.draftPhase==8) return true;
    s.readStage="draft-duration";
    if (!DurationLower(save,s.durationLowerBound,s.draftPhase==9)) return false;
    s.readStage="draft-clock";
    if (active && s.clock) {
        uint32_t numerator=0,denominator=0; const uint64_t now=mach_absolute_time();
        if (!Read(h+PHOrbMultiClockNumeratorRVA,numerator) || !numerator ||
            !Read(h+PHOrbMultiClockDenominatorRVA,denominator) || !denominator || now<s.clock) return false;
        const float nanos=(float(now-s.clock)*float(numerator))/float(denominator);
        if (!std::isfinite(nanos) || nanos<0 || double(nanos)>=double(UINT64_MAX)) return false;
        s.elapsed=double(float(uint64_t(nanos))/1000000000.0f);
        if (!std::isfinite(s.elapsed)) return false;
    }
    const bool timeReady=active && s.clock && s.durationLowerBound-s.elapsed>1;
    s.readStage="draft-layout";
    uint16_t size[2]{}; uint32_t layout=0,display=0; uint8_t tall=0;
    if (!Viewport(h,size) || !Read(h+PHStageLayoutRVA,layout) || !Read(h+PHStageTallLayoutRVA,tall) || tall>1 ||
        !Read(h+PHFourDisplayModeRVA,display)) return false;
    if (s.draftPhase==9) {
        s.readStage="draft-ready";
        // 0x100353BA0: at least two present players, every present player's
        // four native HOLD slots populated. The host's ready bit is separate.
        unsigned present=0; bool ready=true; float targetStart=0,currentStart=0;
        if (!Read(shared+9408u*s.seat+24,s.localFlags) ||
            !Read(h+PHFourStartTargetRVA,targetStart) || !Read(h+PHFourStartCurrentRVA,currentStart)) return false;
        for (unsigned i=0;i<4;++i) {
            if (!Read(shared+9408u*i+28,s.participants[i]) ||
                !PHReadMemory(shared+85064+16u*i,s.readyMembers[i],sizeof(s.readyMembers[i]))) return false;
            if (!s.participants[i]) continue;
            ++present;
            for (uint32_t id:s.readyMembers[i]) if (!id) ready=false;
        }
        s.readyToStart=present>=2 && ready && s.participants[s.seat] && PHFourSelected(s)==4;
        if (!(controls && timeReady && targetStart==1 && currentStart==1 &&
            (s.implFlags&1u) && (s.hostFlags&2u) && !(s.hostFlags&4u) && !(s.localFlags&0x2000u) &&
            s.readyToStart)) return true;
        s.startX=float(size[0]>>1);
        if (display==3) s.startY=float(int(size[1])-188);
        else {
            // Native 0x10056E6F8 -> sprite1209 height, not a guessed screen offset.
            uintptr_t resources=0,table=0; uint16_t spriteHeight=0;
            if (!Read(h+PHFourResourcesRVA,resources) || !Range(resources,64) || !Read(resources+16,table) ||
                !table || table>UINTPTR_MAX-16u*1210 || !Read(table+16u*1209+10,spriteHeight)) return true;
            s.startY=float(spriteHeight+(layout==2 ? 804 : 923));
        }
        s.canStart=s.startX>=104 && s.startX+104<=size[0] && s.startY>=46 && s.startY+46<=size[1];
        return true;
    }
    if (draftDialog) {
        s.canAcceptDraft=controls && timeReady && Window(s.modal,s.impl,h+PHFourDraftCallbackRVA);
        return true;
    }
    s.interactive=controls && !s.modal && !s.modalKind && (s.draftStep==0 || s.draftStep==3) && fade==1 && timeReady;
    s.readStage="draft-animation";
    if (!Read(h+PHFourOfferPositionRVA,offerPosition) || !Read(h+PHFourOfferTargetRVA,offerTarget) ||
        !std::isfinite(offerPosition) || !std::isfinite(offerTarget)) return false;
    s.refreshX=float(size[0]>>1); s.refreshY=layout==2 ? 850 : display==3 ? 1052 : 1023;
    const int height=tall ? (layout==2 && size[1]>960 ? 2*int(size[1])-1512 : int(size[1])-552) :
        (layout==2 && size[1]>960 ? int(size[1])-552 : 408);
    const int bottom=tall || (layout==2 && size[1]>960) ? int(size[1])-96 : 864;
    for (unsigned i=0;i<5;++i) {
        s.readStage="draft-candidate"; s.readIndex=int8_t(i);
        const uintptr_t row=shared+85720+140u*i; auto &c=s.candidates[i]; int32_t animation=0;
        if (!Read(row,c.x) || !Read(row+4,c.y) || !Read(row+8,c.id) || !Read(row+16,animation) ||
            !std::isfinite(c.x) || !std::isfinite(c.y) || !c.id || !Card(save,c)) return false;
        for (unsigned j=0;j<i;++j) if (s.candidates[j].id==c.id) return false;
        // 0x100351188 leaves row state 1 after refresh. The actual animation
        // is 13ba924/928 -> 2 and draftStep 2 -> 0, not a state-1 -> 0 edge.
        const bool settled=animation==0 || (animation==1 && s.offerIndex>0 && s.draftStep==0 &&
            offerPosition==2 && offerTarget==2);
        c.selectable=settled && c.x>=24 && c.x<float(size[0])-32 && c.y>616 &&
            c.y<float(608+height+(display==3 ? 0 : 97))-8 && c.y<float(bottom)-8;
        bool selected=false;
        for (uint32_t id:s.selected) selected|=id==c.id;
        // Wait for the whole offered set to settle before ranking it. A card
        // sliding on-screen must not cause a premature no-candidate stop.
        if (!selected && !c.selectable) s.interactive=false;
        if (selected) c.selectable=false;
    }
    s.readIndex=-1;
    s.canRefresh=s.interactive && s.offerIndex<2 && PHFourSelected(s)<4 && !(s.implFlags&0x800u) &&
        s.refreshX>=138 && s.refreshX+138<=size[0] && s.refreshY>=40 && s.refreshY+40<=size[1];
    s.canFinishDraft=s.interactive && s.draftStep==0 && PHFourSelected(s)==4 && (s.implFlags&0x800u) &&
        s.refreshX>=138 && s.refreshX+138<=size[0] && s.refreshY>=40 && s.refreshY+40<=size[1];
    return true;
}
bool Capture(PHFourState &s,PHBattleFrame frame,NSString **reason) {
    s={}; s.frame=frame; s.seat=UINT8_MAX; s.page=PHFourOther; s.globalOverlay=s.request=-1;
    s.readStage="frame"; s.readIndex=-1;
    if (reason) *reason=@"4P 原生頁面或操作來源未確認";
    if (!NSThread.isMainThread || !frame.ready || !frame.enabled || !frame.header || frame.header>UINTPTR_MAX-0x3000000) return false;
    const uintptr_t h=frame.header,save=h+PHSaveRVA; uint32_t player=0;
    s.readStage="scene-input";
    PHInputState input{};
    if (!Read(save+PHPlayerIDOffset,player) || player!=frame.player || !player ||
        !Read(save,s.scene) || !Read(save+1,s.requestedScene) || s.scene>3 || s.requestedScene>3 ||
        !Read(h+PHBattleInputRVA,s.input) || !PHReadGameInput(h,&input) || !Read(save+0x88c0,s.variant)) return false;
    s.valid=true; s.inputQuiet=PHInputIsQuiet(&input); s.stable=s.scene==s.requestedScene;
    if (!s.stable) { s.page=PHFourTransition; return true; }
    if (s.scene==1) { s.page=PHFourBattle; return true; }
    if (s.scene!=0) return true;
    s.readStage="menu-source";
    uintptr_t object=h+PHStageMenuObjectRVA,check=0,back=0;
    if (!Read(h+PHSceneTableRVA+8,check) || check!=object || !Read(object+88,s.impl) || !Range(s.impl,3169336) ||
        !Read(h+PHStageMenuImplRVA,check) || check!=s.impl || !Read(s.impl,back) || back!=object ||
        !Read(s.impl+3790,s.phase) || !Read(s.impl+7644,s.menu) || !Read(s.impl+7648,s.requestedMenu) ||
        !Read(s.impl+7756,s.category) || !Read(s.impl+7760,s.dungeon) || !Read(s.impl+7762,s.floor)) return false;
    if (!Read(s.impl+10128,s.globalModal) || !Read(s.impl+10184,s.globalOverlay) ||
        !Read(s.impl+7908,s.nativeInputBlocked)) return false;
    s.blocked=s.globalModal || s.globalOverlay>=0;
    if (s.menu==15 || s.menu==217 || s.requestedMenu==15 || s.requestedMenu==217) {
        s.blocked=true; if (reason) *reason=@"體力不足，4P 配對已停止"; return true;
    }
    // 0x100343370 action9627 sets menu267/variant23. Room Match is 266/16.
    // Permit the 260/16 -> 267/23 transition, never an arbitrary variant change.
    s.readStage="route";
    if (!PHFourRoute(s)) {
        if (reason && (s.menu==266 || s.requestedMenu==266)) *reason=@"目前是ルームマッチ，請返回大廳或開啟オートマッチ";
        return true;
    }
    if (s.phase!=18 || s.menu!=s.requestedMenu) {
        s.page=PHFourTransition; s.stable=false;
        if (s.phase==59 || s.phase==60 || s.phase==42 || s.phase==43 || s.phase==35 || s.phase==25) s.page=PHFourMatching;
        if (s.phase==50 || s.phase==61) s.blocked=true;
        return true;
    }
    const uintptr_t expected=s.menu==260 ? h+PHFourLobbyHandlerRVA : s.menu==267 ? h+PHFourOverviewHandlerRVA : PHFourDraftMenu(s.menu) ? h+PHFourDraftHandlerRVA : 0;
    if (!expected) return true;
    uintptr_t node=0,vt=0;
    s.readStage="dispatch-owner";
    // Verify the native dispatch table as well as the current host. Adjacent
    // menu266 uses PHFourRoomHandlerRVA, not the Auto Match handler at PHFourOverviewHandlerRVA.
    if (!Read(h+PHFourDispatchTableRVA+8u*s.menu,check) || check!=expected ||
        !Read(s.impl+3704,node) || !Range(node,32) || !Read(node+16,s.window) || !Read(node+24,s.handler) ||
        s.handler!=expected || !Read(s.handler,vt) ||
        vt!=h+(s.menu==260 ? PHFourLobbyVtableRVA : s.menu==267 ? PHFourOverviewVtableRVA : PHFourDraftVtableRVA)) return false;
    uintptr_t callback=0;
    s.readStage="window-source";
    if (s.menu==260) {
        uintptr_t window=0; uint8_t enabled=0; uint32_t onboarding=0;
        if (!Read(s.handler+32,window) || window!=s.window || !Read(s.handler+24,s.modalKind) ||
            !Read(s.handler+40,enabled) || !Read(s.handler+16,onboarding)) return false;
        callback=h+PHFourLobbyCallbackRVA;
        s.page=PHFourLobby; s.blocked|=s.modalKind || onboarding; s.interactive=(enabled&1u)!=0;
    } else if (s.menu==267) {
        uintptr_t data=0,window=0;
        if (!Read(s.handler+40,window) || window!=s.window || !Read(s.handler+24,data) || !Range(data,16) ||
            !Read(data,s.modalKind) || !Read(data+8,s.modal)) return false;
        s.data=data; s.page=PHFourOverview; callback=h+PHFourOverviewCallbackRVA; s.interactive=true;
        if (s.modal || s.modalKind) {
            if (s.modal && s.modalKind==3) { s.page=PHFourQueueConfirm; s.window=s.modal; }
            else s.blocked=true;
        }
    } else {
        callback=h+PHFourDraftCallbackRVA; s.interactive=true;
    }
    s.interactive &= !s.nativeInputBlocked && !s.blocked && Window(s.window,s.impl,callback);
    if (!Read(s.window+338,s.serial)) return false;
    if (PHFourDraftMenu(s.menu) && !Draft(s)) return false;
    s.readStage="consistent-read"; s.readIndex=-1;
    uint8_t scenes[2]{}; uint32_t menu=0,variant=0,requested=0; uint16_t phase=0,category=0,dungeon=0,floor=0;
    if (!PHReadMemory(save,scenes,2) || scenes[0]!=s.scene || scenes[1]!=s.requestedScene ||
        !Read(save+PHPlayerIDOffset,player) || player!=frame.player || !Read(save+0x88c0,variant) || variant!=s.variant ||
        !Read(s.impl+3790,phase) || phase!=s.phase || !Read(s.impl+7644,menu) || menu!=s.menu ||
        !Read(s.impl+7648,requested) || requested!=s.requestedMenu || !Read(s.impl+7756,category) || category!=s.category ||
        !Read(s.impl+7760,dungeon) || dungeon!=s.dungeon || !Read(s.impl+7762,floor) || floor!=s.floor ||
        !Read(h+PHBattleInputRVA,check) || check!=s.input) return false;
    s.readStage="ready";
    if (reason) *reason=s.blocked && s.wait==PHFourWaitNone ? @"4P 出現其他原生視窗或連線異常，流程已停止" : nil;
    return true;
}
bool RawPoint(uintptr_t header,float x,float y,float *raw) {
    uint8_t enabled=0;
    if (!Read(header+PHOrbTransformEnabledRVA,enabled) || enabled>1) return false;
    if (!enabled) { raw[0]=x; raw[1]=y; return true; }
    auto convert=reinterpret_cast<uintptr_t (*)(float *,const float *)>(header+PHOrbInputTransformRVA);
    const float zero[2]{},ex[2]{1,0},ey[2]{0,1}; float a[2]{},b[2]{},c[2]{},check[2]{};
    convert(a,zero); convert(b,ex); convert(c,ey);
    const float bx=b[0]-a[0],by=b[1]-a[1],cx=c[0]-a[0],cy=c[1]-a[1],det=bx*cy-by*cx;
    if (!std::isfinite(det) || std::fabs(std::fabs(det)-1)>.001f) return false;
    raw[0]=((x-a[0])*cy-(y-a[1])*cx)/det; raw[1]=(bx*(y-a[1])-by*(x-a[0]))/det;
    convert(check,raw);
    return std::isfinite(raw[0]) && std::isfinite(raw[1]) && std::fabs(raw[0])<8192 && std::fabs(raw[1])<8192 &&
        std::fabs(check[0]-x)<.01 && std::fabs(check[1]-y)<.01;
}
}

@interface PHNativeFourEngine : NSObject <PHFourEngine>
@end
@implementation PHNativeFourEngine {
    alignas(8) std::array<uint8_t,PHOrbInputBytes> _manager;
    PHFourState _page;
    PHFourAction _action;
    unsigned _candidate;
    uintptr_t _header,_real,_part;
    uint16_t _button;
    float _x,_y;
    double _downAt;
    bool _staged,_pending;
}
- (BOOL)inputStaged { return _staged; }
- (BOOL)inputPending { return _pending; }
- (BOOL)read:(PHFourState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state) return NO;
    *state={}; state->frame=frame; state->readStage="code"; state->readIndex=-1;
    if (_staged || !frame.ready || !frame.header || !NSThread.isMainThread || !Code(frame.header,reason)) return NO;
    const bool ok=Capture(*state,frame,reason);
    if (!ok && reason) *reason=[NSString stringWithFormat:@"4P 原生讀取未完成（%s，位置 %d）",state->readStage,state->readIndex];
    return ok;
}
- (BOOL)stage:(BOOL)begin frame:(PHBattleFrame)frame reason:(NSString **)reason {
    PHFourState live{},final{}; float raw[2]{}; uintptr_t real=0;
    if (reason) *reason=@"4P 原生點擊來源已改變，未重送操作";
    if (_staged || ![self read:&live frame:frame reason:reason]) return NO;
    if (reason) *reason=@"4P 點擊前頁面、HOLD、批次或可操作狀態已改變";
    if (!PHFourSamePage(_page,live) || !PHFourActionReady(_action,live)) return NO;
    if (reason) *reason=@"4P 短按時間、輸入來源或座標轉換未能確認";
    if ((!begin && NSProcessInfo.processInfo.systemUptime-_downAt>=.2) ||
        !Read(frame.header+PHBattleInputRVA,real) || real!=live.input || !Range(real,PHOrbInputBytes) ||
        (!begin && real!=_real) || !RawPoint(frame.header,_x,_y,raw)) return NO;
    if (!Capture(final,frame,reason)) {
        if (reason) *reason=[NSString stringWithFormat:@"4P 點擊前重讀未完成（%s，位置 %d）",final.readStage,final.readIndex];
        return NO;
    }
    if (reason) *reason=@"4P 點擊前重讀的頁面或可操作狀態已改變";
    if (!PHFourSamePage(live,final) || !PHFourActionReady(_action,final)) return NO;
    if (reason) *reason=@"4P 原生按下位置或按鈕追蹤未確認，未重送操作";
    if (_action==PHFourPick) {
        const auto &a=_page.candidates[_candidate],&b=final.candidates[_candidate]; int32_t drag=-1;
        if (!b.selectable || a.id!=b.id || a.x!=b.x || a.y!=b.y ||
            !Read(final.data+81388,drag) || (begin ? drag!=-1 : drag!=int(_y))) return NO;
    } else if (_action==PHFourRefresh || _action==PHFourFinishDraft || _action==PHFourStart) {
        int32_t tracking=-1;
        const float x=_action==PHFourStart ? final.startX : final.refreshX;
        const float y=_action==PHFourStart ? final.startY : final.refreshY;
        if (PHFourButtonID(_action,final)!=_button || _x!=x || _y!=y ||
            !Read(final.window,tracking) || (begin ? tracking>=0 : tracking!=_button)) return NO;
    } else {
        int16_t rect[4]{}; int32_t tracking=-1;
        const uintptr_t window=_action==PHFourAcceptDraft ? final.modal : final.window;
        if (Button(frame.header,window,_button)!=_part || !Rectangle(frame.header,window,_part,rect) ||
            _x<rect[0]+8 || _x>rect[0]+rect[2]-8 || _y<rect[1]+8 || _y>rect[1]+rect[3]-8 ||
            !Read(window,tracking) || (begin ? tracking>=0 : tracking!=_button)) return NO;
    }
    if (reason) *reason=@"4P 點擊前輸入管理器不再閒置或已改變";
    PHInputState input{}; uintptr_t current=0;
    if (!Read(frame.header+PHBattleInputRVA,current) || current!=real || !PHReadGameInput(frame.header,&input) || !PHInputIsQuiet(&input)) return NO;
    if (begin) {
        _manager.fill(0);
        if (!PHReadMemory(real+2664,_manager.data()+2664,8)) return NO;
        Store<float>(_manager.data()+2648,-1); Store<float>(_manager.data()+2652,-1);
        Store<double>(_manager.data()+232,CFAbsoluteTimeGetCurrent());
        Store<double>(_manager.data()+240,CFAbsoluteTimeGetCurrent()+3600);
        Store<float>(_manager.data()+224,raw[0]); Store<float>(_manager.data()+228,raw[1]);
        Store<float>(_manager.data()+36,_x); Store<float>(_manager.data()+40,_y);
        Store<float>(_manager.data()+176,_x); Store<float>(_manager.data()+180,_y);
        Store<uint32_t>(_manager.data()+208,4); _downAt=NSProcessInfo.processInfo.systemUptime;
    }
    Store<float>(_manager.data()+4,raw[0]); Store<float>(_manager.data()+8,raw[1]);
    _manager[213]=begin; _manager[214]=begin; _manager[215]=!begin; _manager[216]=0; _manager[2640]=begin;
    _header=frame.header; _real=real; const uintptr_t manager=reinterpret_cast<uintptr_t>(_manager.data());
    if (reason) *reason=@"4P 私有觸控輸入未能發布";
    if (!PHWriteData(_header+PHBattleInputRVA,&manager,sizeof(manager))) return NO;
    _staged=true; _pending=begin; if (reason) *reason=nil; return YES;
}
- (BOOL)perform:(PHFourAction)action candidate:(NSUInteger)index expected:(const PHFourState *)state reason:(NSString **)reason {
    if (!state || _staged || _pending || !PHFourActionReady(action,*state)) return NO;
    _page=*state; _action=action; _button=0; _part=0;
    if (action==PHFourPick) {
        if (state->page!=PHFourDraft || index>=5 || !state->candidates[index].selectable) return NO;
        _candidate=unsigned(index); _x=state->candidates[index].x; _y=state->candidates[index].y;
    } else if (action==PHFourRefresh || action==PHFourFinishDraft || action==PHFourStart) {
        _button=PHFourButtonID(action,*state);
        if (!_button) return NO;
        _x=action==PHFourStart ? state->startX : state->refreshX;
        _y=action==PHFourStart ? state->startY : state->refreshY;
    } else {
        _button=PHFourButtonID(action,*state);
        const uintptr_t window=action==PHFourAcceptDraft ? state->modal : state->window;
        uint16_t size[2]{}; int16_t rect[4]{};
        if (!_button || !Code(state->frame.header,reason) || !Viewport(state->frame.header,size) ||
            !(_part=Button(state->frame.header,window,_button)) || !Rectangle(state->frame.header,window,_part,rect) ||
            rect[2]<24 || rect[3]<24 || rect[0]<0 || rect[1]<0 || rect[0]+rect[2]>size[0] || rect[1]+rect[3]>size[1]) return NO;
        _x=rect[0]+rect[2]*.5f; _y=rect[1]+rect[3]*.5f;
    }
    return [self stage:YES frame:state->frame reason:reason];
}
- (BOOL)continueInput:(PHBattleFrame)frame reason:(NSString **)reason {
    return !_pending || [self stage:NO frame:frame reason:reason];
}
- (void)cancelInput {
    _pending=false; std::fill_n(_manager.data(),2664,0);
    Store<float>(_manager.data()+2648,-1); Store<float>(_manager.data()+2652,-1);
}
- (BOOL)finishInput:(NSString **)reason {
    if (!_staged) return YES;
    uintptr_t current=0;
    if (!Read(_header+PHBattleInputRVA,current)) {
        [self cancelInput]; if (reason) *reason=@"4P 輸入指標無法確認，已清除私有觸控"; return NO;
    }
    if (current!=reinterpret_cast<uintptr_t>(_manager.data())) {
        _staged=false; [self cancelInput]; if (reason) *reason=@"4P 輸入管理器已更換，已停止"; return NO;
    }
    if (!PHWriteData(_header+PHBattleInputRVA,&_real,sizeof(_real))) {
        [self cancelInput]; if (reason) *reason=@"4P 等待恢復原生輸入指標，已停止"; return NO;
    }
    _staged=false; return YES;
}
@end
id<PHFourEngine> PHCreateFourEngine(void) { return [PHNativeFourEngine new]; }
