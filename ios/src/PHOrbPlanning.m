#import "PHOrbPlanning.h"
#import <CoreFoundation/CoreFoundation.h>
#include "PHOrbLeaderGenerated.h"
#include <math.h>
#include <string.h>
#include "PHOrbAssistPlanning.inc"

NSArray<NSNumber *> *PHOrbSolverThreadChoices(void) {
    return @[@0, @1, @2, @4, @6];
}

NSArray<NSString *> *PHOrbGoalKinds(void) {
    return @[@"combo", @"colors", @"match", @"l", @"cross", @"t", @"square", @"row", @"column", @"four", @"exact", @"pure_column"];
}

NSString *PHOrbGoalTitle(NSString *kind) {
    NSUInteger index = [PHOrbGoalKinds() indexOfObject:kind ?: @""];
    return index == NSNotFound ? @"未知條件" : @[@"Combo", @"多色消除", @"連消", @"L 字", @"十字", @"T 字",
        @"3×3 正方形", @"整橫排", @"整直行", @"四連", @"精確顆數", @"獨立整直行"][(NSUInteger)index];
}

NSString *PHOrbColorTitle(NSUInteger mask) {
    if (mask == 63) return @"任意珠色";
    if (mask == 31) return @"五色攻擊珠";
    NSMutableArray *names = [NSMutableArray array];
    for (NSUInteger i = 0; i < 6; ++i) if (mask & (1u << i)) [names addObject:@[@"火", @"水", @"木", @"光", @"暗", @"心"][i]];
    return [names componentsJoinedByString:@"／"];
}

static BOOL UnsignedNumber(id value, NSUInteger maximum, uint8_t *out) {
    if (![value isKindOfClass:NSNumber.class] || CFGetTypeID((__bridge CFTypeRef)value) == CFBooleanGetTypeID()) return NO;
    double number = [value doubleValue];
    if (!isfinite(number) || number < 0 || number > maximum || number != trunc(number)) return NO;
    *out = (uint8_t)number; return YES;
}

BOOL PHOrbReadGoals(id value, PHOrbGoalSet *goals) {
    if (goals) *goals = (PHOrbGoalSet){0};
    if (![value isKindOfClass:NSArray.class] || [value count] > PHOrbMaxGoals) return NO;
    PHOrbGoalSet result = {0};
    for (id item in value) {
        if (![item isKindOfClass:NSDictionary.class] || ![item[@"kind"] isKindOfClass:NSString.class]) return NO;
        for (id key in [item allKeys]) if (![@[@"kind", @"colors", @"count", @"length"] containsObject:key]) return NO;
        NSUInteger kind = [PHOrbGoalKinds() indexOfObject:item[@"kind"]];
        if (kind == NSNotFound) return NO;
        PHOrbGoal *g = &result.items[result.count++]; g->kind = (uint8_t)kind;
        if (!UnsignedNumber(item[@"colors"] ?: (kind == PHOrbGoalCombo ? @0 : @63), 63, &g->colors) ||
            !UnsignedNumber(item[@"count"] ?: @1, 14, &g->count) ||
            !UnsignedNumber(item[@"length"] ?: @0, PHOrbMaxCells, &g->length)) return NO;
    }
    if (!PHOrbGoalsValid(&result)) return NO;
    if (goals) *goals = result;
    return YES;
}

NSArray<NSDictionary *> *PHOrbGoalsJSON(const PHOrbGoalSet *goals) {
    if (!PHOrbGoalsValid(goals)) return @[];
    NSMutableArray *result = [NSMutableArray array];
    for (unsigned i = 0; i < goals->count; ++i) {
        PHOrbGoal goal = goals->items[i];
        [result addObject:@{@"kind":PHOrbGoalKinds()[goal.kind], @"colors":@(goal.colors), @"count":@(goal.count), @"length":@(goal.length)}];
    }
    return result;
}

NSString *PHOrbGoalDescriptionForScope(NSDictionary *goal, BOOL cascadeShapes) {
    NSString *kind = goal[@"kind"], *color = PHOrbColorTitle([goal[@"colors"] unsignedIntegerValue]);
    NSUInteger count = [goal[@"count"] unsignedIntegerValue];
    if ([kind isEqual:@"combo"]) return [NSString stringWithFormat:@"至少 %lu Combo", (unsigned long)count];
    if ([kind isEqual:@"colors"]) return [NSString stringWithFormat:@"%@中消除 %lu 種顏色", color, (unsigned long)count];
    NSString *shape = [kind isEqual:@"match"] ? [NSString stringWithFormat:@"至少 %@ 顆連消", goal[@"length"]] : PHOrbGoalTitle(kind);
    if ([kind isEqual:@"exact"]) shape = [NSString stringWithFormat:cascadeShapes ? @"剛好 %@ 顆連消（含盤內掉落）" : @"首批剛好 %@ 顆連消", goal[@"length"]];
    return [NSString stringWithFormat:@"%@ %@ × %lu 組", color, shape, (unsigned long)count];
}

