// Included by PHOrbPlanning.m. No native reads and no saved-profile mutation.
static NSDictionary *AssistBlocked(NSMutableDictionary *plan, NSString *code, NSString *message) {
    plan[@"available"] = @NO; plan[@"message"] = message; plan[@"assistRecoveryMessage"] = message;
    plan[@"assistRecoveryBlocker"] = code;
    return [plan copy];
}

static BOOL AddAssistL(PHOrbGoalSet *goals, unsigned color, unsigned count) {
    if (!count) return YES;
    for (unsigned i = 0; i < goals->count; ++i) {
        PHOrbGoal *goal = &goals->items[i];
        if (goal->kind == PHOrbGoalL && goal->colors == (1u << color)) {
            goal->count = (uint8_t)MAX(count, goal->count); return YES;
        }
    }
    if (goals->count == PHOrbMaxGoals) return NO;
    goals->items[goals->count++] = (PHOrbGoal){PHOrbGoalL, (uint8_t)(1u << color), (uint8_t)count, 0};
    return YES;
}

// Merge conjunctions without weakening explicit group counts.
static BOOL AssistMergeGoal(PHOrbGoalSet *goals, PHOrbGoal goal) {
    for (unsigned i = 0; i < goals->count; ++i) {
        PHOrbGoal *g = &goals->items[i];
        if (g->kind == goal.kind && g->colors == goal.colors && g->length == goal.length) {
            g->count = MAX(g->count,goal.count); return YES;
        }
    }
    if (goals->count == PHOrbMaxGoals) return NO;
    goals->items[goals->count++] = goal; return YES;
}

static BOOL AssistHasLeaderConditions(const PHOrbAssistRecoveryState *e) {
    return (e->leaderGoalsKnown || e->leaderGoalsPartial) && e->leaderSignature && PHOrbGoalsValid(&e->leaderGoals);
}

static BOOL AssistMergeLeaderGoal(PHOrbGoalSet *goals, PHOrbGoal required) {
    // A saved wood five already satisfies a leader's wood-or-dark five.
    // Keep the stricter recipe and leave the free slot for another condition.
    for (unsigned i=0; i<goals->count; ++i) {
        const PHOrbGoal g = goals->items[i];
        if (g.kind == required.kind && (g.colors & ~required.colors) == 0 && g.count >= required.count &&
            (g.kind == PHOrbGoalColors || (g.kind == PHOrbGoalMatch && g.length >= required.length))) return YES;
    }
    return AssistMergeGoal(goals,required);
}

