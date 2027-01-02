// Included by PHOrbPlanning.m. No native reads and no saved-profile mutation.
static NSDictionary *AssistBlocked(NSMutableDictionary *plan, NSString *code, NSString *message) {
    plan[@"available"] = @NO; plan[@"message"] = message; plan[@"assistRecoveryMessage"] = message;
    plan[@"assistRecoveryBlocker"] = code;
    return [plan copy];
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
        if ((g.colors & ~required.colors) || g.count < required.count) continue;
        // Two independent columns are two groups. One column cannot also
        // prove the second group. Keep first-wave healing proofs separate.
        if (g.kind == PHOrbGoalPureColumn && g.colors < 32 && required.kind == PHOrbGoalMatch && required.length == 3) return YES;
        if (g.kind == required.kind &&
            (g.kind == PHOrbGoalColors || (g.kind == PHOrbGoalMatch && g.length >= required.length))) return YES;
    }
    return AssistMergeGoal(goals,required);
}

// Called only when an injured team's healing goal is not already covered.
// Upgrade a single compatible heart group in place to leave room for Combo/L.
static BOOL AssistAddHealingGoal(PHOrbGoalSet *goals, PHOrbGoal heart) {
    if (heart.kind == PHOrbGoalFour) {
        for (unsigned i = 0; i < goals->count; ++i) {
            PHOrbGoal *g = &goals->items[i];
            if (g->kind == PHOrbGoalMatch && g->colors == 32 && g->length <= 4 && g->count == 1) {
                *g = heart;
                return YES;
            }
        }
    }
    return AssistMergeGoal(goals,heart);
}

static BOOL AssistColumnCovered(PHOrbGoal goal, const PHOrbGoalSet *recipe, const PHOrbGoalSet *leaders) {
    if (goal.kind != PHOrbGoalColumn && goal.kind != PHOrbGoalPureColumn) return NO;
    // Disjoint color masks guarantee distinct groups. For example, fire and
    // wood columns jointly cover two attack-color columns, but fire and
    // fire-or-wood could refer to the very same group.
    unsigned guaranteed[1u << PHOrbBasicTypes] = {0};
    const PHOrbGoalSet *sets[] = {recipe, leaders};
    for (unsigned s = 0; s < 2; ++s) for (unsigned i = 0; i < sets[s]->count; ++i) {
        const PHOrbGoal other = sets[s]->items[i];
        if (other.kind != PHOrbGoalPureColumn && other.kind != goal.kind) continue;
        if (other.colors & ~goal.colors) continue;
        // Identical clauses merge by maximum count in AssistMergeGoal.
        if (other.kind == goal.kind && other.colors == goal.colors) continue;
        for (unsigned mask = 0; mask <= goal.colors; ++mask) {
            if (mask & other.colors) continue;
            const unsigned count = guaranteed[mask] + other.count;
            if (count >= goal.count) return YES;
            guaranteed[mask | other.colors] = MAX(guaranteed[mask | other.colors], count);
        }
    }
    return NO;
}

static BOOL AssistTryMergeLeaderGoals(PHOrbGoalSet *recipe, const PHOrbGoalSet *leaders, BOOL packTriples) {
    PHOrbGoalSet merged = *recipe;
    merged.count = 0;
    BOOL ordinary = NO, pure = NO;
    unsigned colors = 0;
    const PHOrbGoalSet *sets[] = {recipe, leaders};
    for (unsigned s = 0; s < 2; ++s) for (unsigned i = 0; i < sets[s]->count; ++i) {
        const PHOrbGoal g = sets[s]->items[i];
        if (AssistColumnCovered(g,recipe,leaders)) continue;
        ordinary |= g.kind == PHOrbGoalColumn;
        pure |= g.kind == PHOrbGoalPureColumn;
        // Keep hearts separate for the first-wave healing contract.
        if (packTriples && g.kind == PHOrbGoalMatch && g.length == 3 && g.count == 1 &&
            g.colors < 32 && !(g.colors & (g.colors - 1u))) {
            colors |= g.colors;
            continue;
        }
        if (s == 0) merged.items[merged.count++] = g;
        else if (!AssistMergeLeaderGoal(&merged,g)) return NO;
    }
    if (packTriples) {
        const unsigned count = (unsigned)__builtin_popcount(colors);
        if (!ordinary || !pure || count < 2) return NO;
        if (!AssistMergeGoal(&merged,(PHOrbGoal){PHOrbGoalColors,(uint8_t)colors,(uint8_t)count,0})) return NO;
    }
    *recipe = merged;
    return YES;
}