NSString *PHOrbGoalDescription(NSDictionary *goal) { return PHOrbGoalDescriptionForScope(goal,NO); }

NSString *PHOrbGoalsDescription(NSArray *goals) {
    if (!goals.count) return @"優先提高 Combo";
    NSMutableArray *lines = [NSMutableArray array];
    for (NSDictionary *goal in goals) [lines addObject:PHOrbGoalDescription(goal)];
    return [lines componentsJoinedByString:@"\n"];
}

NSDictionary *PHOrbClosestFailedAttempt(NSArray<NSDictionary *> *attempts, NSArray *baseGoals) {
    NSDictionary *best = nil;
    unsigned bestMatched = 0, bestProgress = 0;
    for (NSUInteger index = 0; index < attempts.count; ++index) {
        NSDictionary *attempt = attempts[index];
        NSArray *goals = attempt[@"goals"], *hits = attempt[@"goalHits"];
        if (![attempt[@"status"] isEqual:@"goals-unmet"] || ![attempt[@"hazardsSafe"] boolValue] ||
            !baseGoals.count || hits.count != goals.count || goals.count < baseGoals.count ||
            ![[goals subarrayWithRange:NSMakeRange(0,baseGoals.count)] isEqual:baseGoals]) continue;
        unsigned matched = 0, progress = 0;
        NSMutableArray *clauses = [NSMutableArray array];
        for (NSUInteger clause = 0; clause < baseGoals.count; ++clause) {
            unsigned need = [baseGoals[clause][@"count"] unsignedIntValue];
            if (!need) break;
            unsigned hit = MIN(need,[hits[clause] unsignedIntValue]);
            matched += hit == need; progress += 4096u * hit / need;
            [clauses addObject:[NSString stringWithFormat:@"%@（%u／%u）",PHOrbGoalDescription(baseGoals[clause]),hit,need]];
        }
        if (clauses.count != baseGoals.count || (best && (matched < bestMatched || (matched == bestMatched && progress <= bestProgress)))) continue;
        bestMatched = matched; bestProgress = progress;
        best = @{@"index":@(index), @"baseGoals":baseGoals, @"goalHits":[hits subarrayWithRange:NSMakeRange(0,baseGoals.count)],
            @"message":[NSString stringWithFormat:@"各輪中最接近原盤面目標的%@候選：%@；仍須通過完整步驟條件，不能執行。",
                [attempt[@"fishingRequested"] boolValue] ? @"撈珠" : @"普通", [clauses componentsJoinedByString:@"、"]]};
    }
    return best;
}

#include "PHOrbRecovery.inc"
#include "PHOrbHealingPlanning.inc"

// New battle forms can appear before the embedded leader index is refreshed.
// Use one complete, paired battle read for both leaders, never a saved team
// or a mix of one current skill tree and one catalog profile.
static BOOL CurrentLeaderPairMatches(const PHOrbSnapshot *state, BOOL requireComplete) {
    if (!state || state->leaderContext.known || state->multiplayer.kind != PHOrbMultiplayerNone ||
        !PHOrbLeaderContextReady(state) || !PHOrbCanPreview(state) || !PHOrbSmartPlanningMode(state) ||
        !state->automation.valid || state->automation.busy || !state->automation.statusKnown ||
        !state->assistRecovery.valid || !state->assistRecovery.leaderSignature) return NO;
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned slot = i ? 5 : 0;
        const PHOrbSkillMember *member = &state->automation.members[slot];
        uint16_t catalogID = 0;
        if (!member->active || member->bound || member->temporaryTurns || !state->assistRecovery.leaderSkillIDs[i] ||
            member->number != state->leaderNumbers[i] || state->assistRecovery.temporaryTurns[slot] ||
            state->assistRecovery.numbers[slot] != member->number || !PHBattleCatalogIDForNumber(member->number,&catalogID) ||
            member->nativeCatalogIDs[0] != catalogID) return NO;
    }
    // Smart planning may still use a separately proved shield if an attack
    // lacks its provider. A strict plan needs the entire pair on this board.
    if (!requireComplete) return YES;
    const PHOrbAssistRecoveryState *e = &state->assistRecovery;
    return e->leaderGoalsKnown && !e->leaderGoalsPartial && !e->leaderGoalOverflow &&
        !e->leaderAttackUnavailable && !e->leaderShieldUnavailable && state->automation.skillUses >= e->leaderMinimumSkillUses &&
        PHOrbGoalsValid(&e->leaderGoals) && PHOrbGoalsValid(&e->leaderRecoveryGoals) &&
        (e->leaderGoals.count || e->leaderMinimumTotalCombo) && (state->board.minErase ?: 3) == 3 && state->board.minMatch <= 3;
}

