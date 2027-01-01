// C-compatible model cases, included by the private C++ suite. No solver is
// invoked: these exercise full-list replay, live one-step prediction and the
// narrowly scoped selected-spinner comparison directly.
static PHOrbBoard FishingModelBoard(void) {
    PHOrbBoard board; memset(&board,0,sizeof(board)); board.width = 6; board.height = 5;
    for (unsigned i = 0; i < 30; ++i) {
        board.types[i] = (uint8_t)(i % 6); board.tokens[i] = 100 + i;
        board.x[i] = (int16_t)(i % 6); board.y[i] = (int16_t)(i / 6);
    }
    board.spinnerMask = UINT64_C(1) << 7; board.spinnerColors = 63;
    board.types[6] = 3; board.types[7] = 1; board.types[8] = 2; board.types[13] = 4;
    board.types[20] = PHOrbMortalPoison;
    board.enhancement[7] = 1031127695u; board.enhancement[8] = 3204448256u;
    return board;
}

static PHOrbRoute FishingModelRoute(void) {
    PHOrbRoute route; memset(&route,0,sizeof(route)); route.fishing = true; route.fishCell = 7; route.fishColor = 5;
    const uint8_t cells[] = {6,7,8,7,13};
    route.count = (uint8_t)sizeof(cells); memcpy(route.cells,cells,sizeof(cells));
    route.fishingExchangeCount = 2;
    route.fishingExchanges[0].entry = 1; route.fishingExchanges[0].exit = 2;
    route.fishingExchanges[0].take = 5; route.fishingExchanges[0].leave = 2;
    route.fishingExchanges[1].entry = 3; route.fishingExchanges[1].exit = 4;
    route.fishingExchanges[1].take = 3; route.fishingExchanges[1].leave = 4;
    return route;
}

