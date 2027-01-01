#include <cmath>

static void SearchAttemptPolicyTests() {
    // Model elapsed work, independent of the host's beam speed. The 0.5.107
    // 5,550 ms failed generation retained no per-stage split.
    const PHOrbSoloSearchBudget recipe{800, PHOrbSoloRetryMilliseconds};
    Check(recipe.remainingMS(0) == 2800 && recipe.carryMS(2) == 2000 && recipe.carryMS(800) == 2000 &&
        recipe.carryMS(1400) == 1400 && !recipe.carryMS(5550) && !recipe.remainingMS(UINT64_MAX),
        "only elapsed work beyond the tier base debits the shared supplement, saturating on overrun");
    Check(recipe.retryMS(800,800,0) == 2000 && recipe.retryMS(800,800,1) == 1200 &&
        !recipe.retryMS(800,800,2) && !recipe.retryMS(2000,800,0) && !recipe.retryMS(2800,800,0),
        "reserving fishing stages cannot authorize an equal, shorter or exhausted retry");
    const unsigned firstColor = recipe.initialMS(800,2);
    const unsigned nextColor = recipe.initialMS(800 + firstColor,1);
    Check(firstColor == 666 && nextColor == 667 && recipe.initialMS(800 + firstColor + nextColor,0) == 667 &&
        !recipe.retryMS(800 + firstColor,firstColor,2) && !recipe.initialMS(2800,0),
        "two single-take colours and the multi-take pass each retain a share after an ordinary timeout");
    Check(recipe.initialMS(0,0) == 800 && recipe.retryMS(800,800,0) == 2000 && recipe.retryMS(802,800,0) == 1998,
        "a two-spinner inventory rejection still lets a time-limited Himmel plan draw the unused extension");
    const PHOrbSoloSearchBudget leader{800, recipe.carryMS(2400)};
    const PHOrbSoloSearchBudget shield{800, leader.carryMS(1200)};
    Check(leader.remainingMS(0) == 1200 && leader.initialMS(800,0) == 400 && shield.remainingMS(0) == 800 &&
        shield.initialMS(0,1) == 400 && !shield.retryMS(800,800,0),
        "leader and shield tiers retain their base after earlier searches spend the supplement");
    const PHOrbSoloSearchBudget spinnerRecipe{800, PHOrbSoloRetryMilliseconds, true};
    const PHOrbSoloSearchBudget spinnerLeader{800, spinnerRecipe.carryMS(2400), true};
    const PHOrbSoloSearchBudget spinnerShield{800, spinnerLeader.carryMS(1000)};
    Check(spinnerRecipe.fallbackMS() == 400 && spinnerRecipe.remainingMS(0) == 2400 &&
        spinnerRecipe.initialMS(800,0) == 1600 && !spinnerRecipe.retryMS(1600,800,0) &&
        spinnerRecipe.carryMS(2401) == 399 && !spinnerRecipe.carryMS(5550),
        "an eligible fallback keeps half a base, a last pass uses stranded time and actual overrun still debits the pool");
    Check(!spinnerRecipe.retryMS(799,800,1) && spinnerRecipe.initialMS(799,0) == 1601 &&
        spinnerRecipe.retryMS(600,800,1) == 1000 && spinnerRecipe.initialMS(600,0) == 800,
        "a millisecond left over from the first take cannot restart the same beam, but a quarter more can");
    const PHOrbSoloSearchBudget balanced{350, PHOrbSoloRetryMilliseconds};
    Check(!balanced.retryMS(1913,350,0) && balanced.retryMS(1912,350,0) == 438 &&
        balanced.initialMS(1563,0) == 787 && balanced.initialMS(1562,0) == 350,
        "the balanced retry rounds up to 438 ms and the final take uses the exact two-pass boundary");
    Check(spinnerLeader.fallbackMS() == 200 && spinnerLeader.remainingMS(0) == 1000 &&
        spinnerLeader.initialMS(800,2) == 66 && spinnerLeader.initialMS(866,1) == 67 && spinnerLeader.initialMS(933,0) == 67 &&
        spinnerShield.remainingMS(0) == 1000 && spinnerShield.initialMS(800,0) == 200,
        "after a full ordinary search the next two tiers can still try real takes from their shared reserve");
    Check(PHOrbRetryFishingGeometry(0,2,1,false) && PHOrbRetryFishingGeometry(0,0,0,true) &&
        PHOrbRetryFishingGeometry(0,0,1,false),
        "recorded zero-shortage spinner retry retains timed-out or skipped geometry alternatives");
    Check(!PHOrbRetryFishingGeometry(0,0,0,false) && !PHOrbRetryFishingGeometry(1,2,1,true) &&
        !PHOrbRetryFishingGeometry(4,2,1,true),
        "completed geometry and required-take baselines keep their existing retry allocation");
    PHOrbRoute candidate{}; candidate.count = 2; candidate.deadlineReached = true;
    for (auto status : {PHOrbSolveStatus::GoalsUnmet, PHOrbSolveStatus::Unsafe}) {
        Check(PHOrbDecideSoloRetry(true,false,false,800,status,candidate) == PHOrbSoloRetryDecision::Retry,
            "a timed-out solo failure with a retained candidate may use the longer budget");
        candidate.deadlineReached = false;
        Check(PHOrbDecideSoloRetry(true,false,false,800,status,candidate) == PHOrbSoloRetryDecision::SearchCompleted,
            "a completed failed search does not repeat the same deterministic candidates");
        candidate.deadlineReached = true;
    }
    for (auto status : {PHOrbSolveStatus::Solved, PHOrbSolveStatus::InsufficientOrbs,
            PHOrbSolveStatus::Cancelled, PHOrbSolveStatus::Invalid, PHOrbSolveStatus::NoRoute,
            PHOrbSolveStatus::Failed, PHOrbSolveStatus::IncompatibleGoals})
        Check(PHOrbDecideSoloRetry(true,false,false,800,status,candidate) == PHOrbSoloRetryDecision::Ineligible,
            "terminal and candidate-free statuses cannot acquire a solo retry from a deadline flag");
    Check(PHOrbDecideSoloRetry(false,false,false,800,PHOrbSolveStatus::GoalsUnmet,candidate) == PHOrbSoloRetryDecision::Ineligible &&
        PHOrbDecideSoloRetry(true,true,false,800,PHOrbSolveStatus::GoalsUnmet,candidate) == PHOrbSoloRetryDecision::Ineligible &&
        PHOrbDecideSoloRetry(true,false,true,800,PHOrbSolveStatus::GoalsUnmet,candidate) == PHOrbSoloRetryDecision::Ineligible &&
        PHOrbDecideSoloRetry(true,false,false,PHOrbSoloRetryMilliseconds,PHOrbSolveStatus::GoalsUnmet,candidate) ==
            PHOrbSoloRetryDecision::Ineligible,
        "multiplayer, assist work, cancellation and an already-extended budget retain their retry exclusions");
    for (unsigned count : {0u,1u,unsigned(PHOrbMaxSteps + 2)}) {
        candidate.count = uint8_t(count);
        Check(PHOrbDecideSoloRetry(true,false,false,800,PHOrbSolveStatus::GoalsUnmet,candidate) == PHOrbSoloRetryDecision::Ineligible,
            "a missing or invalid retained route cannot be treated as a timed-out search candidate");
    }

    // Script the observed ordering rather than depending on a host being slow
    // enough to hit a solver deadline: ordinary shortage, then fishing timeout.
    PHOrbSolveOptions options; options.milliseconds = 800; options.steps = 48; options.beam = 512;
    options.goals.count = 2;
    options.goals.items[0] = {PHOrbGoalT,8,1,0}; options.goals.items[1] = {PHOrbGoalFour,32,1,0};
    options.diagonal = options.allowPoisonWithHeartFour = true;
    std::atomic_bool cancel(false);
    unsigned calls = 0;
    PHOrbSearchWithSoloRetry(options,true,false,cancel,
        [&](const PHOrbSolveOptions &trial, PHOrbRoute &output, bool retry) {
            ++calls;
            Check(trial.fishCell < 0 && trial.milliseconds == 800 && !retry && !output.count,
                "ordinary inventory rejection is one fresh attempt without a retry");
            return PHOrbSolveStatus::InsufficientOrbs;
        });
    Check(calls == 1, "ordinary shortage does not consume or preclude a later fishing retry");
    options.fishCell = 6; options.fishColor = 3; options.steps = 36;
    for (const unsigned elapsed : {800u,2000u,5550u}) {
        calls = 0;
        PHOrbSearchWithSoloRetry(options,true,false,cancel,
            [&](const PHOrbSolveOptions &trial, PHOrbRoute &output, bool retry) {
                ++calls;
                Check(trial.milliseconds == (retry ? 1200u : 800u) && trial.fishColor == 3,
                    "a capped single take uses the actual remaining time with the same colour");
                output.count = 2; output.deadlineReached = true;
                return PHOrbSolveStatus::GoalsUnmet;
            }, [&] { return recipe.retryMS(elapsed,options.milliseconds,1); });
        Check(calls == (elapsed == 800 ? 2u : 1u), "only a longer slice can restart a timed-out fishing beam");
    }
    for (unsigned outcome = 0; outcome < 3; ++outcome) {
        PHOrbRoute selected{}; PHOrbSolveStatus selectedStatus = PHOrbSolveStatus::InsufficientOrbs;
        PHOrbSolveOptions selectedOptions; unsigned selectedIndex = 0;
        calls = 0;
        PHOrbSearchWithSoloRetry(options,true,false,cancel,
            [&](const PHOrbSolveOptions &trial, PHOrbRoute &output, bool retry) {
                const unsigned index = ++calls;
                Check(retry == (index == 2) && trial.milliseconds == (retry ? PHOrbSoloRetryMilliseconds : 800u) &&
                    trial.fishCell == 6 && trial.fishColor == 3 && trial.steps == 36 && trial.beam == 512 &&
                    trial.diagonal && trial.allowPoisonWithHeartFour && trial.goals.count == 2 &&
                    trial.goals.items[0].kind == PHOrbGoalT && trial.goals.items[0].colors == 8 &&
                    trial.goals.items[1].kind == PHOrbGoalFour && trial.goals.items[1].colors == 32 && !output.count,
                    "fishing retry changes only the time budget and starts with a fresh output route");
                PHOrbSolveStatus status = PHOrbSolveStatus::GoalsUnmet;
                if (retry && outcome == 2) status = PHOrbSolveStatus::NoRoute;
                else {
                    output.count = 2; output.cells[0] = 5; output.cells[1] = 6;
                    output.fishing = true; output.fishCell = 6; output.fishColor = 3;
                    output.hazardsSafe = true; output.goalCount = 2; output.matchedGoals = 1;
                    output.goalHits[0] = 1; output.deadlineReached = true;
                    if (retry && outcome == 0) {
                        output.goalsMet = true; output.matchedGoals = 2; output.goalHits[1] = 1;
                        status = PHOrbSolveStatus::Solved;
                    }
                }
                if (PHOrbPreferSearchCandidate(status,output,selectedStatus,selected)) {
                    selected = output; selectedStatus = status; selectedOptions = trial; selectedIndex = index;
                }
                return status;
            });
        Check(calls == 2 && selectedIndex == (outcome == 2 ? 1u : 2u) && selected.fishing &&
            selectedOptions.fishCell == 6 && selectedOptions.fishColor == 3 && selectedOptions.steps == 36 &&
            selectedOptions.milliseconds == (outcome == 2 ? 800u : PHOrbSoloRetryMilliseconds),
            "one fishing retry retains matching route, options and attempt identity even when it finds no candidate");
        Check(selectedStatus == (outcome == 0 ? PHOrbSolveStatus::Solved : PHOrbSolveStatus::GoalsUnmet) &&
            selected.goalsMet == (outcome == 0),
            "an equal-progress retry is visible without declaring its unfinished goals solved");
        PHOrbRoute absent{};
        Check(!PHOrbPreferSearchCandidate(PHOrbSolveStatus::InsufficientOrbs,absent,selectedStatus,selected),
            "a later fishing colour rejected for shortage cannot hide a useful earlier fishing attempt");
    }

    for (unsigned scenario = 0; scenario < 7; ++scenario) {
        calls = 0; cancel.store(scenario == 0);
        PHOrbSolveOptions trialOptions = options;
        if (scenario == 6) trialOptions.milliseconds = PHOrbSoloRetryMilliseconds;
        PHOrbSearchWithSoloRetry(trialOptions,scenario != 4,scenario == 5,cancel,
            [&](const PHOrbSolveOptions &, PHOrbRoute &output, bool retry) {
                ++calls; Check(!retry, "ineligible fishing searches do not schedule an extended attempt");
                output.count = scenario == 3 ? 0 : 2;
                output.deadlineReached = scenario != 2;
                if (scenario == 1) cancel.store(true);
                return PHOrbSolveStatus::GoalsUnmet;
            });
        Check(calls == (scenario == 0 ? 0u : 1u),
            "cancellation, completed search, absent candidate, multiplayer, assist and extended budgets suppress fishing retries");
    }
    cancel.store(false);

    PHOrbRoute partial{}; partial.count = 2; partial.hazardsSafe = true; partial.matchedGoals = 1;
    PHOrbRoute unsafe = partial; unsafe.hazardsSafe = false; unsafe.matchedGoals = 2;
    PHOrbRoute solved = partial; solved.goalsMet = true; solved.matchedGoals = 2;
    Check(PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,partial,PHOrbSolveStatus::Unsafe,unsafe) &&
        !PHOrbPreferSearchCandidate(PHOrbSolveStatus::Unsafe,unsafe,PHOrbSolveStatus::GoalsUnmet,partial),
        "failed candidate selection preserves the safer partial route ahead of a hazardous route with more goals");
    Check(PHOrbPreferSearchCandidate(PHOrbSolveStatus::Solved,solved,PHOrbSolveStatus::GoalsUnmet,partial) &&
        !PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,partial,PHOrbSolveStatus::Solved,solved),
        "a complete safe solution takes precedence and cannot be replaced by a failed fishing route");
    PHOrbRoute less = partial; less.matchedGoals = 0;
    Check(!PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,less,PHOrbSolveStatus::GoalsUnmet,partial),
        "a longer retry with fewer completed goals does not discard the better retained candidate");

    PHOrbGoalSet colors{}; colors.count = 2;
    colors.items[0] = {PHOrbGoalColors,31,5,0}; colors.items[1] = {PHOrbGoalMatch,32,1,3};
    auto four = partial; four.goalCount = 2; four.goalHits[0] = 4; four.goalHits[1] = 1;
    auto three = four; three.goalHits[0] = 3;
    Check(!PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,three,PHOrbSolveStatus::GoalsUnmet,four,&colors,&colors) &&
        PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,four,PHOrbSolveStatus::GoalsUnmet,three,&colors,&colors),
        "recorded single-spinner failure retains four colours plus heart ahead of later three colours plus heart");
    Check(PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,four,PHOrbSolveStatus::GoalsUnmet,four,&colors,&colors),
        "an actually equal-progress later attempt remains visible");
    auto extra = four; extra.goalHits[1] = 20;
    Check(PHOrbSearchGoalProgress(extra,colors) == PHOrbSearchGoalProgress(four,colors),
        "overfilling an already complete heart clause cannot compensate for a missing attack colour");
    PHOrbGoalSet firstWaveCombo{}; firstWaveCombo.count = 1;
    firstWaveCombo.items[0] = {PHOrbGoalCombo,0,8,0}; firstWaveCombo.minimumFirstWaveCombos = 5;
    auto lowerFirstWave = partial; lowerFirstWave.goalCount = 1; lowerFirstWave.goalHits[0] = 8;
    lowerFirstWave.firstWaveCombos = 3;
    auto higherFirstWave = lowerFirstWave; higherFirstWave.firstWaveCombos = 4;
    Check(PHOrbSearchGoalProgress(higherFirstWave,firstWaveCombo) > PHOrbSearchGoalProgress(lowerFirstWave,firstWaveCombo) &&
        PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,higherFirstWave,PHOrbSolveStatus::GoalsUnmet,lowerFirstWave,
            &firstWaveCombo,&firstWaveCombo),
        "a candidate meeting more of an independent first-wave Combo floor outranks one with the same total-Combo hit");
    auto floorMet = lowerFirstWave; floorMet.firstWaveCombos = 5; floorMet.matchedGoals = 0;
    auto totalMet = lowerFirstWave; totalMet.matchedGoals = 1;
    Check(PHOrbPreferSearchCandidate(PHOrbSolveStatus::GoalsUnmet,floorMet,PHOrbSolveStatus::GoalsUnmet,totalMet,
        &firstWaveCombo,&firstWaveCombo),
        "meeting the independent first-wave floor outranks a higher total-Combo hit that misses the floor");
    auto differentFirstWave = firstWaveCombo; differentFirstWave.minimumFirstWaveCombos = 4;
    Check(!PHOrbComparableSearchGoals(firstWaveCombo,differentFirstWave),
        "independent first-wave floors with different thresholds cannot be compared as the same retry goal");
    auto different = colors; different.items[0].colors = 15; different.items[0].count = 4;
    Check(!PHOrbComparableSearchGoals(colors,different),
        "different goal masks and requirements have no comparable within-clause diagnostic progress");
    different = colors; different.bonusFirstWave = true;
    Check(!PHOrbComparableSearchGoals(colors,different),"first-removal policy differences prevent unlike progress comparison");
    different = colors; different.firstWaveHearts = true;
    Check(!PHOrbComparableSearchGoals(colors,different),"cascade healing and required first-wave healing have different retry contracts");
    auto hazardous = four; hazardous.hazardsSafe = false;
    Check(!PHOrbPreferSearchCandidate(PHOrbSolveStatus::Unsafe,hazardous,PHOrbSolveStatus::GoalsUnmet,three,&colors,&colors),
        "within-goal progress never overrides hazard safety");
}

