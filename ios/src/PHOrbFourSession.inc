- (void)recordFourBoard:(NSString *)event state:(const PHOrbSnapshot *)state reason:(NSString *)reason {
    if (!_fourBoardEvents) _fourBoardEvents=[NSMutableArray new];
    NSMutableDictionary *row=[@{@"event":event,@"seconds":@(std::max(0.0,_now-_fourBoardAt)),
        @"nativePhase":@(state ? state->phase : 0),@"sessionPhase":SessionPhaseText(_phase),
        @"inputSent":@(_fourInputSent),@"heldOrb":@(state && state->dragged),
        @"moves":@(state ? state->moves : 0),@"reason":reason ?: @""} mutableCopy];
    // boardHistory outlives the three full execution records. Bind the
    // measurements to the released route after any animation or tier retry.
    if ([event isEqual:@"released"] && [_searchTrace[@"generation"] isEqual:@(_generation)] && _route.count > 1) {
        row[@"search"] = @{@"generation":@(_generation), @"tier":_goalPlan[@"teamTurnTier"] ?: @"",
            @"steps":@(_route.count - 1), @"firstWaveCombos":@(_route.firstWaveCombos),
            @"spinnerMask":@(_preview.board.spinnerMask), @"spinnerColors":@(_preview.board.spinnerColors),
            @"spinnerCount":@(__builtin_popcountll(_preview.board.spinnerMask)),
            @"spinnerVariants":@(PHOrbSpinnerVariants(&_preview.board)),
            @"firstWaveColors":_searchTrace[@"evaluation"][@"firstWaveColors"] ?: NSNull.null,
            @"firstWaveHeartOrbs":_searchTrace[@"evaluation"][@"firstWaveHeartOrbs"] ?: NSNull.null,
            @"budgetMS":@(_solveOptions.milliseconds), @"elapsedMS":@(_route.elapsedMS),
            @"deadline":@(_route.deadlineReached), @"evaluated":@(_route.evaluated),
            @"spinnerGuide":_searchTrace[@"spinnerGuide"] ?: @{},
            @"fiveGroupGuide":_searchTrace[@"fiveGroupGuide"] ?: @{}, @"fourLeaderOutcome":_searchTrace[@"fourLeaderOutcome"] ?: @{},
            @"beamExpansion":_searchTrace[@"beamExpansion"] ?: @{}, @"solveWindow":_searchTrace[@"solveWindow"] ?: @{}};
    }
    // First input ends waiting, so later wait cycles cannot evict its receipt.
    if (_fourBoardEvents.count>=24) [_fourBoardEvents removeObjectAtIndex:1];
    [_fourBoardEvents addObject:[row copy]];
}
- (NSDictionary *)fourBoardProgress {
    return @{@"waiting":@(_fourWaiting),@"inputSent":@(_fourInputSent),
        @"waitBudgetSeconds":@(std::max(0.0,_fourBoardDeadline-_fourBoardAt)),
        @"events":[_fourBoardEvents copy] ?: @[]};
}
- (void)limitFourBoardWaitUntil:(NSTimeInterval)deadline {
    if (_fourPuzzle && std::isfinite(deadline)) _fourBoardDeadline=std::min(_fourBoardDeadline,deadline);
}
- (void)requestFourBoardReview:(const PHOrbSnapshot *)state {
    _fourReviewBoard=*state;
    _fourRouteRecoveryAllowed=false;
    _fourRecoveryRequested=true;
    [self cancelWorker]; [self clearRoute]; [_engine armMultiplayerOnce:NO];
    _oneShot=_oneShotBound=_smartOnceActive=_fourPuzzle=_readQueued=_hasStable=false;
    _phase=PHOrbSessionPhase::Reading;
}
- (void)beginFourEnemyWait:(const PHOrbSnapshot *)state {
    [self recordFourBoard:@"waiting-before-input" state:state reason:nil];
    _fourEnemyWaitAt=_now;
    _fourEnemyDueMask=_fourBoardOrigin.automation.fourEnemyDueMask | state->automation.fourEnemyDueMask;
    _fourSawEnemyAnimation=state->phase==8;
    _fourSawEnemyFinishing=_fourBoardOrigin.automation.fourEnemyFinishing || state->automation.fourEnemyFinishing;
    if (_fourSawEnemyAnimation) [self recordFourBoard:@"enemy-animation" state:state reason:nil];
    [self cancelWorker]; [self clearRoute]; [_engine armMultiplayerOnce:NO];
    _readQueued=_hasStable=_recordingExecution=false;
    _fourWaiting=true; _phase=PHOrbSessionPhase::Reading;
    _message=@"4P：等待本盤敵方動作完成，再重新讀盤";
}
- (BOOL)resumeFourEnemyWait:(const PHOrbSnapshot *)state frame:(PHBattleFrame)frame time:(NSTimeInterval)time {
    if (!state || !_fourRecoveryRequested || _fourRecoveryPending || _fourInputSent || _startSent || _ownedOrb ||
        _staged || _releaseStaged || _inputFault || _oneShot || _auto.active() || !frame.ready || !frame.enabled ||
        !std::isfinite(time) || time<_fourBoardAt || time>=_fourBoardDeadline ||
        (!PHFourPassivePhase(state->phase) && !PHFourEnemyPending(*state)) ||
        !PHFourWaitContext(_fourReviewBoard,*state) || !PHFourWaitContext(_fourBoardOrigin,*state)) return NO;
    _now=time; _frame=frame; _fourRecoveryRequested=false;
    _oneShot=_oneShotBound=_smartOnceActive=_fourPuzzle=true;
    [self beginFourEnemyWait:state];
    return YES;
}
// This is a suspension of an unstarted board, not a retry of a stopped run.
// The original match, turn, deadline and roster survive; the route does not.
- (BOOL)handleFourWait:(const PHOrbSnapshot *)state read:(BOOL)read {
    if (!_fourPuzzle || _fourInputSent || _startSent || _ownedOrb || _staged || _releaseStaged || _inputFault) return NO;
    const bool pending=read && PHFourEnemyPending(*state);
    if (!_fourWaiting && (!read || (!PHFourPassivePhase(state->phase) && !pending))) return NO;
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
    if (!_fourWaiting) [self beginFourEnemyWait:state];
    if (state->phase==8 && !_fourSawEnemyAnimation) {
        _fourSawEnemyAnimation=true;
        [self recordFourBoard:@"enemy-animation" state:state reason:nil];
    }
    if (pending) {
        _fourEnemyDueMask|=state->automation.fourEnemyDueMask;
        _fourSawEnemyFinishing|=state->automation.fourEnemyFinishing;
    }
    if (pending || state->phase!=2 || !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy) return YES;
    if (!PHFourWaitRoster(_fourBoardOrigin,*state)) {
        [self queueStop:@"4P 等待後隊長、隊員或技能使用來源已改變，未重開手勢"]; return YES;
    }
    // No saved route, skill action or stale evidence crosses this edge.
    _fourWaiting=false; _oneShotOrigin=*state; _fourSolveDeadline=0;
    _preview={}; _goalPlan=@{}; _assistTrace=@{}; _unmatchableTrace=@{};
    _assistCheckedAt=_enemyComboCheckedAt=_unmatchableCheckedAt=0;
    _fourRetryFallback=nil; _fourRecoveryFailure=nil;
    [self recordFourBoard:@"resumed-fresh-board" state:state reason:nil];
    if (_fourReviewAfterWait) {
        // Only the match owner can prepare a skill. Retire the old search,
        // including any fallback tied to its board, before returning control.
        _fourEnemyWait=@{@"dueMask":@(_fourEnemyDueMask),@"sawPhase8":@(_fourSawEnemyAnimation),
            @"sawFinishing":@(_fourSawEnemyFinishing),@"seconds":@(std::max(0.0,_now-_fourEnemyWaitAt)),
            @"boardChanged":@(!PHOrbSamePlanBoard(&_fourBoardOrigin.board,&state->board)),
            @"hpChanged":_fourBoardOrigin.automation.hpKnown && state->automation.hpKnown ?
                @(_fourBoardOrigin.automation.hp!=state->automation.hp) : NSNull.null};
        _fourRouteRecovery=false;
        [self requestFourBoardReview:state];
        _message=@"4P：敵方動作完成，重新核對本盤 HP、珠色及六格主動技";
        return YES;
    }
    _readQueued=_monitoring=true; _hasStable=false; _requestedAt=_now;
    _phase=PHOrbSessionPhase::Reading;
    [_engine armMultiplayerOnce:YES];
    _message=@"4P：動畫結束，重新核對隊長與盤面求路";
    return YES;
}
- (BOOL)fourPreparingBoard { return _fourRecoveryPending; }
- (BOOL)fourBoardRecoveryRequested { return _fourRecoveryRequested; }
- (BOOL)fourSkillRecoveryEnabled {
    return !_profileLibrary[@"fourSkillRecovery"] || [_profileLibrary[@"fourSkillRecovery"] boolValue];
}
- (BOOL)fourHPRecoveryEnabled {
    return !_profileLibrary[@"fourHPRecovery"] || [_profileLibrary[@"fourHPRecovery"] boolValue];
}
- (NSInteger)prepareFourBoard:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    const double now=NSProcessInfo.processInfo.systemUptime;
    _frame=frame; _now=now;
    if (!state || !frame.ready || !frame.enabled || [self executing] || _oneShot || _auto.active() || _inputFault) return -1;
    if (_fourRecoveryRequested) {
        if (now>=_fourBoardDeadline || !PHFourWaitContext(_fourReviewBoard,*state) ||
            !PHOrbSameAutomation(&_fourReviewBoard,state) || !PHFourWaitRoster(_fourBoardOrigin,*state)) {
            if (reason) *reason=@"4P 重新檢查技能前盤面、來源或操作期限已改變"; return -1;
        }
        _fourRecoveryRequested=false; _fourPreparationDone=false; _fourResubmitting=true;
    }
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
                if (reason) *reason=@"4P 技能次數增加，但來源回報與這次技能不符"; return -1;
            }
            _fourRecoveryAcknowledged=true;
            if (![_fourRecoveryTrace[@"receipt"] boolValue]) {
                NSMutableDictionary *trace=[_fourRecoveryTrace mutableCopy];
                trace[@"receipt"]=@YES; _fourRecoveryTrace=[trace copy];
            }
        }
        *state=live;
        if (live.phase==22 || live.automation.busy || !PHOrbCanPreview(&live)) return 1;
        if (!_fourRecoveryAcknowledged) { if (reason) *reason=@"4P 技能已回到盤面但沒有完成回報"; return -1; }
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; _fourRecoveryPending=false;
        if (![self readSmartOnceState:state frame:frame reason:reason] || !PHOrbCanPreview(state) ||
            !PHFourSameMatch(_fourRecoveryBefore,*state) || !PHOrbSameLeaders(&_fourRecoveryBefore,state) ||
            !PHOrbSameAutomationExceptWindow(&live,state)) return -1;
        const unsigned expectedCombo=PHOrbFourSkillCombo(member);
        if (expectedCombo) {
            if (![_engine armFourRecovery:state afterSearchFailure:NO]) return -1;
            const BOOL known=[_engine readEnemyCombo:state frame:frame reason:reason];
            [_engine armFourRecovery:nullptr afterSearchFailure:NO];
            if (!known || !state->enemyCombo.valid || !state->enemyCombo.bonus.valid ||
                int16_t(uint16_t(state->enemyCombo.adjustmentTurns<<6))<=0 ||
                state->enemyCombo.adjustment!=int(expectedCombo)) {
                if (reason) *reason=@"4P 技能完成但實際 Combo 加算未確認，已停止"; return -1;
            }
        }
        _fourPreparationDone=true; _fourPrepared=*state;
        _fourRetryFallback=nil; // Confirmed recovery owns a freshly read actual board.
        const auto &before=_fourRecoveryBefore.automation; const auto &after=state->automation;
        const bool hpReadback=before.hpKnown && after.hpKnown && before.maximumHP==after.maximumHP;
        const uint32_t actualHeal=hpReadback && after.hp>before.hp ? after.hp-before.hp : 0;
        NSMutableDictionary *trace=[_fourRecoveryTrace mutableCopy];
        [trace addEntriesFromDictionary:@{@"status":@"confirmed",@"slot":@(_fourRecoverySlot+1),@"skill":@(member.activeSkill),
            @"catalog":@(member.catalogID),@"receipt":@YES,@"boardReread":@YES,@"confirmedComboBonus":@(expectedCombo)}];
        trace[@"hpAfter"]=after.hpKnown ? @(after.hp) : NSNull.null;
        trace[@"actualHPGain"]=hpReadback ? @(actualHeal) : NSNull.null;
        unsigned actualCounts[6]{};
        trace[@"actualInventory"]=PHOrbFourCounts(state->board,actualCounts) ?
            FourSupplyTrace(PHOrbFourSupplyFor(_fourRecoveryBefore,actualCounts,expectedCombo),
                _fourRecoveryBefore.assistRecovery.heartFourKnown,trace[@"inventoryBefore"]) : (id)NSNull.null;
        if (_fourRecoveryHealing && !actualHeal) {
            trace[@"status"]=@"healing-unconfirmed"; _fourRecoveryTrace=[trace copy];
            if (reason) *reason=@"4P 回復技來源已確認，但未讀到實際 HP 增加，已停止且不重送";
            return -1;
        }
        _fourRecoveryTrace=[trace copy];
        return 0;
    }
    if (_fourPreparationDone) {
        if (!PHOrbSameAutomation(&_fourPrepared,state)) return -1;
        return 0;
    }
    if (!_fourResubmitting) _fourEnemyWait=nil;
    _fourPreparationDone=true; _fourPrepared=*state;
    _fourWaitBeforePlan=PHFourEnemyPending(*state);
    if (_fourWaitBeforePlan) {
        _fourRecoveryTrace=@{@"status":@"waiting-for-enemy",@"enemyDueMask":@(state->automation.fourEnemyDueMask),
            @"enemyFinishing":@(state->automation.fourEnemyFinishing)};
        return 0;
    }
    _fourRecoveryTrace=@{@"status":@"capability-unavailable"};
    const bool conversionEnabled=[self fourSkillRecoveryEnabled],healingEnabled=[self fourHPRecoveryEnabled];
    if (!conversionEnabled && !healingEnabled) {
        _fourRecoveryTrace=@{@"status":@"disabled"}; return 0;
    }
    if (![_engine respondsToSelector:@selector(readFourRecovery:frame:reason:)] ||
        ![_engine respondsToSelector:@selector(armFourRecovery:afterSearchFailure:)] ||
        ![_engine respondsToSelector:@selector(useFourConversion:expected:frame:diagnostics:reason:)]) return 0;
    PHOrbSnapshot evidence=*state;
    if (![_engine armFourRecovery:state afterSearchFailure:_fourRouteRecovery]) return -1;
    if (![self readAssistRecovery:&evidence reason:nil] || !evidence.assistRecovery.valid ||
        !evidence.assistRecovery.leaderGoalsKnown || !evidence.assistRecovery.leaderSignature) {
        _fourRecoveryTrace=@{@"status":@"leader-evidence-unavailable"};
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return 0;
    }
    unsigned counts[6]{};
    if (!PHOrbFourCounts(evidence.board,counts)) {
        _fourRecoveryTrace=@{@"status":@"unsupported-board"};
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return 0;
    }
    const auto &leader=evidence.assistRecovery;
    const bool comboKnown=[_engine respondsToSelector:@selector(readEnemyCombo:frame:reason:)] &&
        [_engine readEnemyCombo:&evidence frame:frame reason:nil] && evidence.enemyCombo.valid && evidence.enemyCombo.bonus.valid;
    if ((leader.leaderMinimumTotalCombo || leader.leaderAttackMinimumCombo) && !comboKnown) {
        _fourRecoveryTrace=@{@"status":@"combo-evidence-unavailable"};
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return 0;
    }
    NSMutableArray *inventory=[NSMutableArray new];
    for (unsigned c:counts) [inventory addObject:@(c)];
    const auto supply=PHOrbFourSupplyFor(evidence,counts);
    NSDictionary *inventoryBefore=FourSupplyTrace(supply,leader.heartFourKnown,nil);
    const bool critical=PHOrbFourLowHP(evidence,25);
    const unsigned fullCombo=PHOrbFourRequiredCombo(evidence,leader.leaderGoals,leader.leaderMinimumTotalCombo);
    const unsigned attackCombo=PHOrbFourRequiredCombo(evidence,leader.leaderAttackGoals,leader.leaderAttackMinimumCombo);
    const bool heartFour=supply.fourCompatible && PHOrbFourPreferredHeartCount(evidence)==4;
    const bool deferHealing=healingEnabled && !critical && heartFour && !_fourRouteRecovery;
    const bool needsHealing=healingEnabled && PHOrbFourLowHP(evidence) && !deferHealing &&
        [_engine respondsToSelector:@selector(useFourHealing:expected:frame:diagnostics:reason:)];
    const unsigned inventoryTier=PHOrbFourInventoryTier(evidence,counts);
    NSMutableDictionary *trace=[@{@"status":@"inventory-sufficient",@"counts":inventory,
        @"hpKnown":@(evidence.automation.hpKnown),@"hpBefore":@(evidence.automation.hp),@"maximumHP":@(evidence.automation.maximumHP),
        @"healingEnabled":@(healingEnabled),@"needsHealing":@(needsHealing),@"criticalHP":@(critical),
        @"heartFourPreferred":@(heartFour),@"heartFourInventoryCompatible":@(supply.fourCompatible),
        @"healingDeferredForHeartFour":@(deferHealing),@"heartFourProviders":@(leader.heartFourProviders&31),
        @"leaderCombo":@(leader.leaderMinimumTotalCombo),
        @"leaderAttackCombo":@(leader.leaderAttackMinimumCombo),@"inventoryCapacity":@(supply.firstWaveUpper),
        @"leaderInventoryComboUpper":@(supply.leaderUpper),@"inventoryBefore":inventoryBefore,
        @"requiredActualCombo":@(fullCombo),@"requiredAttackActualCombo":@(attackCombo),
        @"inventoryTier":@(inventoryTier)} mutableCopy];
    if (_fourEnemyWait) trace[@"enemyWait"]=_fourEnemyWait;
    if (_fourRouteRecovery) trace[@"routeFailure"]=_fourRecoveryFailure ?: @{};
    _fourRecoveryTrace=[trace copy];
    if ((!conversionEnabled || (!_fourRouteRecovery && inventoryTier==2)) && !needsHealing) {
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return 0;
    }
    PHOrbSnapshot skillState{};
    if (![_engine readFourRecovery:&skillState frame:frame reason:reason]) {
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return -1;
    }
    if (!PHOrbSameAutomationExceptWindow(state,&skillState)) { [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return -1; }
    _fourWaitBeforePlan=PHFourEnemyPending(skillState);
    if (!state->automation.fourEnemyTimingKnown || !skillState.automation.fourEnemyTimingKnown || _fourWaitBeforePlan) {
        trace[@"status"]=_fourWaitBeforePlan ? @"waiting-for-enemy" : @"enemy-timing-unavailable";
        _fourRecoveryTrace=[trace copy];
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return 0;
    }
    skillState.assistRecovery=evidence.assistRecovery;
    skillState.enemyCombo=evidence.enemyCombo;
    NSMutableArray *candidates=[NSMutableArray new];
    unsigned best=PHOrbFourSkillSlots; uint32_t bestHeal=0;
    auto bestRank=PHOrbFourSkillRank(false,0,0,nullptr,0);
    for (unsigned slot=0;slot<PHOrbFourSkillSlots;++slot) {
        const auto &m=skillState.fourSkills.members[slot]; const auto &a=skillState.automation.members[slot];
        unsigned after[6]{},capacity=0,remainingColors=0;
        // An unchanged inventory is a valid projection for a heal or support skill.
        // Conversion eligibility separately requires a real change on this board.
        const bool projection=PHOrbFourProjectedCounts(skillState.board,m,after,&capacity,false,&remainingColors);
        const bool supportOnly=projection && std::all_of(m.effects,m.effects+m.effectCount,[](const PHOrbFourEffect &effect) {
            return effect.type==146 || effect.type==160 || effect.type==172 || effect.type==173;
        });
        const unsigned comboBonus=PHOrbFourSkillCombo(m);
        const unsigned projectedTier=projection ? PHOrbFourInventoryTier(skillState,after,capacity,comboBonus,remainingColors) : 0;
        const bool exact=projection && std::accumulate(std::begin(after),std::end(after),0u)==30;
        const auto projected=exact ? PHOrbFourSupplyFor(skillState,after,comboBonus) : PHOrbFourSupply{};
        bool capacityRecovery=false,linkRecovery=false,linkBlockedByHeartLoss=false;
        const bool bodySelection=a.selection==0 || a.selection==UINT32_MAX;
        const bool eligible=bodySelection && (!comboBonus || comboKnown);
        const unsigned benefit=conversionEnabled && eligible ?
            PHOrbFourConversionBenefit(skillState,slot,_fourRouteRecovery,&capacityRecovery,&linkRecovery,&linkBlockedByHeartLoss) : 0;
        // A conversion can heal above the low-HP threshold. Its incidental
        // gain must not make it a healing attempt or change the ranking.
        const uint32_t projectedHPGain=eligible && projection && PHOrbFourReadyMember(skillState,slot) ?
            PHOrbFourHealAmount(skillState,m) : 0;
        const uint32_t heal=needsHealing && eligible ? PHOrbFourHealingBenefit(skillState,slot) : 0;
        const bool missingState=slot==PHOrbFourExtraSlot && !a.nativeCatalogIDs[0];
        NSString *skip=missingState ? @"skill-state-unavailable" :
            !m.known ? @"unsupported-skill" :
            !PHOrbFourSkillSourceMatches(skillState,slot) ? @"skill-source-mismatch" :
            a.bound || a.state ? @"member-unavailable" :
            !bodySelection ? @"selection-override" :
            a.charge<m.cooldown ? @"not-charged" : heal ? @"beneficial-healing" : !projection ? @"projection-unavailable" :
            supportOnly ? @"support-only" : comboBonus && !comboKnown ? @"combo-evidence-unavailable" :
            linkBlockedByHeartLoss ? @"would-lose-hearts" : benefit ? @"beneficial" : @"no-leader-improvement";
        [candidates addObject:@{@"slot":@(slot+1),@"catalog":@(m.catalogID),@"skill":@(m.activeSkill),
            @"role":slot==PHOrbFourExtraSlot ? @"extra" : slot ? @"member" : @"leader",
            @"extraRecord":slot==PHOrbFourExtraSlot ? @(skillState.leaderContext.extraRecord) : NSNull.null,
            @"known":@(m.known),@"unsupportedEffect":@(m.unsupportedEffect),@"charge":missingState ? NSNull.null : @(a.charge),
            @"cooldown":missingState ? NSNull.null : @(m.cooldown),@"projectedTier":@(projectedTier),
            @"benefitTier":@(benefit),@"projectedCapacity":@(capacity),
            @"projectedRemainingColors":@(remainingColors),
            @"projectedLeaderComboCapacity":projection ? @(PHOrbFourGoalComboCapacity(after,leader.leaderGoals,capacity,remainingColors)) : (id)NSNull.null,
            @"comboBonus":@(comboBonus),@"reason":skip,
            @"projectedHPGain":@(projectedHPGain),@"healingBenefit":@(heal),
            @"healRateKnown":@(skillState.fourSkills.healRateKnown),@"healRate":@(skillState.fourSkills.healRate),
            @"capacityRecovery":@(capacityRecovery),@"linkRecovery":@(linkRecovery),@"linkBlockedByHeartLoss":@(linkBlockedByHeartLoss),
            @"wouldLoseHearts":exact ? @(projected.hearts<supply.hearts) : (id)NSNull.null,
            @"projectedInventory":exact ? FourSupplyTrace(projected,leader.heartFourKnown,inventoryBefore) : (id)NSNull.null,
            @"selection":missingState ? NSNull.null : @(int32_t(a.selection)),@"memberState":@(a.state)}];
        const auto rank=PHOrbFourSkillRank(critical,benefit,heal,exact ? &projected : nullptr,m.cooldown);
        if ((benefit || heal) && (best==PHOrbFourSkillSlots || rank>bestRank)) {
            best=slot; bestHeal=heal; bestRank=rank;
        }
    }
    trace[@"candidates"]=candidates;
    if (best==PHOrbFourSkillSlots || !skillState.automation.window || skillState.automation.busy || skillState.multiplayer.remainingSeconds<8) {
        trace[@"status"]=best!=PHOrbFourSkillSlots ? @"window-or-time-unavailable" : needsHealing ? @"no-beneficial-ready-skill" : @"no-beneficial-ready-conversion";
        _fourRecoveryTrace=[trace copy];
        [_engine armFourRecovery:nullptr afterSearchFailure:NO]; return 0;
    }
    // One chosen attempt for this board, never a chain of random rerolls.
    NSDictionary *nativeAttempt=nil; NSString *nativeReason=nil;
    _fourRecoveryHealing=bestHeal>0;
    const PHOrbSkillResult result=_fourRecoveryHealing ?
        [_engine useFourHealing:best expected:&skillState frame:frame diagnostics:&nativeAttempt reason:&nativeReason] :
        [_engine useFourConversion:best expected:&skillState frame:frame diagnostics:&nativeAttempt reason:&nativeReason];
    if (reason) *reason=nativeReason;
    if (result==PHOrbSkillUnavailable && ![nativeAttempt[@"nativeCanUseCalled"] boolValue] &&
        ([nativeAttempt[@"reasonCode"] isEqual:@"enemy-not-clear"] || [nativeAttempt[@"reasonCode"] isEqual:@"enemy-timing-unavailable"])) {
        // No native attempt took place. The scheduler became pending between
        // selection and its final read. Keep the one attempt for the new board.
        [_engine armFourRecovery:nullptr afterSearchFailure:NO];
        _fourWaitBeforePlan=[nativeAttempt[@"reasonCode"] isEqual:@"enemy-not-clear"];
        trace[@"status"]=_fourWaitBeforePlan ? @"waiting-for-enemy" : @"enemy-timing-unavailable";
        _fourRecoveryTrace=[trace copy];
        return 0;
    }
    NSDictionary *selected=candidates[best];
    [trace addEntriesFromDictionary:@{@"status":result==PHOrbSkillStarted ? @"started" : result==PHOrbSkillUnavailable ? @"unavailable" : @"rejected",
        @"attemptID":@(++_fourRecoveryAttemptID),@"slot":@(best+1),@"catalog":@(skillState.fourSkills.members[best].catalogID),
        @"skill":@(skillState.fourSkills.members[best].activeSkill),
        @"projectedTier":selected[@"projectedTier"],@"benefitTier":selected[@"benefitTier"],
        @"projectedInventory":selected[@"projectedInventory"],@"wouldLoseHearts":selected[@"wouldLoseHearts"],
        @"role":selected[@"role"],@"extraRecord":selected[@"extraRecord"],
        @"purpose":_fourRecoveryHealing ? @"hp-recovery" : @"leader-conversion",
        @"projectedHPGain":selected[@"projectedHPGain"],@"healingBenefit":@(bestHeal),
        @"nativeAttempt":nativeAttempt ?: @{},@"reason":nativeReason ?: @""}];
    _fourRecoveryTrace=[trace copy];
    if (result!=PHOrbSkillStarted) {
        [_engine armFourRecovery:nullptr afterSearchFailure:NO];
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
    if ((!_fourPuzzle && ![self fourFallbackEnabled]) || ![@[@"insufficient-orbs",@"no-route",@"goals-unmet",@"total-combo-limit"] containsObject:status] ||
        !PHOrbCanPreview(&_live) || !PHOrbSameAutomation(&_preview,&_live)) return NO;
    NSString *tier=_goalPlan[@"teamTurnTier"];
    if (![tier isEqual:@"four-player"] && ![tier isEqual:@"four-attack"]) return NO;
    if (NSProcessInfo.processInfo.systemUptime>=_fourSolveDeadline-.03) return NO;
    const auto &e=_preview.assistRecovery;
    NSString *next=[tier isEqual:@"four-player"] && e.leaderAttackGoalsKnown && !e.leaderAttackUnavailable &&
        (e.leaderMinimumTotalCombo!=e.leaderAttackMinimumCombo ||
        ![PHOrbGoalsJSON(&e.leaderGoals) isEqual:PHOrbGoalsJSON(&e.leaderAttackGoals)]) ? @"four-attack" : @"four-combo";
    NSDictionary *fallback=@{@"tier":next,@"status":status,@"goals":goals ?: @[],@"signature":@(e.leaderSignature)};
    const bool retryConversion=[self fourSkillRecoveryEnabled] && (e.leaderMinimumTotalCombo || e.leaderAttackMinimumCombo);
    const bool deferredHeal=[self fourHPRecoveryEnabled] && [_fourRecoveryTrace[@"healingDeferredForHeartFour"] boolValue];
    if (_fourPuzzle && _fourRouteRecoveryAllowed && (retryConversion || deferredHeal) && !_fourInputSent && !_startSent &&
        !_ownedOrb && !_staged && !_releaseStaged && !_fourRecoveryPending && !_inputFault &&
        _live.multiplayer.remainingSeconds>=8 && PHFourWaitContext(_fourBoardOrigin,_live)) {
        _fourRouteRecovery=true;
        _fourRecoveryFailure=@{@"status":status,@"tier":tier,@"goals":goals ?: @[]};
        _fourRetryFallback=[self fourFallbackEnabled] ? fallback : @{@"tier":tier,@"status":status,@"goals":goals ?: @[],@"signature":@(e.leaderSignature)};
        _fourRetryBudgetLeft=std::max(0.0,_fourSolveDeadline-NSProcessInfo.processInfo.systemUptime);
        [self recordFourBoard:deferredHeal ? @"healing-review-requested" : @"combo-recovery-requested" state:&_live reason:status];
        [self requestFourBoardReview:&_live];
        _message=@"4P：隊長條件求路未達標，先檢查六格主動技";
        return YES;
    }
    if (![self fourFallbackEnabled]) return NO;
    [self beginSolveWithTeamFallback:fallback];
    return YES;
}