// At the six-goal limit, pack equivalent triples for mixed-column plans so a
// subsequent healing, Combo or recovery requirement can still fit this turn.
static BOOL AssistMergeLeaderGoals(PHOrbGoalSet *recipe, const PHOrbGoalSet *leaders) {
    if (!PHOrbGoalsValid(leaders)) return NO;
    PHOrbGoalSet merged = *recipe;
    const BOOL fits = AssistTryMergeLeaderGoals(&merged, leaders, NO);
    if ((!fits || merged.count == PHOrbMaxGoals) && AssistTryMergeLeaderGoals(recipe, leaders, YES)) return YES;
    if (fits) *recipe = merged;
    return fits;
}

// Try an RCV-only trigger after the required shapes and healing have fit.
// One pure light column plus two light groups needs height + 3 orbs, not
// two full columns. Do not give up the heart four to chase a missing group.
static void AssistPreferLeaderRecovery(PHOrbGoalSet *goals, const PHOrbSnapshot *state) {
    const PHOrbGoalSet *extra = &state->assistRecovery.leaderRecoveryGoals;
    if (!extra->count || !state->assistRecovery.leaderGoalsKnown) return;
    PHOrbGoalSet trial = *goals;
    if (!AssistMergeLeaderGoals(&trial,extra)) return;
    // Total Combo is resolved after this step, once its bonus proof is known.
    if (trial.count == PHOrbMaxGoals && state->assistRecovery.leaderMinimumTotalCombo) {
        BOOL hasCombo = NO;
        for (unsigned i = 0; i < trial.count; ++i) hasCombo |= trial.items[i].kind == PHOrbGoalCombo;
        if (!hasCombo) return;
    }
    for (unsigned i = 0; i < extra->count; ++i) {
        const PHOrbGoal g = extra->items[i];
        if (g.kind != PHOrbGoalMatch || (g.colors & (g.colors - 1u)) || (g.colors & state->board.unmatchableColors)) return;
        const unsigned color = (unsigned)__builtin_ctz(g.colors);
        unsigned guaranteed = 0, possible = 0;
        PHOrbColorCountRange(&state->board,color,&guaranteed,&possible);
        if (PHOrbFixedGroupDemand(&trial,color,state->board.height,3).orbs > guaranteed) return;
    }
    *goals = trial;
}

static BOOL AssistEligibleColor(const PHOrbSnapshot *state, unsigned color) {
    const PHOrbAssistRecoveryState *evidence = &state->assistRecovery;
    return color < 5 && evidence->perColor[color] && evidence->providers[color] &&
        !(evidence->providers[color] & ~63u) && !(state->board.unmatchableColors & (1u << color));
}

