// Included in PHOrbSession.mm's anonymous namespace. Presentation only: keep
// search statuses and 8P skill/preparation recovery in their existing order.
NSString *FixedConstraintFailureMessage(NSDictionary *trace) {
    if (![trace[@"applicable"] boolValue] || [trace[@"satisfied"] boolValue]) return @"";
    NSMutableArray<NSString *> *details=[NSMutableArray array];
    for (NSDictionary *deficit in trace[@"deficits"]) {
        NSString *kind=deficit[@"kind"];
        if ([kind isEqual:@"first-colors"]) [details addObject:[NSString stringWithFormat:
            @"固定步驟要求首批消除指定顏色；目前候選的首批缺少%@（須在全部色序成立，後續連鎖不計入此條件）",deficit[@"missingColorNames"]]];
        else if ([kind isEqual:@"six-color-fours"]) [details addObject:[NSString stringWithFormat:
            @"固定攻擊要求首批六色各一組四顆；目前候選至少 %u 組四顆，%@尚未在全部色序達成四顆消除",
            [deficit[@"observedMinimum"] unsignedIntValue],deficit[@"missingColorNames"]]];
        else if ([kind isEqual:@"heart-four"]) [details addObject:@"固定步驟要求首批心四連；目前候選未在全部色序達成"];
        else if ([kind isEqual:@"recovery-heart-four"]) [details addObject:@"心珠不可消解除後，須以既有珠的確定連鎖消出心四連；目前候選未在全部色序達成"];
        else if ([kind isEqual:@"unmatchable-recovery"]) [details addObject:@"須先以合資格的火／木四連解除不可消，再由既有珠連鎖補齊受阻顏色；目前候選未在全部色序達成"];
        else if ([kind isEqual:@"forbidden-fours"]) [details addObject:[NSString stringWithFormat:
            @"固定存技步驟禁止四顆消除；目前候選含既有珠連鎖最多有 %u 組四顆消除",[deficit[@"observedMaximum"] unsignedIntValue]]];
        else if ([kind isEqual:@"absorbed-colors"]) [details addObject:@"候選路徑的首消或後續連鎖消到敵人吸收的顏色，不能用來避開屬性吸收"];
        else if ([kind isEqual:@"single-removal"]) [details addObject:[NSString stringWithFormat:
            @"固定步驟只允許一組 %u 顆消除，且不得有後續連鎖；目前候選未在全部色序符合（最低首批 %u Combo、盤內 %u Combo、消 %u 顆）",
            [deficit[@"requiredOrbs"] unsignedIntValue],[trace[@"firstWaveCombosMinimum"] unsignedIntValue],
            [trace[@"resolvedCombosMinimum"] unsignedIntValue],[trace[@"erasedMinimum"] unsignedIntValue]]];
        else [details addObject:@"固定步驟的精確消除條件未在全部色序成立"];
    }
    return [[details componentsJoinedByString:@"\n"] stringByAppendingString:@"；未開始轉珠"];
}
NSString *GoalsUnmetHeadline(const PHOrbEvaluation &evaluation, const PHOrbGoalSet &goals, uint8_t forbiddenColors) {
    if (evaluation.matchedGoals==goals.count) {
        NSString *constraint=evaluation.firstWaveCombos < goals.minimumFirstWaveCombos ? @"首消 Combo 門檻" :
            (evaluation.resolvedAttackColors & forbiddenColors) ? @"避開吸收顏色的條件" :
            evaluation.fixedBoardSatisfied ? @"其他操作條件" : @"固定步驟的消除限制";
        return goals.count ? [NSString stringWithFormat:
            @"盤面目標已達成 %u／%u 項，但%@未達成；未開放執行。本次搜尋未找到完整路徑，不代表盤面無解。",
            evaluation.matchedGoals,goals.count,constraint] : [NSString stringWithFormat:
            @"%@未達成；未開放執行。本次搜尋未找到完整路徑，不代表盤面無解。",constraint];
    }
    return [NSString stringWithFormat:@"目標僅達成 %u／%u 項，未開放執行。本次搜尋未找到完整路徑，不代表盤面無解。",
        evaluation.matchedGoals,goals.count];
}
NSString *FishingSkipReasonMessage(NSString *reason) {
    if ([reason isEqual:@"mode-not-supported"]) return @"此模式尚未支援取色";
    if ([reason isEqual:@"continuation-manual-once-required"]) return @"3 人協力・單人續玩須在目前操作窗口手動點「轉一次」";
    if ([reason isEqual:@"three-player-manual-once-required"]) return @"3 人協力取色須在自己的目前回合手動點「轉一次」";
    if ([reason isEqual:@"local-window-closed"]) return @"本機操作窗口已關閉或剩餘操作時間無法確認";
    if ([reason isEqual:@"state-unavailable"] || [reason isEqual:@"invalid-board"]) return @"盤面或本機操作狀態無法確認";
    if ([reason isEqual:@"unsupported-color-table"]) return @"轉轉色表含尚未支援的珠色";
    if ([reason isEqual:@"timing-unavailable"]) return @"轉轉速度、倒數或遊戲影格時間無法確認";
    if ([reason isEqual:@"motion-unavailable"]) return @"轉轉珠子的移動狀態無法確認";
    if ([reason isEqual:@"exchange-limit"]) return @"所需取色次數超過連撈上限";
    if ([reason isEqual:@"shared-search-budget-exhausted"] || [reason isEqual:@"insufficient-slice"] ||
        [reason isEqual:@"deadline"]) return @"連撈搜尋時間不足";
    if ([reason isEqual:@"insufficient-time"] || [reason isEqual:@"insufficient-move-time"]) return @"剩餘原生操作時間不足以保留取色等待及放手時間";
    if ([reason isEqual:@"requires-one-unlocked-spinner"]) return @"單次取色目前需要剛好一個未鎖定的轉轉";
    if ([reason isEqual:@"taped-spinner"]) return @"轉轉位於禁止操作的膠帶格";
    if ([reason isEqual:@"thorn-token"]) return @"單次取色目前不支援有荊棘的盤面";
    if ([reason isEqual:@"thorn-use-multi-planner"]) return @"荊棘取色交由逐步計算傷害的連續取色搜尋處理";
    if ([reason isEqual:@"assist-multi-plan-required"]) return @"目前回復目標需要連續取色規劃";
    if ([reason isEqual:@"multiple-exchanges-required"]) return @"本回合必須取色多次，交由連續取色搜尋處理";
    if ([reason isEqual:@"unmatchable-recovery-ordinary-only"]) return @"不可消潛覺回復目前只支援普通求路，取色等待尚未驗證";
    if ([reason isEqual:@"invalid-goals"]) return @"連續取色目標未通過解析";
    return @"";
}
NSString *FishingNotAttemptedMessage(const PHOrbBoard &board, NSString *eligibility,
    NSString *singleEligibility, NSString *multiEligibility, NSDictionary *coverage) {
    if (PHOrbSpinnerVariants(&board) < 2) return @"";
    NSString *common = FishingSkipReasonMessage(eligibility);
    if (common.length) return [NSString stringWithFormat:@"本次未嘗試取色：%@。",common];
    NSMutableArray<NSString *> *reasons = [NSMutableArray array];
    NSString *single = FishingSkipReasonMessage(singleEligibility);
    if (single.length) [reasons addObject:single];
    if ([multiEligibility isEqual:@"locked-or-thorn-token"]) {
        bool locked = false, thorn = false;
        for (unsigned i = 0; i < board.width * board.height; ++i) {
            locked |= (board.flags[i] & PHOrbFlagLocked) != 0;
            thorn |= (board.flags[i] & PHOrbFlagThorn) != 0;
        }
        if (locked) [reasons addObject:thorn ? @"鎖珠與荊棘同在；連續取色仍不支援鎖珠" : @"連續取色目前不支援有鎖珠的盤面"];
        else [reasons addObject:@"荊棘取色未開啟或此模式不適用；僅單人可選「荊棘盤允許取色」"];
    } else {
        NSString *multi = FishingSkipReasonMessage(multiEligibility);
        if (multi.length && ![multi isEqual:single]) [reasons addObject:multi];
        if ([multiEligibility isEqual:@"eligible"]) [reasons addObject:
            [coverage[@"endReason"] isEqual:@"no-eligible-cell"] ? @"沒有未被封條擋住的取色入口" :
            @"本次共用搜尋時間內未進入連續取色搜尋"];
    }
    if (!reasons.count) return @"";
    return [NSString stringWithFormat:@"本次未嘗試取色：%@。這些限制不代表手動取色無解。",
        [reasons componentsJoinedByString:@"；"]];
}

