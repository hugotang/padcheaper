// Run start/stop and countdown policy. Native release cleanup stays in the session.
- (BOOL)stageBusy {
    return _auto.active() || _oneShot || _fourRecoveryPending || _fourRecoveryRequested || [self executing] || _inputFault || _openingInFlight ||
        _readQueued || _phase == PHOrbSessionPhase::Solving;
}
- (BOOL)stageAutomatic { return _auto.active() && !_auto.eight(); }
- (BOOL)stageInputFault { return _inputFault; }
- (BOOL)readFourBattle:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    return state && frame.ready && [self readSmartOnceState:state frame:frame reason:reason];
}
- (BOOL)fourRosterMatches:(const PHFourState *)draft battle:(const PHOrbSnapshot *)state {
    if (!draft || !state || !PHOrbCanPreview(state) || !state->automation.valid ||
        !PHOrbLeaderContextReady(state) || state->multiplayer.kind!=PHOrbMultiplayerFour ||
        state->multiplayer.localSeat!=draft->seat || state->leaderContext.catalogIDs[0]!=draft->leader) return NO;
    for (unsigned i=0;i<4;++i) if (!draft->selected[i] ||
        !state->automation.members[i+1].active || state->automation.members[i+1].nativeCatalogIDs[0]!=draft->selected[i]) return NO;
    return YES;
}
- (BOOL)startFourBoard:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    _fourStartWait=false; _fourStartRemaining=0;
    if (!state || [self stageBusy] || !frame.ready || !frame.enabled ||
        (_fourResubmitting && NSProcessInfo.processInfo.systemUptime>=_fourBoardDeadline)) return NO;
    PHOrbSnapshot live{};
    if (![self readSmartOnceState:&live frame:frame reason:reason]) return NO;
    // An enemy can take the window between the two reads. The first read
    // holds the full roster. A passive second read supplies only identity,
    // input and clocks, and cannot authorize a skill or gesture.
    const bool waitForEnemy=_fourWaitBeforePlan || PHFourEnemyPending(*state) || PHFourEnemyPending(live) ||
        PHFourPassivePhase(live.phase);
    if (waitForEnemy) {
        if (!PHFourWaitContext(*state,live) || (live.phase!=2 && !PHFourPassivePhase(live.phase))) {
            if (reason) *reason=@"4P 等待敵方行動的本機窗口已改變";
            return NO;
        }
    } else if (PHFourSameMatch(*state,live) && state->wave==live.wave &&
        state->multiplayer.turnSerial==live.multiplayer.turnSerial && !live.moves && !live.dragged &&
        PHInputIsQuiet(&live.input) && !live.multiplayer.finished && !live.multiplayer.resolvePending &&
        (!PHOrbCanPreview(&live) || !live.automation.valid || live.automation.busy)) {
        _fourStartWait=true; return NO;
    }
    const auto &origin=waitForEnemy ? *state : live;
    if (origin.multiplayer.kind!=PHOrbMultiplayerFour || !PHOrbCanPreview(&origin) ||
        (!waitForEnemy && !PHOrbSameAutomation(state,&live)) ||
        origin.identity.header!=frame.header || origin.identity.player!=frame.player || origin.identity.epoch!=frame.epoch ||
        !origin.automation.valid || !origin.automation.statusKnown || origin.automation.busy || origin.moves || origin.dragged) {
        if (reason) *reason=@"4P 成對讀取的盤面、隊員或隊長不一致，未開始手勢";
        return NO;
    }
    if (origin.multiplayer.remainingSeconds<PHOrbTiming::MinimumMatchSeconds(origin)) {
        // The clock can cross the limit between the owner's read and this
        // paired read. Return control before queueing or arming anything.
        _fourStartRemaining=origin.multiplayer.remainingSeconds;
        _fourStartFPS=origin.fps;
        if (reason) *reason=@"4P 本場剩餘時間不足，未開始手勢";
        return NO;
    }
    if (TimeAvailable(origin)<=ArmDelay+TimeMargin+StepDuration(origin)) {
        if (reason) *reason=@"4P 本盤轉珠時間不足，未開始手勢";
        return NO;
    }
    _frame=frame; _now=NSProcessInfo.processInfo.systemUptime;
    _hasLive=true; _live=live; _liveReadReason=@""; _lastReadUptime=_now;
    [self queueRead];
    _requiredWaitRules=0; _stageAvoidColors=0; _stageSkillsOnly=_stageLightQuick=false;
    _oneShot=_oneShotBound=_smartOnceActive=_fourPuzzle=true; _fixedOnceActive=false; _oneShotOrigin=origin;
    _fourWaiting=_fourInputSent=false; _fourBoardOrigin=origin;
    if (!_fourResubmitting) {
        _fourBoardAt=_now; _fourBoardDeadline=_now+45; _fourBoardEvents=[NSMutableArray new];
    }
    [self recordFourBoard:_fourResubmitting ? @"resubmitted" : @"submitted" state:&origin reason:nil];
    _fourSolveDeadline=0; // A retained fallback starts its remaining budget when fresh planning begins.
    _fourReviewAfterWait=_fourPreparationDone && !_fourRecoveryTrace[@"attemptID"] &&
        ([self fourSkillRecoveryEnabled] || [self fourHPRecoveryEnabled]);
    _fourRouteRecoveryAllowed=!_fourRouteRecovery && !_fourRecoveryTrace[@"attemptID"] &&
        [@[@"inventory-sufficient",@"no-beneficial-ready-skill"] containsObject:_fourRecoveryTrace[@"status"] ?: @""];
    _fourRouteRecovery=_fourPreparationDone=_fourResubmitting=_fourWaitBeforePlan=false;
    if (waitForEnemy) {
        [self beginFourEnemyWait:&live];
        return YES;
    }
    [_engine armMultiplayerOnce:YES];
    _message=@"4P 本場：本機固定隊長與所選隊員求路";
    return YES;
}
- (BOOL)fourStartCanWait { return _fourStartWait; }
- (BOOL)fourStartLimitedByClock:(double *)remaining fps:(uint8_t *)fps {
    if (!remaining || !fps || _fourStartRemaining<=0) return NO;
    *remaining=_fourStartRemaining;
    *fps=_fourStartFPS;
    return YES;
}
- (BOOL)suspendFourForRevival:(const PHOrbSnapshot *)state {
    if (!state || _fourRecoveryPending || _fourRecoveryRequested || _inputFault || _ownedOrb || _staged || _releaseStaged ||
        state->dragged || !PHInputIsQuiet(&state->input) || !PHFourSameMatch(_fourBoardOrigin,*state)) return NO;
    const bool unstarted=_fourPuzzle && _oneShot && !_fourInputSent && !_startSent && !state->moves &&
        (_phase==PHOrbSessionPhase::Reading || _phase==PHOrbSessionPhase::Solving || _phase==PHOrbSessionPhase::Arming);
    const bool released=!_oneShot && _phase==PHOrbSessionPhase::Complete && _releaseComplete && _fourInputSent;
    if (!unstarted && !released) return NO;
    [self queueStop:@"4P：等待本場原生復活，已廢棄舊路徑"];
    [self clearRoute];
    return YES;
}
- (NSString *)stageStopReasonForEntry:(const PHBattleIdentity *)entry {
    return _stageStopReason && entry && PHBattleSameIdentity(&_stageStopIdentity,entry) ? _stageStopReason : nil;
}
- (BOOL)readStageBattle:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    // The engine checks the actual pointer lease. Session _staged records
    // the preceding draw for acknowledgements and can outlive restoration.
    if (!state || !frame.ready) return NO;
    return [_engine readAutomation:state frame:frame reason:reason];
}
- (BOOL)startStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    if (!state || [self stageBusy] || !frame.ready || !frame.enabled) return NO;
    _stageSkillsOnly=_stageLightQuick=false;
    PHOrbSnapshot live{};
    if (![_engine readAutomation:&live frame:frame reason:reason] || !live.automation.valid ||
        !PHBattleSameIdentity(&state->identity,&live.identity) || !PHOrbCanPreview(&live) ||
        live.identity.header != frame.header || live.identity.player != frame.player || live.identity.epoch != frame.epoch ||
        live.moves || live.automation.busy || live.identity.sourceMode ||
        !PHBattleIsSinglePlayer(live.identity.entryMode,live.identity.multiplayer)) return NO;
    if (!PHOrbProfilesValid(_profileLibrary) || (![_profileLibrary[@"autoSelect"] boolValue] &&
        !PHOrbProfileNamed(_profileLibrary,_profileLibrary[@"selected"]))) {
        if (reason) *reason = @"推進需要已選策略，不能使用空白通用設定";
        return NO;
    }
    _frame = frame; _now = NSProcessInfo.processInfo.systemUptime;
    _hasLive = true; _live = live; _liveReadReason = @""; _lastReadUptime = _now;
    [_engine armMultiplayerOnce:NO];
    [self beginSoloAutomatic];
    // Bind the already validated entry through the existing profile/opening
    // resolver before returning authority to the outer navigation session.
    // It gathers opted-in assist-void evidence before resolving the team;
    // resolving here first would reject a correctly retained, voided weapon.
    // queueAutomatic's general read also supports 8P and must not reselect a
    // different run type here.
    if (![self observeAutomation:&live read:YES reason:nil] || !_auto.bound || !_auto.active() || !_activeProfile.count) {
        if (_auto.active()) [self queueStop:@"尚未完成本場策略綁定，未啟動推進 Auto"];
        if (reason) *reason = _message;
        return NO;
    }
    _stageTracksStop = true;
    return YES;
}
- (BOOL)startStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    selectedProfile:(NSDictionary *)profile reason:(NSString **)reason {
    if (!profile || [self stageBusy]) return NO;
    NSDictionary *library=@{@"schema":@1,@"selected":profile[@"id"] ?: @"",@"autoSelect":@NO,@"profiles":@[profile]};
    if (!PHOrbProfilesValid(library) || profile[@"activity"]) return NO;
    NSDictionary *saved=_profileLibrary;
    BOOL started=NO;
    @try {
        _profileLibrary=library;
        started=[self startStageBattle:state frame:frame reason:reason];
    } @finally { _profileLibrary=saved; }
    return started;
}
- (BOOL)startStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    profile:(NSDictionary *)profile skillsOnly:(BOOL)skillsOnly reason:(NSString **)reason {
    if (!profile[@"formation"]) return NO;
    const BOOL started=[self startStageBattle:state frame:frame selectedProfile:profile reason:reason];
    // The existing resolver has bound the immutable profile and settings.
    // Saved profile selection and ordinary manual Auto stay unchanged.
    if (started) {
        _stageSkillsOnly=skillsOnly;
        _stageLightQuick=!skillsOnly && [profile isEqual:PHStageGuideProfile(NO)];
        _stageResumeProfile=_activeProfile; _stageResumeOrigin=_auto.origin;
        _stageResumeSkillsOnly=skillsOnly;
    }
    return started;
}
- (BOOL)canResumeStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    profile:(NSDictionary *)profile skillsOnly:(BOOL)skillsOnly reason:(NSString **)reason {
    if (reason) *reason=@"等待同一場戰鬥的穩定操作畫面，未接續 Auto";
    if (!state || [self stageBusy] || !frame.ready || !frame.enabled || !PHOrbCanPreview(state) ||
        !state->automation.valid || state->automation.busy || state->moves || PHOrbBattleEnded(state) ||
        !PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer) || state->multiplayerDisabled ||
        state->multiplayer.kind != PHOrbMultiplayerNone || state->identity.sourceMode ||
        state->identity.header != frame.header || state->identity.player != frame.player || state->identity.epoch != frame.epoch) return NO;
    if (reason) *reason=@"本場策略、入場識別或開場進度不符，未重播開場；請手動完成本場";
    if (!profile || ![_stageResumeProfile isEqual:profile] || _stageResumeSkillsOnly!=bool(skillsOnly) ||
        !PHBattleSameIdentity(&_stageResumeOrigin.identity,&state->identity) ||
        state->wave < _stageResumeOrigin.wave ||
        _stageResumeOrigin.inputManager!=state->inputManager || !_historyBound ||
        !PHBattleSameIdentity(&_historyIdentity,&state->identity) || ![_openingProfile isEqual:profile] ||
        _openingInFlight || _openingPuzzlePending || _openingStep!=[profile[@"opening"] count] ||
        !PHOrbProfileMatchesRunningTeam(profile,state)) return NO;
    for (unsigned slot=0;slot<6;++slot) {
        const auto &old=_stageResumeOrigin.automation.members[slot], &live=state->automation.members[slot];
        if (old.active!=live.active || std::memcmp(old.sourceCatalogIDs,live.sourceCatalogIDs,sizeof(old.sourceCatalogIDs))) return NO;
    }
    // Receipt-only openings cannot be inferred from an unchanged monster ID.
    if (PHOrbProfileNeedsOpeningReceipts(profile)) {
        if (_openingLog.count!=_openingStep) return NO;
        for (NSDictionary *record in _openingLog) if (![record[@"status"] isEqual:@"confirmed"]) return NO;
    }
    if (reason) *reason=@"已確認本場策略及開場進度，可從目前樓層接續";
    return YES;
}
- (BOOL)resumeStageBattle:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame
    profile:(NSDictionary *)profile skillsOnly:(BOOL)skillsOnly reason:(NSString **)reason {
    if (![self canResumeStageBattle:state frame:frame profile:profile skillsOnly:skillsOnly reason:reason]) return NO;
    PHOrbSnapshot live{};
    if (![_engine readAutomation:&live frame:frame reason:reason] || !PHOrbSameAutomation(state,&live) ||
        ![self canResumeStageBattle:&live frame:frame profile:profile skillsOnly:skillsOnly reason:reason]) return NO;
    // The ordinary resolver can resume its retained opening only while the
    // exact temporary Stage profile is in scope. Never save it to the library.
    NSDictionary *saved=_profileLibrary;
    BOOL started=NO;
    @try {
        _profileLibrary=@{@"schema":@1,@"selected":profile[@"id"],@"autoSelect":@NO,@"profiles":@[profile]};
        _frame=frame; _now=NSProcessInfo.processInfo.systemUptime;
        _hasLive=true; _live=live; _liveReadReason=@""; _lastReadUptime=_now;
        [self beginSoloAutomatic];
        started=[self observeAutomation:&live read:YES reason:nil] && _auto.bound && _auto.active() &&
            [_activeProfile isEqual:profile];
    } @finally { _profileLibrary=saved; }
    if (!started) {
        if (_auto.active()) [self queueStop:@"本場策略重新綁定失敗，未接續 Auto"];
        if (reason) *reason=_message;
        return NO;
    }
    _stageSkillsOnly=skillsOnly;
    _stageLightQuick=!skillsOnly && [profile isEqual:PHStageGuideProfile(NO)];
    _stageTracksStop = true;
    return YES;
}
- (void)stopForLifecycle:(NSString *)reason {
    const bool intent = _auto.active() || _oneShot || PHOrbSessionPendingIntent(_phase, _readQueued, _releaseComplete);
    if (intent) [self queueStop:reason];
    // An aborted gesture may still await release. Keep that state and its
    // original error; the next native frame will complete the release.
}
- (void)stopByUser {
    _watchNextBoard = false;
    if (_phase == PHOrbSessionPhase::Solving || _phase == PHOrbSessionPhase::Preview) [self retainFixedOnceStep];
    [self queueStop:@"已手動停止自動轉珠"];
}
- (void)queueStop:(NSString *)reason {
    if (_fourPuzzle) [self recordFourBoard:@"stopped" state:&_live reason:reason];
    _fourWaiting=false;
    if (_requiredWaitRules && _auto.active()) {
        for (NSUInteger i=0;i<_skillRules.count;++i) if (_requiredWaitRules & (1u<<i)) {
            _ruleDecisions[i]=[_ruleDecisions[i] stringByAppendingFormat:@"；%@",reason ?: @"已停止等候"];
            [self recordRequiredSkillStop:i]; break;
        }
    }
    _requiredWaitRules=0;
    _stageAvoidColors=0;
    _stageSkillsOnly=_stageLightQuick=false;
    const bool wasAutomatic = _auto.active();
    const bool wasEightAutomatic = _auto.eight();
    const bool pendingStart = [self executing] && _awaitingStart && _startSent;
    const bool skillRunning = _fourRecoveryPending || (_phase == PHOrbSessionPhase::SkillWaiting) || (_phase == PHOrbSessionPhase::FixedSkillWaiting) || _openingInFlight ||
        (_eightSkillPending && _eightSkillStarted && _hasLive && _live.phase == 22);
    const bool cancelledIntent = _auto.active() || PHOrbSessionPendingIntent(_phase, _readQueued, _releaseComplete);
    const bool awaitingDrag = [self executing] || (_phase == PHOrbSessionPhase::Preview && (_oneShot || wasAutomatic));
    if (!_recordingExecution && _preview.board.spinnerMask && [_searchTrace[@"generation"] isEqual:@(_generation)] &&
        ([_searchTrace[@"status"] isEqual:@"searching"] || (awaitingDrag && [_searchTrace[@"status"] isEqual:@"solved"]))) {
        // The native drag was never accepted. Preserve the interrupted search
        // without constructing an execution or a release acknowledgement.
        NSMutableDictionary *record = [_searchTrace mutableCopy];
        record[@"status"] = @"cancelled";
        record[@"reason"] = reason ?: @"已停止";
        _lastSpinnerFailure = [record copy];
        [self recordSpinnerSummary:_lastSpinnerFailure];
    }
    [self cancelWorker];
    [_engine armMultiplayerOnce:NO];
    [_engine armEightPlayerAuto:nullptr];
    if ([_engine respondsToSelector:@selector(armFourRecovery:afterSearchFailure:)]) [_engine armFourRecovery:nullptr afterSearchFailure:NO];
    _fourRecoveryPending=_fourPreparationDone=_fourRecoveryRequested=_fourRouteRecovery=_fourRecoveryHealing=false;
    _fourReviewAfterWait=_fourResubmitting=_fourWaitBeforePlan=false; _fourEnemyWait=nil;
    _fourRouteRecoveryAllowed=false; _fourRetryFallback=nil; _fourRecoveryFailure=nil; _fourSolveDeadline=0;
    [self openSpinnerCell:-1]; // A release is not a down step, so it still works.
    _auto.stop(); _oneShot = _oneShotBound = _fixedOnceActive = _smartOnceActive = _fourPuzzle = false;
    _onceWatchRequested = false;
    _skillWindowWaitAt = 0;
    _readQueued = false; _hasStable = false;
    _message = reason ?: @"已停止";
    if (skillRunning) _message = [_message stringByAppendingString:@"；已啟動的技能由遊戲完成"];
    if (_stageTracksStop && wasAutomatic && _auto.bound) {
        _stageStopIdentity = _auto.origin.identity;
        if (_hasLive && _live.valid && _live.wave < 999 && PHBattleSameIdentity(&_stageStopIdentity,&_live.identity))
            _message = [NSString stringWithFormat:@"B%u · %@",_live.wave+1,_message];
        _stageStopReason = [_message copy];
    }
    _stageTracksStop = false;
    // Every stop of a bound fixed run keeps its own reason: the consumed-run
    // refusal of a later restart is issued before binding and cannot replace it.
    if (wasAutomatic && _auto.bound && _fixedProfile && _activeProfile == _fixedProfile) [self recordFixedStop];
    if (wasEightAutomatic) _eightLastStop =@{@"reason":_message,@"sessionPhase":SessionPhaseText(_phase),
        @"autoTurn":@(_auto.turn),@"autoMoves":@(_auto.moves),@"autoSkills":@(_auto.skills),
        @"wave":@(_live.wave),@"nativePhase":@(_live.phase),@"battleEnded":@(PHOrbBattleEnded(&_live)),
        @"connectionState":@(_live.multiplayer.connectionState),@"localStatus":@(_live.multiplayer.localStatus),
        @"remainingSeconds":@(_live.multiplayer.remainingSeconds),
        @"skillPending":@(_eightSkillPending),@"skillAcknowledged":@(_eightSkillAcknowledged)};
    if (_eightPrep.active && !_eightPrep.used) _eightPlan.guidePrepared = false;
    _eightPrep.active = false;
    if (_dungeonBound && cancelledIntent &&
        ((_hasLive && PHBattleSameIdentity(&_dungeonIdentity,&_live.identity)) ||
         (wasAutomatic && _auto.bound && PHBattleSameIdentity(&_dungeonIdentity,&_auto.origin.identity)))) {
        _dungeonLastStop = @{@"reason":_message, @"sessionPhase":SessionPhaseText(_phase), @"autoTurn":@(_auto.turn),
            @"waveKnown":@(_hasLive && PHBattleSameIdentity(&_dungeonIdentity,&_live.identity)),
            @"wave":@(_live.wave), @"capturedUptimeMS":@(uint64_t(NSProcessInfo.processInfo.systemUptime * 1000))};
    }
    if (_recordingExecution) {
        [self recordExecution:@"cancelled" state:_hasLive ? &_live : nullptr evaluation:nil];
        NSMutableDictionary *record = [_executionHistory.lastObject mutableCopy];
        if (!record[@"reason"]) record[@"reason"] = _message;
        record[@"assistRecovery"] = _assistTrace;
        [self storeExecutionOutcome:record];
    }
    if (wasAutomatic) [self logAutomation:[NSString stringWithFormat:@"連續模式停止：%@", _message]];
    _releaseComplete = false;
    if (_assistAwaitingResult) {
        NSMutableDictionary *trace = [_assistTrace mutableCopy];
        if ([trace[@"status"] isEqual:@"awaiting-next-turn"]) trace[@"status"] = @"interrupted";
        trace[@"actualConfirmed"] = @NO; trace[@"reason"] = _message;
        _assistTrace = [trace copy]; _assistAwaitingResult = false;
        if (_executionHistory.count) {
            NSMutableDictionary *record = [_executionHistory.lastObject mutableCopy];
            record[@"assistRecovery"] = _assistTrace;
            [self storeExecutionOutcome:record];
        }
    }
    if (_ownedOrb || _staged || pendingStart) _phase = PHOrbSessionPhase::Releasing;
    else { _phase = PHOrbSessionPhase::Stopped; _recordingExecution = false; }
    if (cancelledIntent) ++_cancelled;
}

