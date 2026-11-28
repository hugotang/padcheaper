#import "PHStageSession.h"
#import "PHOrbProfiles.h"
#import "PHFormationModel.h"
#include "PHStagePolicy.h"
#include <cmath>

namespace {
enum class Run { Idle, Preparing, Dungeons, OpeningDungeon, Returning, Floors, Helper, Entry, Loading, Battle, Results, Verify, Stopped, Complete };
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
bool HasStrategy(NSDictionary *library, uint16_t dungeon, uint16_t floor, const PHBattleLoadout *loadouts, uint8_t mask) {
    if (!PHOrbProfilesValid(library)) return false;
    NSArray *records = library[@"profiles"];
    if (![library[@"autoSelect"] boolValue]) {
        NSDictionary *selected = PHOrbProfileNamed(library,library[@"selected"]);
        records = selected ? @[selected] : @[];
    }
    for (NSDictionary *p in records) {
        if (p[@"activity"]) continue;
        if ([p[@"dungeon"] unsignedIntValue] && [p[@"dungeon"] unsignedIntValue] != dungeon) continue;
        if ([p[@"floor"] unsignedIntValue] && [p[@"floor"] unsignedIntValue] != floor) continue;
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
        if (!PHStageSoloCategory(s.category)) return @"目前只支援 Stage／普通／技術地下城的子關卡清單";
        if (!s.interactive) return @"子關卡清單仍在載入，請稍候再開始";
        if (!s.floorsKnown) return @"子關卡／Clear 資料尚未讀取完成";
    }
    return @"請到 Stage／普通／技術地下城總清單，或點進一個地下城的子關卡清單再開始";
}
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
    PHBattleLoadout _loadouts[6];
    uint8_t _teamMask;
    NSString *_message;
    NSMutableArray *_history;
    NSTimeInterval _now, _phaseAt, _nextRead, _pageAt, _clearTipsAt;
    uintptr_t _clearTipsWindow;
    uint16_t _clearTipsSerial;
    uint16_t _floor, _resultPage;
    uint16_t _dungeonTarget, _listFilter;
    NSUInteger _completed, _taps, _completedDungeons;
    bool _startedAuto, _clearSeen, _resultTapped, _useAppliedTeam, _entryTeamConfirmed, _startRead;
    bool _fromDungeons;
    bool _returnTapped;
    bool _clearTipsTapped;
    NSMutableSet *_finishedDungeons;
}
- (instancetype)initWithEngine:(id<PHStageEngine>)engine battle:(id<PHStageBattleDriver>)battle
    teams:(id<PHBattleEntryTeamDriver>)teams {
    if ((self = [super init])) {
        _engine = engine; _battle = battle; _teams = teams; _history = [NSMutableArray array];
        _message = @"到 Stage／普通／技術地下城總清單或子關卡清單，選好隊伍與策略後開始";
    }
    return self;
}
- (BOOL)active { return _run >= Run::Preparing && _run <= Run::Verify; }
- (BOOL)inputStaged { return [_engine inputStaged]; }
- (void)configure:(NSDictionary *)config {
    if (self.active && ![_boundConfig isEqual:config]) [self stop:@"設定或策略已改變，推進已停止"];
    if ([_config isEqual:config]) return;
    NSData *data = config ? [NSJSONSerialization dataWithJSONObject:config options:0 error:NULL] : nil;
    _config = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
}
- (void)transition:(Run)run message:(NSString *)message {
    _run = run; _phaseAt = _now; _message = message;
    [_history addObject:@{@"phase":Name(run),@"dungeon":@(_origin.dungeon),@"floor":@(_floor),@"message":message}];
    if (_history.count > 24) [_history removeObjectAtIndex:0];
}
- (void)stop:(NSString *)reason {
    if (!self.active) return;
    [_engine cancelInput];
    if ([_battle stageBusy]) [_battle queueStop:reason];
    [self transition:Run::Stopped message:reason ?: @"推進已停止"];
}
- (void)start:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (self.active) return;
    _now = time; NSString *reason = nil; PHStageState state{};
    _run=Run::Idle; _startRead=false; _last={}; _origin={}; _entry={}; _boundConfig=nil;
    _formation=nil; _teamMask=0; _useAppliedTeam=_fromDungeons=false;
    _floor=_dungeonTarget=_listFilter=0; _resultPage=UINT16_MAX;
    _completed=_taps=_completedDungeons=0;
    _startedAuto=_clearSeen=_resultTapped=_returnTapped=_entryTeamConfirmed=false;
    _clearTipsAt=0; _clearTipsWindow=0; _clearTipsSerial=0; _clearTipsTapped=false;
    memset(_loadouts,0,sizeof(_loadouts)); [_history removeAllObjects];
    _finishedDungeons=[NSMutableSet set];
    if (!std::isfinite(time) || !frame.ready || !frame.enabled) {
        _message = @"請確認總開關與自動轉珠已啟用，並等待遊戲載入及登入完成"; return;
    }
    if (self.inputStaged || [_battle stageBusy]) { _message = @"請先停止其他操作，等待輸入恢復後再開始推進"; return; }
    _startRead = [_engine read:&state frame:frame reason:&reason];
    _last = state; // Retain failed-start evidence instead of reporting zeroes from an unstarted run.
    if (!_startRead || (!PHStageFloorPage(state) && !PHStageDungeonPage(state))) {
        _message = reason ?: StartPageMessage(state); return;
    }
    _origin = _last = state; _boundConfig = _config; _floor = 0; _entry = {};
    _fromDungeons=PHStageDungeonPage(state); _dungeonTarget=0; _listFilter=state.listFilter;
    _useAppliedTeam = [_config[@"battle"][@"autoApplyTeam"] boolValue];
    if (_useAppliedTeam) {
        if (![_config[@"features"][@"battleSwap"] boolValue] || !_teams) {
            _message = @"要用儲存隊伍推進，請啟用戰鬥隊員替換與入場自動套用隊伍"; return;
        }
        if (!PHBattlePolicyAllows(&frame.policy,int16_t(state.plannedEntryMode),0,0)) {
            _message=@"目前地下城分類不在套隊入口允許清單內，請先調整入口設定"; return;
        }
        NSDictionary *formation=nil;
        if (!PHFormationReadLibrary(_config[@"formations"],&formation,&reason) ||
            !PHFormationReadTeam(formation,_loadouts,&reason)) { _message = reason; return; }
        _formation=formation;
        for (unsigned i = 0; i < 6; ++i) if (_loadouts[i].bodyNumber) _teamMask |= uint8_t(1u << i);
        if (!_teamMask) { _message = @"目前儲存隊伍沒有本體，請先編好並儲存隊伍"; return; }
        if (![_teams canUseAutomaticLoadouts:_loadouts mask:_teamMask frame:frame reason:&reason]) {
            _message = reason ?: @"入場套隊尚未就緒"; return;
        }
    }
    _nextRead = time + 0.20;
    [self transition:state.inputQuiet ? (_fromDungeons ? Run::Dungeons : Run::Floors) : Run::Preparing
        message:state.inputQuiet ? (_fromDungeons ? @"核對目前總清單的未通關地下城" : @"核對本地下城的未通關樓層") :
            @"請放開開始按鈕，等待清單可操作"];
}
- (void)send:(PHStageAction)action state:(const PHStageState *)state next:(Run)next message:(NSString *)message {
    NSString *reason = nil;
    PHStageActionResult result = [_engine perform:action floor:action == PHStageSelectDungeon ? _dungeonTarget : _floor expected:state reason:&reason];
    if (result == PHStageActionRejected) { [self stop:reason ?: @"原生操作條件已改變，推進已停止"]; return; }
    if (result == PHStageActionDeferred) return;
    ++_taps; [self transition:next message:message];
}
- (void)completeDungeon:(const PHStageState *)state {
    ++_completedDungeons;
    [_finishedDungeons addObject:@(_origin.dungeon)]; _returnTapped=false;
    if (!_fromDungeons) { [self transition:Run::Complete message:@"本地下城已全部 Clear，推進完成"]; return; }
    _floor=0; _entry={}; _startedAuto=_clearSeen=_entryTeamConfirmed=false;
    [self transition:PHStageDungeonPage(*state) ? Run::Dungeons : Run::Returning
        message:@"本地下城已全部 Clear，返回總清單尋找下一個"];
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
    if (![_engine continueInput:frame reason:&reason]) { [self stop:reason ?: @"頁面輸入已取消"]; return; }
    if (self.inputStaged) return; // The release frame must first run natively.
    if (time < _nextRead) return;
    _nextRead = time + 0.20;
    const double limit = _run == Run::Battle ? 1800 : _run == Run::Results ? 180 : 60;
    if (time - _phaseAt > limit) { [self stop:@"等待原生回報逾時，未重送入場或重試關卡"]; return; }
    PHStageState state{};
    if (![_engine read:&state frame:frame reason:&reason]) {
        [self stop:reason ?: @"無法確認原生頁面，推進已停止"]; return;
    }
    _last = state;
    if (!state.stable) return;
    if (state.blocked) { [self stop:reason ?: @"出現需要手動處理的原生視窗"]; return; }
    if (state.scene == 0 && !state.inputQuiet) { [self stop:@"偵測到手動操作，推進已停止"]; return; }
    if (!PHStageSameDeck(_origin,state)) { [self stop:@"目前隊伍或自用助人已改變，推進已停止"]; return; }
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
            [self transition:Run::Floors message:@"已開啟未通關地下城，核對子關卡與策略"];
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
            int next=PHStageNextDungeon(state);
            if (next < 0) { [self stop:@"無法確認可選的未通關地下城"]; return; }
            if (!next) { [self transition:Run::Complete message:@"目前分類清單沒有可推進的未通關地下城，推進完成"]; return; }
            if ([_finishedDungeons containsObject:@(next)]) {
                [self stop:@"已完成地下城的 Clear 記錄出現變更，未重複進入"]; return;
            }
            _dungeonTarget=uint16_t(next); _resultTapped=false;
            [self send:PHStageSelectDungeon state:&state next:Run::OpeningDungeon message:@"已選未通關地下城，等待子關卡清單"];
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
                [self stop:@"本場 Auto 已停止；請查看轉珠診斷後手動處理"];
            return;
        }
        if (!battle.present || !battle.valid) return;
        if (battle.identity.dungeon != _origin.dungeon || battle.identity.floor != _floor ||
            battle.identity.header != frame.header || battle.identity.player != frame.player || battle.identity.epoch != frame.epoch ||
            !PHBattleIsSinglePlayer(battle.identity.entryMode,battle.identity.multiplayer) ||
            battle.identity.sourceMode || battle.multiplayerDisabled) {
            [self stop:@"戰鬥與綁定的單人關卡不符，推進已停止"]; return;
        }
        if (_entry.dungeon && !PHBattleSameIdentity(&_entry,&battle.identity)) {
            [self stop:@"戰鬥入場識別已改變，推進已停止"]; return;
        }
        if (!_entry.dungeon) _entry = battle.identity;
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
            if (![_battle stageAutomatic]) [self stop:@"本場 Auto 已停止；請查看轉珠診斷後手動處理"];
            return;
        }
        if (!PHOrbCanPreview(&battle) || !battle.automation.valid || battle.automation.busy) return;
        if (_useAppliedTeam) {
            PHBattleEntryTeamStatus status = [_teams entryTeamStatus:_loadouts mask:_teamMask identity:&battle.identity reason:&reason];
            if (status == PHBattleEntryTeamWaiting) { _message = reason ?: @"等待本次入場套隊確認"; return; }
            if (status != PHBattleEntryTeamReady) { [self stop:reason ?: @"本場未成功套用指定隊伍"]; return; }
            _entryTeamConfirmed = true;
        }
        if (![_battle startStageBattle:&battle frame:frame reason:&reason]) {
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
        // native result phase is independent evidence; still require a later
        // fresh Clear flag before any new entry.
        if (state.phase == 81 && (state.resultDungeon != _origin.dungeon || state.resultFloor != _floor ||
            std::memcmp(state.resultEntryHash,_entry.entryHash,sizeof(_entry.entryHash)))) {
            [self stop:@"原生結算的關卡與本次入場不符"]; return;
        }
        if (_run == Run::Battle && state.phase == 81 && _startedAuto) {
            if ([_battle stageAutomatic]) [_battle queueStop:@"本場已通關，交回原生結算"];
            _clearSeen = true; _resultPage = UINT16_MAX; _resultTapped = false;
            [self transition:Run::Results message:@"原生通關結算中，等待 Clear 更新"];
        }
        if (!_clearSeen && (state.phase == 75 || state.phase == 80 || (state.phase >= 25 && state.phase <= 28))) return;
        if (!_clearSeen) { [self stop:@"戰鬥離場但未確認通關，推進已停止"]; return; }
        if (state.phase == 81) {
            if (_resultPage != state.result) {
                _resultPage = state.result; _resultTapped = false; _pageAt = time;
            }
            if (time - _pageAt > 30) { [self stop:@"結算頁未繼續，請手動完成；未重複點擊"]; return; }
            if (!_resultTapped && time - _pageAt >= 1.0 && PHStageResultTap(state.result)) {
                PHStageActionResult r = [_engine perform:PHStageResult floor:_floor expected:&state reason:&reason];
                if (r == PHStageActionRejected) { [self stop:reason ?: @"此結算頁需要手動處理"]; return; }
                if (r == PHStageActionSent) { _resultTapped = true; ++_taps; }
            }
            return;
        }
        if (state.phase != 18) return;
        if (state.menu == 30 && !state.interactive) return; // Menu entrance animation.
        if (!PHStageReturnPage(state)) { [self stop:@"結算後未回到原地下城的清單"]; return; }
        [self transition:Run::Verify message:@"核對剛完成樓層的 Clear 記錄"];
    }
    if (_run == Run::Verify) {
        if (!PHStageReturnPage(state)) return;
        const PHStageFloor *done = nullptr;
        for (unsigned i = 0; i < state.floorCount; ++i) if (state.floors[i].id == _floor) done = &state.floors[i];
        if (!done || !done->cleared) return;
        if ([_battle stageBusy]) return; // Finish any battle-owned input cleanup before another entry.
        ++_completed; _startedAuto = _clearSeen = _entryTeamConfirmed = false; _entry = {};
        _clearTipsAt=0; _clearTipsWindow=0; _clearTipsSerial=0; _clearTipsTapped=false;
        if (PHStageNextFloor(state) == 0) { [self completeDungeon:&state]; return; }
        if (!PHStageFloorPage(state)) { [self stop:@"原生已返回地下城清單，但仍有未通關樓層；請手動確認"]; return; }
        [self transition:Run::Floors message:@"Clear 已更新，尋找下一個未通關樓層"];
    }
    if (_run == Run::Floors) {
        if (!PHStageFloorPage(state)) return;
        if ([_battle stageBusy]) { [self stop:@"仍有其他戰鬥操作，推進已停止"]; return; }
        int next = PHStageNextFloor(state);
        if (!next) { [self completeDungeon:&state]; return; }
        if (next < 0) { [self stop:@"剩餘樓層尚未開放或不是可入場關卡"]; return; }
        _floor = uint16_t(next);
        if (_useAppliedTeam && ![_teams canUseAutomaticLoadouts:_loadouts mask:_teamMask frame:frame reason:&reason]) {
            [self stop:reason ?: @"入場套隊設定已改變"]; return;
        }
        if (!HasStrategy(_boundConfig[@"orbProfiles"],_origin.dungeon,_floor,_loadouts,_teamMask)) {
            [self stop:_useAppliedTeam ? @"下一子關卡沒有符合所選套用隊伍的策略；請先選用適用的 plan／策略" :
                @"下一樓層沒有適用的已選策略；請先設定策略"]; return;
        }
        [self send:PHStageSelectFloor state:&state next:Run::Helper message:@"已選未通關樓層，等待原生助人／入場頁"];
    } else if (_run == Run::Helper) {
        if (state.phase != 18 || !state.interactive) return;
        if (state.menu == 77) { [self transition:Run::Entry message:@"核對原生入場頁"]; return; }
        if (state.menu != 40) return;
        [self send:PHStageSelectHelper state:&state next:Run::Entry message:@"已選目前隊伍的自用助人，等待入場頁"];
    } else if (_run == Run::Entry && state.phase == 18 && state.menu == 77 && state.interactive) {
        if (state.floor != _floor) { [self stop:@"入場頁樓層已改變，推進已停止"]; return; }
        if (state.entrySource || !PHStageSoloCategory(state.plannedEntryMode) ||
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
- (NSDictionary *)snapshot {
    return @{@"active":@(self.active),@"phase":Name(_run),@"message":_message ?: @"",
        @"inputStaged":@(self.inputStaged),
        @"teamMode":_useAppliedTeam ? @"applied" : @"native",@"teamName":_formation[@"title"] ?: @"",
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
        @"clearSeen":@(_clearSeen),@"history":[_history copy]};
}
@end
