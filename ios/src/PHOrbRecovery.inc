// Included by PHOrbPlanning.m. Uses only the captured, read-only snapshot.
NSDictionary *PHOrbDefaultRecovery(void) {
    return @{@"hpAtMost":@0, @"groups":@1, @"shape":@"match"};
}

BOOL PHOrbRecoveryValid(id settings) {
    if (![settings isKindOfClass:NSDictionary.class] ||
        ![[NSSet setWithArray:[settings allKeys]] isEqual:[NSSet setWithArray:@[@"hpAtMost", @"groups", @"shape"]]]) return NO;
    uint8_t hp = 0, groups = 0;
    return UnsignedNumber(settings[@"hpAtMost"], 100, &hp) &&
        UnsignedNumber(settings[@"groups"], 3, &groups) && groups >= 1 &&
        [settings[@"shape"] isKindOfClass:NSString.class] && [@[@"match", @"four"] containsObject:settings[@"shape"]];
}

NSString *PHOrbRecoveryDescription(NSDictionary *settings) {
    if (!PHOrbRecoveryValid(settings)) return @"低血心珠設定無效";
    if (![settings[@"hpAtMost"] unsignedIntegerValue]) return @"低血心珠：已關閉";
    return [NSString stringWithFormat:@"連續／智慧轉一次 HP ≤ %@%%：心珠%@ × %@ 組", settings[@"hpAtMost"],
        [settings[@"shape"] isEqual:@"four"] ? @"四顆直線" : @"至少三連", settings[@"groups"]];
}

static NSDictionary *RecoveryBlocked(NSMutableDictionary *plan, NSString *message) {
    plan[@"available"] = @NO; plan[@"message"] = message; plan[@"recoveryMessage"] = message;
    return [plan copy];
}

NSDictionary *PHOrbPlanWithRecovery(NSDictionary *plan, NSDictionary *settings, const PHOrbSnapshot *state, BOOL automatic) {
    // Standalone planning has no bound gesture or validated exchange budget.
    return PHOrbPlanWithRecoveryInventory(PHOrbPlanForRecoveryTurn(plan,settings,state,automatic),state,0);
}

