// Written for the B9 4/5 cooldown stop. Execution awaits build/test approval.
static void SkillEvidenceSessionTests() {
    NSMutableDictionary *cleanse = [PHOrbDefaultSkillRule() mutableCopy];
    cleanse[@"slot"] = @3; cleanse[@"monster"] = @14060; cleanse[@"skill"] = @64720;
    cleanse[@"source"] = @"body"; cleanse[@"status"] = @"awoken_bind"; cleanse[@"required"] = @YES;
    FakeOrbEngine *engine = [FakeOrbEngine new];
    engine->live.identity.dungeon = 7823; engine->live.identity.floor = 2; engine->live.wave = 8;
    engine->live.automation.members[2].number = 14060;
    engine->live.automation.members[2].charge = 5; engine->minimumSkillCharge[2] = 5;
    engine->chosenSource[2] = PHOrbSkillBody; engine->chosenSkill[2] = 64720;
    engine->live.automation.playerEffects = PHOrbPlayerAwokenBind; engine->clearPlayerStatusWithSkill = YES;
    PHOrbSession *session = AutomaticSession(engine,@[cleanse]);
    Check(UntilPhase(session,engine,@"turnWaiting") && engine->skillOrder == std::vector<NSUInteger>{2},
        "native-ready B9 rescue is confirmed before its ordinary puzzle");
    NSDictionary *use = [session.snapshot[@"skillUseHistory"] lastObject];
    Check([use[@"status"] isEqual:@"confirmed"] && [use[@"slot"] isEqual:@3] &&
        [use[@"requestedSkill"] isEqual:@64720] && [use[@"before"][@"playerEffects"] isEqual:@1] &&
        [use[@"after"][@"playerEffects"] isEqual:@0],
        "skill history binds trigger, slot, requested skill and before/after status to confirmed completion");
    const NSUInteger stages = engine->stages;
    engine->live.automation.playerEffects = PHOrbPlayerAwokenBind; engine->live.automation.members[2].charge = 4;
    engine->live.phase = 2; engine->live.moves = 0; engine->live.automation.skillUses = 0;
    FinishSurvivalAttempt(session,engine,400);
    NSDictionary *stop = session.snapshot[@"requiredSkillStop"];
    Check(![session.snapshot[@"automatic"] boolValue] && engine->stages == stages && engine->skillOrder.size() == 1 &&
        [stop[@"state"][@"members"][2][@"charge"] isEqual:@4] && [stop[@"reason"] containsString:@"冷卻尚未完成"] &&
        [stop[@"lastConfirmedUse"] isEqual:use] && [stop[@"observedTurnsSinceLastUse"] isEqual:@1] &&
        ![stop[@"deferred"] boolValue] && ![stop[@"survivalKnown"] boolValue],
        "4/5 required rescue keeps the previous receipt and charge evidence while preventing another gesture");
    Check([NSJSONSerialization isValidJSONObject:stop],"required-stop evidence is directly exportable JSON");
    NSMutableDictionary *changed = [cleanse mutableCopy]; changed[@"every"] = @2;
    Check([session configureSettings:@{@"quality":@"fast",@"mode":@"combo",@"goals":@[],@"rules":@[changed]}],
        "changed rule set is accepted while stopped");
    [session queueAutomatic]; FinishSurvivalAttempt(session,engine,400);
    NSDictionary *newStop = session.snapshot[@"requiredSkillStop"];
    Check(![newStop[@"timingEpoch"] isEqual:stop[@"timingEpoch"]] &&
        [newStop[@"lastConfirmedUse"] isEqual:use] && !newStop[@"observedTurnsSinceLastUse"] &&
        engine->stages == stages && engine->skillOrder.size() == 1,
        "changed timing epoch retains a real receipt but cannot compute a misleading turn distance");
    stop = newStop;
    engine->live.automation.playerEffects = 0;
    const NSUInteger releases = engine->releases;
    [session queueOnce];
    for (unsigned i = 0; i < 2200 && [session.snapshot[@"busy"] boolValue]; ++i) Tick(session,engine,Frame());
    Check(engine->releases == releases + 1 && [session.snapshot[@"requiredSkillStop"] isEqual:stop] &&
        [[session.snapshot[@"skillUseHistory"] lastObject] isEqual:use],
        "a subsequent manual gesture cannot overwrite the frozen required-stop or skill receipt");
    engine->live.present = false; engine->live.valid = false;
    for (unsigned i = 0; i < 12; ++i) Tick(session,engine,Frame(),0.12);
    Check([session.snapshot[@"requiredSkillStop"] isEqual:stop] &&
        ![session.snapshot[@"skillEvidenceContext"][@"current"] boolValue],
        "battle exit retains evidence but marks its identity noncurrent");
    [session monitorReadiness]; // Reopen the shortcuts for the next battle.
    engine->live.present = engine->live.valid = true; engine->live.identity.entryHash[0] = 2;
    engine->live.phase = 2; engine->live.moves = 0;
    for (unsigned i = 0; i < 12; ++i) Tick(session,engine,Frame(),0.12);
    Check(![session.snapshot[@"skillUseHistory"] count] && [session.snapshot[@"requiredSkillStop"] isEqual:stop] &&
        ![session.snapshot[@"skillEvidenceContext"][@"lastStopMatchesBattle"] boolValue],
        "same-dungeon reentry resets current skill history without reassigning the previous battle's stop");

    // A native start or timeout is never promoted to a confirmed history item.
    engine = [FakeOrbEngine new]; engine->failSkillAck = YES;
    session = AutomaticSession(engine,@[PHOrbDefaultSkillRule()]); FinishSurvivalAttempt(session,engine,300);
    Check(![session.snapshot[@"skillUseHistory"] count],"unacknowledged skill cannot become a confirmed-use record");
    [session queueStop:@"end skill evidence fixture"];

    engine = [FakeOrbEngine new]; session = AutomaticSession(engine,@[PHOrbDefaultSkillRule()]);
    Check(UntilPhase(session,engine,@"turnWaiting"),"bounded history fixture completes its first skill");
    for (unsigned turn = 0; turn < 25; ++turn)
        Check(NextOrbTurn(session,engine),"bounded history fixture completes another native skill/puzzle turn");
    NSArray *history = session.snapshot[@"skillUseHistory"];
    Check(history.count == 24 && [history.firstObject[@"observedTurn"] isEqual:@3] &&
        [history.lastObject[@"observedTurn"] isEqual:@26],
        "only the newest 24 confirmed ordinary rotation skills are retained");
    [session queueStop:@"end bounded skill evidence fixture"];
}
