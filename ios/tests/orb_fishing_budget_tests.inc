// Private scheduling contract: fixed shares, no wall-clock expectations and
// no requirement that a particular machine rediscovers a route in a deadline.
static void FishingBudgetTests() {
    // Two dark donors both prefer the one heart target. The other paid
    // return has to reach wood, and the light donor can be left last.
    PHOrbAssistFishingPlan mixed{};
    mixed.exchangeCount = 3;
    mixed.take[2] = 2; mixed.take[5] = 1;
    mixed.leave[4] = 2; mixed.leave[3] = 1;
    PHOrbTimedFishingTiming timing{390,2,6,12,30,PHOrbFishingMinimumCountdown};
    mixed.minimumWaitFrames = FishingInventoryWait(63,mixed,timing);
    Check(mixed.minimumWaitFrames == 157 + 31 + 121 && FishingPlanSteps(mixed,timing,48) == 22,
        "the cheapest mixed order charges distinct targets and donors, with one free last donor");
    timing.allowDonorWindow = false;
    mixed.minimumWaitFrames = FishingInventoryWait(63,mixed,timing);
    Check(mixed.minimumWaitFrames == 471 && !FishingPlanSteps(mixed,timing,48),
        "the same inventory needs all-phase waits on a clock without directed returns");

    PHOrbAssistFishingInventory inventory{};
    inventory.count = 12;
    for (unsigned p = 0; p < inventory.count; ++p) {
        inventory.plans[p].lCounts[3] = 1;
        inventory.plans[p].exchangeCount = 2;
    }
    auto weights = FishingSearchWeights(inventory);
    unsigned total = 0;
    for (unsigned p = 0; p < inventory.count; ++p) total += weights[p];
    Check(weights[0] == 11 && total == 22,
        "twelve donor alternatives for one L allocation reserve half the stage for their first representative");
    for (unsigned p = 1; p < inventory.count; ++p)
        Check(weights[p] == 1,"every other baseline retains a positive equal share instead of being discarded");
    auto remaining = std::chrono::milliseconds(220);
    for (unsigned p = 0; p < inventory.count; ++p) {
        const auto share = remaining * weights[p] / total;
        Check(share.count() == (p ? 10 : 110),
            "consumed fixed shares leave exactly half for the eleven remaining baseline plans");
        remaining -= share; total -= weights[p];
    }
    Check(remaining.count() == 0 && total == 0,"weighted baseline scheduling preserves the original total stage budget");

    inventory.plans[11].lCounts[3] = 0; inventory.plans[11].lCounts[0] = 1;
    weights = FishingSearchWeights(inventory);
    Check(std::all_of(weights.begin(),weights.end(),[](unsigned weight) { return weight == 1; }),
        "a different retained L allocation preserves the original equal time distribution");
    inventory.plans[11] = inventory.plans[0];
    inventory.geometrySelectedPlans = 4;
    for (unsigned p = 8; p < inventory.count; ++p) {
        inventory.plans[p].geometryExtraExchanges = 1;
        inventory.plans[p].lCounts[0] = 1; // Geometry allocation cannot alter the baseline stage.
    }
    weights = FishingSearchWeights(inventory);
    unsigned baselineWeight = 0, geometryWeight = 0;
    for (unsigned p = 0; p < 8; ++p) baselineWeight += weights[p];
    for (unsigned p = 8; p < inventory.count; ++p) geometryWeight += weights[p];
    Check(weights[0] == 7 && baselineWeight == 14 && geometryWeight == 4,
        "baseline weighting excludes geometry plans and leaves their separate reserved stage equally divided");
    for (unsigned count : {0u,1u,2u,3u}) {
        inventory.count = count; inventory.geometrySelectedPlans = 0;
        weights = FishingSearchWeights(inventory);
        for (unsigned p = 0; p < weights.size(); ++p)
            Check(weights[p] == unsigned(p < count),"fewer than four baseline plans retain original equal shares");
    }

    // B17 G31 has four one-take wood L plans interleaved with eight
    // four-take light L plans. All recover four turns with one verified tick.
    PHOrbAssistFishingInventory fallback{};
    fallback.count = 12;
    for (unsigned p = 0; p < fallback.count; ++p) {
        auto &plan = fallback.plans[p];
        const bool wood = p < 5 && p != 1;
        plan.lCounts[wood ? 2 : 3] = 1;
        plan.predictedTurns = 4;
        plan.exchangeCount = wood ? 1 : 4;
    }
    weights = FishingSearchWeights(fallback);
    PrioritizeAssistFallback(fallback,5,weights);
    Check(weights[0] == 11 && std::all_of(weights.begin() + 1,weights.end(),[](unsigned w) { return w == 1; }),
        "the first minimum-take fallback gets half the time while all other alternatives retain a share");
    std::printf("B17 G31 assist fallback weight=%u total=%u\n",weights[0],std::accumulate(weights.begin(),weights.end(),0u));
    fallback.plans[1].exchangeCount = 1;
    weights = FishingSearchWeights(fallback);
    PrioritizeAssistFallback(fallback,5,weights);
    Check(std::all_of(weights.begin(),weights.end(),[](unsigned w) { return w == 1; }),
        "tied minimum-take L allocations share fallback time equally");
    fallback.plans[1].exchangeCount = 4;
    weights[0] = 0;
    PrioritizeAssistFallback(fallback,5,weights);
    Check(!weights[0] && weights[2] == 1,"a rejected donor cannot supply the fourth minimum-take plan");
    fallback.plans[5] = fallback.plans[2];
    fallback.plans[6].predictedTurns = 8;
    fallback.plans[11].geometryExtraExchanges = 1;
    fallback.geometrySelectedPlans = 1;
    PrioritizeAssistFallback(fallback,5,weights);
    Check(!weights[0] && weights[2] == 8 && weights[1] == 1 && weights[6] == 1 && weights[11] == 1,
        "only the nine usable baseline fallback plans contribute to the new first donor's share");
}
