// Model the optional solo entry point without changing the live board or its charge.
@interface CooldownDebugEngine : FixedTestEngine {
@public
    NSUInteger debugCalls, debugProbes, automationReads;
    NSDictionary *rejection, *probeRejection;
}
@end
@implementation CooldownDebugEngine
- (BOOL)readAutomation:(PHOrbSnapshot *)state frame:(PHBattleFrame)frame reason:(NSString **)reason {
    const BOOL read = [super readAutomation:state frame:frame reason:reason];
    if (read && state->automation.valid) ++automationReads;
    return read;
}
- (PHOrbSkillResult)soloSkillIgnoringCooldown:(NSUInteger)slot request:(PHOrbSkillRequest)request
    expected:(const PHOrbSnapshot *)expected frame:(PHBattleFrame)frame probe:(BOOL)probe
    diagnostics:(NSDictionary **)diagnostics reason:(NSString **)reason {
    if (slot >= 6 || live.multiplayerDisabled || live.multiplayer.kind != PHOrbMultiplayerNone || live.identity.sourceMode ||
        !PHBattleIsSinglePlayer(live.identity.entryMode,live.identity.multiplayer)) {
        Check(false,"debug skill dispatch requires an ordinary solo slot");
        return PHOrbSkillRejected;
    }
    if (probe) {
        ++debugProbes;
        if (probeRejection) {
            if (diagnostics) *diagnostics = probeRejection;
            return PHOrbSkillRejected;
        }
        return [self fixedSkillReadiness:slot request:request expected:expected frame:frame reason:reason];
    }
    ++debugCalls;
    if (rejection) {
        if (diagnostics) *diagnostics = rejection;
        return PHOrbSkillRejected;
    }
    const uint16_t minimum = std::exchange(minimumSkillCharge[slot],0);
    const auto before = skillOrder.size();
    PHOrbSkillResult result = [super useSkill:slot request:request expected:expected frame:frame reason:reason];
    minimumSkillCharge[slot] = minimum;
    if (diagnostics) *diagnostics = @{@"applied":@YES,@"originalCharge":@(live.automation.members[slot].charge),
        @"targetCharge":@(minimum),@"nativeStartCalled":@(before != skillOrder.size()),@"restored":@YES,@"selectionRestored":@YES};
    return result;
}
@end