static NSDictionary *CurrentLeaderPlan(const PHOrbSnapshot *state) {
    const PHOrbAssistRecoveryState *e = &state->assistRecovery;
    PHOrbGoalSet goals = e->leaderGoals;
    if (!AssistMergeLeaderGoals(&goals,&e->leaderRecoveryGoals)) return nil;
    NSArray *items = PHOrbGoalsJSON(&goals);
    NSArray *leaders = @[[NSString stringWithFormat:@"隊長 #%u · 本回合技能",state->leaderNumbers[0]],
                         [NSString stringWithFormat:@"助人 #%u · 本回合技能",state->leaderNumbers[1]]];
    // The Combo clause is a total, including independently proved bonuses.
    // A second raw Combo goal here would incorrectly require six actual clears.
    return @{@"available":@YES, @"leaders":leaders, @"goals":items, @"unsupported":@[],
        @"leaderSource":@"current-team", @"teamTurnLeaderRequired":@YES, @"teamTurnLeaderSignature":@(e->leaderSignature),
        @"teamTurnLeaderMinimumCombo":@(e->leaderMinimumTotalCombo), @"message":PHOrbGoalsDescription(items),
        @"warning":@"依本回合雙隊長與有效覺醒規劃。回復量以遊戲實際結算為準。"};
}