// A weaker color may help reach full recovery. It cannot do so if even
// its best phase and every possible take leave it short of one L. Exclude
// such colors before proving mandatory leader and badge Combo bonuses.
static unsigned AssistRecoveryColors(const PHOrbSnapshot *state, const PHOrbGoalSet *goals) {
    const PHOrbBoard *board = &state->board;
    const unsigned floor = PHOrbAssistRecoveryTargetTurns(&state->assistRecovery);
    unsigned colors = 0;
    for (unsigned c = 0; c < 5; ++c) {
        if (!AssistEligibleColor(state,c)) continue;
        if (state->assistRecovery.perColor[c] < floor) {
            PHOrbGoalSet trial = *goals;
            if (!PHOrbSetAssistL(&trial,1u << c,1)) continue;
            unsigned guaranteed = 0, possible = 0;
            PHOrbColorCountRange(board,c,&guaranteed,&possible);
            if ((board->spinnerColors & (1u << c)) && (board->spinnerMask & ~board->tapeMask) &&
                PHOrbSpinnerVariants(board) > 1) possible += PHOrbRouteMaxFishingExchanges;
            if (PHOrbFixedGroupDemand(&trial,c,board->height,3).orbs > possible) continue;
        }
        colors |= 1u << c;
    }
    return colors;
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
    if (requireLeaders && !AssistMergeLeaderGoals(&goals,&evidence->leaderGoals))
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
    const BOOL addHealing = injured && ![plan[@"assistRecoveryHeartPolicy"] isEqual:@"keep"];
    if (addHealing) {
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
        if (!covered && !AssistAddHealingGoal(&goals,heart))
            return AssistBlocked(result,@"healing-goal-limit",@"武裝回復的回血目標與必要條件超過 6 項，已停止");
        result[@"assistRecoveryHeart"] = four ? @"four" : @"match";
    }
    // Reserve the L slot before optional RCV. Preserve any required leader L.
    BOOL hasL = NO;
    for (unsigned i = 0; i < goals.count; ++i) hasL |= goals.items[i].kind == PHOrbGoalL;
    if (reduced && !hasL && goals.count < PHOrbMaxGoals)
        hasL = PHOrbSetAssistL(&goals,AssistRecoveryColors(state,&goals),1);
    if (addHealing && requireLeaders) {
        PHOrbGoalSet trial = goals;
        AssistPreferLeaderRecovery(&trial,state);
        // A multi-group recovery may still need its first L slot.
        if (hasL || trial.count < PHOrbMaxGoals) goals = trial;
    }
    result[@"goals"] = PHOrbGoalsJSON(&goals);
    result[@"message"] = PHOrbGoalsDescription(result[@"goals"]);
    NSString *warning = reduced ? @"武裝回復回合依當前雙隊長條件安排 L 與回血，解除後恢復原目標。" :
        @"武裝回復保留原有條件，HP 已知且受傷時追加可用回血形狀。";
    result[@"warning"] = [plan[@"warning"] length] ? [plan[@"warning"] stringByAppendingFormat:@"\n%@",warning] : warning;
    return [result copy];
}

// The mix of L colors may change with the shared spinner phase.
static BOOL AssistCoveredLAvailable(const PHOrbBoard *board, const PHOrbSharedL *shared, const PHOrbGoalSet *goals) {
    const unsigned variants = PHOrbSpinnerVariants(board);
    for (unsigned phase = 0; phase < variants; ++phase) {
        unsigned counts[PHOrbTypes] = {0};
        for (unsigned cell = 0; cell < board->width * board->height; ++cell)
            ++counts[PHOrbSpinnerType(board, cell, phase)];
        if (!PHOrbSharedLSupplied(shared,counts,goals)) return NO;
    }
    return YES;
}

static BOOL AssistRequiresFirstWave(NSDictionary *plan) {
    return [plan[@"assistRecoveryLeaderReduced"] boolValue] || [plan[@"assistRecoveryLeaderRequired"] boolValue];
}