NSString *ThornSearchRestrictionMessage(const PHOrbBoard &board, const PHOrbSolveOptions &options) {
    const auto &t = options.thorns;
    if (t.known && t.hp > 0 && t.hp <= t.maximumHP && t.maximumHP <= INT32_MAX && t.pendingDamage < t.hp) return @"";
    for (unsigned i = 0; i < board.width * board.height; ++i)
        if ((board.flags[i] & PHOrbFlagThorn) && board.thornDamage[i]) return
            @"荊棘傷害預算未確認，普通求路只允許零荊棘接觸；起手持有荊棘珠仍可，途中不可碰入其他會造成傷害的荊棘珠。";
    return @"";
}

NSString *ShapeRuleFailureMessage(const PHOrbBoard &board, const PHOrbGoalSet &goals, unsigned goal) {
    if (PHOrbRowColumnConflict(&goals) == goal) {
        if (!PHOrbIsStrictColumn(&goals,goals.items[goal].kind))
            return @"整橫排與整直行必定交叉，兩項條件須能由同色的同一消除群組達成。";
        return @"整橫排與獨立整直行必定交叉。只計盤內既有珠時，分批消除也無法同時達成，請選擇其中一項。";
    }
    const unsigned run = board.minErase ? board.minErase : 3;
    return [NSString stringWithFormat:@"%@與消珠規則不相容。直線至少 %u 顆、消除群至少 %u 顆，換珠色也無法達成。",
        PHOrbGoalDescription(PHOrbGoalsJSON(&goals)[goal]),run,std::max(run,unsigned(board.minMatch))];
}
NSString *InventoryFailureMessage(const PHOrbBoard &board, const PHOrbSolveOptions &options) {
    const unsigned minimum = std::max(unsigned(board.minErase ? board.minErase : 3), unsigned(board.minMatch));
    const auto issue = PHOrbInspectInventory(board, options);
    if (issue.kind == PHOrbInventoryKind::ShapeMatchRule)
        return ShapeRuleFailureMessage(board,options.goals,issue.goal);
    const unsigned capacity = unsigned(board.width) * board.height / minimum;
    for (unsigned g = 0; g < options.goals.count; ++g) {
        const auto &goal = options.goals.items[g];
        if (goal.kind == PHOrbGoalCombo && goal.count > capacity)
            return [NSString stringWithFormat:
                @"本次目標要求%@至少 %u Combo；%u×%u 盤面每組至少 %u 顆，既有珠最多 %u Combo（不計天降／加算）。",
                options.goals.comboFirstWave || options.activity.firstWaveOnly ? @"首消" : @"盤內消除",
                goal.count, board.width, board.height, minimum, capacity];
    }
    NSString *detail;
    NSArray<NSDictionary *> *goals = PHOrbGoalsJSON(&options.goals);
    switch (issue.kind) {
        case PHOrbInventoryKind::ShapeOrbs:
            detail = [NSString stringWithFormat:@"%@珠的消除條件合計至少需 %u 顆，目前按此色序只有 %u 顆。",
                PHOrbColorTitle(1u << issue.color), issue.required, issue.available];
            break;
        case PHOrbInventoryKind::MatchRule:
            detail = [NSString stringWithFormat:@"%@與最少消珠規則衝突：每組至少 %u 顆，目標指定剛好 %u 顆。",
                PHOrbGoalDescription(goals[issue.goal]), issue.required, issue.available];
            break;
        case PHOrbInventoryKind::GoalCapacity: {
            const auto &goal = options.goals.items[issue.goal];
            NSString *unit = goal.kind == PHOrbGoalCombo ? @" Combo" : goal.kind == PHOrbGoalColors ? @" 種顏色" : @" 組";
            detail = [NSString stringWithFormat:@"%@：按目前珠色數量及消除限制，上限 %u%@，需要 %u%@。",
                PHOrbGoalDescription(goals[issue.goal]), issue.available, unit, issue.required, unit];
            break;
        }
        case PHOrbInventoryKind::FirstWaveComboCapacity:
            detail = [NSString stringWithFormat:@"按目前珠量及消除限制，首消最多 %u Combo，要求至少 %u Combo。",
                issue.available,issue.required];
            break;
        case PHOrbInventoryKind::FishingExchange:
            detail = @"只撈一顆時，每種換回轉轉的珠色都有未通過的珠量條件，無法同時滿足目前目標。";
            break;
        default:
            return @"目前目標未通過珠量／消除規則檢查，未取得可執行路徑；請查看目標與盤面限制。";
    }
    if (board.unmatchableColors & 63u) detail = [detail stringByAppendingFormat:@"目前不可消：%@。",
        PHOrbColorTitle(board.unmatchableColors & 63u)];
    if (minimum > 3) detail = [detail stringByAppendingFormat:@"目前每組至少消 %u 顆。", minimum];
    if (issue.variants > 1) detail = [detail stringByAppendingString:options.fishCell >= 0 ?
        @"此檢查包含不撈及只撈一顆，扣除換回轉轉的珠後，要求放手時全部色序達標。" :
        @"避開轉轉的搜尋要求全部色序達標；至少一種色序未通過，不代表手動取色也無解。"];
    return detail;
}

