#import "PHStageSession.h"
#import "PHOrbProfiles.h"
#include "PHStagePolicy.h"
#include <cmath>

namespace {
enum class Run { Idle, Floors, Helper, Entry, Loading, Battle, Results, Verify, Stopped, Complete };
NSString *Name(Run run) {
    switch (run) {
        case Run::Idle: return @"idle"; case Run::Floors: return @"floors";
        case Run::Helper: return @"helper"; case Run::Entry: return @"entry";
        case Run::Loading: return @"loading"; case Run::Battle: return @"battle";
        case Run::Results: return @"results"; case Run::Verify: return @"verify";
        case Run::Stopped: return @"stopped"; case Run::Complete: return @"complete";
    }
    return @"stopped";
}
bool HasStrategy(NSDictionary *library, uint16_t dungeon, uint16_t floor) {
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
        return true; // Team compatibility is checked from the fresh battle.
    }
    return false;
}
}

@implementation PHStageSession {
    id<PHStageEngine> _engine;
    id<PHStageBattleDriver> _battle;
    Run _run;
    PHStageState _origin, _last;
    PHBattleIdentity _entry;
    NSDictionary *_config, *_boundConfig;
    NSString *_message;
    NSMutableArray *_history;
    NSTimeInterval _now, _phaseAt, _nextRead, _pageAt;
    uint16_t _floor, _resultPage;
    NSUInteger _completed, _taps;
    bool _startedAuto, _clearSeen, _resultTapped;
}
- (instancetype)initWithEngine:(id<PHStageEngine>)engine battle:(id<PHStageBattleDriver>)battle {
    if ((self = [super init])) {
        _engine = engine; _battle = battle; _history = [NSMutableArray array];
        _message = @"到單人地下城的樓層清單，選好隊伍與策略後開始";
    }
    return self;
}
- (BOOL)active { return _run >= Run::Floors && _run <= Run::Verify; }
- (BOOL)inputStaged { return [_engine inputStaged]; }
- (void)configure:(NSDictionary *)config {
    if (self.active && ![_boundConfig isEqual:config]) [self stop:@"設定或策略已改變，推進已停止"];
    if ([_config isEqual:config]) return;
    NSData *data = config ? [NSJSONSerialization dataWithJSONObject:config options:0 error:NULL] : nil;
    _config = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
}
- (void)transition:(Run)run message:(NSString *)message {
    _run = run; _phaseAt = _now; _message = message;
    [_history addObject:@{@"phase":Name(run),@"floor":@(_floor),@"message":message}];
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
    if (!std::isfinite(time) || !frame.ready || !frame.enabled || self.inputStaged || [_battle stageBusy] ||
        ![_engine read:&state frame:frame reason:&reason] || !PHStageFloorPage(state) || !state.inputQuiet) {
        _message = reason ?: @"請在普通／技術地下城的單人樓層清單開始，並先停止其他操作"; return;
    }
    _origin = _last = state; _boundConfig = _config; _floor = 0; _entry = {};
    // Native deck identity is retained for the whole run. Enabling entry team
    // replacement would turn a preflight into a different team after spending
    // stamina; make that combination explicit instead of silently doing both.
    if ([_config[@"features"][@"battleSwap"] boolValue] && [_config[@"battle"][@"autoApplyTeam"] boolValue]) {
        _message=@"請先關閉入場自動套用隊伍；未通關推進會使用目前原生隊伍"; return;
    }
    _completed = _taps = 0; _startedAuto = _clearSeen = _resultTapped = false;
    _nextRead = time + 0.20; [_history removeAllObjects];
    [self transition:Run::Floors message:@"核對本地下城的未通關樓層"];
}
- (void)send:(PHStageAction)action state:(const PHStageState *)state next:(Run)next message:(NSString *)message {
    NSString *reason = nil;
    PHStageActionResult result = [_engine perform:action floor:_floor expected:state reason:&reason];
    if (result == PHStageActionRejected) { [self stop:reason ?: @"原生操作條件已改變，推進已停止"]; return; }
    if (result == PHStageActionDeferred) return;
    ++_taps; [self transition:next message:message];
}
- (void)beforeFrame:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (!self.active) return;
    if (!std::isfinite(time) || time < _now || !frame.ready || !frame.enabled || !PHStageSameAccount(frame,_origin.frame)) {
        [self stop:@"前景、帳號或操作權限已改變，推進已停止"]; return;
    }
    _now = time;
    if ([_battle stageInputFault]) { [self stop:@"戰鬥輸入尚未安全恢復，推進已停止"]; return; }
    NSString *reason = nil;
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
            return;
        }
        if (_clearSeen) { [self stop:@"通關後戰鬥狀態倒退，推進已停止"]; return; }
        if (_startedAuto) {
            if (![_battle stageAutomatic]) [self stop:@"本場 Auto 已停止；請查看轉珠診斷後手動處理"];
            return;
        }
        if (!PHOrbCanPreview(&battle) || !battle.automation.valid || battle.automation.busy) return;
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
        ++_completed; _startedAuto = _clearSeen = false; _entry = {};
        if (PHStageNextFloor(state) == 0) { [self transition:Run::Complete message:@"本地下城已全部 Clear，推進完成"]; return; }
        if (!PHStageFloorPage(state)) { [self stop:@"原生已返回地下城清單，但仍有未通關樓層；請手動確認"]; return; }
        [self transition:Run::Floors message:@"Clear 已更新，尋找下一個未通關樓層"];
    }
    if (_run == Run::Floors) {
        if (!PHStageFloorPage(state)) return;
        if ([_battle stageBusy]) { [self stop:@"仍有其他戰鬥操作，推進已停止"]; return; }
        int next = PHStageNextFloor(state);
        if (!next) { [self transition:Run::Complete message:@"本地下城已全部 Clear，推進完成"]; return; }
        if (next < 0) { [self stop:@"剩餘樓層尚未開放或不是可入場關卡"]; return; }
        _floor = uint16_t(next);
        if (!HasStrategy(_boundConfig[@"orbProfiles"],_origin.dungeon,_floor)) {
            [self stop:@"下一樓層沒有適用的已選策略；請先設定策略"]; return;
        }
        [self send:PHStageSelectFloor state:&state next:Run::Helper message:@"已選未通關樓層，等待原生助人／入場頁"];
    } else if (_run == Run::Helper) {
        if (state.phase != 18 || !state.interactive) return;
        if (state.menu == 77) { [self transition:Run::Entry message:@"核對原生入場頁"]; return; }
        if (state.menu != 40) return;
        [self send:PHStageSelectHelper state:&state next:Run::Entry message:@"已選目前隊伍的自用助人，等待入場頁"];
    } else if (_run == Run::Entry && state.phase == 18 && state.menu == 77 && state.interactive) {
        if (state.floor != _floor) { [self stop:@"入場頁樓層已改變，推進已停止"]; return; }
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
        @"dungeon":@(_origin.dungeon),@"floor":@(_floor),@"completed":@(_completed),@"taps":@(_taps),
        @"nativeMenu":@(_last.menu),@"nativePhase":@(_last.phase),@"nativeResult":@(_last.result),
        @"clearSeen":@(_clearSeen),@"history":[_history copy]};
}
@end