static void CooldownRejectionSessionTests() {
    NSDictionary *clean = @{@"nativeStartCalled":@NO,@"restored":@YES,@"selectionRestored":@YES};
    NSMutableDictionary *rule = [PHOrbDefaultSkillRule() mutableCopy];
    rule[@"required"] = @YES; rule[@"once"] = @YES; rule[@"group"] = @1; rule[@"intervalMode"] = @"accepted";
    for (NSDictionary *rejection in @[clean, @{@"restored":@YES,@"selectionRestored":@YES},
        @{@"nativeStartCalled":@0,@"restored":@YES,@"selectionRestored":@YES},
        @{@"nativeStartCalled":@NO,@"restored":@NO,@"selectionRestored":@YES},
        @{@"nativeStartCalled":@NO,@"restored":@YES,@"selectionRestored":@NO},
        @{@"nativeStartCalled":@YES,@"restored":@YES,@"selectionRestored":@YES}]) {
        auto engine = [CooldownDebugEngine new];
        PHOrbSession *session = AutomaticSession(engine,@[rule]);
        [session stopByUser]; engine->rejection = rejection;
        Check([session configureIgnoreSkillCooldown:@YES],"enable solo debug for a rejected start");
        [session queueAutomatic];
        Check(UntilPhase(session,engine,@"stopped") && engine->debugCalls == 1,"a rejected start always stops Auto");
        const bool retry = rejection == clean;
        NSDictionary *timing = session.snapshot[@"ruleTiming"];
        Check([session.snapshot[@"usedSkillGroups"] boolValue] == !retry &&
            [timing[@"ruleLastUseTurns"][0] boolValue] == !retry && [timing[@"groupLastUseTurns"][0] boolValue] == !retry,
            "only a fully restored pre-start refusal leaves the slot, group and intervals free");
        engine->rejection = nil; [session queueAutomatic];
        Check(UntilPhase(session,engine,retry ? @"skillWaiting" : @"stopped") && engine->debugCalls == (retry ? 2u : 1u) &&
            engine->skillOrder.size() == (retry ? 1u : 0u),"only an untouched once rule can run on explicit restart");
        [session stopByUser];
    }

    auto engine = [CooldownDebugEngine new];
    NSDictionary *profile = PlanSessionProfile();
    PHOrbSession *session = PlanSession(engine,profile);
    [session stopByUser]; engine->rejection = clean;
    Check([session configureIgnoreSkillCooldown:@YES],"enable debug for the first opening attempt");
    [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && [session.snapshot[@"opening"][@"lastCooldownDebug"] isEqual:clean] &&
        ![session.snapshot[@"opening"][@"inFlight"] boolValue] && ![session.snapshot[@"opening"][@"steps"] count] &&
        [session.snapshot[@"canSetIgnoreSkillCooldown"] boolValue],"a clean opening refusal keeps evidence without a phantom step");
    engine->rejection = nil; engine->unavailableSkills[4] = YES; [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && ![session.snapshot[@"opening"][@"steps"] count] &&
        [session.snapshot[@"opening"][@"lastCooldownDebug"][@"originalCharge"] isEqual:@5],
        "an unavailable opening skill also retains its own cooldown trace");
    engine->unavailableSkills[4] = NO; [session queueAutomatic];
    DrivePlanOpening(session,engine,@[profile[@"opening"][0],profile[@"opening"][1]]);
    Check([session.snapshot[@"opening"][@"completed"] isEqual:@2],"the same opening restarts from step one after a clean refusal");
    [session stopByUser];
    ++engine->live.automation.skillUses; // Manual 60998 changes neither form nor equipment.
    engine->live.automation.members[3].charge = 0; engine->minimumSkillCharge[3] = 6;
    [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && engine->skillOrder == std::vector<NSUInteger>{4,0} &&
        [session.snapshot[@"opening"][@"completed"] isEqual:@2],"a manual non-transforming assist cannot be replayed with debug");

    engine = [CooldownDebugEngine new]; profile = MutableFixedSessionProfile(engine);
    NSMutableDictionary *stage = profile[@"fixedPlan"][@"floors"][0][@"variants"][0][@"stages"][0];
    NSDictionary *action = stage[@"actions"][0]; stage[@"actions"] = @[action,action,action];
    session = StartFixedTest(engine,profile); [session stopByUser]; engine->rejection = clean;
    Check([session configureIgnoreSkillCooldown:@YES],"enable debug for a fixed sequence");
    [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && ![session.snapshot[@"fixedPlanProgress"][@"consumed"] boolValue] &&
        engine->debugCalls == 1,"a clean refusal of the first fixed action permits an explicit restart");
    engine->rejection = nil; [session queueAutomatic];
    for (unsigned i = 0; i < 2; ++i)
        Check(UntilPhase(session,engine,@"fixedSkillWaiting") && UntilPhase(session,engine,@"autoWaiting"),
            "a confirmed fixed step permits the next declared use of the same slot");
    engine->rejection = clean;
    Check(UntilPhase(session,engine,@"stopped") && [session.snapshot[@"fixedPlanProgress"][@"consumed"] boolValue] &&
        engine->debugCalls == 4 && engine->skillOrder == std::vector<NSUInteger>{0,0},
        "a later clean refusal never erases an earlier consumed fixed step");

    engine = [CooldownDebugEngine new]; session = StartFixedTest(engine,FixedSessionProfile(engine));
    [session stopByUser]; Check([session configureIgnoreSkillCooldown:@YES],"enable debug for fixed readiness failures");
    engine->unavailableSkills[0] = YES; [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && ![session.snapshot[@"fixedPlanProgress"][@"consumed"] boolValue],
        "an unready required skill does not consume the plan");
    engine->unavailableSkills[0] = NO; engine->probeRejection = clean; [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && ![session.snapshot[@"fixedPlanProgress"][@"consumed"] boolValue],
        "a fully restored readiness refusal also permits a new explicit attempt");
    engine->probeRejection = @{@"nativeStartCalled":@NO,@"restored":@NO,@"selectionRestored":@YES};
    [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && [session.snapshot[@"fixedPlanProgress"][@"consumed"] boolValue] &&
        [session.snapshot[@"fixedPlanProgress"][@"lastCooldownDebug"] isEqual:engine->probeRejection],
        "an unverified charge restoration freezes the probe evidence even without a cast");
    engine->probeRejection = nil; [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && engine->debugProbes == 3 && !engine->debugCalls,
        "a stopped fixed plan never repeats a probe with uncertain restoration");
}