NSString *FishingInventoryMessage(const PHOrbGoalSet &goals, const PHOrbFishingPlan &plan) {
    if (!plan.valid || !plan.count || plan.selectedCount) return @"";
    unsigned comboUpper = 0, firstWaveComboUpper = 0;
    for (unsigned i = 0; i < plan.count; ++i) {
        if (plan.candidates[i].inventory.kind == PHOrbInventoryKind::None) return @"";
        comboUpper = std::max(comboUpper, plan.candidates[i].comboUpper);
        firstWaveComboUpper = std::max(firstWaveComboUpper,plan.candidates[i].firstWaveComboUpper);
    }
    if (goals.minimumFirstWaveCombos > firstWaveComboUpper) return [NSString stringWithFormat:
        @"\n已檢查轉轉可取的 %u 種顏色。只撈一顆時，所有色序的首消上限為 %u Combo，要求至少 %u Combo。",
        plan.count,firstWaveComboUpper,goals.minimumFirstWaveCombos];
    const unsigned requiredComboUpper = goals.comboFirstWave ? firstWaveComboUpper : comboUpper;
    for (unsigned g = 0; g < goals.count; ++g) if (goals.items[g].kind == PHOrbGoalCombo && goals.items[g].count > requiredComboUpper)
        return [NSString stringWithFormat:
            @"\n已檢查轉轉可取的 %u 種顏色。只撈一顆並扣除換回的珠，保留必要珠組時，所有色序都能達到的珠量上限為 %u Combo，目標為 %u。這些取色已在求路前排除。",
            plan.count, requiredComboUpper, goals.items[g].count];
    return @"\n可取的目標色已做單顆交換檢查，沒有顏色能通過全部色序的珠量條件，因此未進入撈珠路徑搜尋。";
}