NSDictionary *PHOrbPlanForAssistRecoveryTurn(NSDictionary *plan, const PHOrbSnapshot *state) {
    PHOrbGoalSet base = {0};
    if (![plan[@"available"] boolValue] || !PHOrbReadGoals(plan[@"goals"],&base) ||
        !state || !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy ||
        state->multiplayer.kind != PHOrbMultiplayerNone || state->identity.sourceMode != 0 ||
        !PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer) ||
        !state->assistRecovery.valid || !state->assistRecovery.turns || (state->assistRecovery.dungeonFlags & 8u) ||
        (state->board.minErase ?: 3) != 3 || state->board.minMatch > 5) return plan;
    const PHOrbAssistRecoveryState *evidence = &state->assistRecovery;
    // The common fallback already contains the current leader and latent
    // requirements. PHOrbPlanWithAssistRecovery still adds the required L.
    if ([plan[@"teamTurnTier"] isEqual:@"shield"] || [plan[@"teamTurnTier"] isEqual:@"leader-attack"] ||
        [plan[@"teamTurnTier"] isEqual:@"unshielded-attack"]) return plan;
    const BOOL hpKnown = state->automation.hpKnown && state->automation.hp &&
        state->automation.maximumHP && state->automation.hp <= state->automation.maximumHP;
    const BOOL injured = hpKnown && state->automation.hp < state->automation.maximumHP;
    const BOOL keep = [plan[@"assistRecoveryKeepGoals"] boolValue];
    // The assist-specific simplification also needs complete provider data.
    // Keep a mandatory latent four or a recipe the common planner retained.
    const BOOL teamPlanned = [plan[@"teamTurnActive"] boolValue];
    const BOOL requireLeaders = !keep && state->board.minMatch <= 3 && AssistHasLeaderConditions(evidence);
    if (requireLeaders && evidence->leaderGoalOverflow)
        return AssistBlocked([plan mutableCopy],@"leader-goal-limit",@"隊長技能的必要消法超過 6 項，已停止");
    const BOOL reduced = requireLeaders && evidence->leaderGoalsKnown && hpKnown && evidence->heartFourKnown && evidence->attackAwakeningsKnown &&
        ![plan[@"unmatchableRecoveryActive"] boolValue] && (!teamPlanned || [plan[@"teamTurnLeaderReduced"] boolValue]);
    PHOrbGoalSet goals = {0};
    for (unsigned i = 0; i < base.count; ++i) {
        PHOrbGoal g = base.items[i];
        // Ordinary output shapes may be relaxed once BOTH current leaders'
        // complete supported clauses are known. Preserve exact/pure-column,
        // square/cross, multigroup, color and Combo constraints as explicit
        // attack/healing requirements. Fixed steps retain every goal.
        if (reduced && g.count == 1 && (g.colors != 32 || g.kind == PHOrbGoalFour || g.kind == PHOrbGoalMatch) &&
            (g.kind == PHOrbGoalFour || g.kind == PHOrbGoalT || g.kind == PHOrbGoalRow ||
             g.kind == PHOrbGoalColumn || g.kind == PHOrbGoalL ||
             (g.kind == PHOrbGoalMatch && g.length == 3))) continue;
        goals.items[goals.count++] = g;
    }
    NSMutableDictionary *result = [plan mutableCopy];
    if (requireLeaders) for (unsigned i = 0; i < evidence->leaderGoals.count; ++i)
        if (!AssistMergeLeaderGoal(&goals,evidence->leaderGoals.items[i]))
            return AssistBlocked(result,@"leader-goal-limit",@"武裝回復與已確認的雙隊長條件超過 6 項，已停止");
    result[@"assistRecoveryOriginalGoals"] = plan[@"goals"];
    result[@"assistRecoveryLeaderRequired"] = @(requireLeaders && evidence->leaderGoals.count);
    result[@"assistRecoveryLeaderReduced"] = @(reduced);
    result[@"assistRecoveryLeaderGoals"] = PHOrbGoalsJSON(&evidence->leaderGoals);
    result[@"assistRecoveryHPDependent"] = @(hpKnown);
    result[@"assistRecoveryHeart"] = hpKnown ? (injured ? @"unchanged" : @"full-hp") : @"unknown-hp";
    if (hpKnown) {
        result[@"assistRecoveryHP"] = @(state->automation.hp);
        result[@"assistRecoveryMaximumHP"] = @(state->automation.maximumHP);
    }
    // Even an unknown leader uses HP-aware healing additively. An unknown
    // awakening read never authorizes removing an existing heart four.
    if (injured && ![plan[@"assistRecoveryHeartPolicy"] isEqual:@"keep"]) {
        const BOOL four = evidence->heartFourProviders && state->board.minMatch <= 4 &&
            ![plan[@"assistRecoveryHeartPolicy"] isEqual:@"match"];
        const unsigned heartLength = MAX(3u,state->board.minMatch);
        PHOrbGoal heart = {(uint8_t)(four ? PHOrbGoalFour : PHOrbGoalMatch),32,1,(uint8_t)(four ? 0 : heartLength)};
        BOOL covered = NO;
        for (unsigned i = 0; i < goals.count; ++i) {
            const PHOrbGoal g = goals.items[i];
            if (g.colors != 32) continue;
            covered |= four ? g.kind == PHOrbGoalFour :
                (g.kind == PHOrbGoalFour || g.kind == PHOrbGoalL || g.kind == PHOrbGoalCross ||
                 g.kind == PHOrbGoalT || g.kind == PHOrbGoalSquare || g.kind == PHOrbGoalRow ||
                 g.kind == PHOrbGoalColumn || g.kind == PHOrbGoalPureColumn ||
                 (g.kind == PHOrbGoalMatch && g.length >= 3) || (g.kind == PHOrbGoalExact && g.length >= 3));
        }
        if (!covered && !AssistMergeGoal(&goals,heart))
            return AssistBlocked(result,@"healing-goal-limit",@"武裝回復的回血目標與必要條件超過 6 項，已停止");
        result[@"assistRecoveryHeart"] = four ? @"four" : @"match";
    }
    // Any current eligible attribute may supply the L. Do not replace a
    // leader/stage L with an OR that could fail that original clause.
    unsigned colors = 0; BOOL existingL = NO;
    for (unsigned i = 0; i < goals.count; ++i) existingL |= goals.items[i].kind == PHOrbGoalL;
    for (unsigned c = 0; c < 5; ++c)
        if (!(state->board.unmatchableColors & (1u << c)) && evidence->providers[c] &&
            !(evidence->providers[c] & ~63u) && evidence->perColor[c] >= PHOrbAssistRecoveryTargetTurns(evidence)) colors |= 1u << c;
    if (reduced && colors && !existingL && goals.count < PHOrbMaxGoals)
        goals.items[goals.count++] = (PHOrbGoal){PHOrbGoalL,(uint8_t)colors,1,0};
    result[@"goals"] = PHOrbGoalsJSON(&goals);
    result[@"message"] = PHOrbGoalsDescription(result[@"goals"]);
    NSString *warning = reduced ? @"武裝回復回合依當前雙隊長條件安排 L 與回血，解除後恢復原目標。" :
        @"武裝回復保留原有條件，HP 已知且受傷時追加可用回血形狀。";
    result[@"warning"] = [plan[@"warning"] length] ? [plan[@"warning"] stringByAppendingFormat:@"\n%@",warning] : warning;
    return [result copy];
}

