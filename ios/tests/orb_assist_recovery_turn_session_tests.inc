#include "orb_attack_fixture.h"

static void AssistRecoveryTurnSessionTests() {
    NSArray *saved = @[@{@"kind":@"four",@"colors":@8,@"count":@1,@"length":@0},
        @{@"kind":@"four",@"colors":@32,@"count":@1,@"length":@0}];
    auto prepare = [&](FakeOrbEngine *engine) {
        SetAssistBoard(engine,3);
        auto &e = engine->live.assistRecovery;
        e.turnEndTickKnown = e.heartFourKnown = e.leaderGoalsKnown = e.attackAwakeningsKnown = true;
        e.heartFourProviders = 1; e.leaderSignature = 99;
        e.leaderGoals.count = 1; e.leaderGoals.items[0] = {PHOrbGoalMatch,8,1,3};
    };
    for (unsigned injured = 0; injured < 2; ++injured) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; prepare(engine);
        if (injured) engine->live.automation.hp /= 2;
        PHOrbSession *session = AssistSession(engine,AssistSettings(YES,saved));
        Check(UntilPhase(session,engine,@"turnWaiting") && engine->releases == 1,
            "shared recovery turn can execute a minimal leader match and L on a bounded fixture");
        NSDictionary *p = session.snapshot[@"goalPlan"];
        NSArray *attempts = session.snapshot[@"searchTrace"][@"candidateAttempts"];
        BOOL comboScopeStayedUnconstrained = attempts.count > 0;
        for (NSDictionary *attempt in attempts) {
            if ([attempt[@"comboFirstWaveRequired"] boolValue]) comboScopeStayedUnconstrained = NO;
        }
        Check([p[@"assistRecoveryLeaderReduced"] boolValue] && [p[@"assistRecoveryNaturalTick"] isEqual:@1] &&
            ![p[@"enemyComboFirstWave"] boolValue] && [p[@"enemyComboBonusFirstWave"] boolValue] &&
            comboScopeStayedUnconstrained &&
            [p[@"assistRecoveryHeart"] isEqual:(injured ? @"four" : @"full-hp")],
            "assist recovery keeps ordinary Combo unconstrained and first-removal leader bonuses active");
        if (!injured) {
            engine->live.assistRecovery.turns = 0;
            NextOrbTurn(session,engine);
            Check(![session.snapshot[@"goalPlan"][@"assistRecoveryLeaderReduced"] boolValue] &&
                [session.snapshot[@"goalPlan"][@"baseGoals"] isEqual:saved],
                "observed clear restores the saved output recipe on the very next planning pass");
        }
        [session queueStop:@"recovery turn fixture complete"]; Tick(session,engine,Frame());
    }
    // Both colors have five orbs. Moving one dark orb off its corner keeps
    // that inventory but makes a second L impossible with only 3 <-> 4 open.
    enum Scenario { BothReachable, OnlyOneReachable, ComboFallback, FreshEffect, UnknownTick };
    for (Scenario scenario : {BothReachable,OnlyOneReachable,ComboFallback,FreshEffect,UnknownTick}) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; prepare(engine);
        engine->live.automation.hp /= 2;
        auto &e = engine->live.assistRecovery;
        e.turns = 5; e.perColor[3] = e.perColor[4] = 4;
        e.colors[0] = 24; e.awakenings[0] = 4; e.providers[4] = 1;
        e.fresh = scenario == FreshEffect;
        e.turnEndTickKnown = scenario != UnknownTick;
        auto &board = engine->live.board;
        const uint8_t cells[] = {3,1,2,0,1,4, 3,2,0,1,2,4, 3,3,3,4,4,4, 0,1,2,0,1,2, 5,5,5,5,2,0};
        std::copy_n(cells,30,board.types);
        const bool both = scenario == BothReachable;
        if (!both) std::swap(board.types[17],board.types[8]);
        if (scenario == ComboFallback) {
            // Ten lights admit a two-L allocation, but the taped extras cannot form a second group.
            for (unsigned cell : {2u,5u,10u,16u,23u}) board.types[cell] = 3;
            e.colors[0] = 8; e.perColor[4] = e.providers[4] = 0;
            e.attackRoster = AttackRosterFixture(); e.attackRoster.colors = 8;
            e.attackRoster.members[1] = {};
            auto &light = e.attackRoster.members[0];
            std::swap(light.attribute[0],light.attribute[3]);
            auto &combo = engine->live.enemyCombo;
            combo.adjustmentTurns = combo.subtractTurns = 1;
            combo.adjustment = 2; combo.subtract = 1;
            auto &bonus = combo.bonus;
            bonus.valid = true; bonus.count = 2; bonus.attackColors = bonus.colorComboColors = 8;
            bonus.effects[0] = {8,1,PHOrbComboLink,0,3,{}};
            bonus.effects[1] = {76,2,PHOrbComboAwakening,2,1,{}};
        }
        PHOrbSession *session = AssistSession(engine,AssistSettings(YES,saved));
        if (scenario == FreshEffect || scenario == UnknownTick) {
            Check(UntilPhase(session,engine,@"stopped") && !engine->stages && !engine->releases,
                "a single four-turn L cannot cover five turns when the effect is fresh or the tick is unknown");
            continue;
        }
        Check(UntilPhase(session,engine,@"turnWaiting") && engine->releases == 1,
            "five-turn assist recovery releases the best reachable allocation");
        NSDictionary *snapshot = session.snapshot, *plan = snapshot[@"goalPlan"], *trace = snapshot[@"assistRecoveryTrace"];
        Check([plan[@"assistRecoveryChoice"][@"predictedTurns"] isEqual:@(both ? 8 : 4)] &&
            [trace[@"targetLTurns"] isEqual:@(both ? 5 : 4)] && [trace[@"naturalTickCredit"] isEqual:@(both ? 0 : 1)] &&
            [plan[@"assistRecoveryTargetTurns"] isEqual:trace[@"targetLTurns"]] &&
            [plan[@"assistRecoveryNaturalTick"] isEqual:trace[@"naturalTickCredit"]],
            "two reachable Ls cover five turns directly and the one-L fallback alone credits a native tick");
        if (!both) Check([snapshot[@"searchTrace"][@"candidateAttempts"] count] >= 2,
            "the five-turn allocation is tried before falling back to one L and the verified tick");
        if (scenario == ComboFallback) {
            NSDictionary *search = snapshot[@"searchTrace"];
            PHOrbGoalSet first{}, selected{};
            const auto &bonus = engine->live.enemyCombo.bonus;
            // One light L and a heart four give two board Combos. At four total, ATK is 1000 x 1.5 x 1.75.
            Check(PHOrbReadGoals([search[@"candidateAttempts"] firstObject][@"goals"],&first) &&
                PHOrbReadGoals(plan[@"goals"],&selected) &&
                PHOrbGuaranteedComboBonuses(&bonus,&first,6,5,nullptr) == 3 &&
                PHOrbGuaranteedComboBonuses(&bonus,&selected,6,5,nullptr) == 1 &&
                [search[@"attackPreference"][@"comboAdjustment"] isEqual:@2] &&
                [search[@"evaluation"][@"memberAttackBaseline"] isEqual:@2625],
                "one L retains the light leader bonus and native +2/-1 without the two-group badge credit");
        }
        NSDictionary *released = [snapshot[@"executionHistory"] lastObject][@"releaseEvaluation"];
        Check([plan[@"goals"] containsObject:@{@"kind":@"match",@"colors":@8,@"count":@1,@"length":@3}] &&
            [plan[@"goals"] containsObject:saved[1]] && [released[@"goalsMet"] boolValue] && [released[@"hazardsSafe"] boolValue] &&
            [released[@"heartFours"] isEqual:@1] && ([released[@"firstWaveColors"] unsignedIntValue] & 24u) == (both ? 24u : 8u),
            "both recovery tiers retain and release the light leader match and injured team's heart four");
        std::printf("Assist Session %s predicted=%u target=%u tick=%u heartFours=%u releases=%u\n",
            both ? "full" : scenario == ComboFallback ? "combo" : "fallback",
            [plan[@"assistRecoveryChoice"][@"predictedTurns"] unsignedIntValue],[trace[@"targetLTurns"] unsignedIntValue],
            [trace[@"naturalTickCredit"] unsignedIntValue],[released[@"heartFours"] unsignedIntValue],unsigned(engine->releases));
        [session queueStop:@"end five-turn assist fixture"]; Tick(session,engine,Frame());
    }
    // With only cells 15,16,17 open, the left swap forms a dark L and the
    // right swap forms a water four. Both preserve the light L and heart four.
    for (unsigned reachable = 0; reachable < 2; ++reachable) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; SetAssistBoard(engine);
        auto &state = engine->live;
        const uint8_t cells[] = {3,2,0,4,4,4, 3,0,2,4,1,2, 3,3,3,2,4,1, 2,0,2,0,1,0, 5,5,5,5,1,2};
        auto &board = state.board;
        std::copy_n(cells,30,board.types);
        if (!reachable) std::swap(board.types[1],board.types[17]); // Four water remain, with no reachable line.
        board.fixedStart = 17;
        board.tapeMask = ((UINT64_C(1) << 30) - 1) & ~(UINT64_C(7) << 15);
        for (unsigned i = 0; i < 30; ++i) board.flags[i] = (board.tapeMask & (UINT64_C(1) << i)) ? PHOrbFlagTape : 0;
        state.automation.hp = state.automation.maximumHP / 2;
        auto &e = state.assistRecovery;
        e.perColor[4] = 2; e.providers[4] = 1;
        e.attackAwakeningsKnown = e.heartFourKnown = true;
        e.attackFour[1] = 3; e.heartFourProviders = 1;
        NSArray *recipe = @[@{@"kind":@"match",@"colors":@8,@"count":@1,@"length":@3}];
        PHOrbSession *session = AssistSession(engine,AssistSettings(YES,recipe));
        Check(UntilPhase(session,engine,@"turnWaiting") && engine->releases == 1,
            "an unreachable optional four retains an executable assist recovery");
        NSDictionary *snapshot = session.snapshot, *search = snapshot[@"searchTrace"];
        NSArray *attempts = search[@"candidateAttempts"];
        NSDictionary *released = [snapshot[@"executionHistory"] lastObject][@"releaseEvaluation"];
        Check(attempts.count == 2 && [attempts[0][@"status"] isEqual:@"solved"] && [attempts[1][@"status"] isEqual:@"solved"] &&
            [released[@"goalsMet"] boolValue] && [released[@"hazardsSafe"] boolValue] && [released[@"heartFours"] unsignedIntValue] &&
            [released[@"effectiveAttackFourColors"] isEqual:@(reachable ? 2 : 0)],
            "both legal L allocations are compared and only a reachable separate water four earns attack credit");
        if (reachable) Check([search[@"selectedAttemptIndex"] isEqual:@1] &&
            [snapshot[@"goalPlan"][@"assistRecoveryChoice"][@"counts"][3] isEqual:@1],
            "the light L and water four supersede the already solved dark L allocation");
        [session queueStop:@"end assist allocation comparison"];
    }
    for (unsigned fault = 0; fault < 5; ++fault) {
        FakeOrbEngine *engine = [FakeOrbEngine new]; prepare(engine);
        PHOrbSession *session = AssistSession(engine,AssistSettings(YES,saved));
        Check(UntilPhase(session,engine,@"arming"),"shared recovery fixture reaches input boundary");
        if (fault == 0) --engine->live.automation.hp;
        if (fault == 1) ++engine->live.automation.maximumHP;
        if (fault == 2) engine->live.assistRecovery.heartFourProviders = 0;
        if (fault == 3) ++engine->live.assistRecovery.leaderSignature;
        if (fault == 4) engine->live.assistRecovery.fresh = true;
        Check(UntilPhase(session,engine,@"stopped") && !engine->stages,
            "HP, cap, healing provider, leader source or native tick changes revoke pre-input plans");
    }
    FakeOrbEngine *engine = [FakeOrbEngine new]; prepare(engine); engine->dropHPOnStart = YES;
    PHOrbSession *session = AssistSession(engine,AssistSettings(YES,saved));
    Check(UntilPhase(session,engine,@"stopped") && engine->releases == 1 && !engine->live.dragged,
        "an HP change while holding cancels the recovery route and retains owned cleanup release");
}