NSString *SolveFailureMessage(PHOrbSolveStatus status, const PHOrbBoard &board,
                             const PHOrbSolveOptions &options, NSDictionary *plan, bool assistCandidates,
                             const PHOrbFishingPlan &fishingPlan) {
    NSString *message;
    switch (status) {
        case PHOrbSolveStatus::Invalid: return @"求路輸入或設定未通過校驗，已停止；請保留診斷紀錄。";
        case PHOrbSolveStatus::Failed: return @"求路器執行或內部校驗失敗，已停止；請保留診斷紀錄。";
        case PHOrbSolveStatus::Cancelled: return @"本次求路已取消。";
        case PHOrbSolveStatus::InsufficientOrbs:
        case PHOrbSolveStatus::IncompatibleGoals: message = InventoryFailureMessage(board, options); break;
        default: message = @"本次搜尋在步數、時間及移動限制內未取得可執行路徑，不代表盤面無解。"; break;
    }
    message = [message stringByAppendingString:FishingInventoryMessage(options.goals, fishingPlan)];
    if (assistCandidates) message = [@"本次武裝回復 L 多候選搜尋未取得完整路徑；最後候選的結果：\n" stringByAppendingString:message];
    if ([plan[@"enemyComboActive"] boolValue]) message = [message stringByAppendingFormat:@"\n%@",
        plan[@"enemyCounterMessage"] ?: @"本回合另有敵人 Combo 吸收條件。"];
    if ([plan[@"totalComboMessage"] length]) message = [message stringByAppendingFormat:@"\n%@",plan[@"totalComboMessage"]];
    if ([plan[@"recoveryActive"] boolValue]) message = [message stringByAppendingFormat:@"\n%@", plan[@"recoveryMessage"] ?: @"本回合另有補心條件。"];
    return [message stringByAppendingString:@"\n未開始轉珠；請調整目標、使用對應技能或手動處理。"];
}

NSString *MonochromeGeometryFailureMessage(const PHOrbGoalSet &goals, unsigned minimumExchanges) {
    NSString *target = @"指定色", *donor = @"同色";
    for (unsigned g = 0; g < goals.count; ++g) {
        if (goals.items[g].kind == PHOrbGoalT) target = PHOrbColorTitle(goals.items[g].colors);
        if (goals.items[g].kind == PHOrbGoalFour) donor = PHOrbColorTitle(goals.items[g].colors);
    }
    return [NSString stringWithFormat:
        @"29 顆同色＋1 個轉轉：%@ T 與獨立%@四連要在轉轉任何終色都成立，至少需取出 %u 顆異色珠；目前最多連撈 %u 次。"
         "四連還需要額外異色珠隔開旁邊的同色消除，因此已略過無法達標的搜尋。"
         "至少 %u 顆只是必要條件，尚未確認更多取色的路徑或時間是否可行。未開始轉珠；可用技能改盤或手動處理。",
        target,donor,minimumExchanges,PHOrbMultiFishingMaxExchanges,minimumExchanges];
}

NSString *MissingOrbDescription(NSArray<NSNumber *> *counts) {
    NSMutableArray *colors = [NSMutableArray array];
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) if (counts[c].unsignedIntValue)
        [colors addObject:[NSString stringWithFormat:@"%@ %@ 顆",PHOrbColorTitle(1u << c),counts[c]]];
    return [colors componentsJoinedByString:@"、"];
}