static void CooldownReceiptSessionTests() {
    NSMutableDictionary *rule = [PHOrbDefaultSkillRule() mutableCopy];
    rule[@"required"] = @YES; rule[@"source"] = @"body"; rule[@"skill"] = @700;
    NSDictionary *settings = @{@"quality":@"fast",@"mode":@"combo",@"goals":@[],@"rules":@[rule]};
    enum Receipt { ChangedCount, FloorClear, OrdinaryReset };
    for (Receipt receipt : {ChangedCount,FloorClear,OrdinaryReset}) {
        auto engine = [CooldownDebugEngine new];
        NSDictionary *fixed = FixedSessionLibrary(FixedSessionProfile(engine));
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        Check([session configureSettings:settings] && [session configureIgnoreSkillCooldown:@(receipt != OrdinaryReset)],
            "select the same slot and body for the ordinary rule and the fixed plan");
        Tick(session,engine,Frame()); [session queueAutomatic];
        Check(UntilPhase(session,engine,@"skillWaiting"),"one skill enters the receipt window");
        auto &state = engine->live.automation;
        engine->skillFrames = 0; state.skillUses = 1; Tick(session,engine,Frame());
        engine->live.phase = 2; state.busy = false; state.members[0].state = 0;
        if (receipt == FloorClear) ++engine->live.wave;
        state.skillUses = receipt == ChangedCount ? 2 : 0;
        if (receipt == OrdinaryReset) {
            Check(UntilPhase(session,engine,@"autoWaiting") && !engine->debugCalls && [session.snapshot[@"autoSkills"] isEqual:@1],
                "with debug disabled the ordinary rule retains its earlier acknowledgement");
            [session stopByUser];
            Check([session configureProfiles:fixed] && [session configureIgnoreSkillCooldown:@YES],
                "enable debug for the fixed plan on the same board after the counter resets");
            [session queueAutomatic];
            Check(UntilPhase(session,engine,@"stopped") && !engine->debugProbes && !engine->debugCalls && engine->skillAttempts == 1 &&
                [session.snapshot[@"fixedPlanProgress"][@"pending"][@"skill"] isEqual:@700],
                "a same-floor counter reset blocks probing the ambiguous slot even when debug was enabled later");
            continue;
        }
        Check(UntilPhase(session,engine,receipt == FloorClear ? @"autoWaiting" : @"stopped") &&
            [session.snapshot[@"skillUseHistory"] count] == (receipt == FloorClear ? 1u : 0u) && engine->debugCalls == 1,
            "a transient +1 survives a floor clear but cannot confirm a changed same-floor count");
        [session stopByUser];
    }

    for (bool fixedFirst : {false,true}) for (bool zeroSwap : {false,true}) {
        auto engine = [CooldownDebugEngine new]; engine->failSkillAck = YES;
        NSDictionary *fixed = FixedSessionLibrary(FixedSessionProfile(engine));
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        Check([session configureIgnoreSkillCooldown:@(fixedFirst)] &&
            (fixedFirst ? [session configureProfiles:fixed] : [session configureSettings:settings]),
            "select the first strategy for the missing receipt");
        Tick(session,engine,Frame()); [session queueAutomatic];
        Check(UntilPhase(session,engine,@"stopped") && engine->skillOrder.size() == 1 && !engine->live.automation.skillUses,
            "the first strategy sends a skill without an acknowledgement");
        engine->failSkillAck = NO;
        Check([session configureIgnoreSkillCooldown:@(!fixedFirst)] &&
            [session configureProfiles:fixedFirst ? PHOrbDefaultProfiles() : fixed] && [session configureSettings:settings],
            "change both the strategy and cooldown switch at the same B1 board");
        [session queueAutomatic];
        Check(UntilPhase(session,engine,@"stopped") && engine->skillAttempts == 1 &&
            engine->debugProbes == (fixedFirst ? 1u : 0u) && !engine->stages,
            "a strategy change never reissues an unconfirmed slot on the same turn");
        const NSUInteger reads = engine->automationReads;
        ObservedManualPuzzle(session,engine,zeroSwap);
        Check(engine->automationReads == reads + (zeroSwap ? 3u : 2u),
            "the passive observer reads native automation during the drag, resolve and idle frames before restart");
        [session queueAutomatic];
        Check(UntilPhase(session,engine,fixedFirst ? @"skillWaiting" : @"fixedSkillWaiting") && engine->skillAttempts == 2,
            "a resolved manual puzzle releases the slot even with an observed drag and zero swaps");
        [session stopByUser];
    }

    auto engine = [CooldownDebugEngine new];
    NSDictionary *profile = PlanSessionProfile();
    PHOrbSession *session = PlanSession(engine,profile); [session stopByUser];
    rule[@"slot"] = @5; rule[@"source"] = @"assist"; rule[@"skill"] = @58344;
    Check([session configureProfiles:PHOrbDefaultProfiles()] && [session configureSettings:settings] &&
        [session configureIgnoreSkillCooldown:@YES],"select the opening assist as an ordinary rule first");
    engine->failSkillAck = YES; [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && engine->debugCalls == 1,"the ordinary assist has no receipt");
    engine->failSkillAck = NO; engine->chosenSource[4] = PHOrbSkillAssist;
    Check([session configureProfiles:FixedSessionLibrary(profile)],"select the full team opening");
    [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && engine->debugCalls == 1 && ![session.snapshot[@"opening"][@"steps"] count],
        "the first opening step cannot repeat a missing ordinary receipt with debug still enabled");
}

