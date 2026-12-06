#import "PHFourSession.h"
#include "PHFourPolicy.h"

namespace {
enum class FourRun { Idle, Open, Find, Confirm, Queue, Draft, Battle, Complete, Stopped };
NSString *RunName(FourRun phase) {
    switch (phase) {
        case FourRun::Idle:return @"idle"; case FourRun::Open:return @"lobby";
        case FourRun::Find:return @"overview"; case FourRun::Confirm:return @"confirm";
        case FourRun::Queue:return @"matching"; case FourRun::Draft:return @"draft";
        case FourRun::Battle:return @"battle"; case FourRun::Complete:return @"complete";
        case FourRun::Stopped:return @"stopped";
    }
    return @"stopped";
}
NSString *PageName(PHFourPage page) {
    switch (page) {
        case PHFourOther:return @"other"; case PHFourTransition:return @"transition";
        case PHFourLobby:return @"lobby"; case PHFourOverview:return @"overview";
        case PHFourQueueConfirm:return @"confirm"; case PHFourMatching:return @"matching";
        case PHFourDraft:return @"draft"; case PHFourWaiting:return @"waiting";
        case PHFourBattle:return @"battle";
    }
    return @"other";
}
NSString *ActionName(PHFourAction action) {
    switch (action) {
        case PHFourOpen:return @"open"; case PHFourFind:return @"find";
        case PHFourConfirm:return @"confirm"; case PHFourPick:return @"pick";
    }
    return @"unknown";
}
NSString *WaitName(PHFourWait wait) {
    return wait==PHFourWaitPlayers ? @"players" : wait==PHFourWaitIntro ? @"intro" : @"none";
}
NSDictionary *PageSnapshot(const PHFourState &s) {
    return @{@"page":PageName(s.page),@"scene":@(s.scene),@"requestedScene":@(s.requestedScene),
        @"menu":@(s.menu),@"requestedMenu":@(s.requestedMenu),@"variant":@(s.variant),
        @"nativePhase":@(s.phase),@"category":@(s.category),@"dungeon":@(s.dungeon),@"floor":@(s.floor),
        @"valid":@(s.valid),@"stable":@(s.stable),@"interactive":@(s.interactive),@"blocked":@(s.blocked),
        @"draftPhase":@(s.draftPhase),@"draftStep":@(s.draftStep),@"hostFlags":@(s.hostFlags),
        @"modalKind":@(s.modalKind),@"modalPresent":@(s.modal!=0),@"modalOwned":@(s.modalOwned),
        @"globalModalPresent":@(s.globalModal!=0),@"globalOverlay":@(s.globalOverlay),
        @"nativeInputBlocked":@(s.nativeInputBlocked),@"implFlags":@(s.implFlags),@"nativeRequest":@(s.request),
        @"hostKnown":@(s.hostKnown),@"eventSourceKnown":@(s.eventSourceKnown),@"passiveWait":WaitName(s.wait),
        @"seat":@(s.seat),@"round":@(s.roundIndex),@"selectedCount":@(PHFourSelected(s)),@"timerActive":@(s.timerActive)};
}
bool SameDraft(const PHFourState &a,const PHFourState &b) {
    return PHFourSameFrame(a.frame,b.frame) && a.data==b.data && a.seat==b.seat && a.variant==b.variant &&
        a.menu==b.menu && PHFourDraftRole(a) && PHFourDraftRole(b) &&
        a.input==b.input && a.impl==b.impl && a.dungeon==b.dungeon && a.floor==b.floor && a.leader==b.leader &&
        a.draftSourceKnown && b.draftSourceKnown && a.roundIndex==b.roundIndex &&
        a.matchSeed==b.matchSeed && a.matchDungeon==b.matchDungeon && a.floorList==b.floorList &&
        (b.page!=PHFourDraft || PHFourSameCandidates(a,b)) &&
        !std::memcmp(a.selected,b.selected,sizeof(a.selected));
}
}
@implementation PHFourSession {
    id<PHFourEngine> _engine;
    id<PHFourBattleDriver> _battle;
    FourRun _phase;
    PHBattleFrame _origin;
    PHFourState _page,_entry,_queue,_sent,_draft,_intro;
    PHOrbSnapshot _match,_submitted;
    PHFourAction _action;
    NSString *_message,*_selection;
    NSMutableArray<NSDictionary *> *_receipts,*_nativeHistory;
    NSTimeInterval _started,_changed,_sentAt,_lastTime,_queueStarted;
    NSUInteger _completedBefore,_boards;
    uint32_t _pick;
    bool _active,_awaiting,_draftBound,_battleBound,_submittedBoard,_sawResolve,_confirmedRelease;
    bool _readOK,_attempted,_accepted,_introBound;
}
- (instancetype)initWithEngine:(id<PHFourEngine>)engine battle:(id<PHFourBattleDriver>)battle {
    if ((self=[super init])) { _engine=engine; _battle=battle; _message=@"到 4 人對戰大廳，按配對打一場"; _receipts=[NSMutableArray new]; }
    return self;
}
- (BOOL)active { return _active; }
- (BOOL)inputStaged { return [_engine inputStaged]; }
- (void)stop:(NSString *)reason {
    const BOOL owned=_active;
    _active=false; _awaiting=false; _phase=FourRun::Stopped;
    _message=[reason copy] ?: @"4P 已停止";
    [_engine cancelInput];
    if (owned) [_battle queueStop:_message];
}
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (_active || self.inputStaged || [_battle stageBusy] || [_battle stageInputFault]) return;
    PHFourState s{}; NSString *reason=nil;
    _attempted=_accepted=_introBound=false; _queue=_sent=_draft=_intro={}; _match=_submitted={};
    _draftBound=_battleBound=_submittedBoard=_sawResolve=_confirmedRelease=_awaiting=false;
    _boards=0; _pick=0; _receipts=[NSMutableArray new]; _nativeHistory=[NSMutableArray new]; _selection=@"";
    _readOK=std::isfinite(time) && frame.ready && frame.enabled && [_engine read:&s frame:frame reason:&reason];
    _page=s;
    if (!_readOK || !PHFourRoute(s) ||
        !s.valid || !s.stable || !s.interactive || s.blocked || !s.inputQuiet ||
        (s.page!=PHFourLobby && s.page!=PHFourOverview)) {
        [self stop:reason ?: @"請先開啟 4 人對戰大廳或オートマッチ頁，再按配對打一場"]; return;
    }
    _origin=frame; _entry=_page=s; _started=_changed=_lastTime=time;
    _phase=s.page==PHFourLobby ? FourRun::Open : FourRun::Find;
    _active=true;
    _message=@"4P：準備配對、選四名隊員並打一場";
}
- (void)send:(PHFourAction)action index:(NSUInteger)index state:(const PHFourState *)s time:(NSTimeInterval)time {
    NSString *reason=nil;
    _sent=*s; _action=action; _pick=action==PHFourPick ? s->candidates[index].id : 0;
    _attempted=true; _accepted=[_engine perform:action candidate:index expected:s reason:&reason];
    if (!_accepted) {
        [self stop:reason ?: @"4P 點擊條件未能確認，未重送操作"]; return;
    }
    if (action==PHFourConfirm) { _queue=*s; _queueStarted=time; }
    _awaiting=true; _sentAt=time;
    _message=action==PHFourOpen ? @"4P：等待オートマッチ頁" : action==PHFourFind ? @"4P：等待配對確認" :
        action==PHFourConfirm ? @"4P：等待遊戲完成配對" : @"4P：等待本機 HOLD 名單確認";
}
- (void)receipt:(NSString *)kind time:(NSTimeInterval)time {
    if (_receipts.count<32) [_receipts addObject:@{@"action":kind,@"seconds":@(time-_started),@"card":@(_pick),
        @"fromMenu":@(_sent.menu),@"fromVariant":@(_sent.variant),
        @"toMenu":@(_page.menu),@"toVariant":@(_page.variant)}];
    _awaiting=false; _changed=time;
}
- (void)play:(PHBattleFrame)frame time:(NSTimeInterval)time {
    PHOrbSnapshot s{}; NSString *reason=nil;
    if (![_battle readFourBattle:&s frame:frame reason:&reason] || !s.valid || !s.present) {
        if (_battleBound || time-_changed>30) [self stop:reason ?: @"4P 戰鬥來源無法確認，已停止"];
        return;
    }
    if (!_draftBound || PHFourSelected(_draft)!=4 || s.identity.header!=frame.header ||
        s.identity.player!=frame.player || s.identity.epoch!=frame.epoch ||
        s.identity.dungeon!=_draft.dungeon || s.identity.floor!=_draft.floor ||
        s.multiplayer.kind!=PHOrbMultiplayerFour || s.multiplayerDisabled) {
        [self stop:@"4P 進場來源與本次配對／選人不同，已停止"]; return;
    }
    NSDictionary *status=[_battle snapshot];
    const NSUInteger completed=[status[@"completed"] unsignedIntegerValue];
    if (_submittedBoard && completed==_completedBefore+1 && !_confirmedRelease) {
        _confirmedRelease=true; ++_boards;
    }
    if (PHOrbBattleEnded(&s) || s.multiplayer.finished) {
        if (!_battleBound || !PHBattleSameIdentity(&_match.identity,&s.identity) ||
            s.inputManager!=_match.inputManager || !s.multiplayer.known || s.multiplayer.localSeat!=_match.multiplayer.localSeat) {
            [self stop:@"4P 未能確認本場結算來源，已停止"]; return;
        }
        [_battle queueStop:@"4P 本場已結束"]; [_engine cancelInput];
        _active=false; _phase=FourRun::Complete; _message=@"4P 本場已結束，已停止；不會再配對";
        return;
    }
    if (_battleBound && !PHFourSameMatch(_match,s)) { [self stop:@"4P 本機席位、輸入或本場時鐘已改變，已停止"]; return; }
    if (_submittedBoard) {
        // Only native resolution observed after this submission counts. Neither
        // different colours nor a worker finishing are a new-board receipt.
        if (!s.dragged && ((s.phase>=3 && s.phase<=6) || s.multiplayer.resolvePending)) _sawResolve=true;
        if (completed>_completedBefore+1) { [self stop:@"4P 出現非本流程的手勢回報，已停止"]; return; }
        if ([_battle stageBusy]) return;
        if (!_confirmedRelease || ![status[@"phase"] isEqual:@"complete"]) {
            [self stop:status[@"message"] ?: @"4P 本盤未成功放手，已停止"]; return;
        }
        if (!PHFourNewBoard(_submitted,s,_sawResolve)) {
            if (time-_changed>45) [self stop:@"4P 等待下一盤逾時，已停止"];
            return;
        }
        _submittedBoard=false; _confirmedRelease=false;
    }
    if (!_submittedBoard && (s.moves || s.dragged || s.multiplayer.resolvePending)) {
        [self stop:@"4P 本盤已由其他操作開始，已停止"]; return;
    }
    if (!PHOrbCanPreview(&s) || s.moves || s.dragged || s.multiplayer.resolvePending) {
        if (time-_changed>45) [self stop:@"4P 等待本機操作窗口逾時，已停止"];
        return;
    }
    if ([_battle stageBusy] || ![_battle fourRosterMatches:&_draft battle:&s]) {
        [self stop:@"4P 目前隊長或隊員與已確認的選人名單不同，已停止"]; return;
    }
    if (!_battleBound) { _match=s; _battleBound=true; }
    _completedBefore=completed;
    if (![_battle startFourBoard:&s frame:frame reason:&reason]) {
        [self stop:reason ?: @"4P 本盤隊長、隊員或操作時間未能確認，未轉珠"]; return;
    }
    _submitted=s; _submittedBoard=true; _sawResolve=_confirmedRelease=false;
    _changed=time; _phase=FourRun::Battle;
    _message=@"4P 本場：依固定隊長與所選隊員逐盤求路";
}
- (void)beforeFrame:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (!_active || self.inputStaged) return;
    if (!PHFourSameFrame(_origin,frame) || !std::isfinite(time) || time<_lastTime || time-_started>900 || [_battle stageInputFault]) {
        [self stop:@"4P 功能、帳號、前景或輸入狀態已改變，已停止"]; return;
    }
    _lastTime=time;
    NSString *reason=nil;
    if ([_engine inputPending]) {
        if (![_engine continueInput:frame reason:&reason]) [self stop:reason ?: @"4P 點擊未完成，已停止且不重送"];
        return;
    }
    PHFourState s{};
    _readOK=[_engine read:&s frame:frame reason:&reason]; _page=s;
    NSDictionary *observed=PageSnapshot(s);
    NSDictionary *previous=_nativeHistory.lastObject;
    if (![previous[@"page"] isEqualToDictionary:observed] || [previous[@"readOK"] boolValue]!=_readOK) {
        if (_nativeHistory.count>=24) [_nativeHistory removeObjectAtIndex:0];
        [_nativeHistory addObject:@{@"seconds":@(time-_started),@"readOK":@(_readOK),@"page":observed}];
    }
    const bool passive=_readOK && !_draftBound && !_battleBound &&
        (_phase==FourRun::Queue || (_awaiting && _action==PHFourConfirm)) &&
        s.wait!=PHFourWaitNone && PHFourIntroFromQueue(_queue,s);
    if (!_readOK || !s.valid || (s.blocked && !passive) || !s.inputQuiet || !PHFourRoute(s) ||
        (s.variant==16 && (_phase!=FourRun::Open || _entry.page!=PHFourLobby)) ||
        s.input!=_entry.input || (s.impl && s.impl!=_entry.impl)) {
        [self stop:reason ?: @"4P 頁面被接管或出現其他操作，已停止"]; return;
    }
    if (!_draftBound && (_phase==FourRun::Queue || (_awaiting && _action==PHFourConfirm)) && time-_queueStarted>120) {
        [self stop:@"4P 配對／入場動畫等候逾時，已停止"]; return;
    }
    if (passive) {
        if (_introBound && (!PHFourSameIntro(_intro,s) || s.draftPhase<_intro.draftPhase)) {
            [self stop:@"4P 載入期間的配對、席位或原生視窗已改變，已停止"]; return;
        }
        _intro=s; _introBound=true;
        // One deadline from the sent confirmation. Modal/animation changes
        // cannot continually renew it, and this branch never emits input.
        if (_awaiting) { [self receipt:@"confirm" time:time]; _phase=FourRun::Queue; }
        _message=s.wait==PHFourWaitPlayers ? @"4P：等待原生配對／載入完成" : @"4P：等待隨機隊長／關卡動畫完成";
        return;
    }
    if (PHFourDraftMenu(s.menu) && s.phase==18 && s.stable && s.page==PHFourMatching) {
        [self stop:@"4P 入場過場來源未能確認，已停止"]; return;
    }
    if (_introBound && !_draftBound &&
        ((s.page!=PHFourDraft && s.page!=PHFourWaiting) || !PHFourSameIntro(_intro,s))) {
        [self stop:@"4P 入場過場交接來源已改變，已停止"]; return;
    }
    if (s.page==PHFourBattle) {
        if (_awaiting) { [self stop:@"4P 選人尚未確認便已進場，已停止"]; return; }
        [self play:frame time:time]; return;
    }
    if (_battleBound || _phase==FourRun::Battle) { [self stop:@"4P 已離開本場，流程停止"]; return; }
    if (_awaiting) {
        if (_action==PHFourOpen && s.page==PHFourOverview) { [self receipt:@"open" time:time]; _phase=FourRun::Find; }
        else if (_action==PHFourFind && s.page==PHFourQueueConfirm) { [self receipt:@"find" time:time]; _phase=FourRun::Confirm; }
        else if (_action==PHFourConfirm && s.dungeon==_queue.dungeon && s.variant==23 && s.category==11 &&
            ((s.page==PHFourMatching && s.floor==_queue.floor) ||
             (s.page==PHFourDraft && PHFourDraftFromQueue(_queue,s)))) {
            [self receipt:@"confirm" time:time]; _phase=FourRun::Queue;
        } else if (_action==PHFourPick && (s.page==PHFourDraft || s.page==PHFourWaiting) && PHFourPickReceipt(_sent,s,_pick)) {
            [self receipt:@"pick" time:time]; _draft=s;
        } else {
            const double limit=PHFourNetworkWait(_action,_sent,s) ? 120 : 8;
            if (time-_sentAt>limit || (s.stable && s.page==PHFourOther)) [self stop:@"4P 原生操作沒有確認回報，已停止且不重送"];
            return;
        }
    }
    if (s.page==PHFourTransition || s.page==PHFourMatching) {
        if (time-_changed>120) [self stop:@"4P 配對等候逾時，已停止；請手動查看遊戲"];
        return;
    }
    if (time-_changed>120) { [self stop:@"4P 頁面未能就緒，已停止"]; return; }
    if (_phase==FourRun::Open && s.page==PHFourLobby) {
        if (s.interactive) [self send:PHFourOpen index:0 state:&s time:time];
    } else if (_phase==FourRun::Find && s.page==PHFourOverview) {
        if (s.interactive) [self send:PHFourFind index:0 state:&s time:time];
    } else if (_phase==FourRun::Confirm && s.page==PHFourQueueConfirm) {
        if (s.interactive) [self send:PHFourConfirm index:0 state:&s time:time];
    } else if ((_phase==FourRun::Queue || _phase==FourRun::Draft) && (s.page==PHFourDraft || s.page==PHFourWaiting)) {
        if (!_draftBound) {
            if (s.page!=PHFourDraft || PHFourSelected(s) || !PHFourDraftFromQueue(_queue,s)) {
                [self stop:@"4P 初次選人來源已改變或逾時，已停止"]; return;
            }
            _draft=s; _draftBound=true; _changed=time;
        } else if (!SameDraft(_draft,s)) { [self stop:@"4P 已選隊員、席位或關卡已改變，已停止"]; return; }
        _phase=FourRun::Draft;
        if (PHFourSelected(s)==4) {
            _message=@"4P：四名隊員已確認，等待遊戲倒數進場";
            if (time-_changed>90) [self stop:@"4P 等待開戰逾時，已停止"];
        } else if (s.interactive) {
            const int pick=PHFourChoose(s);
            if (pick<0) { [self stop:@"4P 剩餘候選隊員無法確認，已停止"]; return; }
            _selection=s.preference.known ? @"固定隊長的屬性／覺醒來源優先，再比較隊員消法偏好" :
                @"隊長選人偏好未完整解析，本次以隊伍屬性覆蓋選人";
            [self send:PHFourPick index:NSUInteger(pick) state:&s time:time];
        } else if (s.timerActive && s.durationLowerBound-s.elapsed<=1) {
            [self stop:@"4P 選人剩餘時間不足，已停止；後續由遊戲處理"];
        }
    } else { [self stop:@"4P 已離開預期的配對流程，已停止"]; }
}
- (void)finishNativeFrame {
    NSString *reason=nil;
    if (![_engine finishInput:&reason]) [self stop:reason ?: @"4P 輸入未能還原，已停止"];
}
- (NSDictionary *)snapshot {
    NSMutableArray *selected=[NSMutableArray new];
    for (uint32_t id:_draft.selected) if (id) [selected addObject:@(id)];
    NSDictionary *attempt=_attempted ? @{@"action":ActionName(_action),@"button":@(PHFourButtonID(_action,_sent)),
        @"card":@(_pick),@"accepted":@(_accepted),@"source":PageSnapshot(_sent)} : @{};
    return @{@"schema":@3,@"active":@(_active),@"phase":RunName(_phase),@"message":_message ?: @"",
        @"selectionReason":_selection ?: @"",@"selected":selected,@"leader":@(_draft.leader),
        @"dungeon":@(_draft.dungeon),@"floor":@(_draft.floor),@"draftSourceKnown":@(_draft.draftSourceKnown),
        @"boards":@(_boards),@"releaseConfirmed":@(_confirmedRelease),
        @"sawResolve":@(_sawResolve),@"inputStaged":@(self.inputStaged),@"awaitingReceipt":@(_awaiting),
        @"receipts":[_receipts copy] ?: @[],@"nativeHistory":[_nativeHistory copy] ?: @[],@"rematch":@NO,
        @"nativeReadOK":@(_readOK),@"nativePage":PageSnapshot(_page),@"lastAttempt":attempt};
}
@end