- (void)queueAutomatic {
    if (_auto.active() || _oneShot || _fourRecoveryPending || _fourRecoveryRequested || [self executing] || _inputFault || !_frame.ready || !_frame.enabled) return;
    _watchNextBoard = false;
    PHOrbSnapshot current{}; NSString *reason = nil;
    const BOOL read = [_engine read:&current frame:_frame reason:&reason];
    _hasLive = read; _live = current;
    _liveReadReason = [reason copy] ?: @""; _lastReadUptime = NSProcessInfo.processInfo.systemUptime;
    [_engine armMultiplayerOnce:NO];
    if (read && PHOrbBattleEnded(&current)) { [self queueStop:BattleEndMessage(current)]; return; }
    if (read && current.multiplayer.kind == PHOrbMultiplayerEight) {
        [self startEightAutomatic:&current]; return;
    }
    if (current.multiplayer.kind != PHOrbMultiplayerNone || current.multiplayerDisabled || (current.present &&
        !PHBattleIsSinglePlayer(current.identity.entryMode, current.identity.multiplayer))) {
        [self queueStop:@"多人只支援轉一次；連續轉珠、開場與技能規則限單人"]; return;
    }
    [self beginSoloAutomatic];
}
- (void)beginSoloAutomatic {
    _requiredWaitRules=_requiredCooldownRules=0; _requiredWaitTrace=@{};
    _unmatchableSkillRefusal={}; _unmatchableRefusalRule=NSNotFound; _unmatchableRecoveryRequired=false;
    _fixedOnceStep = nil;
    _stageAvoidColors=0;
    _stageTracksStop=false; _stageStopReason=nil;
    _stageSkillsOnly=_stageLightQuick=false;
    [self cancelWorker];
    _auto.beginSolo(_now); _hasStable = _readQueued = false;
    _unavailableRules = 0; [self clearRoute]; _goalPlan = @{};
    _assistTrace = @{}; _assistAwaitingResult = false; _assistCheckedAt = 0;
    _skillWindowWaitAt = 0;
    _boardTransitionFrames = 0; _lastReadIssue = @{};
    _activeProfile = @{};
    [self refreshPlayerStateWatch]; // A preceding 8-player run may have cleared it.
    [_automationLog removeAllObjects];
    [_ruleDecisions removeAllObjects]; [_unavailableReasons removeAllObjects];
    [_skillAttemptContexts removeAllObjects];
    [_decisionContexts removeAllObjects];
    _decisionRules = @[]; _decisionState = {}; _decisionTurn = _decisionObservedTurn = _recoveryTurn = 0;
    _phase = PHOrbSessionPhase::AutoWaiting; _message = @"連續模式準備中；點浮動「停止」可隨時中斷";
}
- (void)logAutomation:(NSString *)message {
    [_automationLog addObject:message];
    if (_automationLog.count > 12) [_automationLog removeObjectAtIndex:0];
}
- (void)waitForAutomationBoard {
    _requiredWaitRules=0;
    _stageAvoidColors=0;
    _phase = PHOrbSessionPhase::AutoWaiting; _auto.phaseAt = _now; _hasStable = false;
    _message = [NSString stringWithFormat:@"連續第 %lu 回合 · 等待盤面穩定", (unsigned long)_auto.turn];
}

- (BOOL)tryCountdownAutomatic:(const PHOrbSnapshot *)state read:(BOOL)read active:(BOOL)active {
    // User setting (2026-11-04): start 8P Auto by itself once the countdown
    // finishes. At most once per match (clock identity); a manual stop is not
    // undone in the same match, and nothing ever queues or rematches. The
    // countdown itself must be observed with the setting on (see
    // PHOrbEightAutoStartState); failed reads still carry the countdown state.
    const bool enabled = [_profileLibrary[@"eightAutoStart"] boolValue];
    _eightAutoStart.observe(*state, enabled);
    if (enabled && read && !active && !_auto.active() && !_oneShot &&
        !_inputFault && _frame.ready && _frame.enabled && _eightAutoStart.claimCountdown(*state)) {
        [self logAutomation:@"8 人倒數完成：依設定自動開始本場 Auto"];
        [self queueAutomatic]; return YES;
    }
    return NO;
}