// Capture the failed tier before its generation is discarded. Only an
// enumerated inventory can supply take options and an associated step limit.
NSDictionary *TeamTurnFallbackTrace(NSDictionary *search, NSString *tier, NSString *status,
    const PHOrbBoard &board, const PHOrbGoalSet &goals) {
    NSString *source = @{@"recipe":@"原配方", @"leader-attack":@"隊長攻擊", @"unshielded-attack":@"無盾進攻"}[tier];
    NSString *reason = @{@"planning-blocked":@"規劃受阻", @"insufficient-orbs":@"珠量不足", @"unsafe":@"路徑未通過安全檢查",
        @"incompatible-goals":@"消珠條件衝突", @"goals-unmet":@"目標未達成", @"insufficient-release-hp":@"放手 HP 不足",
        @"enemy-turn-source-changed":@"敵傷或回血來源改變", @"exact-four-separator-bound":@"分隔珠需求超出取色上限",
        @"unmatchable-recovery-bonus-unsupported":@"不可消回復與首消加算衝突"}[status];
    NSMutableString *message = [NSMutableString stringWithFormat:@"%@%@",source ?: @"前一方案",reason ?: @"未找到可執行路徑"];
    NSMutableArray *deficits = [NSMutableArray array];
    const unsigned groupSize = std::max({3u,unsigned(board.minErase),unsigned(board.minMatch)});
    unsigned missingColors = 0;
    for (unsigned c = 0; c < PHOrbBasicTypes; ++c) {
        const unsigned required = PHOrbFixedGroupDemand(&goals,c,board.height,groupSize).orbs;
        unsigned minimum = 0, maximum = 0;
        PHOrbColorCountRange(&board,c,&minimum,&maximum);
        const unsigned missing = required > minimum ? required - minimum : 0;
        if (missing) missingColors |= 1u << c;
        [deficits addObject:@(missing)];
    }

    // For example, restoring the assist may require either two extra wood
    // or two extra light orbs even though the base attack fits the board.
    NSDictionary *best = nil;
    NSMutableArray<NSArray *> *choices = [NSMutableArray array];
    NSDictionary *coverage = search[@"multiFishingCoverage"];
    BOOL complete = ![coverage[@"unsearchedCells"] count];
    BOOL selectionTruncated = NO, inventoryExamined = NO, anyPlanTimeFits = NO;
    for (NSDictionary *attempt in search[@"multiFishingAttempts"]) {
        if ([attempt[@"attackQuality"] boolValue]) continue;
        inventoryExamined |= [attempt[@"inventoryValid"] boolValue];
        // A longer sequence can reach different colors in fewer ticks.
        anyPlanTimeFits |= [attempt[@"anyPlanTimeFits"] boolValue];
        complete &= [attempt[@"minimumKnown"] boolValue];
        if (![attempt[@"minimumFound"] boolValue]) continue;
        if (!best || [attempt[@"minimumExchanges"] unsignedIntValue] < [best[@"minimumExchanges"] unsignedIntValue]) {
            best = attempt;
            selectionTruncated = NO;
            [choices removeAllObjects];
        }
        if (![attempt[@"minimumExchanges"] isEqual:best[@"minimumExchanges"]]) continue;
        // Different entrances can retain different donors. Report the widest
        // affordable window across attempts with the same minimum take count.
        NSNumber *steps = attempt[@"maximumStepsAtMinimum"], *previous = best[@"maximumStepsAtMinimum"];
        if ([steps isKindOfClass:NSNumber.class] &&
            (![previous isKindOfClass:NSNumber.class] || steps.unsignedIntValue > previous.unsignedIntValue)) best = attempt;
        selectionTruncated |= [attempt[@"planSelectionTruncated"] boolValue];
        for (NSArray *take in attempt[@"minimumTakeOptions"])
            if (![choices containsObject:take]) [choices addObject:take];
    }
    const unsigned takes = [best[@"minimumExchanges"] unsignedIntValue];
    NSString *blocker = @"";
    if (takes) {
        NSMutableArray *alternatives = [NSMutableArray array];
        for (NSArray *take in choices) [alternatives addObject:MissingOrbDescription(take)];
        if (alternatives.count) [message appendFormat:selectionTruncated ? @"，保留的方案需補%@" : @"，需補%@",
            [alternatives componentsJoinedByString:@"或"]];
        [message appendFormat:complete ? @"，至少撈 %u 次" : @"，已找到的方案最少撈 %u 次",takes];
        if ([best[@"maximumStepsAtMinimum"] isKindOfClass:NSNumber.class]) {
            [message appendFormat:@"，可用 %@ 幀，撈 %u 次的方案最多 %@ 步",best[@"availableFrames"],takes,best[@"maximumStepsAtMinimum"]];
            if (![best[@"minimumTimeFits"] boolValue]) {
                [message appendFormat:@"，進出轉轉就需要 %u 步",2 * takes];
                if (anyPlanTimeFits) [message appendString:@"，另有撈取次數較多的方案通過時間預檢"];
                else blocker = @"insufficient-time";
            }
        }
    } else if (!best) {
        if (missingColors) [message appendFormat:@"，缺%@",MissingOrbDescription(deficits)];
        const unsigned unavailable = missingColors & ~board.spinnerColors;
        NSString *eligibility = search[@"multiFishingEligibilityReason"];
        NSString *endReason = coverage[@"endReason"];
        NSDictionary *recovery = search[@"turnObjectives"][@"recoveryInventory"];
        if ([search[@"ordinarySearchSkipped"] isEqual:@"bomb-return-required"] && [search[@"status"] isEqual:@"no-route"]) {
            // This tier spent its budget on the mandatory bomb return, whose
            // entry and conversion windows differ from fixed-color fishing.
            NSString *hazardReason = search[@"hazardFishingReason"] ?: @"no-route";
            blocker = [@"hazard-return-" stringByAppendingString:hazardReason];
            [message appendFormat:@"，須向轉轉交還 %@ 顆爆彈，可用 %@ 幀",search[@"requiredBombReturns"],search[@"timing"][@"moveBudgetFrames"]];
            if ([hazardReason isEqual:@"deadline"] || [hazardReason isEqual:@"shared-search-budget-exhausted"])
                [message appendString:@"，搜尋已達時限"];
        } else if (!board.spinnerMask && missingColors) blocker = @"no-cycling-spinner";
        else if (unavailable) {
            blocker = @"missing-spinner-color";
            [message appendFormat:@"，轉轉色表沒有%@珠",PHOrbColorTitle(unavailable)];
        } else if (board.spinnerMask && !(board.spinnerMask & ~board.tapeMask)) blocker = @"taped-spinner";
        else if (board.spinnerMask && eligibility.length && ![eligibility isEqual:@"eligible"]) blocker = eligibility;
        else if ([recovery isKindOfClass:NSDictionary.class] &&
            [recovery[@"requiredTakes"] unsignedIntValue] > [recovery[@"takeLimit"] unsignedIntValue]) {
            blocker = @"recovery-heart-take-limit";
            [message appendFormat:@"，此盤最多可補 %@ 顆心",recovery[@"takeLimit"]];
        } else if ([endReason isEqual:@"shared-search-budget-exhausted"] || [endReason isEqual:@"deadline"] ||
            [endReason isEqual:@"insufficient-slice"]) blocker = endReason;
        else if (inventoryExamined) blocker = @"no-inventory-plan";
        NSString *detail = FishingSkipReasonMessage(blocker);
        if ([blocker isEqual:@"no-cycling-spinner"]) detail = @"沒有可輪換的轉轉";
        if ([blocker isEqual:@"locked-or-thorn-token"]) detail = @"鎖珠或荊棘限制阻擋連撈";
        if ([blocker isEqual:@"no-inventory-plan"]) detail = @"未找到可同時補足條件的換色方案";
        if (detail.length) [message appendFormat:@"，%@",detail];
        if ([blocker isEqual:@"insufficient-time"] && [search[@"timing"][@"moveBudgetFrames"] isKindOfClass:NSNumber.class])
            [message appendFormat:@"，可用 %@ 幀",search[@"timing"][@"moveBudgetFrames"]];
    }
    if ([search[@"anyAttemptDeadlineReached"] boolValue] && !blocker.length) {
        [message appendString:@"，部分搜尋達到時限"];
    }
    return @{@"generation":search[@"generation"], @"tier":tier, @"status":status, @"message":[message copy],
        @"fixedColorDeficits":[deficits copy], @"minimumTakeOptions":[choices copy], @"minimumKnown":@(best && complete),
        @"planSelectionTruncated":@(selectionTruncated),
        @"minimumScope":best ? @"restricted-net-inventory" : @"fixed-color-lower-bound",
        @"anyPlanTimeFits":best ? @(anyPlanTimeFits) : (id)NSNull.null,
        @"fishingBlocker":blocker, @"minimumExchanges":best[@"minimumExchanges"] ?: NSNull.null,
        @"availableFrames":best[@"availableFrames"] ?: search[@"timing"][@"moveBudgetFrames"] ?: NSNull.null,
        @"maximumStepsAtMinimum":best[@"maximumStepsAtMinimum"] ?: NSNull.null};
}

