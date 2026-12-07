- (void)recordFourBoard:(NSString *)event state:(const PHOrbSnapshot *)state reason:(NSString *)reason {
    if (!_fourBoardEvents) _fourBoardEvents=[NSMutableArray new];
    NSDictionary *row=@{@"event":event,@"seconds":@(std::max(0.0,_now-_fourBoardAt)),
        @"nativePhase":@(state ? state->phase : 0),@"sessionPhase":SessionPhaseText(_phase),
        @"inputSent":@(_fourInputSent),@"heldOrb":@(state && state->dragged),
        @"moves":@(state ? state->moves : 0),@"reason":reason ?: @""};
    // First input ends waiting, so later wait cycles cannot evict its receipt.
    if (_fourBoardEvents.count>=24) [_fourBoardEvents removeObjectAtIndex:1];
    [_fourBoardEvents addObject:row];
}
- (NSDictionary *)fourBoardProgress {
    return @{@"waiting":@(_fourWaiting),@"inputSent":@(_fourInputSent),
        @"waitBudgetSeconds":@(std::max(0.0,_fourBoardDeadline-_fourBoardAt)),
        @"events":[_fourBoardEvents copy] ?: @[]};
}
- (void)limitFourBoardWaitUntil:(NSTimeInterval)deadline {
    if (_fourPuzzle && std::isfinite(deadline)) _fourBoardDeadline=std::min(_fourBoardDeadline,deadline);
}
// This is a suspension of an unstarted board, not a retry of a stopped run.
// The original match, turn, deadline and roster survive; the route does not.
- (BOOL)handleFourWait:(const PHOrbSnapshot *)state read:(BOOL)read {
    if (!_fourPuzzle || _fourInputSent || _startSent || _ownedOrb || _staged || _releaseStaged || _inputFault) return NO;
    if (!_fourWaiting && (!read || !PHFourPassivePhase(state->phase))) return NO;
    _hasLive=read; _live=*state;
    if (!read || !_frame.ready || !_frame.enabled || !_oneShot || !_oneShotBound || !_smartOnceActive ||
        _frame.header!=_fourBoardOrigin.identity.header || _frame.player!=_fourBoardOrigin.identity.player ||
        _frame.epoch!=_fourBoardOrigin.identity.epoch || !std::isfinite(_now) || _now<_fourBoardAt ||
        _now>=_fourBoardDeadline || !PHFourWaitContext(_fourBoardOrigin,*state) ||
        (!PHFourPassivePhase(state->phase) && state->phase!=2)) {
        [self queueStop:_now>=_fourBoardDeadline ? @"4P 等待本盤動畫結束逾時，已停止" :
            @"4P 等待期間本機來源、輸入或操作窗口已改變，已停止"];
        return YES;
    }
    _hasLive=true; _live=*state;
    if (!_fourWaiting) {
        [self recordFourBoard:@"waiting-before-input" state:state reason:nil];
        [self cancelWorker]; [self clearRoute]; [_engine armMultiplayerOnce:NO];
        _readQueued=_hasStable=_recordingExecution=false;
        _fourWaiting=true; _phase=PHOrbSessionPhase::Reading;
    }
    if (state->phase!=2 || !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy) {
        _message=@"4P：等待本盤敵方動作完成，再重新讀盤"; return YES;
    }
    if (!PHFourWaitRoster(_fourBoardOrigin,*state)) {
        [self queueStop:@"4P 等待後隊長、隊員或技能使用來源已改變，未重開手勢"]; return YES;
    }
    // No saved route, skill action or stale evidence crosses this edge.
    _fourWaiting=false; _oneShotOrigin=*state; _fourSolveDeadline=0;
    _preview={}; _goalPlan=@{}; _assistTrace=@{}; _unmatchableTrace=@{};
    _assistCheckedAt=_enemyComboCheckedAt=_unmatchableCheckedAt=0;
    _readQueued=_monitoring=true; _hasStable=false; _requestedAt=_now;
    _phase=PHOrbSessionPhase::Reading;
    [_engine armMultiplayerOnce:YES];
    [self recordFourBoard:@"resumed-fresh-board" state:state reason:nil];
    _message=@"4P：動畫結束，重新核對隊長與盤面求路";
    return YES;
}
- (BOOL)fourPreparingBoard { return _fourRecoveryPending; }
- (BOOL)fourSkillRecoveryEnabled {
    return !_profileLibrary[@"fourSkillRecovery"] || [_profileLibrary[@"fourSkillRecovery"] boolValue];
}
- (NSInteger)prepareFourBoard:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    const double now=NSProcessInfo.processInfo.systemUptime;
    _frame=frame; _now=now;
    if (!state || !frame.ready || !frame.enabled || [self executing] || _oneShot || _auto.active() || _inputFault) return -1;
    if (_fourRecoveryPending) {
        PHOrbSnapshot live{};
        if (now<_fourRecoveryAt || now-_fourRecoveryAt>8 ||
            ![_engine readFourRecovery:&live frame:frame reason:reason] || !PHFourSameMatch(_fourRecoveryBefore,live) ||
            live.wave!=_fourRecoveryBefore.wave || live.moves || live.dragged || live.multiplayer.resolvePending ||
            live.multiplayer.turnSerial!=_fourRecoveryBefore.multiplayer.turnSerial ||
            !PHOrbSameFourSkills(_fourRecoveryBefore.fourSkills,live.fourSkills) ||
            live.automation.skillUses>_fourRecoveryBefore.automation.skillUses+1 ||
            live.automation.skillUses<_fourRecoveryBefore.automation.skillUses ||
            (_fourRecoveryAcknowledged && live.automation.skillUses!=_fourRecoveryBefore.automation.skillUses+1)) {
            if (reason && !*reason) *reason=@"4P 技能回報逾時或本機來源改變，未重送";
            return -1;
        }
        const auto &receipt=live.fourReceipt; const auto &member=_fourRecoveryBefore.fourSkills.members[_fourRecoverySlot];
        if (live.automation.skillUses==_fourRecoveryBefore.automation.skillUses+1) {
            if (!receipt.valid || receipt.slot!=_fourRecoverySlot || receipt.source ||
                receipt.skill!=member.activeSkill || receipt.catalogID!=member.catalogID) {
                if (reason) *reason=@"4P 技能次數增加，但來源回報與這次轉色不符"; return -1;
            }
            _fourRecoveryAcknowledged=true;
        }
        *state=live;
        if (live.phase==22 || live.automation.busy || !PHOrbCanPreview(&live)) return 1;
        if (!_fourRecoveryAcknowledged) { if (reason) *reason=@"4P 技能已回到盤面但沒有完成回報"; return -1; }
        [_engine armFourRecovery:nullptr]; _fourRecoveryPending=false;
        if (![self readSmartOnceState:state frame:frame reason:reason] || !PHOrbCanPreview(state) ||
            !PHFourSameMatch(_fourRecoveryBefore,*state) || !PHOrbSameLeaders(&_fourRecoveryBefore,state) ||
            !PHOrbSameAutomationExceptWindow(&live,state)) return -1;
        _fourPreparationDone=true; _fourPrepared=*state;
        _fourRecoveryTrace=@{@"status":@"confirmed",@"slot":@(_fourRecoverySlot+1),@"skill":@(member.activeSkill),
            @"catalog":@(member.catalogID),@"receipt":@YES,@"boardReread":@YES};
        return 0;
    }
    if (_fourPreparationDone) {
        if (!PHOrbSameAutomation(&_fourPrepared,state)) return -1;
        return 0;
    }
    _fourPreparationDone=true; _fourPrepared=*state;
    _fourRecoveryTrace=@{@"status":@"not-needed"};
    if (![self fourSkillRecoveryEnabled]) {
        _fourRecoveryTrace=@{@"status":@"disabled"}; return 0;
    }
    if (![_engine respondsToSelector:@selector(readFourRecovery:frame:reason:)] ||
        ![_engine respondsToSelector:@selector(armFourRecovery:)] ||
        ![_engine respondsToSelector:@selector(useFourConversion:expected:frame:reason:)]) return 0;
    PHOrbSnapshot evidence=*state;
    if (![_engine armFourRecovery:state]) return -1;
    if (![self readAssistRecovery:&evidence reason:nil] || !evidence.assistRecovery.valid ||
        !evidence.assistRecovery.leaderGoalsKnown || !evidence.assistRecovery.leaderSignature) {
        [_engine armFourRecovery:nullptr]; return 0;
    }
    unsigned counts[6]{};
    if (!PHOrbFourCounts(evidence.board,counts) ||
        PHOrbFourInventoryFits(counts,evidence.assistRecovery.leaderGoals,0)) {
        [_engine armFourRecovery:nullptr]; return 0;
    }
    PHOrbSnapshot skillState{};
    if (![_engine readFourRecovery:&skillState frame:frame reason:reason]) {
        [_engine armFourRecovery:nullptr]; return -1;
    }
    if (!PHOrbSameAutomationExceptWindow(state,&skillState)) { [_engine armFourRecovery:nullptr]; return -1; }
    skillState.assistRecovery=evidence.assistRecovery;
    unsigned best=0,tier=0;
    for (unsigned slot=1;slot<=4;++slot) {
        const unsigned benefit=PHOrbFourConversionBenefit(skillState,slot);
        if (benefit>tier || (benefit && benefit==tier &&
            skillState.fourSkills.members[slot].cooldown<skillState.fourSkills.members[best].cooldown)) { best=slot; tier=benefit; }
    }
    if (!best || !skillState.automation.window || skillState.automation.busy || skillState.multiplayer.remainingSeconds<8) {
        _fourRecoveryTrace=@{@"status":best ? @"window-or-time-unavailable" : @"no-beneficial-ready-conversion"};
        [_engine armFourRecovery:nullptr]; return 0;
    }
    // One chosen attempt for this board, never a chain of random rerolls.
    const PHOrbSkillResult result=[_engine useFourConversion:best expected:&skillState frame:frame reason:reason];
    _fourRecoveryTrace=@{@"status":result==PHOrbSkillStarted ? @"started" : result==PHOrbSkillUnavailable ? @"native-unavailable" : @"rejected",
        @"slot":@(best+1),@"skill":@(skillState.fourSkills.members[best].activeSkill),@"projectedTier":@(tier)};
    if (result!=PHOrbSkillStarted) {
        [_engine armFourRecovery:nullptr];
        if (result!=PHOrbSkillUnavailable) return -1;
        // Native can-use may refresh a derived cache. Hand the actual board
        // back to the puzzle owner, and do not retry this preparation.
        PHOrbSnapshot fresh{};
        if (![self readSmartOnceState:&fresh frame:frame reason:reason] || !PHOrbCanPreview(&fresh) ||
            !PHOrbSameAutomationExceptWindow(state,&fresh)) return -1;
        *state=fresh; _fourPrepared=fresh; return 0;
    }
    _fourRecoveryBefore=skillState; _fourRecoverySlot=best; _fourRecoveryAt=now;
    _fourRecoveryPending=true; _fourRecoveryAcknowledged=false;
    return 1;
}
- (BOOL)fourFallbackEnabled {
    return _smartOnceActive && _preview.multiplayer.kind==PHOrbMultiplayerFour &&
        (!_profileLibrary[@"fourComboFallback"] || [_profileLibrary[@"fourComboFallback"] boolValue]);
}
- (BOOL)tryNextFourPlan:(NSString *)status goals:(NSArray *)goals {
    if (![self fourFallbackEnabled] || ![@[@"insufficient-orbs",@"no-route",@"goals-unmet",@"total-combo-limit"] containsObject:status] ||
        !PHOrbCanPreview(&_live) || !PHOrbSameAutomation(&_preview,&_live)) return NO;
    NSString *tier=_goalPlan[@"teamTurnTier"];
    if (![tier isEqual:@"four-player"] && ![tier isEqual:@"four-attack"]) return NO;
    if (NSProcessInfo.processInfo.systemUptime>=_fourSolveDeadline-.03) return NO;
    const auto &e=_preview.assistRecovery;
    NSString *next=[tier isEqual:@"four-player"] && e.leaderAttackGoalsKnown && !e.leaderAttackUnavailable &&
        (e.leaderMinimumTotalCombo!=e.leaderAttackMinimumCombo ||
        ![PHOrbGoalsJSON(&e.leaderGoals) isEqual:PHOrbGoalsJSON(&e.leaderAttackGoals)]) ? @"four-attack" : @"four-combo";
    [self beginSolveWithTeamFallback:@{@"tier":next,@"status":status,@"goals":goals ?: @[],@"signature":@(e.leaderSignature)}];
    return YES;
}