NSMutableDictionary *PHOrbAssistRecoveryChoice(const PHOrbGoalSet *goals, const PHOrbSharedL *shared,
    const PHOrbAssistRecoveryState *recovery, unsigned predictedTurns, unsigned providers) {
    NSMutableDictionary *choice = [@{@"goals":PHOrbGoalsJSON(goals), @"predictedTurns":@(predictedTurns)} mutableCopy];
    if (shared->colors) {
        PHOrbGoal goal = goals->items[shared->index];
        choice[@"coveredLColors"] = @(goal.colors);
        choice[@"sharedGroups"] = @(goal.count);
    }
    // The allocator stores alternatives in the first color's slot. Only a
    // single-color goal guarantees that color in every release phase.
    if (providers) {
        unsigned counts[5] = {0};
        for (unsigned i = 0; i < goals->count; ++i) {
            PHOrbGoal goal = goals->items[i];
            if (goal.kind != PHOrbGoalL) continue;
            for (unsigned c = 0; c < 5; ++c)
                if (goal.colors == (1u << c) && recovery->perColor[c]) counts[c] = goal.count;
        }
        choice[@"counts"] = @[@(counts[0]),@(counts[1]),@(counts[2]),@(counts[3]),@(counts[4])];
        choice[@"providers"] = @(providers);
    }
    return choice;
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
    // Apply the same column scope to inventory, allocation and final replay.
    if (AssistRequiresFirstWave(plan)) result[@"enemyComboBonusFirstWave"] = @YES;
    PHOrbGoalSet base = {0};
    if (![plan[@"available"] boolValue] || !PHOrbReadGoals(plan[@"goals"], &base))
        return AssistBlocked(result, @"base-plan-unavailable", plan[@"message"] ?: @"原有目標無法確認，未加入武裝回復 L");
    base.bonusFirstWave = [result[@"enemyComboBonusFirstWave"] boolValue];
    result[@"assistRecoveryBaseGoals"] = PHOrbGoalsJSON(&base);
    if (!state || !PHOrbCanPreview(state) || !state->automation.valid || state->automation.busy ||
        state->multiplayer.kind != PHOrbMultiplayerNone || state->identity.sourceMode != 0 ||
        !PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer) || !state->assistRecovery.valid)
        return AssistBlocked(result, @"state-unavailable", @"武裝回復 L：目前單人狀態或機制資料未確認，已停止");
    const PHOrbAssistRecoveryState *evidence = &state->assistRecovery;
    const unsigned targetTurns = PHOrbAssistRecoveryTargetTurns(evidence);
    result[@"assistVoidTurns"] = @(evidence->turns);
    result[@"assistRecoveryTargetTurns"] = @(evidence->turns);
    result[@"assistRecoveryNaturalTick"] = @0;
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
    if (PHOrbRowColumnConflict(&base) < PHOrbMaxGoals)
        return AssistBlocked(result, @"row-column-conflict", @"整橫排與整直行必定交叉，這組條件無法共用同一消除群組。");
    // Enumerate all five-color allocations, bounded by the board inventory
    // (at most 8 L groups on 7x6). Exact shapes retain their own minimum demand.
    unsigned capacity[5] = {0}, existing[5] = {0}, usable = 0;
    const PHOrbSharedL shared = PHOrbSharedRecoveryL(&state->board,&base,evidence);
    const unsigned groupMinimum = MAX(3u, state->board.minMatch);
    NSMutableArray *inventory = [NSMutableArray array];
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        unsigned minimum = 0, maximum = 0;
        PHOrbColorCountRange(&state->board, color, &minimum, &maximum);
        unsigned baseL = 0;
        for (unsigned i = 0; i < base.count; ++i)
            if (base.items[i].kind == PHOrbGoalL && base.items[i].colors == (1u << color)) baseL = base.items[i].count;
        const PHOrbGroupDemand demand = PHOrbFixedGroupDemand(&base, color, state->board.height, groupMinimum);
        const unsigned reserved = demand.shapeOrbs - 5u * baseL;
        const unsigned perL = color < 5 ? evidence->perColor[color] : 0;
        const BOOL eligible = AssistEligibleColor(state,color);
        if (eligible) {
            usable |= 1u << color; existing[color] = baseL;
            capacity[color] = minimum >= reserved ? (minimum - reserved) / 5u : 0;
            // A new L can cover an exact five or a shorter minimum link.
            // Leave slot overflow to the allocation check below.
            while (capacity[color] > baseL) {
                PHOrbGoalSet trial = base;
                if (shared.colors & (1u << color))
                    trial.items[shared.index] = (PHOrbGoal){PHOrbGoalL,(uint8_t)(1u << color),(uint8_t)capacity[color],0};
                else if (!PHOrbSetAssistL(&trial, 1u << color, capacity[color])) break;
                if (PHOrbFixedGroupDemand(&trial, color, state->board.height, groupMinimum).orbs <= minimum) break;
                --capacity[color];
            }
        }
        [inventory addObject:@{@"color":@(color), @"guaranteed":@(minimum), @"possible":@(maximum),
            @"baseShapeOrbs":@(demand.shapeOrbs), @"reservedWithoutL":@(reserved), @"existingL":@(baseL),
            @"eligible":@(eligible), @"turnsPerL":@(perL), @"lCapacity":@(eligible ? capacity[color] : 0)}];
    }
    result[@"assistRecoveryInventory"] = [inventory copy];
    if (!usable) return AssistBlocked(result, @"no-eligible-l", evidence->unknownMembers ?
        @"武裝回復 L：潛覺、有效 L 或屬性資料不完整，已停止" :
        @"目前沒有可消的有效武裝回復 L；請先解綁／封覺醒／禁消或手動處理");
    // The strongest colors always remain in the shared goal. Only weaker
    // colors and providers outside that goal need separate allocations.
    for (unsigned c = 0; c < 5; ++c) capacity[c] = PHOrbNamedLCapacity(&shared,c,capacity[c]);
    const BOOL singleL = [plan[@"assistRecoveryLOnly"] boolValue];
    NSMutableArray *candidates = [NSMutableArray array];
    BOOL goalLimit = NO, missingOrbs = NO;
    NSUInteger fullCount = 0;
    for (unsigned a = existing[0]; a <= capacity[0]; ++a) for (unsigned b = existing[1]; b <= capacity[1]; ++b)
    for (unsigned c = existing[2]; c <= capacity[2]; ++c) for (unsigned d = existing[3]; d <= capacity[3]; ++d)
    for (unsigned e = existing[4]; e <= capacity[4]; ++e) for (unsigned extra = 0; extra <= shared.maxExtra; ++extra)
    for (unsigned target = targetTurns; target <= evidence->turns; ++target) {
        const uint8_t counts[5] = {(uint8_t)a,(uint8_t)b,(uint8_t)c,(uint8_t)d,(uint8_t)e};
        PHOrbAssistLAllocation allocation;
        if (!PHOrbAllocateAssistL(&state->board,&base,evidence,&shared,existing,counts,extra,target,true,&allocation)) {
            goalLimit |= allocation.goalLimit; continue;
        }
        if (singleL && !PHOrbCanShareSingleL(&allocation.goals)) continue;
        if (!PHOrbShapeInventoryAvailable(&state->board, &allocation.goals) ||
            (allocation.sharedGroups && !AssistCoveredLAvailable(&state->board,&shared,&allocation.goals))) {
            missingOrbs = YES; continue;
        }
        if (allocation.predictedTurns >= evidence->turns) ++fullCount;
        NSMutableDictionary *candidate = PHOrbAssistRecoveryChoice(&allocation.goals,&shared,evidence,
            allocation.predictedTurns,allocation.providers);
        candidate[@"groups"] = @(allocation.groups);
        candidate[@"addedGroups"] = @(allocation.addedGroups);
        [candidates addObject:[candidate copy]];
    }
    if (!candidates.count) {
        if (goalLimit && !missingOrbs) return AssistBlocked(result, @"goal-limit",
            @"武裝回復 L 與原有目標超過 6 項，未刪除原有條件；請調整策略");
        NSMutableArray *details = [NSMutableArray array];
        const BOOL singleColor = !(usable & (usable - 1));
        for (NSDictionary *entry in inventory) {
            const unsigned color = [entry[@"color"] unsignedIntValue];
            const unsigned minimum = [entry[@"guaranteed"] unsignedIntValue];
            NSString *name = PHOrbColorTitle(1u << color);
            if (singleColor && (usable & (1u << color))) {
                const unsigned groups = MAX(existing[color], (targetTurns + evidence->perColor[color] - 1u) / evidence->perColor[color]);
                PHOrbGoalSet trial = base;
                unsigned needed = [entry[@"reservedWithoutL"] unsignedIntValue] + 5u * groups;
                if (PHOrbSetAssistL(&trial, 1u << color, groups))
                    needed = PHOrbFixedGroupDemand(&trial, color, state->board.height, groupMinimum).orbs;
                [details addObject:[NSString stringWithFormat:@"%@珠保證 %u 顆，原有條件與 %u 組 %@ L 合計至少需 %u 顆",
                    name, minimum, groups, name, needed]];
            } else {
                const unsigned required = PHOrbFixedGroupDemand(&base, color, state->board.height, groupMinimum).orbs;
                if (required > minimum) [details addObject:[NSString stringWithFormat:
                    @"%@珠保證 %u 顆，原有條件至少需 %u 顆", name, minimum, required]];
                if (usable & (1u << color)) [details addObject:[NSString stringWithFormat:
                    @"%@珠保證 %u 顆；保留原目標後按珠數最多 %u 組 L，每組回復 %u 回合",
                    name, minimum, [entry[@"lCapacity"] unsignedIntValue], evidence->perColor[color]]];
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
        const BOOL fullA = [a[@"predictedTurns"] unsignedIntValue] >= evidence->turns;
        const BOOL fullB = [b[@"predictedTurns"] unsignedIntValue] >= evidence->turns;
        if (fullA != fullB) return fullA ? NSOrderedAscending : NSOrderedDescending;
        for (NSString *key in @[@"addedGroups", @"groups", @"predictedTurns"])
            if (![a[key] isEqual:b[key]]) return [a[key] compare:b[key]];
        if ([a[@"sharedGroups"] unsignedIntValue] != [b[@"sharedGroups"] unsignedIntValue])
            return [a[@"sharedGroups"] unsignedIntValue] > [b[@"sharedGroups"] unsignedIntValue] ? NSOrderedAscending : NSOrderedDescending;
        for (unsigned color = 0; color < 5; ++color) {
            unsigned countA = [a[@"counts"][color] unsignedIntValue];
            unsigned countB = [b[@"counts"][color] unsignedIntValue];
            if (countA != countB) return countA < countB ? NSOrderedAscending : NSOrderedDescending;
        }
        return NSOrderedSame;
    }];
    // Search a bounded selection, sharing one original deadline. Not finding
    // a route among these is explicitly not a proof that all choices fail.
    if (fullCount >= 12 && fullCount < candidates.count) candidates[11] = candidates[fullCount];
    if (candidates.count > 12) [candidates removeObjectsInRange:NSMakeRange(12, candidates.count - 12)];
    const unsigned preferred = fullCount ? evidence->turns : targetTurns;
    result[@"assistRecoveryTargetTurns"] = @(preferred);
    result[@"assistRecoveryNaturalTick"] = @(evidence->turns - preferred);
    result[@"assistRecoveryCandidates"] = [candidates copy];
    result[@"goals"] = candidates[0][@"goals"];
    result[@"assistRecoveryMessage"] = [NSString stringWithFormat:
        @"武裝無效剩 %u 回合：保留原目標並安排足量 L；轉珠後重新讀取確認", evidence->turns];
    if (preferred < evidence->turns) result[@"assistRecoveryMessage"] =
        [result[@"assistRecoveryMessage"] stringByAppendingString:@"；已另計正常回合扣減 1，未算入 L 回復量"];
    result[@"message"] = PHOrbGoalsDescription(result[@"goals"]);
    return [result copy];
}