NSDictionary *PHOrbPlanForLeaderCatalog(const PHOrbSnapshot *state, NSDictionary *catalog) {
    NSMutableArray *goals = [NSMutableArray array], *leaders = [NSMutableArray array];
    NSMutableOrderedSet *warnings = [NSMutableOrderedSet orderedSet], *unsupported = [NSMutableOrderedSet orderedSet];
    NSMutableArray *missing = [NSMutableArray array];
    const BOOL multiplayer = state && !PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer);
    if (!PHOrbLeaderContextReady(state)) {
        NSString *message = multiplayer ? @"未能確認本機回合的隊長／助人；請在自己的操作窗口重新讀盤，或改用指定形狀。" :
            @"未能確認目前隊長與助人；請重新讀盤，或改用指定形狀。";
        if (multiplayer && PHOrbInputContextReady(state) && state->leaderRead.status != PHOrbLeaderReadNotAttempted &&
            state->leaderRead.status != PHOrbLeaderReadReady)
            message = @"本機隊長資料讀取未通過校驗；可複製診斷查看原因，或改用指定形狀。";
        return @{@"available":@NO, @"goals":@[], @"leaders":@[], @"warning":@"",
            @"message":message};
    }
    NSDictionary *cards = [catalog[@"cards"] isKindOfClass:NSDictionary.class] ? catalog[@"cards"] : nil;
    NSDictionary *skills = [catalog[@"skills"] isKindOfClass:NSDictionary.class] ? catalog[@"skills"] : nil;
    const BOOL nativeSkills = state->leaderContext.known;
    for (unsigned slot = 0; slot < 2; ++slot) {
        if (multiplayer && slot == 1 && state->leaderContext.extraHelper) {
            [leaders addObject:@"助人 · 4 人額外技能（不提供助人隊長技）"];
            continue;
        }
        NSString *number = [NSString stringWithFormat:@"%u", state->leaderNumbers[slot]];
        NSDictionary *card = [cards[number] isKindOfClass:NSDictionary.class] ? cards[number] : @{};
        // Fixed-team variants can share a displayed number while using a
        // different native leader skill. Never borrow the base card's skill.
        NSString *skillKey = nativeSkills ? [NSString stringWithFormat:@"%u", state->leaderContext.skillIDs[slot]] :
            [card[@"skill"] description];
        NSDictionary *profile = skills[skillKey ?: @""];
        if (nativeSkills && !state->leaderContext.skillIDs[slot])
            profile = @{@"goals":@[], @"warnings":@[], @"unsupported":@[]};
        NSString *title = [NSString stringWithFormat:@"%@ #%@ · %@", slot ? @"助人" : @"隊長", number,
            [card[@"name"] isKindOfClass:NSString.class] ? card[@"name"] : @"未收錄"];
        if (nativeSkills && state->leaderContext.catalogIDs[slot] >= 1000000u)
            title = [title stringByAppendingString:@"（固定隊伍版本）"];
        [leaders addObject:title];
        if (!multiplayer && !nativeSkills && cards && skills && !cards[number]) {
            [missing addObject:[NSString stringWithFormat:@"#%@ 尚未收錄，需核對本回合雙隊長技能",number]];
            continue;
        }
        PHOrbGoalSet parsed = {0};
        if (![profile isKindOfClass:NSDictionary.class] || !PHOrbReadGoals(profile[@"goals"], &parsed) ||
            ![profile[@"warnings"] isKindOfClass:NSArray.class] || ![profile[@"unsupported"] isKindOfClass:NSArray.class]) {
            [unsupported addObject:[NSString stringWithFormat:@"#%@ 的隊長技 %@ 資料未收錄或無效", number, skillKey ?: @"未知"]]; continue;
        }
        for (id warning in profile[@"warnings"]) {
            if ([warning isKindOfClass:NSString.class]) [warnings addObject:warning];
            else [unsupported addObject:@"隊長技限制資料無效"];
        }
        for (id item in profile[@"unsupported"]) {
            if ([item isKindOfClass:NSString.class]) [unsupported addObject:item];
            else [unsupported addObject:@"隊長技限制資料無效"];
        }
        for (NSDictionary *goal in PHOrbGoalsJSON(&parsed)) {
            NSUInteger same = [goals indexOfObjectPassingTest:^BOOL(NSDictionary *other, NSUInteger index, BOOL *stop) {
                (void)index; (void)stop;
                return [other[@"kind"] isEqual:goal[@"kind"]] && [other[@"colors"] isEqual:goal[@"colors"]] &&
                    [other[@"length"] isEqual:goal[@"length"]];
            }];
            if (same == NSNotFound) [goals addObject:goal];
            else if ([goal[@"count"] unsignedIntegerValue] > [goals[same][@"count"] unsignedIntegerValue]) goals[same] = goal;
        }
    }
    if (goals.count > PHOrbMaxGoals) [unsupported addObject:@"雙隊長的盤面條件超過 6 項"];
    const BOOL missingCards = missing.count && !unsupported.count;
    if (missingCards && CurrentLeaderPairMatches(state,YES)) {
        NSDictionary *current = CurrentLeaderPlan(state);
        if (current) return current;
    }
    [unsupported addObjectsFromArray:missing];
    NSString *warning = [[@[@"只規劃最低盤面門檻；不計傷害、天降、追加 Combo 或重複發動倍率。"]
        arrayByAddingObjectsFromArray:warnings.array] componentsJoinedByString:@"\n"];
    if (multiplayer) warning = [warning stringByAppendingString:
        @"\n多人只讀取本機目前隊長／助人的盤面條件；不施放技能，也不驗證當回合技能次數、HP 或完整隊長技發動。"];
    // Keep unknown rules visible and require a deliberate manual profile.
    BOOL available = unsupported.count == 0;
    NSString *message = available ? PHOrbGoalsDescription(goals) : @"這組隊長包含尚未支援或缺少資料的條件，請改用指定形狀。";
    if (missingCards) message = @"隊長索引缺少角色，本回合雙隊長條件未能完整確認。請重新讀盤或改用指定形狀。";
    return @{@"available":@(available), @"goals":available ? goals : @[], @"leaders":leaders,
        @"leaderSource":missingCards ? @"unindexed" : @"catalog",
        @"message":message, @"warning":warning, @"unsupported":unsupported.array};
}

#include "PHOrbTurnPlanning.inc"
#include "PHOrbEnemyComboPlanning.inc"

NSDictionary *PHOrbPlanForLeaders(const PHOrbSnapshot *state) {
    static NSDictionary *catalog;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSData *data = [NSData dataWithBytes:PHOrbLeaderData length:sizeof(PHOrbLeaderData)];
        id decoded = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
        catalog = [decoded isKindOfClass:NSDictionary.class] && [decoded[@"schema"] isEqual:@1] &&
            [decoded[@"region"] isEqual:@"ja"] && [decoded[@"numbering"] isEqual:@"encyclopedia"] ? decoded : @{};
    });
    return PHOrbPlanForLeaderCatalog(state, catalog);
}