NSString *MultiFishingFailureMessage(NSString *base, const PHOrbBoard &board,
    const PHOrbGoalSet &goals, NSArray *multiAttempts) {
    if (!multiAttempts.count) return base;
    for (NSDictionary *attempt in multiAttempts) {
        NSNumber *goal = attempt[@"shapeRuleGoal"];
        if ([attempt[@"status"] isEqual:@"incompatible-goals"] && [goal isKindOfClass:NSNumber.class] && goal.unsignedIntValue < goals.count)
            return [ShapeRuleFailureMessage(board,goals,goal.unsignedIntValue) stringByAppendingString:@"未開始轉珠。"];
        if ([attempt[@"exactGeometryBound"] boolValue] &&
            [attempt[@"minimumExchangesLowerBound"] unsignedIntValue] > PHOrbMultiFishingMaxExchanges)
            return MonochromeGeometryFailureMessage(goals,[attempt[@"minimumExchangesLowerBound"] unsignedIntValue]);
    }
    NSMutableArray *missing = [NSMutableArray array];
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        const unsigned required = PHOrbFixedGroupDemand(&goals,color,board.height,std::max(3u,unsigned(board.minMatch))).orbs;
        unsigned minimum = 0, maximum = 0;
        PHOrbColorCountRange(&board,color,&minimum,&maximum);
        if (required > maximum && !(board.spinnerColors & (1u << color)))
            [missing addObject:[NSString stringWithFormat:@"%@需 %u 顆，盤面最多 %u 顆，而且轉轉色表沒有此色",
                PHOrbColorTitle(1u << color),required,maximum]];
    }
    if (missing.count) return [NSString stringWithFormat:
        @"%@。等待更久也不會轉出缺少的顏色；沒有開始取色或轉珠。",
        [missing componentsJoinedByString:@"；"]];

    NSUInteger searched = 0, timeRejected = 0, evaluated = 0, slicesExpired = 0, budgetSkipped = 0;
    NSUInteger guideCandidates = 0, guideChecks = 0;
    NSUInteger columnCandidates = 0, columnChecks = 0;
    BOOL columnLimited = NO;
    NSUInteger geometryRequested = 0, geometrySearched = 0, geometrySelected = 0, geometryTimeRejected = 0;
    NSUInteger geometryBudgetSkipped = 0, separatorMinimum = 0, separatorRejected = 0;
    BOOL limited = NO, inventoryIncomplete = NO, anyValidInventory = NO, invalid = NO;
    BOOL geometryLimited = NO, geometryTruncated = NO, geometrySlotsFull = NO;
    unsigned retryBudgetMS = 0;
    NSMutableSet *entryCells = [NSMutableSet set];
    for (NSDictionary *attempt in multiAttempts) {
        if (attempt[@"fishCell"]) [entryCells addObject:attempt[@"fishCell"]];
        if ([attempt[@"soloRetry"] boolValue]) retryBudgetMS = [attempt[@"passBudgetMS"] unsignedIntValue];
        searched += [attempt[@"plansSearched"] unsignedIntegerValue];
        timeRejected += [attempt[@"plansTimeRejected"] unsignedIntegerValue];
        evaluated += [attempt[@"evaluated"] unsignedIntegerValue];
        guideCandidates += [attempt[@"fourTakeGuideCandidates"] unsignedIntegerValue];
        guideChecks += [attempt[@"fourTakeGuideChecks"] unsignedIntegerValue];
        columnCandidates += [attempt[@"columnGuideCandidates"] unsignedIntegerValue];
        columnChecks += [attempt[@"columnGuideChecks"] unsignedIntegerValue];
        columnLimited |= [attempt[@"columnGuideDeadlineReached"] boolValue];
        slicesExpired += [attempt[@"planSlicesExpired"] unsignedIntegerValue];
        budgetSkipped += [attempt[@"plansBudgetSkipped"] unsignedIntegerValue];
        limited |= [attempt[@"searchBudgetExhausted"] boolValue] || [attempt[@"deadline"] boolValue] ||
            [attempt[@"inventoryDeadline"] boolValue];
        inventoryIncomplete |= [attempt[@"inventoryStateLimit"] boolValue] ||
            [attempt[@"planSelectionTruncated"] boolValue] || [attempt[@"inventoryGoalLimit"] boolValue];
        anyValidInventory |= [attempt[@"inventoryValid"] boolValue];
        invalid |= [attempt[@"status"] isEqual:@"invalid"] || [attempt[@"status"] isEqual:@"failed"];
        geometryRequested = std::max(geometryRequested,[attempt[@"geometryRequestedExtra"] unsignedIntegerValue]);
        geometrySelected += [attempt[@"geometrySelectedPlans"] unsignedIntegerValue];
        geometrySearched += [attempt[@"geometryPlansSearched"] unsignedIntegerValue];
        geometryTimeRejected += [attempt[@"geometryPlansTimeRejected"] unsignedIntegerValue];
        geometryBudgetSkipped += [attempt[@"geometryPlansBudgetSkipped"] unsignedIntegerValue];
        geometryLimited |= [attempt[@"geometryDeadlineReached"] boolValue] ||
            [attempt[@"geometryStateLimitReached"] boolValue];
        geometryTruncated |= [attempt[@"geometrySelectionTruncated"] boolValue];
        geometrySlotsFull |= [attempt[@"geometrySlotLimitReached"] boolValue];
        separatorMinimum = std::max(separatorMinimum,[attempt[@"separatorMinimumExchanges"] unsignedIntegerValue]);
        separatorRejected += [attempt[@"separatorPlansRejected"] unsignedIntegerValue];
    }
    // Replace the earlier single-take explanation after multi-take attempts;
    // neither a capped inventory enumeration nor beam failure proves no route.
    NSMutableString *message = [[NSString stringWithFormat:
        @"已按完整目標嘗試連續撈珠（最多 %u 次），檢查 %lu 個轉轉入口，搜尋 %lu 個方案、評估 %lu 個候選；尚未取得同時符合形狀、取色與妨礙處理條件的可執行路徑。",
        PHOrbMultiFishingMaxExchanges,(unsigned long)(entryCells.count ?: multiAttempts.count),(unsigned long)searched,(unsigned long)evaluated] mutableCopy];
    if (retryBudgetMS) [message appendFormat:@"單人盤已追加一輪連撈搜尋，各入口共用 %u ms。方案與候選數含兩輪。",retryBudgetMS];
    if (guideCandidates) [message appendFormat:@"四次取色引導為 %lu 個候選排序，其中 %lu 個在完成交換後核對了全部色相。",
        (unsigned long)guideCandidates,(unsigned long)guideChecks];
    if (columnCandidates) [message appendFormat:@"直行與四連引導為 %lu 個候選排序，其中 %lu 個完成交換並核對了全部色相。",
        (unsigned long)columnCandidates,(unsigned long)columnChecks];
    if (columnLimited) [message appendString:@"直行與四連引導曾用完分配的搜尋時間。"];
    if (!searched && anyValidInventory) [message appendString:@"珠量／可用色表或時間預檢尚未留下可搜尋的方案。"];
    if (timeRejected) [message appendFormat:@"有 %lu 個方案的移動、逐次等待及放手預留超出操作時間。",(unsigned long)timeRejected];
    if (limited) [message appendString:@"本次搜尋／規劃時間額度已用盡。"];
    if (slicesExpired) [message appendFormat:@"有 %lu 個方案用完分配的搜尋時間；單一方案逾時並不代表整體無解。",(unsigned long)slicesExpired];
    if (budgetSkipped) [message appendFormat:@"有 %lu 個方案因分配的時間已用盡而略過，沒有進入路徑搜尋。",(unsigned long)budgetSkipped];
    if (inventoryIncomplete) [message appendString:@"候選保留或狀態上限有截斷，並非窮盡所有可能。"];
    if (separatorMinimum) [message appendFormat:
        @"為隔開指定形狀，至少需 %lu 次換色；這只是必要下限，不保證有可執行路線。已略過 %lu 個分隔珠不足的方案。",
        (unsigned long)separatorMinimum,(unsigned long)separatorRejected];
    if (geometryRequested) {
        if (geometrySearched) [message appendFormat:
            @"也搜尋了 %lu 個以額外取色改善珠子位置的方案（比原補珠方案最多多 %lu 次，總取色仍最多 %u 次），未找到完整路徑。",
            (unsigned long)geometrySearched,(unsigned long)geometryRequested,PHOrbMultiFishingMaxExchanges];
        else if (geometrySelected) [message appendFormat:
            @"已保留 %lu 個額外取色的位置改善方案，但本次尚未進入它們的路徑搜尋。",(unsigned long)geometrySelected];
        else [message appendString:@"本次未保留可供路徑搜尋的額外取色位置改善方案。"];
        if (geometryTimeRejected) [message appendFormat:
            @"其中 %lu 個位置改善方案未通過操作時間預檢。",(unsigned long)geometryTimeRejected];
        if (geometryBudgetSkipped) [message appendFormat:
            @"其中 %lu 個位置改善方案因搜尋時間不足而略過，未計入已搜尋數。",(unsigned long)geometryBudgetSkipped];
        if (geometrySlotsFull) [message appendString:@"原補珠候選已佔用方案名額，限制了可保留的位置改善方案。"];
        if (geometryLimited) [message appendString:@"位置改善規劃達到本次時間或狀態額度。"];
        if (geometryTruncated) [message appendString:@"額外取色候選亦有保留上限。"];
    }
    if (invalid || !anyValidInventory) [message appendString:@"部分入口的資料或重播校驗未通過，請保留診斷紀錄。"];
    [message appendString:@"這不代表手動撈珠無解。未開始轉珠；可用技能改盤或手動處理。"];
    return message;
}