static void HazardFishingModelTests(void) {
    PHOrbBoard board = FishingModelBoard();
    board.spinnerColors = 42; // Water, light and heart. Held orb is light.
    board.types[8] = PHOrbBomb; board.enhancement[8] = 0; board.types[13] = PHOrbJammer;
    board.flags[8] = PHOrbFlagBlindTouch | PHOrbFlagBlind; board.blindTurns[8] = 4;
    PHOrbRoute route = FishingModelRoute();
    route.fishingExchanges[0].leave = PHOrbBomb; route.hazardTakeColors[0] = 34;
    route.fishingExchanges[1].leave = PHOrbJammer; route.hazardTakeColors[1] = 8;
    PHOrbBoard first = board, final = board, live = board, projected = board;
    Check(PHOrbCanReturnHazard(&board,8) && PHOrbReplay(&board,&route,2,&first) &&
        first.types[7] == 1 && first.tokens[7] == board.tokens[8] && first.tokens[8] == board.tokens[6] &&
        first.flags[7] == PHOrbFlagBlind && first.blindTurns[7] == 4 && first.enhancement[6] == board.enhancement[7],
        "offline exit advances only the bomb to the first enabled color and preserves swapped metadata");
    Check(PHOrbReplay(&board,&route,4,&final) && final.types[6] == 5 && final.types[8] == 3 &&
        final.tokens[8] == board.tokens[8] && final.tokens[7] == board.tokens[13] && final.types[7] == 1 &&
        final.tokens[13] == board.tokens[6] && final.types[13] == 3,
        "a converted donor can leave on the second take while the same held orb reaches the final exit");
    Check(!PHOrbReplayFishingStep(&board,&route,1,&live) && PHOrbSameBoard(&board,&live),
        "a different proved entry color still requires an explicit updated take before live input");
    PHOrbRoute selected = route; selected.fishingExchanges[0].take = 1;
    Check(!PHOrbReplayFishingStep(&board,&selected,1,&projected),
        "a stale first take cannot disagree with the representative fishing color");
    selected.fishColor = 1;
    Check(PHOrbReplayFishingStep(&board,&selected,1,&projected) && projected.types[6] == 1,
        "the session may select the exact current take from the proved mask");
    live.types[7] = 5;
    Check(PHOrbReplayFishingStep(&live,&route,1,&live) && PHOrbReplayFishingStep(&live,&route,2,&live) &&
        live.types[7] == PHOrbBomb && live.tokens[7] == board.tokens[8] && !PHOrbBoardValid(&live) &&
        !PHOrbCanReturnHazard(&live,7) && !PHOrbSameFishingPlanBoard(&live,&live,7,board.tokens[6]) &&
        !PHOrbReplayFishingStep(&live,&route,3,&projected),
        "live exit retains the raw bomb and cannot authorize movement before the native color tick");
    Check(PHOrbProjectHazardReturn(&live,7,&projected) && PHOrbSameBoard(&projected,&first),
        "the first tick projection agrees with the offline prefix on a sparse table");
    PHOrbBoard changed = live; changed.spinnerMask |= UINT64_C(1) << 20;
    Check(!PHOrbProjectHazardReturn(&changed,7,&projected) && PHOrbSameBoard(&projected,&first),
        "the selected donor cannot mask another out-of-cycle spinner or overwrite a previous result");
    changed = live; changed.spinnerColors = 2;
    Check(!PHOrbProjectHazardReturn(&changed,7,&projected),"a noncycling table cannot authorize a conversion");
    changed.spinnerColors = 42 | (1u << PHOrbPoison);
    Check(!PHOrbProjectHazardReturn(&changed,7,&projected),"hazard-inclusive tables cannot project a basic donor tick");
    projected.types[7] = 3;
    Check(PHOrbReplayFishingStep(&projected,&route,3,&projected) && PHOrbReplayFishingStep(&projected,&route,4,&projected) &&
        projected.types[7] == PHOrbJammer && PHOrbProjectHazardReturn(&projected,7,&projected) && PHOrbSameBoard(&projected,&final),
        "the second exit retains its own donor until a separate tick, including aliased replay");

    PHOrbRoute bad = route; bad.hazardTakeColors[0] = 0;
    Check(!PHOrbReplay(&board,&bad,0,&live),"a second mask cannot opt the ordinary list into hazard returns");
    bad.hazardTakeColors[1] = 0;
    Check(!PHOrbReplay(&board,&bad,0,&live),"the ordinary list cannot declare hazards even when both donors match");
    bad = route; bad.hazardTakeColors[1] = 0;
    Check(!PHOrbReplay(&board,&bad,0,&live),"two hazard exits need two proved masks");
    bad = route; bad.hazardTakeColors[0] |= 4;
    Check(!PHOrbReplay(&board,&bad,0,&live),"every entry color in a mask must belong to the live table");
    bad = route; bad.hazardTakeColors[0] = 2;
    Check(!PHOrbReplay(&board,&bad,0,&live),"a declared take must belong to its own mask");
    bad = route; bad.fishingExchanges[1].leave = 3; changed = board; changed.types[13] = 3;
    Check(!PHOrbReplay(&changed,&bad,0,&live),"a later basic exit cannot share a hazard list");
    bad = route; bad.fishingExchangeCount = 3;
    Check(!PHOrbReplay(&board,&bad,0,&live),"a third hazard exit is rejected before indexing its mask");
    bad = route; bad.allowThornFishing = true;
    Check(!PHOrbReplay(&board,&bad,0,&live),"a hazard list cannot opt into thorn fishing");
    changed = board; changed.types[6] = 4;
    Check(!PHOrbReplay(&changed,&route,0,&live),"the held orb must remain inside the spinner table");
    changed = board; changed.fixedStart = 1;
    Check(!PHOrbReplay(&changed,&route,0,&live),"a hazard exit does not override the fixed starting cell");
    const uint32_t blocked[] = {PHOrbFlagLocked,PHOrbFlagThorn,PHOrbFlagNail,PHOrbFlagCombo,PHOrbFlagTape};
    for (unsigned i = 0; i < sizeof(blocked)/sizeof(blocked[0]); ++i) {
        changed = board; changed.flags[8] |= blocked[i];
        if (blocked[i] == PHOrbFlagTape) changed.tapeMask = UINT64_C(1) << 8;
        Check(!PHOrbCanReturnHazard(&changed,8) && !PHOrbReplay(&changed,&route,0,&live),
            "locked, thorn, nail, Combo and taped hazard donors are never eligible");
    }

    route.fishingExchangeCount = 1; route.count = 3;
    Check(!PHOrbReplay(&board,&route,0,&live),"a one-exchange route rejects an unused second mask");
    route.hazardTakeColors[1] = 0; board.spinnerColors = 63;
    for (unsigned type = PHOrbJammer; type <= PHOrbBomb; ++type) {
        board.types[8] = route.fishingExchanges[0].leave = (uint8_t)type;
        Check(PHOrbReplay(&board,&route,2,&live) && live.types[7] == 0 && live.tokens[7] == board.tokens[8],
            "the default spinner turns each of the four hazards into fire on its first tick");
    }
    route.fishingExchangeCount = 0;
    Check(!PHOrbReplay(&board,&route,0,&live),"an implicit single take cannot carry hazard masks");
}

