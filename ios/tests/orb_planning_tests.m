#import "PHOrbPlanning.h"
#include <stdio.h>

static unsigned failures;
static void Check(BOOL ok, const char *message) { if (!ok) { fprintf(stderr, "FAIL: %s\n", message); ++failures; } }
static NSDictionary *Goal(NSString *kind, unsigned colors, unsigned count, unsigned length) {
    return @{@"kind":kind, @"colors":@(colors), @"count":@(count), @"length":@(length)};
}
static NSDictionary *Profile(NSArray *goals) { return @{@"goals":goals, @"warnings":@[], @"unsupported":@[]}; }

#include "orb_recovery_planning_tests.inc"
#include "orb_assist_planning_tests.inc"
#include "orb_enemy_combo_planning_tests.inc"
#include "orb_total_combo_planning_tests.inc"
#include "orb_team_turn_planning_tests.inc"
#include "orb_leader_fixture.h"

static void MultiplayerLeaderPlanningTests(void) {
    PHOrbSnapshot solo = {0}; solo.present = solo.valid = true; solo.identity.entryMode = 1;
    SetLeaderContextFixture(&solo,14242,54198,13834,0);
    solo.leaderContext.teamBank = 0;
    solo.leaderContext.catalogIDs[0] = solo.leaderContext.parameterIDs[0] = 90014342;
    NSDictionary *soloPlan = PHOrbPlanForLeaders(&solo);
    Check([soloPlan[@"available"] boolValue] && [soloPlan[@"goals"] isEqual:@[Goal(@"colors",31,4,0)]] &&
        [soloPlan[@"leaders"][0] containsString:@"固定隊伍"],
        "single-player variants use the actual leader skill and zero-skill helper without a multiplayer bank");
    solo.leaderContext.skillIDs[0] = 120000;
    Check(![PHOrbPlanForLeaders(&solo)[@"available"] boolValue],
        "unknown solo variant leader skills never fall back to the ordinary card profile");
    const unsigned modes[] = {7,11,10}, players[] = {3,4,8};
    for (unsigned mode = 0; mode < 3; ++mode) for (unsigned seat = 0; seat < players[mode]; ++seat) {
        PHOrbSnapshot s = {0}; s.present = s.valid = true; s.phase = 2;
        s.identity.entryMode = modes[mode]; s.identity.multiplayer = 1;
        PHOrbMultiplayerState *m = &s.multiplayer;
        m->kind = PHOrbMultiplayerMode(s.identity.entryMode,1); m->known = m->clockKnown = true;
        m->localSeat = m->viewTeam = seat; m->teamCount = players[mode]; m->turnSerial = mode ? 0 : seat;
        m->localStatus = 3; m->networkFlags = 1; m->connectionState = 2; m->remainingSeconds = 60;
        m->countdownReady = 1; m->clockStart = mode ? 100 : 0; m->clockFlags = mode ? 4 : 0;
        SetLeaderContextFixture(&s,14242,66063,13834,63039);
        NSDictionary *plan = PHOrbPlanForLeaders(&s);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] count] == 3 &&
            [plan[@"goals"] containsObject:Goal(@"pure_column",4,1,0)] &&
            [plan[@"warning"] containsString:@"本機目前隊長"],
            "3/4/8-player local pairs merge the actual native skills with explicit scope");
        PHOrbSnapshot changed = s; changed.multiplayer.viewTeam = (seat + 1) % players[mode];
        Check(![PHOrbPlanForLeaders(&changed)[@"available"] boolValue], "other-player view cannot borrow local leader conditions");
        changed = s; changed.leaderContext.skillIDs[0] = 6196;
        Check(![PHOrbPlanForLeaders(&changed)[@"available"] boolValue], "native unsupported skill blocks even when base-card skill is supported");
        changed.leaderContext.skillIDs[0] = 120000;
        Check(![PHOrbPlanForLeaders(&changed)[@"available"] boolValue], "uncatalogued native skill never falls back to base-card or Combo");
        changed = s; changed.leaderContext.catalogIDs[0] += 1000000;
        changed.leaderContext.skillIDs[0] = 54198;
        plan = PHOrbPlanForLeaders(&changed);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] containsObject:Goal(@"colors",31,4,0)] &&
            ![plan[@"goals"] containsObject:Goal(@"pure_column",4,1,0)] && [plan[@"leaders"][0] containsString:@"固定隊伍"],
            "fixed-team variant uses its own skill instead of the displayed base number");
        changed = s; changed.leaderContext.skillIDs[1] = 0;
        plan = PHOrbPlanForLeaders(&changed);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[Goal(@"pure_column",4,1,0)]],
            "verified zero native helper skill contributes no board requirement");
        if (players[mode] == 4) {
            changed = s; SetExtraLeaderFixture(&changed); plan = PHOrbPlanForLeaders(&changed);
            Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[Goal(@"pure_column",4,1,0)]] &&
                [plan[@"leaders"][1] containsString:@"不提供助人隊長技"],
                "4P extra helper is disclosed and never treated as a missing normal card");
            changed.ordinary = changed.settled = changed.input.valid = changed.automation.valid = true;
            changed.board = RecoverySizedBoard(6,5,5).board;
            changed.assistRecovery.valid = changed.assistRecovery.leaderGoalsKnown = true;
            changed.assistRecovery.leaderSignature = 1;
            changed.assistRecovery.leaderGoals.count = 1;
            changed.assistRecovery.leaderGoals.items[0] = (PHOrbGoal){PHOrbGoalPureColumn,4,1,0};
            NSArray *manual = @[Goal(@"column",4,1,0),Goal(@"match",1,1,3),Goal(@"match",2,1,3),
                Goal(@"match",8,1,3),Goal(@"match",16,1,3),Goal(@"match",32,1,3)];
            NSDictionary *team = PHOrbPlanForTeamTurn(RecoveryBase(manual),&changed,NO);
            Check([team[@"available"] boolValue] && [team[@"goals"] count] == 6 &&
                [team[@"goals"] containsObject:Goal(@"pure_column",4,1,0)] && ![team[@"goals"] containsObject:manual[0]] &&
                [team[@"teamTurnOriginalGoals"] isEqual:manual],
                "a 4P leader's pure wood column covers the saved ordinary column even at the six-goal limit");
            changed.leaderContext.catalogIDs[0] += 1000000;
            changed.leaderContext.skillIDs[0] = 54198;
            changed.leaderContext.skillIDs[1] = 6196;
            plan = PHOrbPlanForLeaders(&changed);
            Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[Goal(@"colors",31,4,0)]] &&
                [plan[@"leaders"][0] containsString:@"固定隊伍"] &&
                [plan[@"leaders"][1] containsString:@"不提供助人隊長技"],
                "fixed 4P leader contributes its own skill while extra helper never requires a leader profile");
            changed.leaderContext.skillIDs[0] = 120000;
            Check(![PHOrbPlanForLeaders(&changed)[@"available"] boolValue],
                "unindexed fixed leader still blocks instead of borrowing the ordinary card skill");
            changed = s; changed.leadersValid = false; memset(&changed.leaderContext,0,sizeof(changed.leaderContext));
            changed.leaderRead.status = PHOrbLeaderReadParameter; changed.leaderRead.catalogID = 1014342;
            plan = PHOrbPlanForLeaders(&changed);
            Check(![plan[@"available"] boolValue] && [plan[@"leaders"] count] == 0 &&
                [plan[@"message"] hasPrefix:@"本機隊長資料讀取未通過校驗"],
                "failed parameter observations are diagnostic only and explain a currently open local window");
            SetLeaderContextFixture(&changed,8388,35997,13834,63039); SetExtraLeaderFixture(&changed);
            changed.leaderContext.catalogIDs[0] = changed.leaderContext.parameterIDs[0] = 9008388;
            plan = PHOrbPlanForLeaders(&changed);
            Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[Goal(@"combo",0,6,0)]],
                "real fixed Volcano Dragon profile is present without a base-card or helper requirement");
            SetLeaderContextFixture(&changed,7170,36017,13834,63039); SetExtraLeaderFixture(&changed);
            changed.leaderContext.catalogIDs[0] = changed.leaderContext.parameterIDs[0] = 9007170;
            plan = PHOrbPlanForLeaders(&changed);
            Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[Goal(@"l",63,1,0),Goal(@"combo",0,6,0)]] &&
                [plan[@"warning"] containsString:@"任意珠種條件只以"],
                "fixed Royal Oak uses an explicit safe six-color L rather than the normal water profile");
            SetLeaderContextFixture(&changed,7625,36024,13834,63039); SetExtraLeaderFixture(&changed);
            changed.leaderContext.catalogIDs[0] = changed.leaderContext.parameterIDs[0] = 9007625;
            plan = PHOrbPlanForLeaders(&changed);
            Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[Goal(@"colors",31,3,0),Goal(@"exact",63,1,5)]] &&
                [plan[@"message"] containsString:@"首批剛好 5 顆"],
                "fixed Fagan retains its exact five instead of silently widening to at least five");
            SetLeaderContextFixture(&changed,14098,52001,13834,0); SetExtraLeaderFixture(&changed);
            changed.leaderContext.catalogIDs[0]=changed.leaderContext.parameterIDs[0]=9014198;
            changed.leaderContext.sourceCatalogIDs[0]=14198;
            plan=PHOrbPlanForLeaders(&changed);
            Check([plan[@"available"] boolValue] && [plan[@"goals"] count]==2 &&
                [plan[@"goals"] containsObject:Goal(@"exact",63,1,5)] &&
                [plan[@"goals"] containsObject:Goal(@"colors",31,3,0)] &&
                ![plan[@"goals"] containsObject:Goal(@"t",31,1,0)],
                "recorded fixed Dain uses native 52001 exact-five plus three colors, not ordinary display-card 65153 light/T requirements");
        }
        SetLeaderContextFixture(&s,14184,65745,14190,65762); plan = PHOrbPlanForLeaders(&s);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] count] == 1 &&
            [plan[@"warning"] containsString:@"技能使用條件未評估"],
            "CIEL board conditions retain the unevaluated skill-use warning in multiplayer");
    }
}