NSDictionary *PHOrbPlanForRecoveryTurn(NSDictionary *plan, NSDictionary *settings, const PHOrbSnapshot *state, BOOL automatic) {
    NSMutableDictionary *result = [plan isKindOfClass:NSDictionary.class] ? [plan mutableCopy] : [NSMutableDictionary dictionary];
    result[@"recoveryActive"] = @NO; result[@"recoveryMessage"] = @"";
    [result removeObjectForKey:@"recoveryInventory"];
    [result removeObjectForKey:@"recoveryClauseMinimum"];
    if (![plan isKindOfClass:NSDictionary.class]) return RecoveryBlocked(result, @"原有盤面目標無法確認，已停止");
    if (!PHOrbRecoveryValid(settings)) return RecoveryBlocked(result, @"低血心珠設定無效，請重新儲存");
    PHOrbGoalSet base = {0};
    if (!PHOrbReadGoals(plan[@"goals"], &base)) return RecoveryBlocked(result, @"原有盤面目標無法確認，已停止");
    // Common turn planning already added conditional healing. Keep the saved
    // recipe as the editable source, while solving its assembled goals.
    result[@"baseGoals"] = plan[@"teamTurnOriginalGoals"] ?: PHOrbGoalsJSON(&base);
    result[@"goals"] = PHOrbGoalsJSON(&base);
    // Unsupported leader clauses remain blocking; recovery must not replace them.
    if (![plan[@"available"] boolValue]) return [result copy];
    unsigned hpLimit = [settings[@"hpAtMost"] unsignedIntValue];
    if (!hpLimit) return [result copy];
    if (!automatic) {
        result[@"recoveryMessage"] = @"低血心珠用於連續模式與智慧轉一次；本次嚴格求路未套用";
        return [result copy];
    }
    if (!state || !state->present || !state->valid || !state->automation.valid || state->multiplayerDisabled ||
        !PHOrbSmartPlanningMode(state))
        return RecoveryBlocked(result, @"無法確認低血心珠所需的本機戰鬥資料，已停止");
    const PHOrbAutomationState *player = &state->automation;
    if (!player->hpKnown || !player->maximumHP || !player->hp || player->hp > player->maximumHP)
        return RecoveryBlocked(result, @"低血心珠：目前 HP 或有效上限無法確認，已停止");
    if ((uint64_t)player->hp * 100 > (uint64_t)player->maximumHP * hpLimit) {
        result[@"recoveryMessage"] = [NSString stringWithFormat:@"本回合 HP %.1f%% 高於 %@%%，未增加心珠要求",
            100.0 * player->hp / player->maximumHP, settings[@"hpAtMost"]];
        return [result copy];
    }
    result[@"recoveryActive"] = @YES;
    if (!player->boardKnown || !PHOrbCanPreview(state))
        return RecoveryBlocked(result, @"低血心珠：盤面或操作條件尚未確認，已停止");
    const BOOL four = [settings[@"shape"] isEqual:@"four"];
    const uint8_t policyGroups = (uint8_t)[settings[@"groups"] unsignedIntValue];
    PHOrbGoal heart = {.kind = (uint8_t)(four ? PHOrbGoalFour : PHOrbGoalMatch), .colors = 32,
        .count = policyGroups, .length = (uint8_t)(four ? 0 : 3)};
    unsigned same = base.count;
    for (unsigned i = 0; i < base.count; ++i) {
        const PHOrbGoal *goal = &base.items[i];
        if (goal->colors != heart.colors) continue;
        // Prefer the exact clause even if an earlier match could be upgraded.
        // Replacing it would create two identical fours and lose the goals.
        if (goal->kind == heart.kind && goal->length == heart.length) { same = i; break; }
        // A stronger four may replace the added ordinary heart match only
        // when it covers every group and its minimum size. Conversely an
        // existing four already covers a no-stronger ordinary requirement.
        if (heart.kind == PHOrbGoalFour && goal->kind == PHOrbGoalMatch &&
            goal->length <= 4 && goal->count <= heart.count) same = i;
        if (heart.kind == PHOrbGoalMatch && goal->kind == PHOrbGoalFour &&
            goal->count >= heart.count) same = i;
    }
    if (same == base.count) {
        if (base.count == PHOrbMaxGoals) {
            result[@"teamTurnGoalLimit"] = @YES;
            return RecoveryBlocked(result, @"低血心珠與原有目標合共超過 6 項，請調整目標後再開始");
        }
        base.items[base.count++] = heart;
    } else {
        // The same matches may meet both requirements; retain the stronger count.
        if (heart.kind == PHOrbGoalMatch && base.items[same].kind == PHOrbGoalFour) heart = base.items[same];
        heart.count = MAX(heart.count, base.items[same].count); base.items[same] = heart;
    }
    result[@"goals"] = PHOrbGoalsJSON(&base);
    // A validated latent plan may clear blocked hearts before a later
    // existing-orb cascade. Inventory still applies and the solver must prove
    // the actual heart groups after that clear in every spinner phase.
    if ((state->board.unmatchableColors & 32u) && ![plan[@"unmatchableRecoveryActive"] boolValue])
        return RecoveryBlocked(result, @"低血心珠：心珠目前不可消，請先解除效果");
    if (heart.kind == PHOrbGoalFour && (state->board.minErase > 4 || state->board.minMatch > 4))
        return RecoveryBlocked(result, @"低血心珠：最少消珠限制無法達成獨立心四連");
    // Keep the policy threshold independent of stronger recipe shapes and
    // group counts. The solver still has to satisfy the full merged goals.
    const unsigned minimum = MAX(four ? 4 : 3, MAX(state->board.minErase,state->board.minMatch));
    result[@"recoveryClauseMinimum"] = @(policyGroups * minimum);
    result[@"message"] = PHOrbGoalsDescription(result[@"goals"]);
    result[@"recoveryMessage"] = [NSString stringWithFormat:@"本回合 HP %.1f%% ≤ %@%%，要求心珠%@ × %u 組",
        100.0 * player->hp / player->maximumHP, settings[@"hpAtMost"], heart.kind == PHOrbGoalFour ? @"四顆直線" : @"至少三連", heart.count];
    NSString *warning = @"心珠目標只核對消除，不估算回復量，也不保證能承受下一次攻擊。";
    result[@"warning"] = [plan[@"warning"] length] ? [plan[@"warning"] stringByAppendingFormat:@"\n%@", warning] : warning;
    return [result copy];
}