static void IgnoreSkillCooldownSessionTests() {
    CooldownRejectionSessionTests();
    CooldownReceiptSessionTests();
    PHOrbSession *unsupported = [[PHOrbSession alloc] initWithEngine:[FakeOrbEngine new]];
    Check(![unsupported.snapshot[@"canSetIgnoreSkillCooldown"] boolValue] &&
        ![unsupported configureIgnoreSkillCooldown:@YES] && ![unsupported.snapshot[@"ignoreSkillCooldown"] boolValue],
        "an engine without the optional solo entry point cannot enable the debug switch");

    // Naruto slot 4, body 67884. A second awoken bind can arrive before CD4.
    NSMutableDictionary *rule = [PHOrbDefaultSkillRule() mutableCopy];
    rule[@"slot"] = @4; rule[@"monster"] = @14512; rule[@"skill"] = @67884; rule[@"source"] = @"body";
    rule[@"status"] = @"awoken_bind"; rule[@"required"] = @YES; rule[@"group"] = @2; rule[@"intervalMode"] = @"accepted";
    NSDictionary *settings = @{@"quality":@"fast",@"mode":@"combo",@"goals":@[],@"rules":@[rule],@"waitRequiredSkill":@YES};
    enum Scenario { RepeatedBind, Refused, MissingReceipt };
    for (Scenario scenario : {RepeatedBind,Refused,MissingReceipt}) {
        auto engine = [CooldownDebugEngine new];
        auto &state = engine->live.automation;
        state.members[3].number = 14512; state.members[3].charge = 1; state.playerEffects = PHOrbPlayerAwokenBind;
        engine->minimumSkillCharge[3] = 4; engine->chosenSkill[3] = 67884; engine->chosenSource[3] = PHOrbSkillBody;
        engine->unavailableSkills[3] = scenario == Refused;
        engine->failSkillAck = scenario == MissingReceipt;
        engine->clearPlayerStatusWithSkill = scenario == RepeatedBind;
        PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
        Tick(session,engine,Frame());
        Check([session.snapshot[@"ignoreSkillCooldown"] isEqual:@NO] && [session.snapshot[@"canSetIgnoreSkillCooldown"] boolValue] &&
            ![session configureIgnoreSkillCooldown:@1],"solo debug starts disabled and requires a boolean");
        if (scenario == RepeatedBind) {
            Check([session configureSettings:settings],"load a required cleanse with cooldown waiting enabled");
            [session queueAutomatic];
            Check(UntilPhase(session,engine,@"stopped") && !engine->debugCalls && engine->skillOrder.empty() &&
                [session.snapshot[@"requiredSkillStop"][@"nativeDecision"][@"bodyChargeDeficit"] isEqual:@3],
                "with debug off the ordinary CD check reports a three-turn deficit");
            NSDictionary *wait = session.snapshot[@"requiredSkillWait"][@"lastPlan"];
            Check([wait[@"status"] isEqual:@"blocked"] && [wait[@"deferred"] isEqual:@NO] &&
                [wait[@"enemyTurnBoundKnown"] isEqual:@NO] && [wait[@"skillConfirmed"] isEqual:@NO] &&
                [session.snapshot[@"goalPlan"][@"assistRecoveryBlocker"] isEqual:@"cooldown-defense-unavailable"] &&
                [wait[@"reason"] isEqual:session.snapshot[@"message"]] && !engine->stages,
                "without shield or damage evidence cooldown waiting stops before a gesture");
        }
        Check([session configureIgnoreSkillCooldown:@YES] && [session configureSettings:settings] &&
            [session.snapshot[@"ignoreSkillCooldown"] boolValue],"solo debug survives loading ordinary settings");
        [session queueAutomatic];
        Check(![session.snapshot[@"canSetIgnoreSkillCooldown"] boolValue] && ![session configureIgnoreSkillCooldown:@NO],
            "the cooldown switch is locked during Auto");
        if (scenario == Refused) {
            Check(UntilPhase(session,engine,@"stopped") && engine->debugCalls == 1 && engine->skillOrder.empty() && !engine->stages,
                "a native refusal after ignoring cooldown still blocks a required rescue");
            NSDictionary *decision = session.snapshot[@"requiredSkillStop"][@"nativeDecision"];
            Check([decision[@"cooldownDebug"][@"originalCharge"] isEqual:@1] && !decision[@"bodyChargeDeficit"] &&
                ![session.snapshot[@"requiredSkillWait"][@"lastPlan"] count],"a non-CD refusal never starts a cooldown stall");
        } else if (scenario == MissingReceipt) {
            Check(UntilPhase(session,engine,@"stopped"),"missing native receipt stops the debug rescue");
            [session queueAutomatic];
            Check(UntilPhase(session,engine,@"stopped") && engine->debugCalls == 1 && engine->skillOrder.size() == 1 &&
                ![session.snapshot[@"skillUseHistory"] count] && !engine->stages,
                "restarting on the same turn cannot confirm or replay an unacknowledged debug cast");
        } else {
            Check(UntilPhase(session,engine,@"turnWaiting") && !state.playerEffects && engine->skillOrder == std::vector<NSUInteger>{3},
                "the solo rescue clears the first bind at 1/4 charge");
            state.members[3].charge = 3; state.playerEffects = PHOrbPlayerAwokenBind;
            Check(NextOrbTurn(session,engine) && !state.playerEffects && engine->debugCalls == 2 &&
                engine->skillOrder == std::vector<NSUInteger>{3,3},"a fresh bind at 3/4 can be cleared on the next turn");
            NSArray *history = session.snapshot[@"skillUseHistory"];
            Check(history.count == 2 && [history.firstObject[@"nativeDecision"][@"cooldownDebug"][@"originalCharge"] isEqual:@1] &&
                [history.lastObject[@"nativeDecision"][@"cooldownDebug"][@"originalCharge"] isEqual:@3] &&
                [history.lastObject[@"nativeDecision"][@"cooldownDebug"][@"targetCharge"] isEqual:@4] &&
                [history.lastObject[@"requestedSkill"] isEqual:@67884] && [history.lastObject[@"before"][@"playerEffects"] isEqual:@1] &&
                [history.lastObject[@"after"][@"playerEffects"] isEqual:@0],"confirmed rescues retain separate native charge and bind evidence");
            [session stopByUser];
            Check([session configureIgnoreSkillCooldown:@NO] && ![session.snapshot[@"ignoreSkillCooldown"] boolValue],
                "the switch can be disabled again after stopping");
        }
    }

    NSDictionary *profile = PlanSessionProfile();
    for (bool manual : {false,true}) {
        auto engine = [CooldownDebugEngine new];
        engine->minimumSkillCharge[manual ? 3 : 4] = 6;
        PHOrbSession *session = PlanSession(engine,profile,^{
            if (manual) {
                engine->live.automation.members[0].number = 14038; engine->transformAfterSkill[0] = 0;
                engine->live.automation.skillUses = 2; engine->live.wave = 1;
            }
        });
        [session stopByUser];
        Check([session configureIgnoreSkillCooldown:@YES],"enable debug before the first opening frame");
        [session queueAutomatic];
        if (manual) {
            DrivePlanOpening(session,engine,profile[@"opening"]);
            NSArray *steps = session.snapshot[@"opening"][@"steps"];
            Check(steps.count == 6 && [steps[2][@"status"] isEqual:@"skipped"] && !engine->debugCalls &&
                engine->skillOrder == std::vector<NSUInteger>{1,2,5},"manual handoff still skips the unready opening assist");
            engine->chosenSource[4] = PHOrbSkillBody; engine->chosenSkill[4] = 64914; engine->minimumSkillCharge[4] = 6;
            Check(UntilPhase(session,engine,@"skillWaiting") && UntilPhase(session,engine,@"autoWaiting") &&
                engine->debugCalls == 1 && engine->skillOrder == std::vector<NSUInteger>{1,2,5,4} &&
                [[session.snapshot[@"skillUseHistory"] lastObject][@"nativeDecision"][@"cooldownDebug"][@"targetCharge"] isEqual:@6],
                "the first ordinary body rule after a manual opening uses the debug switch again");
        } else {
            Check(UntilPhase(session,engine,@"openingWaiting") && UntilPhase(session,engine,@"autoWaiting") &&
                engine->skillOrder == std::vector<NSUInteger>{4} &&
                [[session.snapshot[@"opening"][@"steps"] firstObject][@"cooldownDebug"][@"targetCharge"] isEqual:@6],
                "a fresh opening can use the exact uncharged assist and retain its diagnostics");
        }
        [session stopByUser];
    }

    auto engine = [CooldownDebugEngine new];
    profile = MutableFixedSessionProfile(engine);
    NSMutableDictionary *variant = profile[@"fixedPlan"][@"floors"][0][@"variants"][0];
    NSMutableDictionary *wait = [variant[@"stages"][0] mutableCopy];
    wait[@"id"] = @"charge"; wait[@"actions"] = @[];
    wait[@"repeat"] = @{@"minimumPuzzles":@0,@"maximumPuzzles":@1,
        @"until":@{@"kind":@"skill_ready",@"slot":@1,@"monster":@100,@"skill":@700}};
    variant[@"stages"] = @[wait,variant[@"stages"][0]];
    engine->minimumSkillCharge[0] = 6;
    PHOrbSession *session = [[PHOrbSession alloc] initWithEngine:engine];
    Check([session configureIgnoreSkillCooldown:@YES] && [session configureProfiles:FixedSessionLibrary(profile)],
        "select a fixed guide after enabling debug");
    Tick(session,engine,Frame()); [session queueAutomatic];
    Check(UntilPhase(session,engine,@"fixedSkillWaiting") && engine->debugProbes == 2 && engine->debugCalls == 1 &&
        engine->skillOrder == std::vector<NSUInteger>{0} && !engine->stages &&
        [session.snapshot[@"fixedPlanProgress"][@"lastCooldownDebug"][@"targetCharge"] isEqual:@6],
        "fixed skill_ready and preflight probe separately before one native cast");
    [session stopByUser];

    engine = [CooldownDebugEngine new];
    session = [[PHOrbSession alloc] initWithEngine:engine];
    [session monitorReadiness]; Tick(session,engine,Frame());
    Check([session configureIgnoreSkillCooldown:@YES],"enable solo debug before entering multiplayer");
    SetSessionContinuation(engine); Tick(session,engine,Frame(),0.26);
    Check(![session.snapshot[@"canSetIgnoreSkillCooldown"] boolValue] && ![session configureIgnoreSkillCooldown:@YES],
        "a native co-op continuation locks the solo cooldown switch");
    [session queueAutomatic];
    Check(![session.snapshot[@"automatic"] boolValue] && !engine->skillAttempts && !engine->debugCalls,
        "a previous solo setting cannot arm skills in a co-op continuation");
    SetMultiplayer(engine,8,7); EightTeamFixture(&engine->live,EightProfileFixture()); engine->live.wave = 1;
    engine->live.automation.members[1].charge = 0;
    engine->chosenSource[1] = PHOrbSkillBody; engine->chosenSkill[1] = engine->live.eight.members[1].activeSkill;
    Tick(session,engine,Frame(),0.26); EightSelectProfile(session,EightGuideProfileFixture(YES));
    Check(![session.snapshot[@"canSetIgnoreSkillCooldown"] boolValue] && ![session configureIgnoreSkillCooldown:@YES],
        "the cooldown switch stays locked even before 8P Auto starts");
    [session queueAutomatic];
    Check(UntilPhase(session,engine,@"stopped") && !engine->skillAttempts && !engine->debugCalls && !engine->stages,
        "8P still waits for the required opener's native cooldown");
    engine->live.automation.members[1].charge = 20;
    Tick(session,engine,Frame(),0.26); [session queueAutomatic];
    EightWaitForSkill(session,engine);
    Check(!engine->debugCalls && !engine->debugProbes && engine->skillOrder == std::vector<NSUInteger>{1},
        "the 8P guide always uses its own native skill entry point");
    [session stopByUser];
}