int main(void) {
    @autoreleasepool {
        TeamTurnPlanningTests();
        PHOrbGoalSet goals = {0};
        NSArray *manual = @[Goal(@"l", 4, 1, 0), Goal(@"cross", 32, 1, 0), Goal(@"combo", 0, 7, 0)];
        Check(PHOrbReadGoals(manual, &goals) && goals.count == 3 && [PHOrbGoalsJSON(&goals) isEqual:manual],
              "manual multi-goal plan round-trips without changing meaning");
        NSArray *exact = @[Goal(@"exact",63,1,5),Goal(@"match",63,1,5)];
        Check([PHOrbGoalDescriptionForScope(exact[0],YES) containsString:@"含盤內掉落"] &&
            ![PHOrbGoalDescriptionForScope(exact[0],YES) containsString:@"首批"],
            "effective cascade scope describes exact length without claiming first-removal proof");
        Check(PHOrbReadGoals(exact,&goals) && [PHOrbGoalsJSON(&goals) isEqual:exact] &&
            [PHOrbGoalDescription(exact[0]) containsString:@"首批剛好 5 顆"],
            "copied fixed-team goals preserve exact semantics in manual JSON and descriptions");
        for (id invalid in @[@YES, @"l", NSNull.null, @[@1], @[@{@"kind":@"unknown"}],
            @[Goal(@"l", 64, 1, 0)], @[Goal(@"combo", 1, 7, 0)], @[Goal(@"colors", 3, 3, 0)],
            @[Goal(@"match", 1, 1, 2)], @[Goal(@"exact",1,1,0)], @[Goal(@"exact",1,1,43)],
            @[Goal(@"l", 1, 1, 3)], @[Goal(@"combo", 0, 15, 0)],
            @[Goal(@"l", 1, 1, 0), Goal(@"l", 1, 2, 0)]]) {
            Check(!PHOrbReadGoals(invalid, &goals) && goals.count == 0, "malformed, duplicate, or out-of-range goals are rejected atomically");
        }
        for (id value in @[@YES, @-1, @1.5, @"1", NSNull.null]) {
            NSMutableDictionary *bad = [Goal(@"l", 4, 1, 0) mutableCopy]; bad[@"count"] = value;
            Check(!PHOrbReadGoals(@[bad], NULL), "goal counts require integers, not booleans, fractions or strings");
        }
        NSArray *columns = @[Goal(@"column",4,2,0),Goal(@"pure_column",4,1,0)];
        Check(PHOrbReadGoals(columns,&goals) && [PHOrbGoalsJSON(&goals) isEqual:columns] &&
            [PHOrbGoalDescription(columns[0]) containsString:@"木 整直行"] &&
            [PHOrbGoalDescription(columns[1]) containsString:@"木 獨立整直行"],
            "saved ordinary and independent columns retain their distinct names and counts");

        PHOrbSnapshot state = {0}; state.present = state.valid = state.leadersValid = true;
        state.leaderNumbers[0] = 14242; state.leaderNumbers[1] = 13834;
        NSDictionary *plan = PHOrbPlanForLeaders(&state);
        NSSet *actual = [NSSet setWithArray:plan[@"goals"]];
        Check([plan[@"available"] boolValue] && actual.count == 3 &&
              [actual containsObject:Goal(@"pure_column", 4, 1, 0)] && [actual containsObject:Goal(@"cross", 32, 1, 0)] &&
              [actual containsObject:Goal(@"four", 31, 1, 0)],
              "recorded leader pair yields pure wood column plus heart cross plus attacking-color four-match");
        Check([plan[@"warning"] containsString:@"有效覺醒"] && [plan[@"warning"] containsString:@"追加 Combo"],
              "board plan never claims to have verified awakening activation or leader-added combos");
        PHOrbSnapshot douma = state; douma.leaderNumbers[0] = douma.leaderNumbers[1] = 12832;
        NSDictionary *doumaPlan = PHOrbPlanForLeaders(&douma);
        NSSet *doumaGoals = [NSSet setWithArray:doumaPlan[@"goals"]];
        Check([doumaPlan[@"available"] boolValue] && doumaGoals.count == 2 &&
            [doumaGoals containsObject:Goal(@"match",2,1,5)] && [doumaGoals containsObject:Goal(@"cross",31,1,0)],
            "recorded unchanged Douma leaders yield one water five-match and one attacking-color cross without duplicating both leaders");
        state.leaderNumbers[0] = 13834;
        plan = PHOrbPlanForLeaders(&state);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] count] == 2, "identical leader clauses share the same matches");
        PHOrbSnapshot previous = state;
        state.leaderNumbers[0] = 12572;
        plan = PHOrbPlanForLeaders(&state);
        Check(!PHOrbSameLeaders(&state, &previous) && [plan[@"goals"] containsObject:Goal(@"colors", 31, 4, 0)],
              "new current leader changes the plan instead of retaining a saved recipe or old profile");
        state.leaderNumbers[0] = 3230;
        plan = PHOrbPlanForLeaders(&state);
        Check(![plan[@"available"] boolValue] && [plan[@"goals"] count] == 0 && [plan[@"unsupported"] count] > 0,
              "unsupported poison requirement blocks the entire automatic pair instead of silently dropping a clause");
        state.leaderNumbers[0] = 65000;
        Check(![PHOrbPlanForLeaders(&state)[@"available"] boolValue], "missing card data does not fall back to an unrelated leader");
        state.leadersValid = false;
        Check(![PHOrbPlanForLeaders(&state)[@"available"] boolValue], "read failures cannot reuse earlier leader IDs");
        state.leadersValid = true; state.leaderNumbers[0] = state.leaderNumbers[1] = 1; state.identity.entryMode = 7;
        Check(![PHOrbPlanForLeaders(&state)[@"available"] boolValue], "unrecognized multiplayer selector cannot authorize leader planning");
        state.identity.entryMode = 0; state.leaderNumbers[1] = 2;
        NSDictionary *catalog = @{@"cards":@{@"1":@{@"name":@"A", @"skill":@1}, @"2":@{@"name":@"B", @"skill":@2}},
            @"skills":@{@"1":Profile(@[Goal(@"combo", 0, 5, 0)]), @"2":Profile(@[Goal(@"combo", 0, 7, 0)])}};
        plan = PHOrbPlanForLeaderCatalog(&state, catalog);
        Check([plan[@"available"] boolValue] && [plan[@"goals"] isEqual:@[Goal(@"combo", 0, 7, 0)]],
              "paired minimum-combo clauses merge to the stronger threshold");
        RecoveryPlanningTests();
        AssistPlanningTests();
        EnemyComboPlanningTests();
        TotalComboPlanningTests();
        MultiplayerLeaderPlanningTests();
    }
    printf("Orb planning tests: %s\n", failures ? "FAILED" : "passed");
    return failures ? 1 : 0;
}