NSDictionary *PHOrbPlanWithRecoveryInventory(NSDictionary *plan, const PHOrbSnapshot *state, unsigned heartTakeLimit) {
    if (![plan[@"available"] boolValue] || ![plan[@"recoveryActive"] boolValue]) return plan;
    NSMutableDictionary *result = [plan mutableCopy];
    PHOrbGoalSet goals = {0};
    if (!PHOrbCanPreview(state) || !PHOrbReadGoals(plan[@"goals"],&goals))
        return RecoveryBlocked(result, @"低血心珠的盤面或目標無法確認，已停止");
    // First-wave bonus proof can turn a column that shares a larger group
    // into an isolated column. Use the same scope as the imminent L planner.
    goals.bonusFirstWave = [plan[@"enemyComboBonusFirstWave"] boolValue] || AssistRequiresFirstWave(plan);
    const PHOrbBoard *board = &state->board;
    unsigned hearts = 0, maximumHearts = 0;
    PHOrbColorCountRange(board,5,&hearts,&maximumHearts);
    const unsigned groupSize = MAX(3, MAX(board->minErase,board->minMatch));
    const unsigned minimum = PHOrbFixedGroupDemand(&goals,5,board->height,groupSize).orbs;
    const unsigned missing = minimum > hearts ? minimum - hearts : 0;
    // Only a shortage of the low-HP clause itself needs the new admission
    // path. Independent recipe shapes can still use the existing single take,
    // including on boards with a locked orb away from the exchange.
    const unsigned policyMinimum = [plan[@"recoveryClauseMinimum"] unsignedIntValue];
    if (!policyMinimum || minimum < policyMinimum)
        return RecoveryBlocked(result, @"合併目標未能保留低血心珠要求，已停止");
    const unsigned requiredTakes = hearts < policyMinimum ? missing : 0;
    // A sampled heart never authorizes a move. Repeated exchanges can supply
    // more hearts than the maximum visible in any single spinner phase.
    if (state->multiplayer.kind != PHOrbMultiplayerNone || [plan[@"unmatchableRecoveryActive"] boolValue] ||
        (board->unmatchableColors & 32u) || !(board->spinnerColors & 32u) || !(board->spinnerMask & ~board->tapeMask) ||
        (board->spinnerColors & ~63u) || PHOrbSpinnerVariants(board) < 2) heartTakeLimit = 0;
    heartTakeLimit = MIN(heartTakeLimit,(unsigned)PHOrbRouteMaxFishingExchanges);
    result[@"recoveryInventory"] = @{@"guaranteed":@(hearts), @"possible":@(maximumHearts), @"policyRequired":@(policyMinimum),
        @"required":@(minimum), @"missing":@(missing), @"requiredTakes":@(requiredTakes), @"takeLimit":@(heartTakeLimit)};
    if (requiredTakes > heartTakeLimit)
        return RecoveryBlocked(result, [NSString stringWithFormat:@"低血心珠不足，保底 %u 顆，合併目標需 %u 顆，缺 %u 顆，已停止", hearts, minimum, missing]);
    if (requiredTakes) result[@"recoveryMessage"] = [result[@"recoveryMessage"] stringByAppendingFormat:
        @"，保底 %u 顆，須從轉轉補至少 %u 顆心",hearts,requiredTakes];
    return [result copy];
}