static void CheckSearchAttemptTrace(NSDictionary *trace) {
    NSArray<NSDictionary *> *attempts = trace[@"candidateAttempts"];
    const NSInteger selected = [trace[@"selectedAttemptIndex"] integerValue];
    Check(attempts.count > 0 && trace[@"selectedAttemptIndex"] && selected >= 0 && NSUInteger(selected) < attempts.count,
        "completed search identifies the selected attempt by its zero-based index");
    if (!attempts.count || selected < 0 || NSUInteger(selected) >= attempts.count) return;
    uint64_t wallMS = 0, retryMS = 0, evaluated = 0, calls = 0, hits = 0;
    uint64_t attackPasses = 0, attackCandidates = 0, attackImprovements = 0;
    NSNumber *firstSolutionMS = nil;
    unsigned passes = 0, backtracks = 0, deepest = 0, fishingRetries = 0;
    bool deadline = false, complete = true;
    for (NSDictionary *attempt in attempts) {
        for (NSString *key in @[@"budgetMS", @"elapsedMS", @"wallElapsedMS", @"deadline", @"deadlineKnown",
                @"statisticsAvailable", @"evaluated", @"evaluationCalls", @"evaluationCacheHits", @"searchPasses",
                @"firstWaveCombos", @"comboDiversityPasses", @"comboDiversityCandidates", @"comboDiversityRounds",
                @"backtracks", @"exploredDepth", @"stepLimit", @"beam",
                @"fishingRequested", @"fishing", @"diagonal", @"startedAfterMS", @"attackAlternativeMS",
                @"attackAlternativePasses", @"attackAlternativeCandidates", @"attackAlternativeImprovements",
                @"stopStalledAttackAlternatives", @"attackAlternativesStoppedEarly"])
            Check([attempt[key] isKindOfClass:NSNumber.class], "each attempt retains its own limits and search statistics");
        if ([attempt[@"status"] isEqual:@"solved"]) {
            Check([attempt[@"firstSolutionMS"] isKindOfClass:NSNumber.class] && [attempt[@"lastImprovementMS"] isKindOfClass:NSNumber.class],
                "safe solved attempts have numeric solution timestamps even for sub-millisecond routes");
            const double first = [attempt[@"firstSolutionMS"] doubleValue];
            const double last = [attempt[@"lastImprovementMS"] doubleValue];
            Check(first >= 0 && last >= first && last < [attempt[@"wallElapsedMS"] doubleValue] + 1,
                "the first retained solution and final improvement fall within the measured attempt");
            if (!firstSolutionMS) firstSolutionMS = @([attempt[@"startedAfterMS"] doubleValue] + first);
        } else Check(attempt[@"firstSolutionMS"] == NSNull.null && attempt[@"lastImprovementMS"] == NSNull.null,
            "failed, unsafe and candidate-free attempts have no solution timestamps");
        if ([attempt[@"soloRetry"] boolValue]) retryMS += [attempt[@"wallElapsedMS"] unsignedLongLongValue];
        NSDictionary *expansion=attempt[@"beamExpansion"];
        Check([expansion[@"known"] isKindOfClass:NSNumber.class], "each attempt marks whether generic expansion was measured");
        if ([expansion[@"known"] boolValue]) {
            const unsigned peak=[expansion[@"peakWorkers"] unsignedIntValue];
            const unsigned limit=[expansion[@"workerLimit"] unsignedIntValue];
            Check(limit>=1 && limit<=8 && peak<=limit && (![expansion[@"poolBusy"] boolValue] || peak<=1) &&
                [expansion[@"resumedLayers"] unsignedIntValue]<=[expansion[@"parallelLayers"] unsignedIntValue] &&
                [expansion[@"evaluationCallsIncludingExtras"] unsignedLongLongValue]==
                    [attempt[@"evaluationCalls"] unsignedLongLongValue]+[expansion[@"extraEvaluationCalls"] unsignedLongLongValue] &&
                [expansion[@"cacheHitsIncludingExtras"] unsignedLongLongValue]==
                    [attempt[@"evaluationCacheHits"] unsignedLongLongValue]+[expansion[@"extraCacheHits"] unsignedLongLongValue],
                "generic expansion reports bounded worker use and separates accepted and speculative work");
        }
        NSDictionary *pruning=attempt[@"beamSelection"];
        NSArray<NSDictionary *> *samples=pruning[@"samples"];
        const unsigned rounds=[pruning[@"rounds"] unsignedIntValue];
        Check([pruning[@"scope"] isEqual:@"generic-beam-pruning-only"] &&
            [pruning[@"known"] boolValue]==(rounds!=0) && ![pruning[@"repairIsGoalProof"] boolValue] &&
            [samples isKindOfClass:NSArray.class] && samples.count==std::min(unsigned(PHOrbBeamSampleLimit),rounds) &&
            [pruning[@"omittedRounds"] unsignedIntValue]+samples.count==rounds,
            "each attempt exports a bounded, scoped pruning history without claiming a solved goal");
        unsigned previousRound=[pruning[@"omittedRounds"] unsignedIntValue];
        for (NSDictionary *sample in samples) {
            Check([sample[@"round"] unsignedIntValue]==++previousRound &&
                [sample[@"kept"] unsignedIntValue]<=[sample[@"candidates"] unsignedIntValue] &&
                [sample[@"elite"] unsignedIntValue]<=[sample[@"kept"] unsignedIntValue] &&
                [sample[@"repairKept"] unsignedIntValue]<=PHOrbMaxGoals,
                "the pruning ring is exported chronologically with bounded selection counts");
        }
        const bool fishingRequested = [attempt[@"fishingRequested"] boolValue];
        if (fishingRequested) Check(![attempt[@"stopStalledAttackAlternatives"] boolValue],
            "a real take never opts in to ordinary post-solution attack pruning");
        fishingRetries += fishingRequested && [attempt[@"soloRetry"] boolValue];
        const bool hazardFishing = [attempt[@"hazardFishing"] boolValue];
        const bool exchangeSearch = [attempt[@"multiFishing"] boolValue] || hazardFishing;
        if ([attempt[@"evaluationBreakdownKnown"] boolValue]) {
            const auto counted = [attempt[@"evaluationCalls"] unsignedLongLongValue] +
                [attempt[@"evaluationCacheHits"] unsignedLongLongValue];
            const auto evaluatedCount = [attempt[@"evaluated"] unsignedLongLongValue];
            // Ordinary alternate guidance may evaluate a candidate again in
            // the canonical scale. Exchange searches count each lookup once.
            Check(exchangeSearch ? counted == evaluatedCount : counted >= evaluatedCount,
                "known counts include cache hits and any extra canonical score evaluations");
        }
        if (exchangeSearch && ![attempt[@"status"] isEqual:@"invalid"] && ![attempt[@"status"] isEqual:@"failed"])
            Check([attempt[@"evaluationBreakdownKnown"] boolValue],
                "exchange searches report the layout cache breakdown even without a retained route");
        NSArray<NSDictionary *> *exchanges = attempt[@"exchanges"];
        const bool hasSingleColor = !exchangeSearch || exchanges.count;
        Check(fishingRequested ? [attempt[@"fishCell"] isKindOfClass:NSNumber.class] &&
            (hasSingleColor ? [attempt[@"fishColor"] isKindOfClass:NSNumber.class] : !attempt[@"fishColor"]) :
            !attempt[@"fishCell"] && !attempt[@"fishColor"],
            "only single-color requests and retained exchanges name a take color");
        if (exchangeSearch && exchanges.count) Check([attempt[@"fishColor"] isEqual:exchanges.firstObject[@"take"]],
            "a retained exchange list names its first take as the representative color");
        if (hazardFishing) {
            Check(fishingRequested && ![attempt[@"multiFishing"] boolValue] &&
                [exchanges isKindOfClass:NSArray.class] && exchanges.count <= PHOrbRouteMaxHazardReturns &&
                (exchanges.count != 0) == [attempt[@"statisticsAvailable"] boolValue],
                "a hazard search records only the exchanges of its retained candidate");
            for (NSDictionary *change in exchanges) {
                const unsigned take = [change[@"take"] unsignedIntValue];
                const unsigned colors = [change[@"takeColors"] unsignedIntValue];
                const unsigned leave = [change[@"leave"] unsignedIntValue];
                Check([change[@"take"] isKindOfClass:NSNumber.class] && take < PHOrbBasicTypes &&
                    !(colors & ~63u) && (colors & (1u << take)) && leave >= PHOrbJammer && leave <= PHOrbBomb,
                    "each hazard exit has a certified basic-color take and a hazard donor");
            }
        }
        if ([attempt[@"statisticsAvailable"] boolValue]) {
            Check([attempt[@"path"] isKindOfClass:NSArray.class] && [attempt[@"path"] count] >= 2 &&
                [attempt[@"goalHits"] isKindOfClass:NSArray.class] &&
                [attempt[@"goalHits"] count] == [attempt[@"goals"] count] &&
                [attempt[@"goalCount"] unsignedIntegerValue] == [attempt[@"goals"] count],
                "every retained candidate includes its own path and per-goal result, including failed fishing attempts");
            for (NSString *key in @[@"goalsMet",@"matchedGoals",@"hazardsSafe"])
                Check([attempt[key] isKindOfClass:NSNumber.class], "candidate outcome flags accompany per-goal diagnostics");
        } else {
            Check(!attempt[@"path"] && !attempt[@"goalHits"] && !attempt[@"goalsMet"] &&
                !attempt[@"matchedGoals"] && !attempt[@"goalCount"] && !attempt[@"hazardsSafe"],
                "inventory failures do not fabricate evaluated goal results or an executable path");
        }
        wallMS += [attempt[@"wallElapsedMS"] unsignedLongLongValue];
        attackPasses += [attempt[@"attackAlternativePasses"] unsignedLongLongValue];
        attackCandidates += [attempt[@"attackAlternativeCandidates"] unsignedLongLongValue];
        attackImprovements += [attempt[@"attackAlternativeImprovements"] unsignedLongLongValue];
        evaluated += [attempt[@"evaluated"] unsignedLongLongValue];
        calls += [attempt[@"evaluationCalls"] unsignedLongLongValue];
        hits += [attempt[@"evaluationCacheHits"] unsignedLongLongValue];
        passes += [attempt[@"searchPasses"] unsignedIntValue];
        backtracks += [attempt[@"backtracks"] unsignedIntValue];
        deepest = std::max(deepest,[attempt[@"exploredDepth"] unsignedIntValue]);
        deadline |= [attempt[@"deadline"] boolValue];
        complete &= [attempt[@"statisticsAvailable"] boolValue] && [attempt[@"evaluationBreakdownKnown"] boolValue];
    }
    NSDictionary *chosen = attempts[NSUInteger(selected)];
    if ([chosen[@"fishing"] boolValue]) Check([trace[@"fishCell"] isEqual:chosen[@"fishCell"]] &&
        [trace[@"fishColor"] isEqual:chosen[@"fishColor"]] && [trace[@"fishing"] boolValue],
        "selected fishing coordinates survive even when the candidate cannot be released");
    if ([trace[@"hazardFishingSelected"] boolValue]) Check([chosen[@"hazardFishing"] boolValue] &&
        ![trace[@"multiFishingSelected"] boolValue] && [chosen[@"exchanges"] isEqual:trace[@"fishingExchanges"]] &&
        [trace[@"evaluation"][@"scope"] isEqual:@"all-allowed-takes-target-independent-other-shared-phases"],
        "the selected hazard attempt retains the complete exchange list and covers all certified takes");
    for (NSString *key in @[@"elapsedMS", @"deadline", @"deadlineKnown", @"statisticsAvailable", @"evaluated",
            @"evaluationCalls", @"evaluationCacheHits", @"searchPasses", @"backtracks", @"exploredDepth", @"stepLimit", @"beam", @"beamSelection", @"beamExpansion", @"fiveGroupGuide"])
        Check([trace[key] isEqual:chosen[key]], "selected-route statistics come from the chosen attempt, not the last attempt");
    Check([trace[@"selectedStatus"] isEqual:chosen[@"status"]] && [trace[@"selectedBudgetMS"] isEqual:chosen[@"budgetMS"]] &&
        [trace[@"selectedWallElapsedMS"] isEqual:chosen[@"wallElapsedMS"]] &&
        [trace[@"statisticsScope"] isEqual:@"selected-attempt"] && [trace[@"budgetMS"] isEqual:trace[@"initialBudgetMS"]],
        "initial job budget is distinct from the chosen attempt's budget and elapsed time");
    Check([trace[@"fishingRetries"] isKindOfClass:NSNumber.class] &&
        [trace[@"fishingRetries"] unsignedIntValue] == fishingRetries,
        "fishingRetries counts every fishing retry attempt");
    Check([trace[@"totalElapsedMS"] unsignedLongLongValue] >= wallMS,
        "the complete job covers the summed wall time of its search attempts");
    NSDictionary *timing = trace[@"stageTiming"];
    NSArray<NSDictionary *> *directions = timing[@"attackDirections"];
    Check([directions isKindOfClass:NSArray.class] && directions.count == attackPasses,
        "attack direction receipts cover every attempted pass, including link rescue");
    NSUInteger cursor = 0;
    for (NSUInteger i = 0; i < attempts.count; ++i) {
        NSDictionary *attempt = attempts[i];
        unsigned candidates = 0, improvements = 0;
        double elapsed = 0;
        const unsigned count = [attempt[@"attackAlternativePasses"] unsignedIntValue];
        for (unsigned j = 0; j < count && cursor < directions.count; ++j) {
            NSDictionary *direction = directions[cursor++];
            const bool rescue = [direction[@"linkRescue"] boolValue];
            const bool hypothetical = [direction[@"pastOneStallStop"] boolValue];
            Check([direction[@"attemptIndex"] isEqual:@(i)] && direction[@"goal"][@"kind"] &&
                [direction[@"skippedRescores"] unsignedIntValue] <= [direction[@"candidates"] unsignedIntValue] &&
                (!hypothetical || (j && !rescue && [attempt[@"stopStalledAttackAlternatives"] boolValue])) &&
                (rescue ? direction[@"elapsedMS"] == NSNull.null : [direction[@"elapsedMS"] isKindOfClass:NSNumber.class]),
                "each direction carries its attempt, optional goal, comparison scope and timer");
            candidates += [direction[@"candidates"] unsignedIntValue];
            improvements += [direction[@"improved"] boolValue];
            if (!rescue) elapsed += [direction[@"elapsedMS"] doubleValue];
        }
        Check(candidates == [attempt[@"attackAlternativeCandidates"] unsignedIntValue] &&
            improvements == [attempt[@"attackAlternativeImprovements"] unsignedIntValue] &&
            std::abs(elapsed - [attempt[@"attackAlternativeMS"] doubleValue]) < 0.0001,
            "per-direction receipts reconcile to their own attempt, with only post-solution time charged");
    }
    Check([timing[@"attackAlternativePasses"] isEqual:(complete ? @(attackPasses) : (id)NSNull.null)] &&
        [timing[@"attackAlternativeCandidates"] isEqual:(complete ? @(attackCandidates) : (id)NSNull.null)] &&
        [timing[@"attackAlternativeImprovements"] isEqual:(complete ? @(attackImprovements) : (id)NSNull.null)],
        "attack counters cover all attempts in the timed generation and stay unknown for partial totals");
    Check([timing[@"hazardFishingMS"] isKindOfClass:NSNumber.class] &&
        [timing[@"ordinaryMS"] unsignedLongLongValue] + [timing[@"singleFishingMS"] unsignedLongLongValue] +
        [timing[@"multiFishingMS"] unsignedLongLongValue] + [timing[@"hazardFishingMS"] unsignedLongLongValue] +
        [timing[@"attackRefinementMS"] unsignedLongLongValue] ==
            [trace[@"totalElapsedMS"] unsignedLongLongValue] && [timing[@"retryMS"] isEqual:@(retryMS)] &&
        [timing[@"firstSolutionMS"] isEqual:firstSolutionMS ?: (id)NSNull.null],
        "stage intervals cover the generation exactly and include the wait for earlier failed attempts before the first solution");
    Check([trace[@"totalEvaluated"] unsignedLongLongValue] == evaluated &&
        [trace[@"totalEvaluationCalls"] unsignedLongLongValue] == calls &&
        [trace[@"totalEvaluationCacheHits"] unsignedLongLongValue] == hits &&
        [trace[@"totalSearchPasses"] unsignedIntValue] == passes &&
        [trace[@"totalBacktracks"] unsignedIntValue] == backtracks &&
        [trace[@"maximumExploredDepth"] unsignedIntValue] == deepest &&
        [trace[@"anyAttemptDeadlineReached"] boolValue] == deadline &&
        [trace[@"totalStatisticsComplete"] boolValue] == complete,
        "whole-job totals include all attempts without claiming a complete count for candidate-free failures");
    Check([NSJSONSerialization isValidJSONObject:trace], "attempt diagnostics remain JSON serializable");
}