static void FishingModelTests(void) {
    HazardFishingModelTests();
    PHOrbBoard board = FishingModelBoard(), replay = board;
    PHOrbRoute route = FishingModelRoute();
    Check(PHOrbReplay(&board,&route,4,&replay) && replay.types[6] == 5 && replay.types[8] == 3 &&
        replay.types[7] == 4 && replay.types[13] == 3 && replay.types[20] == PHOrbMortalPoison,
        "explicit exchange list supports heart then light without discarding nonbasic board tokens");
    Check(replay.tokens[6] == board.tokens[7] && replay.tokens[8] == board.tokens[8] &&
        replay.tokens[7] == board.tokens[13] && replay.tokens[13] == board.tokens[6] &&
        replay.enhancement[6] == board.enhancement[7] && replay.enhancement[8] == board.enhancement[8],
        "multi-take replay preserves complete synthetic native identities and enhancement fields");
    Check(PHOrbReplay(&board,&route,1,&replay) && replay.types[6] == 5 && replay.types[7] == 3 &&
        replay.tokens[7] == board.tokens[6], "full-list validated prefix stops at the requested entry");
    Check(PHOrbReplay(&board,&route,0,&replay) && PHOrbSameBoard(&board,&replay),
        "zero-step prefix still validates the complete exchange sequence");
    PHOrbBoard inPlace = board;
    Check(PHOrbReplay(&inPlace,&route,4,&inPlace) && inPlace.types[6] == 5,
        "explicit full replay supports aliased input and output");
    PHOrbRoute bad = route; bad.fishingExchanges[1].leave = 2;
    replay = board;
    Check(!PHOrbReplay(&board,&bad,0,&replay) && PHOrbSameBoard(&board,&replay),
        "wrong future donor invalidates even a zero-step prefix without altering output");
    bad = route; bad.fishingExchangeCount = PHOrbRouteMaxFishingExchanges + 1;
    Check(!PHOrbReplay(&board,&bad,1,&replay),"exchange array count is bounded before access");
    bad = route; bad.fishingExchangeCount = 1;
    Check(!PHOrbReplay(&board,&bad,1,&replay),"unlisted second spinner entry is rejected before prefix publication");
    bad = route; bad.fishingExchanges[1].entry = 2;
    Check(!PHOrbReplay(&board,&bad,1,&replay),"overlapping entry and exit declarations are rejected");
    bad = route; bad.fishingExchanges[1].exit = 5;
    Check(!PHOrbReplay(&board,&bad,1,&replay),"out-of-range exit rejects an otherwise valid first exchange");
    bad = route; bad.cells[4] = 0;
    Check(!PHOrbReplay(&board,&bad,1,&replay),"future nonadjacent move rejects an earlier prefix");
    bad = route; bad.fishing = false;
    Check(!PHOrbReplay(&board,&bad,1,&replay),"exchange list requires explicit fishing route identity");
    PHOrbBoard changed = board; changed.spinnerMask |= UINT64_C(1) << 8;
    Check(!PHOrbReplay(&changed,&route,1,&replay),"a route cannot enter another spinner even as an exit donor");
    changed = board; changed.spinnerMask |= (UINT64_C(1) << 23) | (UINT64_C(1) << 25);
    Check(PHOrbReplay(&changed,&route,4,&replay),"untouched extra spinners do not prohibit selected-cell fishing");
    changed = board; changed.tapeMask = UINT64_C(1) << 8; changed.flags[8] = PHOrbFlagTape;
    Check(!PHOrbReplay(&changed,&route,1,&replay),"taped future exit rejects the full route");
    changed = board; changed.flags[20] = PHOrbFlagLocked;
    Check(!PHOrbReplay(&changed,&route,1,&replay),"locked boards stay outside multi-take model");
    changed = board; changed.flags[20] = PHOrbFlagThorn;
    Check(!PHOrbReplay(&changed,&route,1,&replay),"thorn boards stay outside multi-take model");
    changed = board; changed.types[6] = PHOrbMortalPoison;
    Check(!PHOrbReplay(&changed,&route,1,&replay),"nonbasic held orb cannot enter the selected spinner");
    changed = board; changed.types[8] = PHOrbMortalPoison; changed.enhancement[8] = 0;
    Check(!PHOrbReplay(&changed,&route,1,&replay),"nonbasic orb cannot be sacrificed as an exit donor");
    changed = board; changed.spinnerColors = (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);
    Check(!PHOrbReplay(&changed,&route,1,&replay),"missing heart in a restricted spinner table rejects the planned take");
    changed = board; changed.spinnerColors = (1u << 1) | (1u << 2) | (1u << 3) | (1u << 5);
    Check(!PHOrbReplay(&changed,&route,1,&replay),"missing donor in the spinner table rejects its future exchange");
    changed = board; changed.fixedStart = 1;
    Check(!PHOrbReplay(&changed,&route,1,&replay),"full replay enforces original fixed start");

    changed = board; changed.types[7] = 5;
    Check(PHOrbReplayFishingStep(&changed,&route,1,&replay) && replay.types[6] == 5 && replay.types[7] == 3,
        "live entry step consumes only the actually observed declared take");
    PHOrbBoard beforeExit = replay;
    Check(PHOrbReplayFishingStep(&beforeExit,&route,2,&replay) && replay.types[7] == 2,
        "live exit step verifies and deposits the declared donor");
    changed = replay; changed.types[7] = 3;
    Check(PHOrbReplayFishingStep(&changed,&route,3,&replay) && replay.types[8] == 3,
        "live second entry uses the new acknowledged board rather than an old prefix");
    changed = board;
    Check(!PHOrbReplayFishingStep(&changed,&route,1,&replay),"live entry never invents an unobserved take color");
    changed = beforeExit; changed.types[8] = 4;
    Check(!PHOrbReplayFishingStep(&changed,&route,2,&replay),"live exit rejects a changed donor color");
    changed = beforeExit; changed.fixedStart = 1;
    Check(PHOrbReplayFishingStep(&changed,&route,2,&replay),"live incremental replay does not reapply the old fixed-start gate");
    Check(!PHOrbReplayFishingStep(&board,&route,0,&replay) && !PHOrbReplayFishingStep(&board,&route,5,&replay),
        "live step index excludes zero and beyond route end");

    PHOrbBoard phases = board;
    phases.spinnerMask |= (UINT64_C(1) << 23) | (UINT64_C(1) << 25);
    phases.types[23] = 0; phases.types[25] = 3;
    PHOrbBoard advanced = phases;
    advanced.types[23] = 1; advanced.types[25] = 4; advanced.types[7] = 5;
    Check(!PHOrbSamePlanBoard(&phases,&advanced) &&
        PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[6]),
        "selected spinner can change relative phase while untouched spinners advance together");
    advanced.types[25] = 5;
    Check(!PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[6]),
        "the independent target exception cannot hide an unrelated spinner phase drift");
    advanced = phases; advanced.types[7] = 5;
    Check(!PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[7]),
        "selected spinner color must remain exact while the held token occupies it");
    advanced = phases; advanced.types[23] = 1; advanced.types[25] = 4;
    Check(PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[7]),
        "other spinners keep cycling while the selected spinner contains the held token");
    advanced = phases; advanced.types[6] = 5;
    Check(!PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[6]),"nonspinner color mismatch remains a hard failure");
    advanced = phases; advanced.tokens[8]++;
    Check(!PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[6]),"same-color donor replacement is rejected by token identity");
    advanced = phases; advanced.enhancement[7] = 0;
    Check(!PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[6]),"selected spinner metadata cannot drift with its color");
    advanced = phases; advanced.flags[7] = PHOrbFlagEffectFresh;
    Check(!PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[6]),"unrelated effect metadata change is not hidden");
    PHOrbBoard visual = phases;
    visual.flags[6] = PHOrbFlagBlindTouch;
    visual.flags[7] = PHOrbFlagBlindTouch | PHOrbFlagBlind | PHOrbFlagNail | PHOrbFlagCombo;
    visual.blindTurns[7] = 3;
    advanced = visual;
    advanced.flags[6] &= ~PHOrbFlagBlindTouch; advanced.flags[7] &= ~PHOrbFlagBlindTouch;
    Check(!PHOrbSameBoard(&visual,&advanced) && PHOrbSamePlanBoard(&visual,&advanced) &&
        PHOrbSameFishingPlanBoard(&visual,&advanced,7,visual.tokens[6]),
        "native ordinary darkness clearing uses the existing visual exception on target and ordinary cells");
    advanced.flags[7] &= ~PHOrbFlagBlind;
    Check(!PHOrbSameFishingPlanBoard(&visual,&advanced,7,visual.tokens[6]),
        "ordinary-darkness visual tolerance cannot hide super-darkness flag loss");
    advanced = visual; advanced.blindTurns[7] = 2;
    Check(!PHOrbSameFishingPlanBoard(&visual,&advanced,7,visual.tokens[6]),
        "ordinary-darkness visual tolerance keeps super-darkness duration exact");
    advanced = visual; advanced.tokens[6]++;
    Check(!PHOrbSameFishingPlanBoard(&visual,&advanced,7,visual.tokens[6]),
        "visual tolerance cannot hide a held-token replacement");
    visual = phases; visual.fixedStart = 7;
    visual.flags[5] = visual.flags[7] = PHOrbFlagStartDim;
    advanced = visual; advanced.flags[5] = advanced.flags[7] = 0;
    Check(PHOrbSamePlanBoard(&visual,&advanced) &&
        PHOrbSameFishingPlanBoard(&visual,&advanced,7,visual.tokens[6]),
        "accepted fixed-start dim clearing preserves the same selected coordinate during multi-take input");
    advanced.fixedStart = 8;
    Check(!PHOrbSameFishingPlanBoard(&visual,&advanced,7,visual.tokens[6]),
        "fixed-start dim tolerance cannot hide a changed start coordinate");
    visual.fixedStart = advanced.fixedStart = 0;
    Check(!PHOrbSameFishingPlanBoard(&visual,&advanced,7,visual.tokens[6]),
        "start dimming without a fixed-start rule remains invalid input");
    advanced = phases; advanced.spinnerColors = 31;
    Check(!PHOrbSameFishingPlanBoard(&phases,&advanced,7,phases.tokens[6]),"changed spinner color table invalidates the accepted route");
    Check(!PHOrbSameFishingPlanBoard(&phases,&phases,30,0) &&
        !PHOrbSameFishingPlanBoard(&phases,&phases,6,0),"selected cell must remain a valid current spinner");

    PHOrbRoute legacy; memset(&legacy,0,sizeof(legacy)); legacy.fishing = true; legacy.fishCell = 7; legacy.fishColor = 5;
    legacy.count = 3; legacy.cells[0] = 6; legacy.cells[1] = 7; legacy.cells[2] = 8;
    Check(PHOrbReplay(&board,&legacy,2,&replay) && replay.types[6] == 5,
        "zero-list legacy single-take routes retain their existing contract");
    legacy.cells[legacy.count++] = 7;
    Check(!PHOrbReplay(&board,&legacy,3,&replay),"legacy route still cannot silently become multi-take");
}