NSDictionary *PHOrbPlanWithAssistRecovery(NSDictionary *plan, BOOL enabled, const PHOrbSnapshot *state, BOOL automatic) {
    if (![plan isKindOfClass:NSDictionary.class]) plan = @{};
    NSMutableDictionary *result = [plan mutableCopy];
    result[@"assistRecoveryActive"] = @NO; result[@"assistRecoveryMessage"] = @"";
    result[@"assistRecoveryCandidates"] = @[];
    result[@"assistRecoveryInventory"] = @[]; result[@"assistRecoveryBlocker"] = @"";
    if (!enabled) return [result copy];
    if (!automatic) {
        result[@"assistRecoveryMessage"] = @"武裝回復 L 僅用於單人連續模式"; return [result copy];
    }
    PHOrbGoalSet base = {0};
    if (![plan[@"available"] boolValue] || !PHOrbReadGoals(plan[@"goals"], &base))
        return AssistBlocked(result, @"base-plan-unavailable", plan[@"message"] ?: @"原有目標無法確認，未加入武裝回復 L");
    result[@"assistRecoveryBaseGoals"] = PHOrbGoalsJSON(&base);
    if (!state || !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy ||
        state->multiplayer.kind != PHOrbMultiplayerNone || state->identity.sourceMode != 0 ||
        !PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer) || !state->assistRecovery.valid)
        return AssistBlocked(result, @"state-unavailable", @"武裝回復 L：目前單人狀態或機制資料未確認，已停止");
    const PHOrbAssistRecoveryState *evidence = &state->assistRecovery;
    const unsigned targetTurns = PHOrbAssistRecoveryTargetTurns(evidence);
    result[@"assistVoidTurns"] = @(evidence->turns);
    result[@"assistRecoveryTargetTurns"] = @(targetTurns);
    result[@"assistRecoveryNaturalTick"] = @(evidence->turns - targetTurns);
    if (!evidence->turns) {
        result[@"assistRecoveryMessage"] = @"目前沒有武裝無效，使用原有目標"; return [result copy];
    }
    result[@"assistRecoveryActive"] = @YES;
    if ([plan[@"unmatchableRecoveryActive"] boolValue])
        return AssistBlocked(result, @"simultaneous-unmatchable-recovery",
            @"武裝無效與不可消的同回合潛覺回復尚未支援，已停止；請先使用對應技能或手動處理");
    if (evidence->dungeonFlags & 8u)
        return AssistBlocked(result, @"assist-prohibited", @"關卡禁止武裝，不能以 L 回復；已停止");
    if ((state->board.minErase ?: 3) > 3 || state->board.minMatch > 5)
        return AssistBlocked(result, @"incompatible-match-rule", @"目前最少消珠規則無法形成有效 L，已停止");
    // Enumerate all five-color allocations, bounded by the board inventory
    // (at most 8 L groups on 7x6). Exact shapes retain their own minimum demand.
    unsigned capacity[5] = {0}, existing[5] = {0}, usable = 0;
    NSMutableArray *inventory = [NSMutableArray array];
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        unsigned minimum = 0, maximum = 0;
        PHOrbColorCountRange(&state->board, color, &minimum, &maximum);
        unsigned baseL = 0;
        for (unsigned i = 0; i < base.count; ++i)
            if (base.items[i].kind == PHOrbGoalL && base.items[i].colors == (1u << color)) baseL = base.items[i].count;
        const unsigned required = PHOrbRequiredShapeOrbs(&base, color), reserved = required - 5u * baseL;
        const unsigned perL = color < 5 ? evidence->perColor[color] : 0;
        const BOOL eligible = perL && !(state->board.unmatchableColors & (1u << color));
        if (eligible) {
            usable |= 1u << color; existing[color] = baseL;
            capacity[color] = minimum >= reserved ? (minimum - reserved) / 5u : 0;
        }
        [inventory addObject:@{@"color":@(color), @"guaranteed":@(minimum), @"possible":@(maximum),
            @"baseShapeOrbs":@(required), @"reservedWithoutL":@(reserved), @"existingL":@(baseL),
            @"eligible":@(eligible), @"turnsPerL":@(perL), @"lCapacity":@(eligible ? capacity[color] : 0)}];
    }
    result[@"assistRecoveryInventory"] = [inventory copy];
    unsigned minimumTurns = 0;
    const unsigned covered = PHOrbCoveredRecoveryL(&state->board, &base, evidence, &minimumTurns);
    if (covered && PHOrbShapeInventoryAvailable(&state->board, &base)) {
        for (unsigned color = 0; color < 5; ++color) if ((covered & (1u << color)) && capacity[color]) {
            result[@"assistRecoveryCandidates"] = @[@{@"goals":result[@"assistRecoveryBaseGoals"], @"coveredLColors":@(covered),
                @"predictedTurns":@(minimumTurns), @"groups":@1, @"addedGroups":@0}];
            result[@"assistRecoveryMessage"] = [NSString stringWithFormat:@"原定 L 的任一顏色均可回復至少 %u 回合，共用一次搜尋", minimumTurns];
            if (targetTurns < evidence->turns) result[@"assistRecoveryMessage"] =
                [result[@"assistRecoveryMessage"] stringByAppendingString:@"；另計正常回合扣減 1，下一穩定回合須實讀為 0"];
            return [result copy];
        }
    }
    if (!usable) return AssistBlocked(result, @"no-eligible-l", evidence->unknownMembers ?
        @"武裝回復 L：潛覺、有效 L 或屬性資料不完整，已停止" :
        @"目前沒有可消的有效武裝回復 L；請先解綁／封覺醒／禁消或手動處理");
    NSMutableArray *candidates = [NSMutableArray array];
    BOOL goalLimit = NO;
    for (unsigned a = existing[0]; a <= capacity[0]; ++a) for (unsigned b = existing[1]; b <= capacity[1]; ++b)
    for (unsigned c = existing[2]; c <= capacity[2]; ++c) for (unsigned d = existing[3]; d <= capacity[3]; ++d)
    for (unsigned e = existing[4]; e <= capacity[4]; ++e) {
        const unsigned counts[5] = {a,b,c,d,e};
        unsigned amount = 0, groups = 0, added = 0, providerMask = 0;
        for (unsigned color = 0; color < 5; ++color) {
            amount += evidence->perColor[color] * counts[color]; groups += counts[color];
            added += counts[color] > existing[color] ? counts[color] - existing[color] : 0;
            if (counts[color]) providerMask |= evidence->providers[color];
        }
        if (amount < targetTurns || groups * 5 > state->board.width * state->board.height) continue;
        // Keep only minimal allocations; existing goals may already satisfy
        // one of the colors. Nonminimal allocations cannot improve feasibility.
        BOOL minimal = YES;
        for (unsigned color = 0; color < 5; ++color)
            if (counts[color] > existing[color] && amount - evidence->perColor[color] >= targetTurns) minimal = NO;
        if (!minimal) continue;
        PHOrbGoalSet goals = base; BOOL fits = YES;
        for (unsigned color = 0; color < 5; ++color) fits &= AddAssistL(&goals, color, counts[color]);
        if (!fits) { goalLimit = YES; continue; }
        if (!PHOrbShapeInventoryAvailable(&state->board, &goals)) continue;
        [candidates addObject:@{@"goals":PHOrbGoalsJSON(&goals), @"counts":@[@(a),@(b),@(c),@(d),@(e)],
            @"predictedTurns":@(amount), @"groups":@(groups), @"addedGroups":@(added), @"providers":@(providerMask)}];
    }
    if (!candidates.count) {
        if (goalLimit) return AssistBlocked(result, @"goal-limit",
            @"武裝回復 L 與原有目標超過 6 項，未刪除原有條件；請調整策略");
        NSMutableArray *details = [NSMutableArray array];
        const BOOL singleColor = !(usable & (usable - 1));
        for (NSDictionary *entry in inventory) {
            const unsigned color = [entry[@"color"] unsignedIntValue];
            const unsigned minimum = [entry[@"guaranteed"] unsignedIntValue];
            const unsigned required = [entry[@"baseShapeOrbs"] unsignedIntValue];
            NSString *name = PHOrbColorTitle(1u << color);
            if (singleColor && (usable & (1u << color))) {
                const unsigned groups = MAX(existing[color], (targetTurns + evidence->perColor[color] - 1u) / evidence->perColor[color]);
                const unsigned needed = [entry[@"reservedWithoutL"] unsignedIntValue] + 5u * groups;
                [details addObject:[NSString stringWithFormat:@"%@珠保證 %u 顆；原有獨立形狀與 %u 組 %@ L 合計至少需 %u 顆",
                    name, minimum, groups, name, needed]];
            } else {
                if (required > minimum) [details addObject:[NSString stringWithFormat:
                    @"%@珠保證 %u 顆，原有獨立形狀至少需 %u 顆", name, minimum, required]];
                if (usable & (1u << color)) [details addObject:[NSString stringWithFormat:
                    @"%@珠保證 %u 顆；保留原目標後按珠數最多 %u 組 L，每組回復 %u 回合",
                    name, minimum, capacity[color], evidence->perColor[color]]];
            }
        }
        NSString *message = [NSString stringWithFormat:
            @"珠數不足以同時完成原有目標及足量武裝回復 L（剩 %u 回合）；%@。請補珠或手動處理",
            evidence->turns, [details componentsJoinedByString:@"；"]];
        if (PHOrbSpinnerVariants(&state->board) > 1) message = [message stringByAppendingString:
            @"。此回復 L 規劃只計固定珠，尚未嘗試從轉轉補珠，不代表手動撈珠無解。"];
        return AssistBlocked(result, @"insufficient-inventory", message);
    }
    [candidates sortUsingComparator:^NSComparisonResult(NSDictionary *a, NSDictionary *b) {
        for (NSString *key in @[@"addedGroups", @"groups", @"predictedTurns"])
            if (![a[key] isEqual:b[key]]) return [a[key] compare:b[key]];
        for (unsigned color = 0; color < 5; ++color)
            if (![a[@"counts"][color] isEqual:b[@"counts"][color]]) return [a[@"counts"][color] compare:b[@"counts"][color]];
        return NSOrderedSame;
    }];
    // Search a bounded selection, sharing one original deadline. Not finding
    // a route among these is explicitly not a proof that all choices fail.
    if (candidates.count > 12) [candidates removeObjectsInRange:NSMakeRange(12, candidates.count - 12)];
    result[@"assistRecoveryCandidates"] = [candidates copy];
    result[@"goals"] = candidates[0][@"goals"];
    result[@"assistRecoveryMessage"] = [NSString stringWithFormat:
        @"武裝無效剩 %u 回合：保留原目標並安排足量 L；轉珠後重新讀取確認", evidence->turns];
    if (targetTurns < evidence->turns) result[@"assistRecoveryMessage"] =
        [result[@"assistRecoveryMessage"] stringByAppendingString:@"；已另計正常回合扣減 1，未算入 L 回復量"];
    result[@"message"] = PHOrbGoalsDescription(result[@"goals"]);
    return [result copy];
}
