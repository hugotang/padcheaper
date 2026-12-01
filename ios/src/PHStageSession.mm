#import "PHStageSession.h"
#import "PHOrbProfiles.h"
#import "PHFormationModel.h"
#import "PHStageTeams.h"
#include "PHStagePolicy.h"
#include <cmath>

namespace {
enum class Run { Idle, Preparing, Dungeons, OpeningDungeon, Returning, Floors, Helper, Entry, Loading, Battle, Results, Verify, Stopped, Complete };
enum class Sale { Unchecked, Ready, Opening, Selecting, Submitted, Done };
NSString *SaleName(Sale sale) {
    switch (sale) {
        case Sale::Unchecked: return @"unchecked"; case Sale::Ready: return @"ready";
        case Sale::Opening: return @"opening"; case Sale::Selecting: return @"selecting";
        case Sale::Submitted: return @"submitted"; case Sale::Done: return @"done";
    }
    return @"unknown";
}
NSString *Name(Run run) {
    switch (run) {
        case Run::Idle: return @"idle"; case Run::Preparing: return @"preparing"; case Run::Floors: return @"floors";
        case Run::Dungeons: return @"dungeons"; case Run::OpeningDungeon: return @"opening_dungeon"; case Run::Returning: return @"returning";
        case Run::Helper: return @"helper"; case Run::Entry: return @"entry";
        case Run::Loading: return @"loading"; case Run::Battle: return @"battle";
        case Run::Results: return @"results"; case Run::Verify: return @"verify";
        case Run::Stopped: return @"stopped"; case Run::Complete: return @"complete";
    }
    return @"stopped";
}
bool MatchesAppliedSlots(NSDictionary *profile, const PHBattleLoadout *loadouts, uint8_t mask) {
    for (unsigned i = 0; i < 6; ++i) if (mask & (1u << i)) {
        if (profile[@"formation"]) {
            NSDictionary *slot = profile[@"formation"][@"slots"][i];
            if ([slot[@"body"][@"id"] unsignedIntValue] != loadouts[i].bodyNumber ||
                [slot[@"assist"][@"id"] unsignedIntValue] != loadouts[i].assistNumber) return false;
        } else if (profile[@"fixedPlan"]) {
            NSDictionary *slot = profile[@"fixedPlan"][@"members"][i];
            if ([slot[@"body"] unsignedIntValue] != loadouts[i].bodyNumber ||
                (slot[@"assist"] != NSNull.null && [slot[@"assist"] unsignedIntValue] != loadouts[i].assistNumber)) return false;
        } else {
            unsigned number = [profile[@"team"][i] unsignedIntValue];
            if (number && number != loadouts[i].bodyNumber) return false;
        }
    }
    return true;
}
bool CoversFloor(NSDictionary *profile, uint16_t dungeon, uint16_t floor) {
    return profile && !profile[@"activity"] && (![profile[@"dungeon"] unsignedIntValue] || [profile[@"dungeon"] unsignedIntValue] == dungeon) &&
        (!floor || ![profile[@"floor"] unsignedIntValue] || [profile[@"floor"] unsignedIntValue] == floor);
}
bool HasStrategy(NSDictionary *library, uint16_t dungeon, uint16_t floor, const PHBattleLoadout *loadouts, uint8_t mask) {
    if (!PHOrbProfilesValid(library)) return false;
    NSArray *records = library[@"profiles"];
    if (![library[@"autoSelect"] boolValue]) {
        NSDictionary *selected = PHOrbProfileNamed(library,library[@"selected"]);
        records = selected ? @[selected] : @[];
    }
    for (NSDictionary *p in records) {
        if (!CoversFloor(p,dungeon,floor)) continue;
        if (mask && !MatchesAppliedSlots(p,loadouts,mask)) continue;
        return true; // Unchanged slots and native opening evidence are checked in the fresh battle.
    }
    return false;
}
NSString *StartPageMessage(const PHStageState &s) {
    if (!s.valid) return @"無法確認遊戲畫面，請等待載入完成再開始";
    if (!s.stable) return @"遊戲正在切換畫面，請稍候再開始";
    if (s.scene == 1) return @"目前在戰鬥中；請回到地下城總清單或子關卡清單再開始";
    if (s.blocked) return @"請先關閉遊戲的確認或詳細資料視窗";
    if (s.scene == 0 && s.phase == 18 && s.menu == 40) return @"目前是助人選擇，請返回上一頁的子關卡清單";
    if (s.scene == 0 && s.phase == 18 && s.menu == 77) return @"目前是挑戰確認，請返回子關卡清單再開始";
    if (PHStageDungeonMenu(s)) {
        if (!s.interactive) return @"地下城總清單仍在載入，請稍候再開始";
        if (!s.dungeonsKnown) return @"地下城總清單／Clear 資料尚未讀取完成";
    }
    if (s.scene == 0 && s.phase == 18 && s.menu == 30) {
        if (!PHStageSoloCategory(s.category)) return @"目前只支援 Stage／普通／技術／Special 地下城的一般單人清單";
        if (!s.interactive) return @"子關卡清單仍在載入，請稍候再開始";
        if (!s.floorsKnown) return @"子關卡／Clear 資料尚未讀取完成";
    }
    return @"請到 Stage／普通／技術／Special 地下城總清單，或點進一個地下城的子關卡清單再開始";
}
NSString *ScopeMessage(bool fromDungeons, uint16_t category, uint16_t filter, uint16_t dungeon, uint16_t startFloor = 0, uint16_t repeatCount = 0) {
    NSString *name = category == 12 ? @"Stage" : category == 2 ? @"技術" : category == PHStageSpecialCategory ? @"Special" : @"普通";
    if (repeatCount) return [NSString stringWithFormat:@"Special · 單關周回\n地下城 #%u／子關卡 #%u · 共 %u 次",dungeon,startFloor,repeatCount];
    if (!fromDungeons && startFloor) return [NSString stringWithFormat:@"Special · 僅本地下城 #%u\n從子關卡 #%u 起，推進後續未通關關卡",dungeon,startFloor];
    if (!fromDungeons && category == PHStageSpecialCategory) return [NSString stringWithFormat:@"Special · 僅本地下城 #%u 的未通關子關卡",dungeon];
    if (!fromDungeons) return [NSString stringWithFormat:@"僅本地下城 #%u 的未通關子關卡",dungeon];
    NSString *selection = filter == 9999 ? @"ALL" :
        [NSString stringWithFormat:category == 12 ? @"Stage %u" : @"篩選 %u",filter];
    return [NSString stringWithFormat:@"%@總清單 · %@\n完成一個地下城後，繼續目前篩選內的下一個",name,selection];
}
NSDictionary *FloorSelectionContext(const PHStageState &s) {
    if (s.category != PHStageSpecialCategory || !PHStageFloorPage(s) || !s.floorCount || s.floorCount > PHStageMaxFloors) return nil;
    NSMutableArray *order=[NSMutableArray arrayWithCapacity:s.floorCount];
    for (unsigned i=0;i<s.floorCount;++i) [order addObject:@(s.floors[i].id)];
    return @{@"header":@(s.frame.header),@"player":@(s.frame.player),@"epoch":@(s.frame.epoch),
        @"impl":@(s.impl),@"window":@(s.window),@"handler":@(s.handler),@"category":@(s.category),
        @"dungeon":@(s.dungeon),@"entryMode":@(s.plannedEntryMode),@"entrySource":@(s.entrySource),
        @"filter":@(s.listFilter),@"deck":@(s.deck),@"helper":@(s.helper),@"order":order,
        @"deckBytes":[[NSData dataWithBytes:s.deckBytes length:sizeof(s.deckBytes)] base64EncodedStringWithOptions:0]};
}
int RepeatCount(NSDictionary *selection, NSString **reason) {
    if (!selection) return 0;
    if (reason) *reason=@"請選擇推進模式，單關周回次數須為 1～100 的整數";
    if (![selection isKindOfClass:NSDictionary.class]) return -1;
    if (!selection[@"mode"] || [selection[@"mode"] isEqual:@"progression"]) return selection[@"repeatCount"] ? -1 : 0;
    if (![selection[@"mode"] isEqual:@"repeat"] || ![selection[@"repeatCount"] isKindOfClass:NSNumber.class]) return -1;
    const double value=[selection[@"repeatCount"] doubleValue];
    return std::isfinite(value) && value >= 1 && value <= 100 && value == std::floor(value) ? int(value) : -1;
}
// -1 refuses an expired panel choice instead of silently selecting another row.
int SelectedStartFloor(const PHStageState &s, NSDictionary *selection, bool repeat, NSString **reason) {
    if (!selection) return 0;
    if (repeat && [selection isKindOfClass:NSDictionary.class] && !selection[@"floor"]) {
        if (reason) *reason=@"請先選擇要周回的 Special 子關卡";
        return -1;
    }
    if (reason) *reason=@"所選 Special 子關卡或清單已改變，請重新選關";
    if (![selection isKindOfClass:NSDictionary.class] ||
        ![selection[@"context"] isEqual:FloorSelectionContext(s)] || ![selection[@"floor"] isKindOfClass:NSNumber.class]) return -1;
    const double value=[selection[@"floor"] doubleValue];
    if (!std::isfinite(value) || value < 1 || value > UINT16_MAX || value != std::floor(value)) return -1;
    if (!PHStageChosenFloorAvailable(s,uint16_t(value),repeat)) {
        if (reason) *reason=repeat ? @"周回關卡未開放、無法入場或體力不足，請重新選關" : @"所選關卡已 Clear、未開放或體力不足，請重新選關";
        return -1;
    }
    if (reason) *reason=nil;
    return int(value);
}
NSArray *FloorChoices(const PHStageState &s, bool repeat = false) {
    NSMutableArray *choices=[NSMutableArray arrayWithCapacity:s.floorCount];
    for (unsigned i=0;i<s.floorCount;++i) {
        const auto &f=s.floors[i];
        NSString *status=!f.available ? @"未開放" : !f.playable ? @"無法入場" :
            f.stamina < 0 ? @"體力未確認" : [NSString stringWithFormat:@"體力 %d%@",f.stamina,
                f.stamina > s.stamina || f.stamina > s.maxStamina ? @"（不足）" : @""];
        if (f.cleared) status=[@"已 Clear · " stringByAppendingString:status];
        NSString *name=std::memchr(f.name,0,sizeof(f.name)) ? [NSString stringWithUTF8String:f.name] : nil;
        NSString *title=name.length ? [NSString stringWithFormat:@"第 %u 關 · %@ · %@",i+1,name,status] :
            [NSString stringWithFormat:@"第 %u 關（#%u）· %@",i+1,f.id,status];
        [choices addObject:@{@"floor":@(f.id),@"ordinal":@(i+1),@"enabled":@(PHStageChosenFloorAvailable(s,f.id,repeat)),
            @"title":title}];
    }
    return choices;
}
struct TeamChoice {
    bool guide, applied;
    NSDictionary *profile, *formation;
    PHBattleLoadout loadouts[6];
    uint8_t mask;
};
}

