#import "PHFourSession.h"
#include "PHFourPolicy.h"
#include "PHOrbSessionState.h"

namespace {
enum class FourRun { Idle, Open, Find, Confirm, Queue, Draft, Battle, AwaitResults, Complete, Stopped };
NSString *RunName(FourRun phase) {
    switch (phase) {
        case FourRun::Idle:return @"idle"; case FourRun::Open:return @"lobby";
        case FourRun::Find:return @"overview"; case FourRun::Confirm:return @"confirm";
        case FourRun::Queue:return @"matching"; case FourRun::Draft:return @"draft";
        case FourRun::Battle:return @"battle"; case FourRun::AwaitResults:return @"awaitResults";
        case FourRun::Complete:return @"complete";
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
        case PHFourRefresh:return @"refresh"; case PHFourStart:return @"start";
        case PHFourFinishDraft:return @"draft-ok"; case PHFourAcceptDraft:return @"draft-confirm";
    }
    return @"unknown";
}
NSString *WaitName(PHFourWait wait) {
    return wait==PHFourWaitPlayers ? @"players" : wait==PHFourWaitIntro ? @"intro" : @"none";
}
NSDictionary *PageSnapshot(const PHFourState &s) {
    NSMutableArray *selected=[NSMutableArray new],*candidates=[NSMutableArray new];
    for (uint32_t id:s.selected) [selected addObject:@(id)];
    unsigned known=0,selectable=0;
    for (unsigned i=0;i<5;++i) {
        [candidates addObject:@(s.candidates[i].id)];
        if (s.candidates[i].known) known|=1u<<i;
        if (s.candidates[i].selectable) selectable|=1u<<i;
    }
    return @{@"page":PageName(s.page),@"scene":@(s.scene),@"requestedScene":@(s.requestedScene),
        @"menu":@(s.menu),@"requestedMenu":@(s.requestedMenu),@"variant":@(s.variant),
        @"nativePhase":@(s.phase),@"category":@(s.category),@"dungeon":@(s.dungeon),@"floor":@(s.floor),
        @"valid":@(s.valid),@"stable":@(s.stable),@"interactive":@(s.interactive),@"blocked":@(s.blocked),
        @"draftPhase":@(s.draftPhase),@"draftStep":@(s.draftStep),@"hostFlags":@(s.hostFlags),
        @"modalKind":@(s.modalKind),@"modalPresent":@(s.modal!=0),@"modalOwned":@(s.modalOwned),
        @"globalModalPresent":@(s.globalModal!=0),@"globalOverlay":@(s.globalOverlay),
        @"nativeInputBlocked":@(s.nativeInputBlocked),@"implFlags":@(s.implFlags),@"nativeRequest":@(s.request),
        @"hostKnown":@(s.hostKnown),@"eventSourceKnown":@(s.eventSourceKnown),@"passiveWait":WaitName(s.wait),
        @"draftSourceKnown":@(s.draftSourceKnown),@"leader":@(s.leader),@"leaderKnown":@(s.leaderCard.known),
        @"offer":@(s.offerIndex+1),@"refreshRemaining":@(s.offerIndex<2 ? 2-s.offerIndex : 0),
        @"canRefresh":@(s.canRefresh),@"canStart":@(s.canStart),@"readyToStart":@(s.readyToStart),
        @"canFinishDraft":@(s.canFinishDraft),@"canAcceptDraft":@(s.canAcceptDraft),
        @"seat":@(s.seat),@"round":@(s.roundIndex),@"selectedCount":@(PHFourSelected(s)),@"timerActive":@(s.timerActive),
        @"readStage":s.readStage ? [NSString stringWithUTF8String:s.readStage] : @"",@"readIndex":@(s.readStage ? s.readIndex : -1),
        @"inputQuiet":@(s.inputQuiet),@"clock":@(s.clock),@"selectedSlots":selected,@"candidateIDs":candidates,
        @"knownCandidateMask":@(known),@"selectableCandidateMask":@(selectable)};
}
bool SameDraft(const PHFourState &a,const PHFourState &b) {
    return PHFourDraftIdentity(a,b) &&
        (b.page!=PHFourDraft || (a.offerIndex==b.offerIndex &&
         (PHFourDraftDialog(a) || PHFourDraftDialog(b) || PHFourSameCandidates(a,b)))) &&
        !std::memcmp(a.selected,b.selected,sizeof(a.selected));
}
NSArray *CandidateSnapshot(const PHFourState &s) {
    NSMutableArray *rows=[NSMutableArray new];
    const auto base=PHFourComposition(s,0);
    for (unsigned i=0;i<5;++i) {
        const auto &c=s.candidates[i]; if (!c.id) continue;
        bool held=false; for (uint32_t id:s.selected) held|=id && id==c.id;
        const auto fit=held ? base : PHFourComposition(s,1u<<i);
        NSMutableArray *awakenings=[NSMutableArray new],*generation=[NSMutableArray new];
        for (unsigned id:c.awakenings) if (id) [awakenings addObject:@(id)];
        for (unsigned count:c.skill.generationSlots) [generation addObject:@(count)];
        [rows addObject:@{@"card":@(c.id),@"colors":@(c.colors),@"primaryColor":@(c.primaryColor),@"selectable":@(c.selectable),
            @"awakenings":awakenings,@"cooldown":@(c.skill.cooldown),@"boardColors":@(c.skill.boardColors),
            @"generatedColors":@(c.skill.generatedColors),@"consumedColors":@(c.skill.consumedColors),@"generationSlots":generation,
            @"providerGain":@(fit.providers-base.providers),@"awakeningFit":@(fit.awakenings-base.awakenings),
            @"coverageGain":@(fit.coverage-base.coverage),@"skillFit":@(fit.skill-base.skill),
            @"attackFit":@(fit.attack-base.attack),@"totalGain":@(fit.total()-base.total()),
            @"manualSkillFit":@(fit.manualSkill-base.manualSkill),@"autoConversionFit":@(fit.autoSkill-base.autoSkill),
            @"healingSkillFit":@(fit.healingSkill-base.healingSkill),@"autoHealingPreference":@(s.autoHealingPreference),
            @"healFixed":@(c.skill.healFixed),@"healPercent":@(c.skill.healPercent),
            @"recoveryCompatible":@(c.skill.recoveryCompatible),@"leaderAttackColors":@(PHFourLeaderAttackColors(s)),
            @"autoConversionPreference":@(s.autoConversionPreference),
            @"activeSkill":@(c.skill.id),@"skillKnown":@(c.skill.known),@"skillPartial":@(c.skill.partial)}];
    }
    return rows;
}
NSDictionary *MatchComparison(const PHOrbSnapshot &a,const PHOrbSnapshot &b) {
    return @{@"identity":@(PHBattleSameIdentity(&a.identity,&b.identity)),@"input":@(a.inputManager==b.inputManager),
        @"known":@(b.multiplayer.known),@"mode":@(b.multiplayer.kind),@"teams":@(b.multiplayer.teamCount),
        @"expectedSeat":@(a.multiplayer.localSeat),@"seat":@(b.multiplayer.localSeat),@"viewTeam":@(b.multiplayer.viewTeam),
        @"clockKnown":@(b.multiplayer.clockKnown),@"expectedClock":@(a.multiplayer.clockStart),@"clock":@(b.multiplayer.clockStart),
        @"expectedRevival":@(a.fourRevivalSerial),@"revivalKnown":@(b.fourRevivalKnown),@"revival":@(b.fourRevivalSerial)};
}
}
@interface PHFourSession ()
- (NSDictionary *)runSnapshot;
@end
@implementation PHFourSession {
    id<PHFourEngine> _engine;
    id<PHFourBattleDriver> _battle;
    FourRun _phase;
    PHBattleFrame _origin;
    PHFourState _page,_entry,_queue,_sent,_draft,_intro;
    PHOrbSnapshot _match,_submitted,_battleObserved;
    PHOrbSnapshot _revivalOrigin,_revivalPaused,_revivalRunning,_betweenBoardOrigin;
    PHFourAction _action;
    NSString *_message,*_selection,*_readReason,*_stoppedFrom,*_battleReadReason;
    NSDictionary *_lastRun,*_battleProgress,*_battleDriverStatus,*_battleSkillRecovery,*_currentSkill;
    NSDictionary *_matchMismatch,*_resultWait;
    NSMutableArray<NSDictionary *> *_revivalEvents;
    NSMutableArray<NSDictionary *> *_receipts,*_nativeHistory,*_decisions,*_boardHistory,*_skillHistory;
    NSTimeInterval _started,_changed,_sentAt,_lastTime,_queueStarted,_battleEntered;
    NSTimeInterval _revivalAt,_revivalPausedAt;
    unsigned _revivalStep,_revivalMoves;
    bool _reviving,_revivalHasPause,_revivalHasClock,_betweenBoards;
    NSUInteger _completedBefore,_boards,_runSequence,_runID,_releasedCompleted,_revivalExpectedCompleted;
    NSUInteger _nativeSkillAttempts,_confirmedSkills,_lastSkillAttemptID,_skillHistoryDropped;
    uint32_t _pick;
    bool _active,_awaiting,_draftBound,_battleBound,_submittedBoard,_sawResolve,_confirmedRelease;
    bool _readOK,_attempted,_accepted,_introBound,_startAttempted,_battleSeen;
    bool _stoppedAwaiting,_stoppedPending,_finishAttempted,_acceptAttempted,_recoveringBoard;
}
- (instancetype)initWithEngine:(id<PHFourEngine>)engine battle:(id<PHFourBattleDriver>)battle {
    if ((self=[super init])) { _engine=engine; _battle=battle; _message=@"到 4 人對戰大廳，按配對打一場"; _receipts=[NSMutableArray new]; }
    return self;
}
- (BOOL)active { return _active; }
- (BOOL)inputStaged { return [_engine inputStaged]; }
- (void)captureBoardStatus:(NSDictionary *)status {
    if (!_submittedBoard) return;
    _battleProgress=status[@"fourBoardProgress"] ?: @{};
    _battleDriverStatus=@{@"phase":status[@"phase"] ?: @"",@"message":status[@"message"] ?: @"",
        @"completed":status[@"completed"] ?: @0};
    // The driver acknowledges release in afterFrame. Stop can arrive before
    // the next owner frame, so consume the same exact completion edge here.
    if (!_confirmedRelease && [status[@"completed"] unsignedIntegerValue]==_completedBefore+1) {
        _confirmedRelease=true; ++_boards;
    }
}
- (void)capturePreparedSkill {
    NSDictionary *trace=[_battle snapshot][@"fourSkillRecovery"] ?: @{};
    const NSUInteger attempt=[trace[@"attemptID"] unsignedIntegerValue];
    if (!attempt) { _battleSkillRecovery=trace; return; }
    // The inner driver can still expose the prior board or prior match while
    // waiting. Only the current attempt can acquire more receipt evidence.
    if (attempt<=_lastSkillAttemptID && attempt!=[_currentSkill[@"attemptID"] unsignedIntegerValue]) {
        _battleSkillRecovery=@{}; return;
    }
    _battleSkillRecovery=trace;
    if (attempt>_lastSkillAttemptID) {
        _lastSkillAttemptID=attempt;
        if (_skillHistory.count>=32) { [_skillHistory removeObjectAtIndex:1]; ++_skillHistoryDropped; }
        NSDictionary *native=trace[@"nativeAttempt"];
        if ([native[@"nativeCanUseCalled"] boolValue]) ++_nativeSkillAttempts;
        NSMutableDictionary *row=[@{@"seconds":@(_lastTime-_started),@"board":@(_boards+1),@"wave":@(_battleObserved.wave),
            @"revivalSerial":_battleObserved.fourRevivalKnown ? @(_battleObserved.fourRevivalSerial) : NSNull.null,
            @"attemptID":@(attempt),@"skill":trace[@"skill"] ?: @0,@"slot":trace[@"slot"] ?: @0,@"purpose":trace[@"purpose"] ?: @"",
            @"nativeCanUseCalled":native[@"nativeCanUseCalled"] ?: @NO,@"nativeCanUseResult":native[@"nativeCanUseResult"] ?: NSNull.null,
            @"nativeStartCalled":native[@"nativeStartCalled"] ?: @NO,@"reasonCode":native[@"reasonCode"] ?: @"",
            @"receipt":@NO,@"boardReread":@NO,@"submitted":@NO,@"releaseConfirmed":@NO,@"boardEvents":@[]} mutableCopy];
        if (trace[@"enemyWait"]) row[@"enemyWait"]=[trace[@"enemyWait"] copy];
        // Keep the three native checks after this board leaves boardHistory.
        // A missing check is distinct from a known clear enemy window.
        NSMutableDictionary *timing=[NSMutableDictionary new];
        for (NSString *stage in @[@"expected",@"before",@"afterCanUse"]) {
            NSDictionary *sample=native[stage];
            if (sample[@"enemyTimingKnown"]) timing[stage]=@{
                @"known":sample[@"enemyTimingKnown"],@"dueMask":sample[@"enemyDueMask"] ?: NSNull.null,
                @"finishing":sample[@"enemyFinishing"] ?: NSNull.null};
        }
        if (timing.count) row[@"enemyTiming"]=[timing copy];
        _currentSkill=[row copy];
    }
    const bool receipt=[trace[@"receipt"] boolValue] && ![_currentSkill[@"receipt"] boolValue];
    const bool reread=[trace[@"boardReread"] boolValue] && ![_currentSkill[@"boardReread"] boolValue];
    NSString *status=trace[@"status"] ?: @"";
    if (!receipt && !reread && [_currentSkill[@"status"] isEqual:status]) return;
    NSMutableDictionary *row=[_currentSkill mutableCopy];
    row[@"status"]=status;
    for (NSString *key in @[@"catalog",@"role",@"extraRecord",@"hpKnown",@"hpBefore",@"hpAfter",@"maximumHP",
        @"projectedHPGain",@"healingBenefit",@"actualHPGain",@"inventoryBefore",@"projectedInventory",@"actualInventory",@"wouldLoseHearts",
        @"confirmedComboBonus",@"projectedTier",@"benefitTier"])
        if (trace[key]) row[key]=trace[key];
    if (receipt) { row[@"receipt"]=@YES; ++_confirmedSkills; }
    if (reread) row[@"boardReread"]=@YES;
    _currentSkill=[row copy];
}
- (NSDictionary *)currentSkillRecord {
    if (!_submittedBoard) return _currentSkill;
    NSMutableDictionary *row=[_currentSkill mutableCopy];
    row[@"submitted"]=@YES; row[@"releaseConfirmed"]=@(_confirmedRelease);
    // Driver event seconds are relative to submission, unlike the attempt's
    // match-relative timestamp. Keep only the event sequence for this board.
    NSMutableArray *events=[NSMutableArray new];
    for (NSDictionary *event in _battleProgress[@"events"]) {
        [events addObject:@{@"seconds":event[@"seconds"] ?: @0,@"nativePhase":event[@"nativePhase"] ?: @0,
            @"event":event[@"event"] ?: @""}];
    }
    row[@"boardEvents"]=[events copy];
    return [row copy];
}
- (void)stop:(NSString *)reason {
    const BOOL owned=_active;
    if (_phase!=FourRun::Stopped) {
        _stoppedFrom=RunName(_phase); _stoppedAwaiting=_awaiting; _stoppedPending=[_engine inputPending];
    }
    _active=false; _awaiting=_reviving=false; _phase=FourRun::Stopped;
    _message=[reason copy] ?: @"4P 已停止";
    [_engine cancelInput];
    if (owned) {
        [self captureBoardStatus:[_battle snapshot]];
        [_battle queueStop:_message];
        if (_submittedBoard) _battleProgress=[_battle snapshot][@"fourBoardProgress"] ?: @{};
        _lastRun=[self runSnapshot];
    }
}
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (_active || self.inputStaged || [_battle stageBusy] || [_battle stageInputFault]) return;
    PHFourState s{}; NSString *reason=nil;
    // A new attempt may fail before opening any page. Its diagnostics are
    // separate from the last accepted run, including repeated rejected starts.
    _runID=0; _phase=FourRun::Idle; _stoppedFrom=nil; _origin={}; _entry={};
    _stoppedAwaiting=_stoppedPending=false;
    _attempted=_accepted=_introBound=false; _queue=_sent=_draft=_intro={}; _match=_submitted={};
    _draftBound=_battleBound=_submittedBoard=_sawResolve=_confirmedRelease=_awaiting=false;
    _startAttempted=_battleSeen=_finishAttempted=_acceptAttempted=_recoveringBoard=false; _battleEntered=0; _battleObserved={};
    _battleReadReason=@"";
    _battleProgress=_battleDriverStatus=_battleSkillRecovery=@{}; _boardHistory=[NSMutableArray new];
    _matchMismatch=_resultWait=@{}; _revivalEvents=[NSMutableArray new];
    _reviving=_revivalHasPause=_revivalHasClock=_betweenBoards=false; _revivalStep=0;
    _revivalOrigin=_revivalPaused=_revivalRunning=_betweenBoardOrigin={}; _revivalAt=_revivalPausedAt=0;
    _releasedCompleted=_revivalExpectedCompleted=0;
    _nativeSkillAttempts=_confirmedSkills=_skillHistoryDropped=0;
    _skillHistory=[NSMutableArray new]; _currentSkill=nil;
    NSDictionary *previousSkill=[_battle snapshot][@"fourSkillRecovery"];
    _lastSkillAttemptID=[previousSkill[@"attemptID"] unsignedIntegerValue];
    _boards=0; _pick=0; _receipts=[NSMutableArray new]; _nativeHistory=[NSMutableArray new]; _decisions=[NSMutableArray new]; _selection=@"";
    _readOK=std::isfinite(time) && frame.ready && frame.enabled && [_engine read:&s frame:frame reason:&reason];
    _page=s; _readReason=[reason copy] ?: @"";
    [_nativeHistory addObject:@{@"seconds":@0,@"readOK":@(_readOK),@"reason":_readReason,@"page":PageSnapshot(s)}];
    if (!_readOK || !PHFourRoute(s) ||
        !s.valid || !s.stable || !s.interactive || s.blocked || !s.inputQuiet ||
        (s.page!=PHFourLobby && s.page!=PHFourOverview)) {
        [self stop:reason ?: @"請先開啟 4 人對戰大廳或オートマッチ頁，再按配對打一場"]; return;
    }
    _origin=frame; _entry=_page=s; _started=_changed=_lastTime=time;
    _phase=s.page==PHFourLobby ? FourRun::Open : FourRun::Find;
    _runID=++_runSequence;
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
    if (action==PHFourStart) _startAttempted=true;
    if (action==PHFourFinishDraft) _finishAttempted=true;
    if (action==PHFourAcceptDraft) _acceptAttempted=true;
    _awaiting=true; _sentAt=time;
    _message=action==PHFourOpen ? @"4P：等待オートマッチ頁" : action==PHFourFind ? @"4P：等待配對確認" :
        action==PHFourConfirm ? @"4P：等待遊戲完成配對" : action==PHFourRefresh ? @"4P：保留 HOLD，等待下一批候選" :
        action==PHFourStart ? @"4P：host 已按開始，等待原生開戰回報" :
        action==PHFourFinishDraft ? @"4P：已按選員 OK，等待原生確認視窗" :
        action==PHFourAcceptDraft ? @"4P：已確認選員，等待原生選員完成回報" : @"4P：等待本機 HOLD 名單確認";
}
- (void)receipt:(NSString *)kind time:(NSTimeInterval)time {
    if (_receipts.count<32) [_receipts addObject:@{@"action":kind,@"seconds":@(time-_started),@"card":@(_pick),
        @"fromMenu":@(_sent.menu),@"fromVariant":@(_sent.variant),
        @"fromOffer":@(_sent.offerIndex+1),@"toOffer":@(_page.offerIndex+1),
        @"toMenu":@(_page.menu),@"toVariant":@(_page.variant)}];
    _awaiting=false; _changed=time;
}
- (void)archiveBoard {
    // A defeat between boards can retire a confirmed skill while the paired
    // start is still waiting. Its submission must not follow the revived turn.
    if (_currentSkill) {
        [_skillHistory addObject:[self currentSkillRecord]];
        _currentSkill=nil;
    }
    if (!_submittedBoard) return;
    if (_boardHistory.count>=16) [_boardHistory removeObjectAtIndex:0];
    // Defeat can retire a submission before its first input. It still owns
    // the next board number, with the pre-revival serial identifying the turn.
    [_boardHistory addObject:@{@"board":@(_confirmedRelease ? _boards : _boards+1),@"wave":@(_submitted.wave),
        @"revivalSerial":_submitted.fourRevivalKnown ? @(_submitted.fourRevivalSerial) : NSNull.null,
        @"releaseConfirmed":@(_confirmedRelease),@"progress":_battleProgress ?: @{},
        @"driverStatus":_battleDriverStatus ?: @{},@"skillRecovery":_battleSkillRecovery ?: @{}}];
}
- (void)revivalEvent:(NSString *)event state:(const PHOrbSnapshot *)s time:(NSTimeInterval)time {
    if (_revivalEvents.count>=24) [_revivalEvents removeObjectAtIndex:0];
    [_revivalEvents addObject:@{@"event":event,@"seconds":@(time-_started),@"phase":@(s->phase),
        @"submittedBoard":@(_submittedBoard),@"betweenBoards":@(_betweenBoards),@"releaseConfirmed":@(_confirmedRelease),
        @"completed":@([[_battle snapshot][@"completed"] unsignedIntegerValue]),
        @"expectedCompleted":@(_revivalExpectedCompleted),
        @"serialKnown":@(s->fourRevivalKnown),@"serial":@(s->fourRevivalSerial),@"clock":@(s->multiplayer.clockStart),
        @"clockFlags":@(s->multiplayer.clockFlags),@"remainingSeconds":std::isfinite(s->multiplayer.remainingSeconds) ?
        @(s->multiplayer.remainingSeconds) : NSNull.null}];
}
- (BOOL)handleRevival:(const PHOrbSnapshot *)state status:(NSDictionary *)status time:(NSTimeInterval)time {
    const auto &s=*state; const unsigned step=PHFourRevivalPhase(s.phase);
    if (!_reviving && (!step || !_battleBound)) return NO;
    NSString *failure=nil;
    if (!_reviving) {
        const NSUInteger completed=[status[@"completed"] unsignedIntegerValue];
        const bool preparing=[_battle respondsToSelector:@selector(fourPreparingBoard)] && [_battle fourPreparingBoard];
        // Archiving an acknowledged board retires its submission, not the
        // receipt. Defeat can arrive while the next board's team is settling.
        const bool between=_betweenBoards && !_submittedBoard && !_recoveringBoard && _boards && _sawResolve &&
            !s.moves && time-_changed<=45 && completed==_releasedCompleted &&
            [status[@"phase"] isEqual:@"complete"] && PHFourRevivalContext(_betweenBoardOrigin,s);
        const bool submitted=_submittedBoard &&
            completed==_completedBefore+(_confirmedRelease ? 1u : 0u) &&
            (!s.moves || _confirmedRelease) && (!_confirmedRelease || [status[@"phase"] isEqual:@"complete"]);
        _revivalExpectedCompleted=between ? _releasedCompleted : _completedBefore+(_confirmedRelease ? 1u : 0u);
        if (step>2 || (!submitted && !between) || preparing || !PHFourSameMatch(_match,s) ||
            !_match.fourRevivalKnown || !s.fourRevivalKnown || s.fourRevivalSerial!=_match.fourRevivalSerial ||
            !PHFourRevivalContext(s,s) || s.wave<_submitted.wave ||
            s.multiplayer.turnSerial<_submitted.multiplayer.turnSerial ||
            [_battle stageInputFault] ||
            ![_battle respondsToSelector:@selector(suspendFourForRevival:)] || ![_battle suspendFourForRevival:&s])
            failure=@"unconfirmed-defeat-or-input";
        else {
            _reviving=true; _revivalOrigin=s; _revivalAt=time; _revivalMoves=s.moves;
            _revivalStep=0; _revivalHasPause=_revivalHasClock=false;
            [self archiveBoard];
            [self revivalEvent:@"native-defeat" state:&s time:time];
        }
    }
    if (!failure) {
        const NSUInteger completed=[status[@"completed"] unsignedIntegerValue];
        if (time-_revivalAt>20) failure=@"revival-timeout";
        else if (_revivalStep==4 && _revivalHasPause && !_revivalHasClock &&
            s.moves<=_revivalMoves && completed==_revivalExpectedCompleted &&
            ![_battle stageBusy] && ![_battle stageInputFault] && [[_battle snapshot][@"phase"] isEqual:@"stopped"] &&
            PHFourRevivalClock(_revivalPaused,s,time-_revivalPausedAt,true))
            failure=s.multiplayer.remainingSeconds==0 ? @"revival-clock-exhausted" : @"revival-insufficient-time";
        else if (!PHFourRevivalContext(_revivalOrigin,s) || s.moves>_revivalMoves ||
            completed!=_revivalExpectedCompleted ||
            [_battle stageBusy] || ![[_battle snapshot][@"phase"] isEqual:@"stopped"]) failure=@"revival-source-or-input-changed";
        else if (step) {
            const bool paused=(s.multiplayer.clockFlags&0x36u)==0x14u;
            if (_revivalHasClock || step<_revivalStep || !PHFourSameMatch(_revivalOrigin,s) ||
                (step>1 && !paused) || s.fourRevivalSerial!=_revivalOrigin.fourRevivalSerial+(step==4 ? 1u : 0u))
                failure=@"revival-phase-or-serial-mismatch";
            else {
                if (!_revivalHasPause && paused && step<=2) {
                    _revivalPaused=s; _revivalPausedAt=time; _revivalHasPause=true;
                }
                if (step!=_revivalStep) [self revivalEvent:@"native-revival-phase" state:&s time:time];
                _revivalStep=step;
            }
        } else if ((s.phase!=0 && s.phase!=2) || _revivalStep!=4 || !_revivalHasPause ||
            !PHFourRevivalClock(_revivalPaused,s,time-_revivalPausedAt)) failure=@"revival-clock-penalty-unconfirmed";
        else {
            if (!_revivalHasClock) {
                _revivalRunning=s; _revivalHasClock=true;
                [self revivalEvent:@"native-clock-resumed" state:&s time:time];
            } else if (!PHFourSameMatch(_revivalRunning,s)) failure=@"revival-clock-changed-again";
            if (!failure && s.phase==2) {
                // Keep the submitted roster, but bind its comparison to the
                // turn already observed after release and before defeat.
                // RevivalContext freezes that turn throughout revival; the
                // clock was independently verified above. No route survives.
                PHOrbSnapshot rosterOrigin=_submitted;
                if (_betweenBoards) {
                    rosterOrigin.wave=_betweenBoardOrigin.wave;
                    rosterOrigin.multiplayer.turnSerial=_betweenBoardOrigin.multiplayer.turnSerial;
                }
                rosterOrigin.multiplayer.clockStart=s.multiplayer.clockStart;
                if (!s.fourWaitReady || !PHOrbCanPreview(&s) || s.moves || !PHFourWaitRoster(rosterOrigin,s) ||
                    ![_battle fourRosterMatches:&_draft battle:&s]) failure=@"revival-roster-or-board-mismatch";
                else {
                    _match=s; _reviving=false; _submittedBoard=_confirmedRelease=_sawResolve=_recoveringBoard=false;
                    _betweenBoards=false; _betweenBoardOrigin={}; _releasedCompleted=0;
                    _changed=time; _battleProgress=_battleDriverStatus=_battleSkillRecovery=@{};
                    [self revivalEvent:@"resumed-fresh-board" state:&s time:time];
                    _message=@"4P：本場原生復活已確認，重新讀盤規劃";
                    return YES;
                }
            }
        }
    }
    _revivalMoves=s.moves;
    if (failure) {
        _matchMismatch=MatchComparison(_match,s);
        [self revivalEvent:failure state:&s time:time];
        [self stop:[failure isEqual:@"revival-timeout"] ? @"4P 等待本場復活逾時，已停止" :
            [failure isEqual:@"revival-clock-exhausted"] ? @"4P 本場原生復活扣時後時間已耗盡，已停止" :
            [failure isEqual:@"revival-insufficient-time"] ? @"4P 本場原生復活扣時後僅剩一秒以內，已停止" :
            @"4P 復活後的本場來源、時計或操作狀態未能確認，已停止"];
    } else _message=@"4P：等待本場原生復活與新時計確認";
    return YES;
}
- (void)awaitResults:(const PHOrbSnapshot *)state completed:(NSUInteger)completed time:(NSTimeInterval)time {
    _phase=FourRun::AwaitResults; _changed=time; _completedBefore=completed;
    _resultWait=@{@"reason":@"insufficient-match-time",@"afterBoards":@(_boards),
        @"remainingSeconds":@(state->multiplayer.remainingSeconds),@"fps":@(state->fps),
        @"minimumSeconds":@(PHOrbTiming::MinimumMatchSeconds(*state))};
    _message=@"4P：剩餘時間不足以再轉一盤，等待本場結算";
}
- (void)play:(PHBattleFrame)frame time:(NSTimeInterval)time {
    // Start this bounded window once at the observed scene entry. Waiting for
    // other players, drafting and the lobby countdown consume a different clock.
    if (!_battleSeen) { _battleSeen=true; _battleEntered=time; _phase=FourRun::Battle; }
    PHOrbSnapshot s{}; NSString *reason=nil;
    const BOOL read=[_battle readFourBattle:&s frame:frame reason:&reason];
    _battleObserved=s;
    _battleReadReason=[reason copy] ?: @"";
    if (!read || !s.valid || !s.present) {
        if (_battleBound || time-_battleEntered>30) [self stop:reason ?: @"4P 戰鬥來源無法確認，已停止"];
        return;
    }
    if (!_draftBound || PHFourSelected(_draft)!=4 || s.identity.header!=frame.header ||
        s.identity.player!=frame.player || s.identity.epoch!=frame.epoch ||
        s.identity.dungeon!=_draft.dungeon || s.identity.floor!=_draft.floor ||
        s.multiplayer.kind!=PHOrbMultiplayerFour || s.multiplayerDisabled) {
        [self stop:@"4P 進場來源與本次配對／選人不同，已停止"]; return;
    }
    NSDictionary *status=[_battle snapshot];
    [self captureBoardStatus:status];
    const NSUInteger completed=[status[@"completed"] unsignedIntegerValue];
    // Native may retire the clock before the result phase. A different
    // nonzero clock cannot complete the old match.
    if (_phase==FourRun::AwaitResults && s.multiplayer.clockStart && s.multiplayer.clockStart!=_match.multiplayer.clockStart) {
        _matchMismatch=MatchComparison(_match,s);
        [self stop:@"4P 等待結算時本場時鐘已改變，已停止"]; return;
    }
    if (PHOrbBattleEnded(&s) || s.multiplayer.finished) {
        if (!_battleBound || !PHBattleSameIdentity(&_match.identity,&s.identity) ||
            s.inputManager!=_match.inputManager || !s.multiplayer.known || s.multiplayer.localSeat!=_match.multiplayer.localSeat) {
            [self stop:@"4P 未能確認本場結算來源，已停止"]; return;
        }
        [_battle queueStop:@"4P 本場已結束"]; [_engine cancelInput];
        if (_submittedBoard) _battleProgress=[_battle snapshot][@"fourBoardProgress"] ?: @{};
        [self archiveBoard];
        _active=_reviving=false; _phase=FourRun::Complete; _message=@"4P 本場已結束，已停止；不會再配對";
        _lastRun=[self runSnapshot];
        return;
    }
    if (_phase==FourRun::AwaitResults) {
        if (!PHFourSameEntry(_match,s)) {
            _matchMismatch=MatchComparison(_match,s);
            [self stop:@"4P 等待結算時本場來源已改變，已停止"];
        } else if (completed!=_completedBefore || [_battle stageBusy] || s.moves || s.dragged || !PHInputIsQuiet(&s.input)) {
            [self stop:@"4P 等待結算時出現其他操作，已停止"];
        } else if (time-_changed>45) [self stop:@"4P 等待本場結算逾時，已停止"];
        return;
    }
    if ([self handleRevival:&s status:status time:time]) return;
    if (_battleBound && !PHFourSameMatch(_match,s)) {
        _matchMismatch=MatchComparison(_match,s);
        [self stop:@"4P 本機席位、輸入或本場時鐘已改變，已停止"]; return;
    }
    const bool recoveryRequest=[_battle respondsToSelector:@selector(fourBoardRecoveryRequested)] && [_battle fourBoardRecoveryRequested];
    if (recoveryRequest) {
        if (!_submittedBoard || _confirmedRelease || completed!=_completedBefore || !PHFourWaitContext(_submitted,s)) {
            [self stop:@"4P 重讀盤面時的本機來源或操作窗口已改變，已停止"]; return;
        }
        if (PHFourPassivePhase(s.phase) || PHFourEnemyPending(s)) {
            if (![_battle respondsToSelector:@selector(resumeFourEnemyWait:frame:time:)] ||
                ![_battle resumeFourEnemyWait:&s frame:frame time:time]) {
                [self stop:@"4P 重新檢查技能期間未能確認同一盤的敵方動作，已停止"]; return;
            }
            _message=@"4P：等候下一個敵方動作結束";
            return;
        }
        if (!PHFourWaitRoster(_submitted,s) || ![_battle fourRosterMatches:&_draft battle:&s]) {
            [self stop:@"4P 重讀盤面時的本機來源、隊員或技能次數已改變，已停止"]; return;
        }
        _submittedBoard=false; _recoveringBoard=true;
    }
    if (_recoveringBoard && time-(_boards ? _changed : _battleEntered)>=45) {
        [self stop:@"4P 本盤技能補救與等待逾時，已停止"]; return;
    }
    const bool preparing=[_battle respondsToSelector:@selector(fourPreparingBoard)] && [_battle fourPreparingBoard];
    if (preparing) {
        const NSInteger preparation=[_battle prepareFourBoard:&s frame:frame reason:&reason];
        [self capturePreparedSkill];
        _battleObserved=s;
        if (preparation<0) [self stop:reason ?: @"4P 補救技能回報未確認，已停止"];
        if (preparation!=0) return;
    }
    if (_submittedBoard) {
        // Only native resolution observed after this submission counts. Neither
        // different colours nor a worker finishing are a new-board receipt.
        if (!s.dragged && ((s.phase>=3 && s.phase<=6) || s.multiplayer.resolvePending)) _sawResolve=true;
        if (completed>_completedBefore+1) { [self stop:@"4P 出現非本流程的手勢回報，已停止"]; return; }
        if ([_battle stageBusy]) {
            if ([_battleProgress[@"waiting"] boolValue]) _message=@"4P：等待敵方行動完成，再重新讀盤";
            else if (_battleProgress[@"waiting"]) _message=@"4P 本場：依固定隊長與所選隊員逐盤求路";
            return;
        }
        if (!_confirmedRelease || ![status[@"phase"] isEqual:@"complete"]) {
            [self stop:status[@"message"] ?: @"4P 本盤未成功放手，已停止"]; return;
        }
        if (!PHFourNewBoard(_submitted,s,_sawResolve)) {
            if (time-_changed>45) [self stop:@"4P 等待下一盤逾時，已停止"];
            return;
        }
        [self archiveBoard];
        _betweenBoards=true; _betweenBoardOrigin=s; _releasedCompleted=completed;
        _submittedBoard=false; _confirmedRelease=false;
    }
    if (!_submittedBoard && (s.moves || s.dragged || s.multiplayer.resolvePending)) {
        [self stop:@"4P 本盤已由其他操作開始，已停止"]; return;
    }
    if (!PHOrbCanPreview(&s) || s.moves || s.dragged || s.multiplayer.resolvePending) {
        if (time-(_battleBound ? _changed : _battleEntered)>45) [self stop:@"4P 等待本機操作窗口逾時，已停止"];
        return;
    }
    if (!s.automation.valid || s.automation.busy) {
        if (time-(_boards ? _changed : _battleEntered)>45) [self stop:@"4P 等待本機隊員資料穩定逾時"];
        else _message=@"4P：等待本機隊員資料與操作窗口穩定";
        return;
    }
    if ((!recoveryRequest && [_battle stageBusy]) || ![_battle fourRosterMatches:&_draft battle:&s]) {
        [self stop:@"4P 目前隊長或隊員與已確認的選人名單不同，已停止"]; return;
    }
    if (!_battleBound) { _match=s; _battleBound=true; }
    if (s.multiplayer.remainingSeconds<PHOrbTiming::MinimumMatchSeconds(s)) {
        [self awaitResults:&s completed:completed time:time];
        return;
    }
    if (!preparing && [_battle respondsToSelector:@selector(prepareFourBoard:frame:reason:)]) {
        const NSInteger preparation=[_battle prepareFourBoard:&s frame:frame reason:&reason];
        [self capturePreparedSkill];
        _battleObserved=s;
        if (preparation<0) [self stop:reason ?: @"4P 補救技能條件未確認，已停止"];
        if (preparation!=0) return;
    }
    if (![_battle startFourBoard:&s frame:frame reason:&reason]) {
        if ([_battle respondsToSelector:@selector(fourStartLimitedByClock:fps:)] &&
            [_battle fourStartLimitedByClock:&s.multiplayer.remainingSeconds fps:&s.fps]) {
            [self awaitResults:&s completed:completed time:time];
            return;
        }
        if ([_battle respondsToSelector:@selector(fourStartCanWait)] && [_battle fourStartCanWait] &&
            time-(_boards ? _changed : _battleEntered)<=45) {
            _message=@"4P：等待同一盤本機窗口與隊員資料穩定"; return;
        }
        [self stop:reason ?: @"4P 本盤隊長、隊員或操作時間未能確認，未轉珠"]; return;
    }
    _completedBefore=completed;
    _submitted=s; _submittedBoard=true; _sawResolve=_confirmedRelease=false;
    _betweenBoards=false; _betweenBoardOrigin={}; _releasedCompleted=0;
    const double submittedAt=_recoveringBoard ? _changed : time;
    if ([_battle respondsToSelector:@selector(limitFourBoardWaitUntil:)])
        [_battle limitFourBoardWaitUntil:(_boards ? submittedAt : _battleEntered)+45];
    [self captureBoardStatus:[_battle snapshot]];
    _changed=submittedAt; _recoveringBoard=false; _phase=FourRun::Battle;
    _message=[_battleProgress[@"waiting"] boolValue] ? @"4P：等待敵方行動完成，再重新讀盤" : @"4P 本場：依固定隊長與所選隊員逐盤求路";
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
    _readOK=[_engine read:&s frame:frame reason:&reason]; _readReason=[reason copy] ?: @"";
    s.autoConversionPreference=[_battle respondsToSelector:@selector(fourSkillRecoveryEnabled)] && [_battle fourSkillRecoveryEnabled];
    s.autoHealingPreference=[_battle respondsToSelector:@selector(fourHPRecoveryEnabled)] && [_battle fourHPRecoveryEnabled];
    _page=s;
    NSDictionary *observed=PageSnapshot(s);
    NSDictionary *previous=_nativeHistory.lastObject;
    if (![previous[@"page"] isEqualToDictionary:observed] || [previous[@"readOK"] boolValue]!=_readOK ||
        ![previous[@"reason"] isEqual:_readReason]) {
        if (_nativeHistory.count>=24) [_nativeHistory removeObjectAtIndex:0];
        [_nativeHistory addObject:@{@"seconds":@(time-_started),@"readOK":@(_readOK),@"reason":_readReason,@"page":observed}];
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
        if (_awaiting && _action==PHFourStart && _draftBound && PHFourSelected(_draft)==4)
            [self receipt:@"start-transition" time:time];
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
        } else if (_action==PHFourRefresh && PHFourRefreshReceipt(_sent,s)) {
            [self receipt:@"refresh" time:time]; _draft=s;
        } else if (_action==PHFourFinishDraft && SameDraft(_sent,s) && PHFourDraftDialog(s)) {
            [self receipt:@"draft-ok" time:time]; _draft=s;
        } else if ((_action==PHFourAcceptDraft || _action==PHFourFinishDraft) && SameDraft(_sent,s) &&
                   !s.modal && !s.modalKind && (s.draftPhase==8 || s.draftPhase==9)) {
            [self receipt:@"draft-complete" time:time]; _draft=s;
        } else if (_action==PHFourStart && s.page==PHFourWaiting && SameDraft(_sent,s) && (s.hostFlags&4u)) {
            [self receipt:@"start" time:time];
        } else if (_action==PHFourStart && s.page==PHFourTransition) {
            // The exact roster and local battle origin are checked on entry.
            if (time-_sentAt>30) [self stop:@"4P host 開始後的進場回報逾時，已停止"];
            return;
        } else {
            if ((_action==PHFourFinishDraft || _action==PHFourAcceptDraft) && !SameDraft(_sent,s)) {
                [self stop:@"4P 選員確認期間名單或來源已改變，已停止"]; return;
            }
            if (_action==PHFourRefresh && !PHFourRefreshTransition(_sent,s)) {
                [self stop:@"4P 換批期間的 HOLD、批次或場次來源已改變，已停止"]; return;
            }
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
            if (s.page!=PHFourDraft || s.offerIndex || PHFourSelected(s) || !PHFourDraftFromQueue(_queue,s)) {
                [self stop:@"4P 初次選人來源已改變或逾時，已停止"]; return;
            }
            _draft=s; _draftBound=true; _changed=time;
        } else if (!SameDraft(_draft,s)) { [self stop:@"4P 已選隊員、席位或關卡已改變，已停止"]; return; }
        _phase=FourRun::Draft;
        if (PHFourSelected(s)==4) {
            _message=@"4P：四名隊員已選，等待確認或遊戲倒數進場";
            if (time-_changed>90) [self stop:@"4P 等待開戰逾時，已停止"];
            else if (s.canFinishDraft && !_finishAttempted) [self send:PHFourFinishDraft index:0 state:&s time:time];
            else if (s.canAcceptDraft && _finishAttempted && !_acceptAttempted) [self send:PHFourAcceptDraft index:0 state:&s time:time];
            else if (s.canStart && !_startAttempted) [self send:PHFourStart index:0 state:&s time:time];
        } else if (s.interactive) {
            const int pick=PHFourChoose(s);
            if (pick==-2 && s.canRefresh) {
                _selection=[NSString stringWithFormat:@"第 %u／3 批：保留 %u 名 HOLD，換下一批比較隊長相容覺醒",s.offerIndex+1,PHFourSelected(s)];
                if (_decisions.count<16) [_decisions addObject:@{@"offer":@(s.offerIndex+1),@"action":@"refresh",@"candidates":CandidateSnapshot(s)}];
                [self send:PHFourRefresh index:0 state:&s time:time]; return;
            }
            if (pick<0) { [self stop:@"4P 剩餘候選或原生換批按鈕無法確認，已停止"]; return; }
            NSString *link=s.preference.length ? [NSString stringWithFormat:@"%u 連、",s.preference.length] : @"";
            NSString *combo=s.preference.combo ? [NSString stringWithFormat:@"Combo ≥ %u、",s.preference.combo] : @"";
            _selection=[NSString stringWithFormat:@"第 %u／3 批：隊長%@%@主攻屬性、覺醒與可用轉色／回復技綜合評分%@",
                s.offerIndex+1,link,combo,s.preference.known ? @"" : @"（部分隊長條件未解析）"];
            if (_decisions.count<16) [_decisions addObject:@{@"offer":@(s.offerIndex+1),@"action":@"pick",@"card":@(s.candidates[pick].id),
                @"leaderKnown":@(s.preference.known),@"combo":@(s.preference.combo),@"length":@(s.preference.length),
                @"exact":@(s.preference.exact),@"exactColors":@(s.preference.exactColors),
                @"colors":@(s.preference.colors),@"colorCount":@(s.preference.colorCount),
                @"lengthColors":@(s.preference.lengthColors),@"candidates":CandidateSnapshot(s)}];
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
- (NSDictionary *)runSnapshot {
    NSMutableArray *selected=[NSMutableArray new];
    for (uint32_t id:_draft.selected) if (id) [selected addObject:@(id)];
    NSArray *skills=_currentSkill ? [_skillHistory arrayByAddingObject:[self currentSkillRecord]] : [_skillHistory copy];
    NSDictionary *attempt=_attempted ? @{@"action":ActionName(_action),@"button":@(PHFourButtonID(_action,_sent)),
        @"card":@(_pick),@"accepted":@(_accepted),@"source":PageSnapshot(_sent)} : @{};
    return @{@"schema":@17,@"runID":@(_runID),@"active":@(_active),@"phase":RunName(_phase),@"message":_message ?: @"",
        @"nativeSkillAttempts":@(_nativeSkillAttempts),@"confirmedSkills":@(_confirmedSkills),
        @"skillHistory":skills ?: @[],@"skillHistoryDropped":@(_skillHistoryDropped),
        @"matchMismatch":_matchMismatch ?: @{},@"resultWait":_resultWait ?: @{},
        @"revivalWaiting":@(_reviving),@"revivalHistory":[_revivalEvents copy] ?: @[],
        @"boardProgress":_battleProgress ?: @{},@"boardDriverStatus":_battleDriverStatus ?: @{},
        @"boardHistory":[_boardHistory copy] ?: @[],@"skillRecovery":_battleSkillRecovery ?: @{},
        @"stoppedFrom":_stoppedFrom ?: @"",
        @"stoppedAwaitingReceipt":@(_stoppedAwaiting),@"stoppedInputPending":@(_stoppedPending),
        @"selectionReason":_selection ?: @"",@"selected":selected,@"leader":@(_draft.leader),
        @"dungeon":@(_draft.dungeon),@"floor":@(_draft.floor),@"draftSourceKnown":@(_draft.draftSourceKnown),
        @"boards":@(_boards),@"releaseConfirmed":@(_confirmedRelease),
        @"betweenBoards":@(_betweenBoards),@"releasedCompleted":@(_releasedCompleted),
        @"battleBound":@(_battleBound),@"submittedBoard":@(_submittedBoard),@"elapsedSeconds":@(MAX(0,_lastTime-_started)),
        @"battleObservation":@{@"valid":@(_battleObserved.valid),@"phase":@(_battleObserved.phase),
            @"previewReady":@(PHOrbCanPreview(&_battleObserved)),@"ordinary":@(_battleObserved.ordinary),
            @"settled":@(_battleObserved.settled),@"teamValid":@(_battleObserved.automation.valid),
            @"enemyTimingKnown":@(_battleObserved.automation.fourEnemyTimingKnown),
            @"enemyDueMask":@(_battleObserved.automation.fourEnemyDueMask),@"enemyFinishing":@(_battleObserved.automation.fourEnemyFinishing),
            @"teamBusy":@(_battleObserved.automation.busy),@"window":@(PHOrbMultiplayerWindow(&_battleObserved)),
            @"moves":@(_battleObserved.moves),@"turnSerial":@(_battleObserved.multiplayer.turnSerial),
            @"heldOrb":@(_battleObserved.dragged!=0),@"passiveWaitReady":@(_battleObserved.fourWaitReady),
            @"boardTransition":@(_battleObserved.boardTransition),@"inputQuiet":@(PHInputIsQuiet(&_battleObserved.input)),
            @"localStatus":@(_battleObserved.multiplayer.localStatus),@"networkFlags":@(_battleObserved.multiplayer.networkFlags),
            @"syncState":@(_battleObserved.multiplayer.syncState),@"syncStep":@(_battleObserved.multiplayer.syncStep),
            @"clockFlags":@(_battleObserved.multiplayer.clockFlags),@"countdownReady":@(_battleObserved.multiplayer.countdownReady),
            @"clockStart":@(_battleObserved.multiplayer.clockStart),@"revivalKnown":@(_battleObserved.fourRevivalKnown),
            @"revivalSerial":@(_battleObserved.fourRevivalSerial),@"remainingSeconds":std::isfinite(_battleObserved.multiplayer.remainingSeconds) ?
                @(_battleObserved.multiplayer.remainingSeconds) : NSNull.null,
            @"readReason":_battleReadReason ?: @""},
        @"draftDecisions":[_decisions copy] ?: @[],@"hostStartAttempted":@(_startAttempted),
        @"battleEntrySeen":@(_battleSeen),@"battleEntrySeconds":@(_battleSeen ? _battleEntered-_started : 0),
        @"sawResolve":@(_sawResolve),@"inputStaged":@(self.inputStaged),@"awaitingReceipt":@(_awaiting),
        @"receipts":[_receipts copy] ?: @[],@"nativeHistory":[_nativeHistory copy] ?: @[],@"rematch":@NO,
        @"nativeReadOK":@(_readOK),@"nativeReadReason":_readReason ?: @"",@"nativePage":PageSnapshot(_page),@"lastAttempt":attempt,
        @"nativeTiming":@{@"elapsed":std::isfinite(_page.elapsed) ? @(_page.elapsed) : NSNull.null,
            @"durationLowerBound":std::isfinite(_page.durationLowerBound) ? @(_page.durationLowerBound) : NSNull.null}};
}
- (NSDictionary *)snapshot {
    NSMutableDictionary *result=[[self runSnapshot] mutableCopy];
    // One immutable, non-recursive receipt. A new explicit run may replace it
    // only when that run stops/completes; no saved intent is ever restored.
    result[@"lastRun"]=_lastRun ?: @{};
    return result;
}
@end