@implementation PHStageSession {
    id<PHStageEngine> _engine;
    id<PHStageBattleDriver> _battle;
    id<PHBattleEntryTeamDriver> _teams;
    Run _run;
    PHStageState _origin, _last;
    PHBattleIdentity _entry;
    NSDictionary *_config, *_boundConfig;
    NSDictionary *_formation;
    NSDictionary *_stageProfile;
    bool _autoTeams, _stageSkillsOnly, _stagePrepared;
    bool _resumeAvailable;
    NSUInteger _resumes;
    uint16_t _stageGroup, _stageIndex, _stageOrdinal, _stageTargetFloor;
    PHBattleLoadout _loadouts[6];
    uint8_t _teamMask;
    NSString *_message;
    NSMutableArray *_history;
    NSTimeInterval _now, _phaseAt, _nextRead, _pageAt, _clearTipsAt;
    uintptr_t _clearTipsWindow;
    uint16_t _clearTipsSerial;
    uint16_t _floor, _resultPage, _startFloor, _repeatCount;
    bool _resultSeen;
    NSMutableSet *_repeatEntries;
    uint16_t _resultPhase, _presentationIndex, _presentationCount;
    uint8_t _presentationDetailPhase;
    uint32_t _revealedDrops, _dismissedDrops;
    uint32_t _presentationInstances[PHStageMaxDrops];
    uint16_t _presentationCatalogs[PHStageMaxDrops];
    bool _rankSkipTapped, _rankSkipConfirmed;
    bool _rewardHeld;
    NSUInteger _rewardHolds;
    uint32_t _heldEggs;
    NSUInteger _eggHolds;
    NSTimeInterval _rankSkipAt;
    uint16_t _dungeonTarget, _listFilter;
    NSUInteger _completed, _taps, _completedDungeons;
    bool _startedAuto, _clearSeen, _resultTapped, _useAppliedTeam, _entryTeamConfirmed, _startRead;
    bool _fromDungeons;
    bool _returnTapped;
    bool _clearTipsTapped;
    bool _sellDrops;
    Sale _saleStep;
    PHStageSale _saleBound;
    uint32_t _saleExpected;
    uintptr_t _saleWindow;
    uint16_t _saleSerial;
    NSTimeInterval _saleAt;
    NSUInteger _soldDrops;
    NSMutableSet *_finishedDungeons;
    NSMutableSet *_finishedFloors;
}
- (instancetype)initWithEngine:(id<PHStageEngine>)engine battle:(id<PHStageBattleDriver>)battle
    teams:(id<PHBattleEntryTeamDriver>)teams {
    if ((self = [super init])) {
        _engine = engine; _battle = battle; _teams = teams; _history = [NSMutableArray array];
        _message = @"到 Stage／普通／技術／Special 地下城總清單或子關卡清單，選好隊伍與策略後開始";
    }
    return self;
}
- (BOOL)active { return _run >= Run::Preparing && _run <= Run::Verify; }
- (BOOL)inputStaged { return [_engine inputStaged]; }
- (void)configure:(NSDictionary *)config {
    if (self.active && ![_boundConfig isEqual:config]) [self stop:@"設定或策略已改變，推進已停止"];
    if (_boundConfig && ![_boundConfig isEqual:config]) _resumeAvailable=false;
    if ([_config isEqual:config]) return;
    NSData *data = config ? [NSJSONSerialization dataWithJSONObject:config options:0 error:NULL] : nil;
    _config = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
}
- (void)note:(NSString *)message {
    _message = message;
    [_history addObject:@{@"phase":Name(_run),@"dungeon":@(_origin.dungeon),@"floor":@(_floor),@"message":message}];
    if (_history.count > 24) [_history removeObjectAtIndex:0];
}
- (void)transition:(Run)run message:(NSString *)message {
    _run = run; _phaseAt = _now; [self note:message];
}
- (void)stop:(NSString *)reason {
    if (!self.active) return;
    _resumeAvailable=_run==Run::Battle && _startedAuto && !_clearSeen && _autoTeams && _stageProfile &&
        _entry.dungeon && _entryTeamConfirmed;
    [_engine cancelInput];
    if ([_battle stageBusy]) [_battle queueStop:reason];
    if (_stagePrepared) {
        // Loading starts as soon as Challenge down is staged, including
        // frames still waiting for its paired up or native response.
        [_teams clearStageLoadouts:_run == Run::Loading]; _stagePrepared=false;
    }
    [self transition:Run::Stopped message:reason ?: @"推進已停止"];
}
- (void)stopAfterBattleAuto {
    NSString *detail = [_battle stageStopReasonForEntry:&_entry];
    [self stop:detail.length ? [@"本場 Auto 已停止：" stringByAppendingString:detail] : @"本場 Auto 已停止；請查看轉珠診斷後手動處理"];
}
- (BOOL)readResume:(PHBattleFrame)frame state:(PHStageState *)state battle:(PHOrbSnapshot *)battle reason:(NSString **)reason {
    if (reason) *reason=@"本場沒有可接續的推進紀錄，請返回清單開始";
    if (_run!=Run::Stopped || !_resumeAvailable || ![_boundConfig isEqual:_config]) return NO;
    if (reason) *reason=@"等待目前單人盤面及輸入恢復後再接續";
    if (!frame.ready || !frame.enabled || self.inputStaged || [_battle stageBusy] || [_battle stageInputFault] ||
        !PHStageSameAccount(frame,_origin.frame) || ![_engine read:state frame:frame reason:reason] ||
        !state->valid || !state->stable || state->scene!=1 || state->requestedScene!=1 || state->blocked ||
        !state->inputQuiet || !PHStageSameDeck(_origin,*state) ||
        ![_battle readStageBattle:battle frame:frame reason:reason]) return NO;
    if (reason) *reason=@"目前戰鬥已不是原本停止的入場，不能接續舊策略";
    if (!PHBattleSameIdentity(&_entry,&battle->identity)) return NO;
    return [_battle canResumeStageBattle:battle frame:frame profile:_stageProfile skillsOnly:_stageSkillsOnly reason:reason];
}
- (BOOL)resume:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (_run!=Run::Stopped || !_resumeAvailable) return NO;
    PHStageState state{}; PHOrbSnapshot battle{}; NSString *reason=nil;
    const BOOL ready=[self readResume:frame state:&state battle:&battle reason:&reason];
    // An explicit request in a different entry belongs to that entry's normal
    // start path, never to the retained navigation/sale scope.
    if (state.valid && state.stable && (state.scene!=1 ||
        (battle.present && battle.valid && !PHBattleSameIdentity(&_entry,&battle.identity)))) {
        _resumeAvailable=false; return NO;
    }
    if (!std::isfinite(time) || time<_now || !ready) {
        _message=reason ?: @"目前尚不能接續本場推進"; return YES;
    }
    if (![_battle resumeStageBattle:&battle frame:frame profile:_stageProfile skillsOnly:_stageSkillsOnly reason:&reason]) {
        _message=reason ?: @"本場 Auto 重新綁定失敗，未接續"; return YES;
    }
    _now=time; _last=state; _nextRead=time+0.20; _resumeAvailable=false; ++_resumes;
    [self transition:Run::Battle message:@"已從目前樓層接續本場 Auto；通關後繼續原推進範圍"];
    return YES;
}
- (BOOL)readTeamChoice:(TeamChoice *)choice state:(const PHStageState *)state frame:(PHBattleFrame)frame startFloor:(uint16_t)startFloor
    destination:(NSString **)destination reason:(NSString **)reason {
    const bool special=state->category == PHStageSpecialCategory;
    choice->guide=!special && [_config[@"stageProgression"][@"autoTeams"] boolValue];
    choice->applied=[_config[@"battle"][@"autoApplyTeam"] boolValue];
    if (!PHStageEntryMode(state->category,state->plannedEntryMode)) {
        *reason=@"清單分類與原生單人入口不符，請重新確認"; return NO;
    }
    if (choice->guide && state->category != 12) {
        *reason=@"按 Stage 自動選隊只適用 Stage 分類；請切回 Stage 清單或關閉此選項"; return NO;
    }
    if ((choice->guide || choice->applied) && (!choice->applied || ![_config[@"features"][@"battleSwap"] boolValue] || !_teams)) {
        *reason=@"請啟用「戰鬥隊員替換」與「入場自動套用隊伍」"; *destination=@"settings"; return NO;
    }
    if (choice->applied && !PHBattlePolicyAllows(&frame.policy,int16_t(state->plannedEntryMode),0,0)) {
        *reason=@"目前分類不在套隊入口允許清單內，請調整單人入場條件"; *destination=@"settings"; return NO;
    }
    if (special) {
        NSDictionary *library=_config[@"orbProfiles"];
        NSDictionary *profile=PHOrbProfilesValid(library) ? PHOrbProfileNamed(library,library[@"selected"]) : nil;
        *destination=@"orbs";
        if (!profile || profile[@"activity"]) { *reason=@"Special 需要在「隊伍／關卡策略」儲存並選用一份單人策略"; return NO; }
        if (profile[@"formation"] && !choice->applied) {
            *reason=@"此策略指定完整隊伍；請啟用「戰鬥隊員替換」與「入場自動套用隊伍」"; *destination=@"settings"; return NO;
        }
        if (profile[@"fixedPlan"] && choice->applied) {
            *reason=@"此策略使用關卡的固定隊伍；請關閉「入場自動套用隊伍」"; *destination=@"settings"; return NO;
        }
        if (profile[@"formationID"]) {
            NSDictionary *formations=_config[@"formations"];
            NSDictionary *linked=PHFormationReadLibrary(formations,NULL,NULL) ? PHFormationLibraryTeam(formations,profile[@"formationID"]) : nil;
            profile=PHOrbProfileUpdatingFormation(profile,linked);
            if (!profile) { *reason=@"策略綁定的隊伍已刪除或配裝不相容；請重新選用隊伍"; return NO; }
        }
        const bool parents=PHStageDungeonPage(*state);
        const int next=parents ? PHStageNextDungeon(*state) : startFloor ? int(startFloor) : PHStageNextFloor(*state);
        if (next > 0 && !CoversFloor(profile,parents ? uint16_t(next) : state->dungeon,parents ? 0 : uint16_t(next))) {
            *reason=@"目前選用的策略不適用下一個 Special 關卡；請選用相符策略或從對應地下城開始"; return NO;
        }
        choice->profile=profile;
    }
    if (choice->applied && !choice->guide) {
        NSDictionary *formation=choice->profile[@"formation"];
        *destination=@"formation";
        if ((!formation && !PHFormationReadLibrary(_config[@"formations"],&formation,reason)) ||
            !PHFormationReadTeam(formation,choice->loadouts,reason)) return NO;
        choice->formation=formation;
        for (unsigned slot=0;slot<6;++slot) if (choice->loadouts[slot].bodyNumber) choice->mask |= uint8_t(1u<<slot);
        if (!choice->mask) { *reason=@"目前儲存隊伍沒有本體，請先編好並儲存隊伍"; return NO; }
        if (special && !MatchesAppliedSlots(choice->profile,choice->loadouts,choice->mask)) {
            *reason=@"目前套用隊伍不符合選用策略的角色／武裝；未選關"; return NO;
        }
        const BOOL ready=choice->profile[@"formation"] ? [_teams canPrepareStageLoadouts:choice->loadouts mask:choice->mask
            entryMode:state->plannedEntryMode frame:frame reason:reason] : [_teams canUseAutomaticLoadouts:choice->loadouts mask:choice->mask frame:frame reason:reason];
        if (!ready) {
            if (!*reason) *reason=@"入場套隊尚未就緒";
            return NO;
        }
    }
    *destination=@""; return YES;
}
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time {
    [self start:frame time:time selection:nil];
}
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time selection:(NSDictionary *)selection {
    if (self.active) return;
    if (!selection && [self resume:frame time:time]) return;
    _now = time; NSString *reason = nil; PHStageState state{};
    _run=Run::Idle; _startRead=false; _last={}; _origin={}; _entry={}; _boundConfig=nil;
    _formation=nil; _teamMask=0; _useAppliedTeam=_fromDungeons=false;
    _stageProfile=nil; _autoTeams=_stageSkillsOnly=_stagePrepared=false; _stageGroup=_stageIndex=_stageOrdinal=_stageTargetFloor=0;
    _floor=_dungeonTarget=_listFilter=_startFloor=_repeatCount=0; _resultPage=UINT16_MAX;
    _resultSeen=false; _repeatEntries=[NSMutableSet set];
    _resultPhase=_presentationIndex=UINT16_MAX; _presentationDetailPhase=UINT8_MAX;
    _presentationCount=0;
    _revealedDrops=_dismissedDrops=0; _rankSkipTapped=_rankSkipConfirmed=false; _rankSkipAt=0;
    _rewardHeld=false; _rewardHolds=0;
    _heldEggs=0; _eggHolds=0;
    std::memset(_presentationInstances,0,sizeof(_presentationInstances));
    std::memset(_presentationCatalogs,0,sizeof(_presentationCatalogs));
    _completed=_taps=_completedDungeons=0;
    _resumes=0; _resumeAvailable=false;
    _startedAuto=_clearSeen=_resultTapped=_returnTapped=_entryTeamConfirmed=false;
    _clearTipsAt=0; _clearTipsWindow=0; _clearTipsSerial=0; _clearTipsTapped=false;
    _sellDrops=false; _saleStep=Sale::Unchecked; _saleBound={}; _saleExpected=0; _saleWindow=0; _saleSerial=0; _saleAt=0; _soldDrops=0;
    memset(_loadouts,0,sizeof(_loadouts)); [_history removeAllObjects];
    _finishedDungeons=[NSMutableSet set];
    _finishedFloors=[NSMutableSet set];
    if (!std::isfinite(time) || !frame.ready || !frame.enabled) {
        _message = @"請確認總開關與自動轉珠已啟用，並等待遊戲載入及登入完成"; return;
    }
    if (self.inputStaged || [_battle stageBusy] || [_battle stageInputFault]) { _message = @"請先停止其他操作，等待輸入恢復後再開始推進"; return; }
    _startRead = [_engine read:&state frame:frame reason:&reason];
    _last = state; // Retain failed-start evidence instead of reporting zeroes from an unstarted run.
    if (!_startRead || (!PHStageFloorPage(state) && !PHStageDungeonPage(state))) {
        _message = reason ?: StartPageMessage(state); return;
    }
    const int repeatCount=RepeatCount(selection,&reason);
    if (repeatCount < 0) { _message=reason; return; }
    const int selected=SelectedStartFloor(state,selection,repeatCount > 0,&reason);
    if (selected < 0) { _message=reason; return; }
    _startFloor=uint16_t(selected); _repeatCount=uint16_t(repeatCount);
    _origin = _last = state; _boundConfig = _config; _floor = 0; _entry = {};
    _sellDrops=[_config[@"stageProgression"][@"sellDrops"] isEqual:@YES];
    _fromDungeons=PHStageDungeonPage(state); _dungeonTarget=0; _listFilter=state.listFilter;
    TeamChoice choice{}; NSString *destination=nil;
    if (![self readTeamChoice:&choice state:&state frame:frame startFloor:_startFloor destination:&destination reason:&reason]) { _message=reason; return; }
    _autoTeams=choice.guide; _useAppliedTeam=choice.applied; _stageProfile=choice.profile;
    _formation=choice.formation; _teamMask=choice.mask; std::memcpy(_loadouts,choice.loadouts,sizeof(_loadouts));
    _nextRead = time + 0.20;
    [self transition:state.inputQuiet ? (_fromDungeons ? Run::Dungeons : Run::Floors) : Run::Preparing
        message:state.inputQuiet ? (_repeatCount ? @"核對單關周回目標與目前體力" : _fromDungeons ? @"核對目前總清單的未通關地下城" : @"核對本地下城的未通關樓層") :
            @"請放開開始按鈕，等待清單可操作"];
}
- (BOOL)prepareStageTeam:(const PHStageState *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (reason) *reason=@"無法確認此地城的 Stage 編號，未選關";
    if (state->category != 12 || !state->stageRouteKnown || !state->stageGroup || !state->stageIndex) return NO;
    const unsigned ordinal=PHStageFloorOrdinal(*state,_floor);
    if (!ordinal) return NO;
    if (_stagePrepared) {
        if (state->stageGroup != _stageGroup || state->stageIndex != _stageIndex ||
            _floor != _stageTargetFloor || ordinal != _stageOrdinal) return NO;
        return [_teams canUseAutomaticLoadouts:_loadouts mask:_teamMask frame:frame reason:reason];
    }
    const unsigned group=state->stageGroup, index=state->stageIndex;
    NSDictionary *profile=nil;
    // The guide overlaps at 4-2-5, a ten-wave dungeon. Switch to the light
    // team there; six breath casts cannot assume native recharge between waves.
    _stageSkillsOnly=(group>=1 && group<=3 && index<=10) ||
        (group==4 && (index==1 || (index==2 && ordinal<5)));
    if (_stageSkillsOnly || (group==4 && index<=10) || (group==5 && index<=10)) {
        profile=PHStageGuideProfile(_stageSkillsOnly);
    } else {
        // Higher stages require an explicitly scoped full plan. Generic
        // strongest-team presets cannot claim every arena automatically.
        unsigned specificity=0; bool ambiguous=false;
        for (NSDictionary *candidate in _boundConfig[@"orbProfiles"][@"profiles"]) {
            if (!candidate[@"formation"] || candidate[@"activity"] || candidate[@"fixedPlan"] ||
                [candidate[@"dungeon"] unsignedIntValue] != _origin.dungeon ||
                ([candidate[@"floor"] unsignedIntValue] && [candidate[@"floor"] unsignedIntValue] != _floor)) continue;
            const unsigned score=[candidate[@"floor"] unsignedIntValue] ? 2 : 1;
            if (score>specificity) { profile=candidate; specificity=score; ambiguous=false; }
            else if (score==specificity) ambiguous=true;
        }
        if (!profile || ambiguous) {
            if (reason) *reason=ambiguous ? @"此關有多份同優先序完整 plan，請整理對應策略後再開始" :
                @"此 Stage／闘技場沒有專用完整 plan，請先儲存指定地城／子關卡的攻略隊";
            return NO;
        }
    }
    if (!profile || !PHOrbProfilesValid(@{@"schema":@1,@"selected":profile[@"id"],@"autoSelect":@NO,@"profiles":@[profile]}) ||
        !PHFormationReadTeam(profile[@"formation"],_loadouts,reason)) return NO;
    _teamMask=0;
    for (unsigned i=0;i<6;++i) if (_loadouts[i].bodyNumber) _teamMask |= uint8_t(1u<<i);
    if (_teamMask!=63 || ![_teams prepareStageLoadouts:_loadouts mask:_teamMask dungeon:_origin.dungeon floor:_floor
        entryMode:state->plannedEntryMode frame:frame reason:reason]) return NO;
    _stagePrepared=true; _stageProfile=profile; _formation=profile[@"formation"];
    _stageGroup=state->stageGroup; _stageIndex=state->stageIndex; _stageOrdinal=uint16_t(ordinal); _stageTargetFloor=_floor;
    return YES;
}
- (void)send:(PHStageAction)action state:(const PHStageState *)state next:(Run)next message:(NSString *)message {
    NSString *reason = nil;
    PHStageActionResult result = [_engine perform:action floor:(action == PHStageSelectDungeon || action == PHStageRepeatDungeon) ? _dungeonTarget : _floor expected:state reason:&reason];
    if (result == PHStageActionRejected) { [self stop:reason ?: @"原生操作條件已改變，推進已停止"]; return; }
    if (result == PHStageActionDeferred) return;
    ++_taps; [self transition:next message:message];
}
- (void)completeDungeon:(const PHStageState *)state {
    if (_stagePrepared) { [_teams clearStageLoadouts:NO]; _stagePrepared=false; }
    const bool allClear=PHStageNextFloor(*state)==0;
    if (allClear) ++_completedDungeons;
    [_finishedDungeons addObject:@(_origin.dungeon)]; _returnTapped=false;
    if (!_fromDungeons) {
        [self transition:Run::Complete message:allClear ? @"本地下城已全部 Clear，推進完成" : @"所選起點之後已全部 Clear，推進完成；前面的關卡未處理"];
        return;
    }
    _floor=0; _entry={}; _startedAuto=_clearSeen=_entryTeamConfirmed=false;
    [self transition:PHStageDungeonPage(*state) ? Run::Dungeons : Run::Returning
        message:@"本地下城已全部 Clear，返回總清單尋找下一個"];
}
// Returns YES while sale owns the result page, including failed/closed runs.
- (BOOL)handleSale:(PHStageState *)state {
    if (!_sellDrops || _saleStep == Sale::Done) return NO;
    if (_saleStep == Sale::Unchecked && (state->phase != 81 || state->result != 40)) {
        if (state->phase == 81 && state->result == 81) {
            [self stop:@"出售視窗不是由本次推進開啟，已停止"]; return YES;
        }
        return NO;
    }
    if (_saleAt && _now-_saleAt > 60) { [self stop:@"等待本場出售完成逾時，未重送出售"]; return YES; }
    if (state->phase != 81) {
        if (_saleStep != Sale::Submitted || !((state->phase >= 25 && state->phase <= 28) || state->phase == 88))
            [self stop:@"尚未確認本場出售完成便離開出售流程，推進已停止"];
        return YES;
    }
    if (state->result != 40 && state->result != 81) {
        if ((_saleStep == Sale::Opening && state->result == 80) ||
            (_saleStep == Sale::Submitted && (state->result == 82 || state->result == 83))) return YES;
        [self stop:@"出售流程出現非預期頁面，未繼續操作"]; return YES;
    }
    NSString *reason=nil;
    if (![_engine readSale:state reason:&reason] || !state->sale.known) {
        [self stop:reason ?: @"無法確認本場掉落與出售狀態"]; return YES;
    }
    _last=*state;
    auto &sale=state->sale;
    if (_saleStep == Sale::Unchecked) {
        _saleBound=sale; _saleAt=_now;
        if (!sale.eligible) { _saleStep=Sale::Done; _message=@"本場沒有需出售的掉落，繼續結算"; return NO; }
        _saleStep=Sale::Ready;
    } else if (_saleStep == Sale::Submitted) {
        if (state->result == 81) {
            if (_saleWindow != state->window || _saleSerial != sale.serial ||
                !PHStageSameDrops(_saleBound,sale) || sale.selected != _saleExpected) [self stop:@"送出後的出售視窗或清單已改變"];
            return YES; // Accepted submission can take several native frames.
        }
        if (!PHStageSameDrops(_saleBound,sale,true) || sale.sold != (_saleBound.sold|_saleBound.eligible)) {
            [self stop:@"未收到本場所有選定怪物的出售成功回報，未重試出售"]; return YES;
        }
        for (uint32_t bits=_saleBound.eligible;bits;bits &= bits-1) ++_soldDrops;
        _saleStep=Sale::Done; _resultTapped=false; _pageAt=_now;
        _message=@"本場選定掉落已出售，繼續結算及核對 Clear"; return NO;
    } else if (!PHStageSameDrops(_saleBound,sale)) {
        [self stop:@"本場掉落、鎖定或可出售清單已改變，未送出出售"]; return YES;
    }
    PHStageAction action=PHStageSaleOpen;
    if (_saleStep == Sale::Ready && state->result != 40) {
        [self stop:@"尚未開啟出售便出現其他視窗，已停止"]; return YES;
    }
    if (_saleStep == Sale::Opening || _saleStep == Sale::Selecting) {
        if (state->result == 40) {
            if (_saleStep != Sale::Opening) [self stop:@"出售視窗已關閉，未重開或重送出售"];
            return YES;
        }
        if (!sale.dialog || sale.selected != _saleExpected) {
            [self stop:@"原生出售勾選與本次操作不符，未送出出售"]; return YES;
        }
        if (_saleStep == Sale::Opening) {
            _saleWindow=state->window; _saleSerial=sale.serial; _saleStep=Sale::Selecting;
        } else if (_saleWindow != state->window || _saleSerial != sale.serial) {
            [self stop:@"原生出售視窗已更換，未送出出售"]; return YES;
        }
        action=PHStageNextSaleBit(sale) ? PHStageSaleSelect : PHStageSaleConfirm;
    }
    if (_now-_pageAt < 1.0) return YES;
    const auto result=[_engine perform:action floor:_floor expected:state reason:&reason];
    if (result == PHStageActionRejected) { [self stop:reason ?: @"原生出售條件無法確認"]; return YES; }
    if (result == PHStageActionDeferred) return YES;
    ++_taps;
    if (action == PHStageSaleOpen) { _saleStep=Sale::Opening; _message=@"開啟本場掉落的出售視窗"; }
    else if (action == PHStageSaleSelect) {
        _saleExpected |= PHStageNextSaleBit(sale); _message=@"選取本場可出售怪物，保留進化素材及可堆疊怪物";
    } else { _saleStep=Sale::Submitted; _message=@"已送出本場出售，等待遊戲確認；不重送"; }
    return YES;
}
- (void)beforeFrame:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (!self.active) return;
    if (!std::isfinite(time) || time < _now || !frame.ready || !frame.enabled || !PHStageSameAccount(frame,_origin.frame)) {
        [self stop:@"前景、帳號或操作權限已改變，推進已停止"]; return;
    }
    _now = time;
    if ([_battle stageInputFault]) { [self stop:@"戰鬥輸入尚未安全恢復，推進已停止"]; return; }
    NSString *reason = nil;
    if (_run == Run::Preparing) {
        // The overlay button's own finger may still be down at Start. Wait
        // without sending input, and only accept its original list page.
        PHStageState page{};
        if (time - _phaseAt > 3 || ![_engine read:&page frame:frame reason:&reason] ||
            !PHStageSamePage(_origin,page) || (!PHStageFloorPage(page) && !PHStageDungeonPage(page))) {
            _last = page; [self stop:reason ?: @"等待放開觸控逾時或清單已改變，請重新開始"]; return;
        }
        _last = page;
        if (!page.inputQuiet) return;
        [self transition:_fromDungeons ? Run::Dungeons : Run::Floors message:@"已放開觸控，核對未通關清單"];
        _nextRead = time + 0.20; return;
    }
    const double limit = _run == Run::Battle ? 1800 : _run == Run::Results ? 180 : 60;
    if (time - _phaseAt > limit) { [self stop:@"等待原生回報逾時，未重送入場或重試關卡"]; return; }
    if (![_engine continueInput:frame reason:&reason]) { [self stop:reason ?: @"頁面輸入已取消"]; return; }
    if (self.inputStaged) return; // Held/release frames must first run natively.
    if (time < _nextRead) return;
    _nextRead = time + 0.20;
    PHStageState state{};
    if (![_engine read:&state frame:frame reason:&reason]) {
        [self stop:reason ?: @"無法確認原生頁面，推進已停止"]; return;
    }
    _last = state;
    if (!state.stable) return;
    if (state.blocked) { [self stop:reason ?: @"出現需要手動處理的原生視窗"]; return; }
    if (state.scene == 0 && !state.inputQuiet) { [self stop:@"偵測到手動操作，推進已停止"]; return; }
    if (!PHStageSameDeck(_origin,state)) { [self stop:@"目前隊伍或自用助人已改變，推進已停止"]; return; }
    if (_startFloor && state.scene == 0 && state.phase == 18 && state.interactive &&
        (state.category != _origin.category || state.dungeon != _origin.dungeon || state.listFilter != _listFilter ||
            (state.floorsKnown && !PHStageSameFloorOrder(_origin,state)))) {
        [self stop:@"所選 Special 子關卡的清單或順序已改變，請重新選關"]; return;
    }
    if (_startFloor && state.floorsKnown) {
        if (!PHStageSameFloorOrder(_origin,state)) { [self stop:@"所選 Special 子關卡清單已改變，請重新選關"]; return; }
        for (unsigned i=0;i<state.floorCount;++i) if (!state.floors[i].cleared && [_finishedFloors containsObject:@(state.floors[i].id)]) {
            [self stop:@"本次已完成關卡的 Clear 記錄已改變，未重複進入"]; return;
        }
    }
    if (_fromDungeons && _origin.category == PHStageSpecialCategory && state.scene == 0 && state.phase == 18 &&
        state.interactive && state.listFilter != _listFilter) { [self stop:@"Special 總清單篩選已改變，推進已停止"]; return; }
    if (_run == Run::Dungeons || _run == Run::OpeningDungeon || _run == Run::Returning) {
        if (state.scene != 0 || state.category != _origin.category) {
            [self stop:@"已離開綁定的單人地下城分類，推進已停止"]; return;
        }
        if (state.phase != 18) return;
        if (_run == Run::OpeningDungeon) {
            if (!PHStageFloorPage(state)) {
                if (PHStageDungeonMenu(state) || !state.interactive) return;
                [self stop:@"選定地下城沒有進入預期子關卡清單，請手動確認"]; return;
            }
            if (state.dungeon != _dungeonTarget) { [self stop:@"開啟的地下城與本次選擇不符"]; return; }
            _origin.dungeon=_dungeonTarget; _floor=0;
            [self transition:Run::Floors message:_repeatCount ? @"已重新開啟周回地下城，核對同一子關卡與體力" : @"已開啟未通關地下城，核對子關卡與策略"];
        } else if (_run == Run::Returning && PHStageFloorPage(state)) {
            if (state.dungeon != _origin.dungeon || PHStageNextFloor(state) != 0) {
                [self stop:@"返回前的地下城尚未全部 Clear，推進已停止"]; return;
            }
            if (_returnTapped) return;
            const NSUInteger taps=_taps;
            [self send:PHStageReturnDungeons state:&state next:Run::Returning message:@"已返回，等待地下城總清單"];
            if (_taps != taps) _returnTapped=true;
            return;
        } else {
            if (!PHStageDungeonPage(state)) {
                if (!state.interactive) return;
                [self stop:@"未回到原地下城總清單，請手動確認"]; return;
            }
            if (state.listFilter != _listFilter) { [self stop:@"總清單的 Stage／分類篩選已改變，推進已停止"]; return; }
            if (_run == Run::Returning) [self transition:Run::Dungeons message:@"已回到總清單，核對新的 Clear 記錄"];
            int next=_repeatCount ? (PHStageRepeatDungeonAvailable(state,_origin.dungeon) ? int(_origin.dungeon) : -1) : PHStageNextDungeon(state);
            if (next < 0) { [self stop:_repeatCount ? @"周回地下城已不在目前可入場清單，未改選其他地下城" : @"無法確認可選的未通關地下城"]; return; }
            if (!next) { [self transition:Run::Complete message:@"目前分類清單沒有可推進的未通關地下城，推進完成"]; return; }
            if ([_finishedDungeons containsObject:@(next)]) {
                [self stop:@"已完成地下城的 Clear 記錄出現變更，未重複進入"]; return;
            }
            if (state.category == PHStageSpecialCategory && !CoversFloor(_stageProfile,uint16_t(next),0)) {
                [self stop:@"下一個 Special 地下城不適用目前策略，未切換隊伍或進入"]; return;
            }
            _dungeonTarget=uint16_t(next); _resultTapped=false;
            [self send:_repeatCount ? PHStageRepeatDungeon : PHStageSelectDungeon state:&state next:Run::OpeningDungeon
                message:_repeatCount ? @"已選原周回地下城，等待子關卡清單" : @"已選未通關地下城，等待子關卡清單"];
            return;
        }
    }
    if (state.scene == 1) {
        if (_run != Run::Loading && _run != Run::Battle && _run != Run::Results) {
            [self stop:@"未經本次入場操作進入戰鬥，推進已停止"]; return;
        }
        PHOrbSnapshot battle{};
        if (![_battle readStageBattle:&battle frame:frame reason:&reason]) {
            if (_startedAuto && ![_battle stageAutomatic] && !_clearSeen)
                [self stopAfterBattleAuto];
            return;
        }
        if (!battle.present || !battle.valid) return;
        if (battle.identity.dungeon != _origin.dungeon || battle.identity.floor != _floor ||
            battle.identity.header != frame.header || battle.identity.player != frame.player || battle.identity.epoch != frame.epoch ||
            !PHBattleIsSinglePlayer(battle.identity.entryMode,battle.identity.multiplayer) ||
            !PHStageEntryMode(_origin.category,battle.identity.entryMode) ||
            battle.identity.sourceMode || battle.multiplayerDisabled) {
            [self stop:@"戰鬥與綁定的單人關卡不符，推進已停止"]; return;
        }
        if (_entry.dungeon && !PHBattleSameIdentity(&_entry,&battle.identity)) {
            [self stop:@"戰鬥入場識別已改變，推進已停止"]; return;
        }
        if (!_entry.dungeon) {
            if (_repeatCount) {
                bool nonzero=false;
                for (uint8_t byte : battle.identity.entryHash) nonzero |= byte != 0;
                NSData *hash=[NSData dataWithBytes:battle.identity.entryHash length:sizeof(battle.identity.entryHash)];
                if (!nonzero || [_repeatEntries containsObject:hash]) {
                    [self stop:@"周回未收到新的戰鬥入場識別，未重用上一場 Auto"]; return;
                }
                [_repeatEntries addObject:hash];
            }
            _entry = battle.identity;
        }
        if (PHOrbBattleEnded(&battle)) {
            if (!_startedAuto) { [self stop:@"沒有本次 Auto 的通關回報"]; return; }
            if (!_clearSeen) {
                if ([_battle stageAutomatic]) [_battle queueStop:@"本場已通關，交回原生結算"];
                _clearSeen = true; _resultPage = UINT16_MAX; _resultTapped = false;
                [self transition:Run::Results message:@"已看到 Dungeon Clear，等待原生結算及 Clear 更新"];
            }
            if (battle.phase == 29 && state.battleKnown && state.battleResult == 14) {
                if (state.battlePhase != battle.phase || !PHBattleSameIdentity(&_entry,&state.battleIdentity)) {
                    [self stop:@"通關提示與本次戰鬥入場不符，推進已停止"]; return;
                }
                if (!_clearTipsAt) _clearTipsAt=time;
                if (time-_clearTipsAt > 30) {
                    [self stop:@"通關 TIPS 未繼續，請手動處理；未重複點擊 OK"]; return;
                }
                if (!state.window) return; // Native has not created the dialog yet.
                if (!PHStageClearTipsPage(state)) {
                    [self stop:@"此通關視窗尚未支援，請手動處理"]; return;
                }
                if (_clearTipsWindow && (_clearTipsWindow != state.window || _clearTipsSerial != state.clearWindowSerial)) {
                    [self stop:@"通關 TIPS 視窗已更換，未重複點擊 OK"]; return;
                }
                _clearTipsWindow=state.window; _clearTipsSerial=state.clearWindowSerial;
                if (!_clearTipsTapped && state.interactive && time-_clearTipsAt >= 1.0 && ![_battle stageBusy]) {
                    PHStageActionResult r=[_engine perform:PHStageClearTips floor:_floor expected:&state reason:&reason];
                    if (r == PHStageActionRejected) { [self stop:reason ?: @"通關 TIPS 的 OK 無法確認"]; return; }
                    if (r == PHStageActionSent) {
                        _clearTipsTapped=true; ++_taps;
                        _message=@"已按通關 TIPS 的 OK，等待原生結算及 Clear 更新";
                        [_history addObject:@{@"phase":Name(_run),@"dungeon":@(_origin.dungeon),@"floor":@(_floor),@"message":_message}];
                        if (_history.count > 24) [_history removeObjectAtIndex:0];
                    }
                }
            }
            return;
        }
        if (_clearSeen) { [self stop:@"通關後戰鬥狀態倒退，推進已停止"]; return; }
        if (_startedAuto) {
            if (![_battle stageAutomatic]) [self stopAfterBattleAuto];
            return;
        }
        if (!PHOrbCanPreview(&battle) || !battle.automation.valid || battle.automation.busy) return;
        if (_useAppliedTeam) {
            PHBattleEntryTeamStatus status = [_teams entryTeamStatus:_loadouts mask:_teamMask identity:&battle.identity reason:&reason];
            if (status == PHBattleEntryTeamWaiting) { _message = reason ?: @"等待本次入場套隊確認"; return; }
            if (status != PHBattleEntryTeamReady) { [self stop:reason ?: @"本場未成功套用指定隊伍"]; return; }
            _entryTeamConfirmed = true;
        }
        BOOL started=_autoTeams ? [_battle startStageBattle:&battle frame:frame profile:_stageProfile skillsOnly:_stageSkillsOnly reason:&reason] :
            _stageProfile ? [_battle startStageBattle:&battle frame:frame selectedProfile:_stageProfile reason:&reason] :
            [_battle startStageBattle:&battle frame:frame reason:&reason];
        if (!started) {
            [self stop:reason ?: @"沒有相符的策略，未啟動本場 Auto"]; return;
        }
        _startedAuto = true; [self transition:Run::Battle message:@"本場 Auto 執行中；停止會取消整個推進"];
        return;
    }
    if (state.scene != 0 || state.dungeon != _origin.dungeon || state.category != _origin.category) {
        [self stop:@"已離開選定地下城，推進已停止"]; return;
    }
    if (state.phase == 18 && state.stable && state.menu != 30 && state.menu != 31 && state.menu != 40 && state.menu != 77 &&
        !((_run == Run::Results || _run == Run::Verify) && PHStageReturnPage(state))) {
        [self stop:@"已到達預期流程以外的頁面，請手動處理"]; return;
    }
    if (_run == Run::Battle || _run == Run::Results) {
        // A scene transition can hide the last battle frame. The successful
        // native result phase is independent evidence. Repetition additionally
        // requires this entry's successful result; an existing Clear is not a receipt.
        if (PHStageBoundResultPhase(state.phase) && (state.resultDungeon != _origin.dungeon || state.resultFloor != _floor ||
            std::memcmp(state.resultEntryHash,_entry.entryHash,sizeof(_entry.entryHash)))) {
            [self stop:@"原生結算的關卡與本次入場不符"]; return;
        }
        if (state.phase == 81 && _startedAuto && _entry.dungeon) _resultSeen=true;
        if (_run == Run::Battle && state.phase == 81 && _startedAuto) {
            if ([_battle stageAutomatic]) [_battle queueStop:@"本場已通關，交回原生結算"];
            _clearSeen = true; _resultPage = UINT16_MAX; _resultTapped = false;
            [self transition:Run::Results message:@"原生通關結算中，等待 Clear 更新"];
        }
        if (!_clearSeen && (state.phase == 75 || state.phase == 80 || (state.phase >= 25 && state.phase <= 28))) return;
        if (!_clearSeen) { [self stop:@"戰鬥離場但未確認通關，推進已停止"]; return; }
        if (state.phase != 81 && _sellDrops && _saleStep != Sale::Unchecked && _saleStep != Sale::Done) {
            [self handleSale:&state]; return;
        }
        if (PHStageBoundResultPhase(state.phase)) {
            const auto &presentation=state.presentation;
            const uint16_t index=presentation.known ? presentation.dropIndex : UINT16_MAX;
            if (_resultPhase != state.phase || _resultPage != state.result || _presentationIndex != index ||
                _presentationDetailPhase != presentation.detailPhase) {
                _resultPhase=state.phase; _resultPage=state.result; _presentationIndex=index;
                _presentationDetailPhase=presentation.detailPhase;
                _resultTapped=_rewardHeld=false; _pageAt=time;
            }
            if (time-_pageAt > 30) { [self stop:@"結算頁未繼續，請手動完成；未重複點擊"]; return; }
            if (_rankSkipTapped && !_rankSkipConfirmed) {
                if (presentation.rankSkipDone) {
                    _rankSkipConfirmed=true;
                    [self note:@"遊戲已確認 Skip，等待升級總結及掉落"];
                } else if (time-_rankSkipAt > 5) {
                    [self stop:@"未收到升級 Skip 的原生確認，未重複點擊"]; return;
                } else return;
            }
            if (PHStagePresentationPhase(state.phase)) {
                if (!presentation.known || presentation.returnPhase != 87 ||
                    !presentation.instance || !presentation.catalog || !presentation.dropCount ||
                    presentation.dropCount > PHStageMaxDrops || presentation.dropIndex >= presentation.dropCount ||
                    (_presentationCount && _presentationCount != presentation.dropCount)) {
                    [self stop:@"首次獲得演出不屬於本場掉落，推進已停止"]; return;
                }
                _presentationCount=presentation.dropCount;
                const unsigned i=presentation.dropIndex;
                if (_presentationInstances[i] && (_presentationInstances[i] != presentation.instance ||
                    _presentationCatalogs[i] != presentation.catalog)) {
                    [self stop:@"首次獲得的掉落資料已改變，推進已停止"]; return;
                }
                _presentationInstances[i]=presentation.instance; _presentationCatalogs[i]=presentation.catalog;
                if (state.phase != 117) return;
                const uint32_t bit=uint32_t(1)<<i;
                if (PHStageMonsterHoldPage(state)) {
                    if (_heldEggs&bit) return;
                    const auto result=[_engine perform:PHStageMonsterHold floor:_floor expected:&state reason:&reason];
                    if (result == PHStageActionRejected) { [self stop:reason ?: @"蛋演出的長按條件已改變"]; return; }
                    if (result == PHStageActionSent) {
                        _heldEggs|=bit; ++_eggHolds; ++_taps;
                        [self note:@"已長按加速本場新怪物的蛋演出，等待原生展示就緒"];
                    }
                    return;
                }
                if (time-_pageAt < 0.5) return;
                PHStageAction action=PHStageMonsterReveal;
                if (state.result == 1) {
                    if (presentation.revealStarted) { _revealedDrops|=bit; return; }
                    if (!presentation.revealReady || (_revealedDrops&bit)) return;
                } else if (state.result == 3) {
                    if (!presentation.detailReady || (_dismissedDrops&bit)) return;
                    action=PHStageMonsterDismiss;
                } else return;
                const auto result=[_engine perform:action floor:_floor expected:&state reason:&reason];
                if (result == PHStageActionRejected) { [self stop:reason ?: @"首次獲得演出條件已改變"]; return; }
                if (result == PHStageActionSent) {
                    ++_taps;
                    if (action == PHStageMonsterReveal) _revealedDrops|=bit; else _dismissedDrops|=bit;
                    [self note:action == PHStageMonsterReveal ? @"已確認本場首次獲得，等待怪物展示" : @"已送出關閉怪物展示，等待結算"];
                }
                return;
            }
            if (state.phase == 81 && PHStageRankSkipPhase(state.result) &&
                presentation.rankSkipVisible && !presentation.rankSkipDone && !_rankSkipTapped && time-_pageAt >= 0.5) {
                const auto result=[_engine perform:PHStageRankSkip floor:_floor expected:&state reason:&reason];
                if (result == PHStageActionRejected) { [self stop:reason ?: @"升級 Skip 的原生條件已改變"]; return; }
                if (result == PHStageActionSent) {
                    _rankSkipTapped=true; _rankSkipAt=time; ++_taps;
                    [self note:@"已按升級 Skip，等待遊戲確認；不重送"];
                }
                return;
            }
            if (PHStageRewardHoldPage(state)) {
                if (_rewardHeld) return;
                const auto result=[_engine perform:PHStageRewardHold floor:_floor expected:&state reason:&reason];
                if (result == PHStageActionRejected) { [self stop:reason ?: @"報酬計數的長按條件已改變"]; return; }
                if (result == PHStageActionSent) {
                    _rewardHeld=true; ++_rewardHolds; ++_taps;
                    [self note:@"已長按加速報酬數字滾動，等待原生畫面繼續"];
                }
                return;
            }
        }
        if (state.phase == 81) {
            if ([self handleSale:&state]) return;
            if (!_resultTapped && time - _pageAt >= 1.0 && PHStageResultTap(state.result)) {
                PHStageActionResult r = [_engine perform:PHStageResult floor:_floor expected:&state reason:&reason];
                if (r == PHStageActionRejected) { [self stop:reason ?: @"此結算頁需要手動處理"]; return; }
                if (r == PHStageActionSent) { _resultTapped = true; ++_taps; }
            }
            return;
        }
        if (state.phase != 18) return;
        if (_sellDrops && _saleStep != Sale::Done) {
            [self stop:@"尚未核對本場掉落出售便離開結算，推進已停止"]; return;
        }
        if (state.menu == 30 && !state.interactive) return; // Menu entrance animation.
        if (!PHStageReturnPage(state)) { [self stop:@"結算後未回到原地下城的清單"]; return; }
        if (_repeatCount && !_resultSeen) { [self stop:@"尚未確認本場通關結算，未計入周回或重新入場"]; return; }
        [self transition:Run::Verify message:@"核對剛完成樓層的 Clear 記錄"];
    }
    if (_run == Run::Verify) {
        if (!PHStageReturnPage(state)) return;
        const PHStageFloor *done = nullptr;
        for (unsigned i = 0; i < state.floorCount; ++i) if (state.floors[i].id == _floor) done = &state.floors[i];
        if (!done || !done->cleared) return;
        if ([_battle stageBusy]) return; // Finish any battle-owned input cleanup before another entry.
        if (_startFloor) [_finishedFloors addObject:@(_floor)];
        ++_completed; _startedAuto = _clearSeen = _entryTeamConfirmed = _resultSeen = false; _entry = {};
        if (_stagePrepared) { [_teams clearStageLoadouts:NO]; _stagePrepared=false; }
        _clearTipsAt=0; _clearTipsWindow=0; _clearTipsSerial=0; _clearTipsTapped=false;
        _resultPhase=_presentationIndex=UINT16_MAX; _presentationDetailPhase=UINT8_MAX;
        _presentationCount=0;
        _revealedDrops=_dismissedDrops=0; _rankSkipTapped=_rankSkipConfirmed=false; _rankSkipAt=0;
        _rewardHeld=false; _heldEggs=0;
        std::memset(_presentationInstances,0,sizeof(_presentationInstances));
        std::memset(_presentationCatalogs,0,sizeof(_presentationCatalogs));
        if (_repeatCount) {
            if (_completed >= _repeatCount) {
                [self transition:Run::Complete message:[NSString stringWithFormat:@"單關周回完成：%lu／%u 次",(unsigned long)_completed,_repeatCount]];
                return;
            }
            [self transition:PHStageFloorPage(state) ? Run::Floors : Run::Dungeons
                message:[NSString stringWithFormat:@"已完成 %lu／%u 次，核對原關卡後繼續周回",(unsigned long)_completed,_repeatCount]];
            // A returned parent may still be animating; select its bound row
            // on the next observation, never fall through to another dungeon.
            if (_run == Run::Dungeons) return;
        } else {
            if (PHStageNextFloor(state,_startFloor) == 0) { [self completeDungeon:&state]; return; }
            if (!PHStageFloorPage(state)) { [self stop:@"原生已返回地下城清單，但仍有未通關樓層；請手動確認"]; return; }
            [self transition:Run::Floors message:@"Clear 已更新，尋找下一個未通關樓層"];
        }
    }
    if (_run == Run::Floors) {
        if (!PHStageFloorPage(state)) return;
        if ([_battle stageBusy]) { [self stop:@"仍有其他戰鬥操作，推進已停止"]; return; }
        if (_startFloor && (_repeatCount || !_completed) && !PHStageChosenFloorAvailable(state,_startFloor,_repeatCount > 0)) {
            [self stop:_repeatCount ? @"周回關卡未開放、無法入場或體力不足，周回已停止" : @"所選起始關卡已 Clear、未開放或體力不足，未改選其他關卡"]; return;
        }
        int next = _repeatCount ? int(_startFloor) : PHStageNextFloor(state,_startFloor);
        if (!next) { [self completeDungeon:&state]; return; }
        if (next < 0) { [self stop:@"剩餘樓層尚未開放或不是可入場關卡"]; return; }
        _floor = uint16_t(next);
        _saleStep=Sale::Unchecked; _saleBound={}; _saleExpected=0; _saleWindow=0; _saleSerial=0; _saleAt=0;
        if (_autoTeams && ![self prepareStageTeam:&state frame:frame reason:&reason]) { [self stop:reason ?: @"對應 Stage 隊伍無法準備"]; return; }
        if (state.category == PHStageSpecialCategory) {
            if (!CoversFloor(_stageProfile,state.dungeon,_floor) || (_stagePrepared && _stageTargetFloor != _floor)) {
                [self stop:@"Special 子關卡已改變或不適用目前策略，未選關"]; return;
            }
            if (_useAppliedTeam && _stageProfile[@"formation"] && !_stagePrepared) {
                if (![_teams prepareStageLoadouts:_loadouts mask:_teamMask dungeon:state.dungeon floor:_floor
                    entryMode:state.plannedEntryMode frame:frame reason:&reason]) { [self stop:reason ?: @"無法準備策略指定的隊伍"]; return; }
                _stagePrepared=true; _stageTargetFloor=_floor;
            }
        }
        if (_useAppliedTeam && ![_teams canUseAutomaticLoadouts:_loadouts mask:_teamMask frame:frame reason:&reason]) {
            [self stop:reason ?: @"入場套隊設定已改變"]; return;
        }
        if (!_stageProfile && !HasStrategy(_boundConfig[@"orbProfiles"],_origin.dungeon,_floor,_loadouts,_teamMask)) {
            [self stop:_useAppliedTeam ? @"下一子關卡沒有符合所選套用隊伍的策略；請先選用適用的 plan／策略" :
                @"下一樓層沒有適用的已選策略；請先設定策略"]; return;
        }
        [self send:_repeatCount ? PHStageRepeatFloor : _startFloor ? PHStageSelectChosenFloor : PHStageSelectFloor state:&state next:Run::Helper
            message:_repeatCount ? @"已選周回關卡，等待原生助人／入場頁" : @"已選未通關樓層，等待原生助人／入場頁"];
    } else if (_run == Run::Helper) {
        if (state.phase != 18 || !state.interactive) return;
        if (state.menu == 77) { [self transition:Run::Entry message:@"核對原生入場頁"]; return; }
        if (state.menu != 40) return;
        [self send:PHStageSelectHelper state:&state next:Run::Entry message:@"已選目前隊伍的自用助人，等待入場頁"];
    } else if (_run == Run::Entry && state.phase == 18 && state.menu == 77 && state.interactive) {
        if (_autoTeams && (!state.stageRouteKnown || state.stageGroup != _stageGroup || state.stageIndex != _stageIndex ||
            PHStageFloorOrdinal(state,_floor) != _stageOrdinal)) {
            [self stop:@"入場前 Stage 分類已改變，未按挑戰"]; return;
        }
        if (state.floor != _floor) { [self stop:@"入場頁樓層已改變，推進已停止"]; return; }
        if (state.entrySource || !PHStageEntryMode(state.category,state.plannedEntryMode) ||
            (_useAppliedTeam && !PHBattlePolicyAllows(&frame.policy,int16_t(state.plannedEntryMode),0,0))) {
            [self stop:@"本次入場方式不符合單人或套隊入口設定，未按挑戰"]; return;
        }
        if (_useAppliedTeam && ![_teams canUseAutomaticLoadouts:_loadouts mask:_teamMask frame:frame reason:&reason]) {
            [self stop:reason ?: @"入場套隊尚未就緒，未按挑戰"]; return;
        }
        [self send:PHStageEnter state:&state next:Run::Loading message:@"已按原生挑戰按鈕，等待戰鬥；不重送入場"];
    }
}
- (void)finishNativeFrame {
    NSString *reason = nil;
    if (![_engine finishInput:&reason]) [self stop:reason ?: @"無法恢復原生輸入"];
}
- (NSDictionary *)preview:(PHBattleFrame)frame {
    return [self preview:frame selection:nil];
}
- (NSDictionary *)preview:(PHBattleFrame)frame selection:(NSDictionary *)selection {
    NSMutableDictionary *result = [@{@"canStart":@NO,@"scope":@"尚未確認目前遊戲清單",@"destination":@""} mutableCopy];
    if (self.active || self.inputStaged || [_battle stageBusy] || [_battle stageInputFault]) {
        result[@"message"]=@"請先停止目前操作，等待輸入恢復";
        return result;
    }
    if (!frame.enabled) {
        result[@"message"]=@"請啟用功能總開關，並確認設定可正常儲存";
        result[@"destination"]=@"settings"; return result;
    }
    if (!frame.ready) { result[@"message"]=@"等待遊戲載入、登入及目前玩家資料就緒"; return result; }
    if (!selection && _run==Run::Stopped && _resumeAvailable) {
        PHStageState page{}; PHOrbSnapshot battle{}; NSString *reason=nil;
        const BOOL ready=[self readResume:frame state:&page battle:&battle reason:&reason];
        if (ready || !page.valid || page.scene==1) {
            result[@"canStart"]=@(ready); result[@"resume"]=@YES;
            result[@"scope"]=ScopeMessage(_fromDungeons,_origin.category,_listFilter,_origin.dungeon,_startFloor,_repeatCount);
            result[@"message"]=ready ? @"可從目前樓層接續；保留開場進度及原推進範圍" : reason ?: @"等待本場盤面可操作";
            return result;
        }
    }
    PHStageState state{}; NSString *reason=nil;
    if (![_engine read:&state frame:frame reason:&reason] || (!PHStageFloorPage(state) && !PHStageDungeonPage(state))) {
        result[@"message"]=reason ?: StartPageMessage(state); return result;
    }
    const bool fromDungeons=PHStageDungeonPage(state);
    result[@"scope"]=ScopeMessage(fromDungeons,state.category,state.listFilter,state.dungeon);
    const int repeatCount=RepeatCount(selection,&reason);
    result[@"mode"]=repeatCount > 0 ? @"repeat" : @"progression";
    result[@"repeatCount"]=@(repeatCount > 0 ? repeatCount : 0);
    if (repeatCount > 0) result[@"scope"]=[NSString stringWithFormat:@"Special · 單關周回 · 共 %d 次\n請選定本次要重複進入的子關卡",repeatCount];
    NSDictionary *context=FloorSelectionContext(state);
    if (context) { result[@"floorContext"]=context; result[@"floorChoices"]=FloorChoices(state,repeatCount > 0); }
    if (repeatCount < 0) { result[@"message"]=reason; return result; }
    const int selected=SelectedStartFloor(state,selection,repeatCount > 0,&reason);
    if (selected < 0) { result[@"message"]=reason; return result; }
    const uint16_t startFloor=uint16_t(selected);
    result[@"startFloor"]=@(startFloor);
    result[@"scope"]=ScopeMessage(fromDungeons,state.category,state.listFilter,state.dungeon,startFloor,uint16_t(repeatCount));
    TeamChoice choice{}; NSString *destination=nil;
    if (![self readTeamChoice:&choice state:&state frame:frame startFloor:startFloor destination:&destination reason:&reason]) {
        result[@"message"]=reason ?: @"隊伍或策略尚未就緒"; result[@"destination"]=destination ?: @""; return result;
    }
    const int next=fromDungeons ? PHStageNextDungeon(state) : repeatCount ? int(startFloor) : PHStageNextFloor(state,startFloor);
    if (next <= 0) {
        result[@"message"]=next == 0 ? @"目前範圍已沒有可進入的未通關關卡" : @"剩餘關卡尚未開放或資料未就緒";
        return result;
    }
    NSDictionary *library=_config[@"orbProfiles"];
    if (!choice.guide && !choice.profile && (!PHOrbProfilesValid(library) || ![library[@"profiles"] count] ||
        (![library[@"autoSelect"] boolValue] && !PHOrbProfileNamed(library,library[@"selected"])))) {
        result[@"message"]=@"請先儲存並選用適用的隊伍／關卡策略";
        result[@"destination"]=@"orbs"; return result;
    }
    if (!choice.guide && !choice.profile && !fromDungeons && !HasStrategy(library,state.dungeon,uint16_t(next),choice.loadouts,choice.mask)) {
        result[@"message"]=@"下一子關卡沒有適用的已選策略，請先選用隊伍／關卡策略";
        result[@"destination"]=@"orbs"; return result;
    }
    if (choice.guide && !fromDungeons && !state.stageRouteKnown) {
        result[@"message"]=@"無法確認目前地下城的 Stage 編號，請等待資料就緒"; return result;
    }
    result[@"canStart"]=@YES;
    result[@"message"]=choice.profile ? [NSString stringWithFormat:@"策略：%@ · %@",choice.profile[@"name"],
        choice.applied ? [NSString stringWithFormat:@"套用隊伍：%@",[choice.formation[@"title"] length] ? choice.formation[@"title"] : @"未命名隊伍"] :
        @"使用遊戲目前隊伍，入場後核對策略"] : @"可從目前清單開始；每次選關及入場仍會核對隊伍與策略";
    return result;
}
- (NSDictionary *)snapshot {
    return @{@"active":@(self.active),@"phase":Name(_run),@"message":_message ?: @"",
        @"lastStopReason":_run==Run::Stopped ? (_history.lastObject[@"message"] ?: @"") : @"",
        @"scope":_boundConfig ? ScopeMessage(_fromDungeons,_origin.category,_listFilter,_origin.dungeon,_startFloor,_repeatCount) : @"",
        @"startFloor":@(_startFloor),@"mode":_repeatCount ? @"repeat" : @"progression",@"repeatCount":@(_repeatCount),
        @"resultSeen":@(_resultSeen),
        @"inputStaged":@(self.inputStaged),
        @"teamMode":_useAppliedTeam ? @"applied" : @"native",@"teamName":_formation[@"title"] ?: @"",
        @"autoTeams":@(_autoTeams),@"stageGroup":@(_stageGroup),@"stageIndex":@(_stageIndex),
        @"stageOrdinal":@(_stageOrdinal),
        @"stageProfile":_stageProfile[@"id"] ?: @"",@"skillsOnly":@(_stageSkillsOnly),
        @"resumeAvailable":@(_resumeAvailable),@"resumes":@(_resumes),
        @"teamMask":@(_teamMask),@"entryTeamConfirmed":@(_entryTeamConfirmed),
        @"fromDungeonList":@(_fromDungeons),@"completedDungeons":@(_completedDungeons),@"dungeonTarget":@(_dungeonTarget),
        @"startRead":@(_startRead),@"nativeScene":@(_last.scene),@"nativeRequestedScene":@(_last.requestedScene),
        @"nativeCategory":@(_last.category),@"nativeDungeon":@(_last.dungeon),@"nativeFloor":@(_last.floor),
        @"plannedEntryMode":@(_last.plannedEntryMode),@"entrySource":@(_last.entrySource),
        @"nativeStamina":@(_last.stamina),@"nativeMaxStamina":@(_last.maxStamina),@"entryStamina":@(_last.entryStamina),
        @"nativeValid":@(_last.valid),@"nativeStable":@(_last.stable),@"nativeInteractive":@(_last.interactive),
        @"nativeBlocked":@(_last.blocked),@"nativeInputQuiet":@(_last.inputQuiet),@"floorsKnown":@(_last.floorsKnown),
        @"dungeonsKnown":@(_last.dungeonsKnown),@"dungeonCount":@(_last.dungeonCount),@"listFilter":@(_last.listFilter),
        @"dungeon":@(_origin.dungeon),@"floor":@(_floor),@"completed":@(_completed),@"taps":@(_taps),
        @"nativeMenu":@(_last.menu),@"nativePhase":@(_last.phase),@"nativeResult":@(_last.result),
        @"nativeBattleKnown":@(_last.battleKnown),@"nativeBattlePhase":@(_last.battlePhase),@"nativeBattleResult":@(_last.battleResult),
        @"nativeClearTips":@(_last.clearTips),@"clearTipsTapped":@(_clearTipsTapped),
        @"rankSkipTapped":@(_rankSkipTapped),@"rankSkipConfirmed":@(_rankSkipConfirmed),
        @"rewardHeld":@(_rewardHeld),@"rewardHolds":@(_rewardHolds),
        @"heldEggs":@(_heldEggs),@"eggHolds":@(_eggHolds),
        @"nativeRankSkipVisible":@(_last.presentation.rankSkipVisible),
        @"nativeRankSkipDone":@(_last.presentation.rankSkipDone),
        @"nativeRevealKnown":@(_last.presentation.known),@"nativeRevealReady":@(_last.presentation.revealReady),
        @"nativeRevealHoldReady":@(_last.presentation.revealHoldReady),
        @"nativeRevealStarted":@(_last.presentation.revealStarted),@"nativeDetailReady":@(_last.presentation.detailReady),
        @"nativeDetailPhase":@(_last.presentation.detailPhase),@"nativeRevealReturn":@(_last.presentation.returnPhase),
        @"nativeRevealDrop":@(_last.presentation.known ? int(_last.presentation.dropIndex) : -1),
        @"nativeRevealMonster":@(_last.presentation.catalog),
        @"revealedDrops":@(_revealedDrops),@"dismissedDrops":@(_dismissedDrops),
        @"sellDrops":@(_sellDrops),@"saleStep":SaleName(_saleStep),@"soldDrops":@(_soldDrops),
        @"saleDropCount":@(_last.sale.count),@"saleEligible":@(_last.sale.eligible),
        @"saleSelected":@(_last.sale.selected),@"saleSold":@(_last.sale.sold),
        @"saleKeptEvolution":@(_last.sale.keptEvolution),@"saleKeptStackable":@(_last.sale.keptStackable),
        @"clearSeen":@(_clearSeen),@"history":[_history copy]};
}
@end
