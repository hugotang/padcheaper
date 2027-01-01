static uintptr_t OrbCell(unsigned cell, unsigned width = 6, unsigned height = 5) {
    unsigned native = (height - 1 - cell / width) * 16 + cell % width;
    return Load<uintptr_t>(implBytes.data() + PHOrbTableOffset + native * 8);
}
static void SpinnerFixture(unsigned width, unsigned height, std::initializer_list<unsigned> cells, unsigned colors = 0) {
    Put<uint16_t>(Impl + PHOrbSpinnerDurationOffset, 0x404);
    Protected(Impl + PHOrbSpinnerCountOffset, uint32_t(cells.size()), 0x6a875a8b);
    Protected(Impl + PHOrbSpinnerPeriodOffset, 30, 0x6a875a8b);
    Protected(Impl + PHOrbSpinnerPeriodOffset + 16, 30, 0x6a875a8b);
    Protected(Impl + PHOrbSpinnerColorsOffset, colors, 0x6a875a8b);
    for (unsigned row = 0; row < 6; ++row) {
        unsigned mask = 0;
        for (unsigned cell : cells) if (height - 1 - cell / width == row) mask |= 1u << (cell % width);
        Protected(Impl + PHOrbSpinnerRowsOffset + 16 * row, mask, 0x6a875a8b);
    }
}
static void OrbMotionNativeTests() {
    for (auto dimensions : {std::pair<unsigned,unsigned>{6,5}, {7,6}, {5,4}}) {
        const unsigned w = dimensions.first, h = dimensions.second, last = w * h - 1;
        Reset(w,h); id<PHOrbEngine> engine = PHCreateOrbEngine(); PHOrbSnapshot state{}; NSString *reason = nil;
        const uintptr_t top = OrbCell(0,w,h), bottom = OrbCell(last,w,h);
        Put<uint16_t>(top + 18,3); Put<uint16_t>(bottom + 18,4);
        Check([engine read:&state frame:Frame() reason:&reason] && state.orbMotionKnown &&
            state.orbMotion[0] == 3 && state.orbMotion[1] == 0 && state.orbMotion[last] == 4 &&
            state.board.tokens[0] == top && state.board.tokens[last] == bottom && state.ordinary &&
            !state.settled && !PHOrbCanPreview(&state) && !writes,
            "native motion 0/3/4 follows bottom-first table pointers into top-first cells without writes");

        // Reassign two table entries with their new cell coordinates. Motion
        // must follow the token's pool block, not its former table index.
        const int16_t topX = state.board.x[0], topY = state.board.y[0];
        const int16_t bottomX = state.board.x[last], bottomY = state.board.y[last];
        Put<uintptr_t>(Impl + PHOrbTableOffset + (h - 1) * 16 * 8,bottom);
        Put<uintptr_t>(Impl + PHOrbTableOffset + (w - 1) * 8,top);
        for (unsigned offset : {24u,28u}) {
            Put<int16_t>(bottom + offset,topX); Put<int16_t>(bottom + offset + 2,topY);
            Put<int16_t>(top + offset,bottomX); Put<int16_t>(top + offset + 2,bottomY);
        }
        Check([engine read:&state frame:Frame() reason:&reason] && state.orbMotionKnown &&
            state.orbMotion[0] == 4 && state.orbMotion[last] == 3 &&
            state.board.tokens[0] == bottom && state.board.tokens[last] == top && !writes,
            "motion observations follow swapped token identities while native cell geometry remains valid");

        Put<uint16_t>(top + 18,0); Put<uint16_t>(bottom + 18,0);
        Check([engine read:&state frame:Frame() reason:&reason] && state.orbMotionKnown &&
            state.orbMotion[0] == 0 && state.orbMotion[last] == 0 && PHOrbCanPreview(&state) && !writes,
            "settled native tokens restore known zero motion without any write from the reader");
        for (uint16_t invalid : {uint16_t(0x100),uint16_t(0x103),uint16_t(0x104)}) {
            Put<uint16_t>(bottom + 18,invalid);
            Check([engine read:&state frame:Frame() reason:&reason] && !state.orbMotionKnown &&
                !state.ordinary && !state.settled && !PHOrbCanPreview(&state) &&
                ![engine stageCell:1 down:YES beginning:YES expected:&state frame:Frame() reason:&reason] && !writes,
                "oversized motion cannot be truncated into an authorized 0/3/4 state or stage native input");
        }
    }
}
static void FirstSwapClockNativeTests() {
    // G117 reported 420 frames at 30 fps. The signed modifiers and the
    // post-swap counter below are synthetic because that log omitted them.
    Reset(); SpinnerFixture(6, 5, {29});
    id<PHOrbEngine> engine = PHCreateOrbEngine(); PHOrbSnapshot state{}; NSString *reason = nil;
    Put<uint8_t>(Header + PHBattleScaleRVA, 30);
    Put<uint16_t>(Impl + PHOrbRemainingOffset, 420);
    Put<int16_t>(Impl + PHOrbFirstSwapModifierOffset, -10);
    Check([engine read:&state frame:Frame() reason:&reason] && state.firstSwapModifierTenths == -10 &&
        PHOrbAvailableMoveFrames(&state) == 420 && !writes,
        "an unconfirmed first-swap extension cannot finance a longer gesture");
    Put<int16_t>(Impl + PHOrbFirstSwapModifierOffset, 10);
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) && !state.masterClock.known &&
        state.firstSwapPending && state.remainingFrames == 420 && PHOrbAvailableMoveFrames(&state) == 390 && !writes,
        "solo preview reserves the pending debit before pickup even without awakening 141");
    [engine allowSpinnerEntry:29];
    const BOOL began = [engine stageCell:12 down:YES beginning:YES expected:&state frame:Frame() reason:&reason];
    Check(began, "a stable first-swap clock permits the fishing start");
    if (!began) return;
    NativeInputFrame();
    Put<uintptr_t>(Impl + PHBattleDragPointerOffset, OrbCell(12));
    Put<uint8_t>(Impl + PHOrbFirstSwapPendingOffset, 1);
    Check([engine finishInput:&reason] && [engine read:&state frame:Frame() reason:&reason] &&
        state.dragged == OrbCell(12) && state.firstSwapPending && PHOrbAvailableMoveFrames(&state) == 390,
        "pickup leaves the first-swap debit pending");
    const unsigned heldWrites = writes;
    changeFishingDuringCoordinateRead = 8; // A further 0.1 s debit while converting the first target.
    Check(![engine stageCell:19 down:YES beginning:NO expected:&state frame:Frame() reason:&reason] &&
        !changeFishingDuringCoordinateRead && writes == heldWrites && GlobalInput() == Input,
        "a smaller budget at the last native read blocks the first swap even above the emergency margin");
    [engine allowSpinnerEntry:-1];
    Check([engine stageCell:12 down:NO beginning:NO expected:&state frame:Frame() reason:&reason] &&
        [engine finishInput:&reason] && GlobalInput() == Input,
        "a rejected first swap still permits cleanup at the held starting token");

    Reset(); engine = PHCreateOrbEngine();
    Put<uint8_t>(Header + PHBattleScaleRVA, 30);
    Put<uintptr_t>(Impl + PHBattleDragPointerOffset, OrbCell(19));
    Put<uint32_t>(Impl + PHOrbMoveSerialOffset, 1);
    Put<int16_t>(Impl + PHOrbFirstSwapModifierOffset, 10);
    Put<uint16_t>(Impl + PHOrbRemainingOffset, 389);
    Check([engine read:&state frame:Frame() reason:&reason] && state.ordinary && !state.firstSwapPending &&
        state.firstSwapModifierTenths == 10 && PHOrbAvailableMoveFrames(&state) == 389 && !writes,
        "after the first swap the live counter already includes the debit");
    Put<uint8_t>(Impl + PHOrbFirstSwapPendingOffset, 2);
    Check([engine read:&state frame:Frame() reason:&reason] && state.dragged == OrbCell(19) && !state.ordinary && !writes,
        "an invalid held-clock flag leaves the token visible for cleanup and blocks further swaps");
}
// Simulate only the native table and token updates after an accepted swap.
// The displaced token has motion 3 until the fixture explicitly settles it.
static void AcceptFishingSwap(const PHOrbSnapshot &before, unsigned from, unsigned to) {
    const auto &board = before.board;
    const auto place = [&](unsigned cell, uintptr_t token, uint16_t motion) {
        const unsigned index = (board.height - 1 - cell / board.width) * 16 + cell % board.width;
        Put<uintptr_t>(Impl + PHOrbTableOffset + index * sizeof(uintptr_t),token);
        Put<uint16_t>(token + 18,motion);
        for (unsigned offset : {24u,28u}) {
            Put<int16_t>(token + offset,board.x[cell]); Put<int16_t>(token + offset + 2,board.y[cell]);
        }
    };
    place(from,board.tokens[to],3); place(to,board.tokens[from],4);
    Put<uint32_t>(Impl + PHOrbMoveSerialOffset,before.moves + 1);
    Put<uint8_t>(Impl + PHOrbFirstSwapPendingOffset,0);
}

static void SoloFishingReleaseNativeTests() {
    enum Change { Stable, ShortClock = 2, HeldColor = 3, NewInput = 7, Disabled, NewInputAtCleanup };
    for (auto change : {Stable,ShortClock,HeldColor,NewInput,Disabled,NewInputAtCleanup}) {
        Reset(); SpinnerFixture(6,5,{0});
        id<PHOrbEngine> engine = PHCreateOrbEngine(); PHOrbSnapshot state{};
        const uintptr_t held = OrbCell(1);
        [engine allowSpinnerEntry:0];
        const bool began = [engine read:&state frame:Frame() reason:nil] &&
            [engine stageCell:1 down:YES beginning:YES expected:&state frame:Frame() reason:nil];
        Check(began,"a single solo take starts next to the open spinner");
        if (!began) continue;
        NativeInputFrame(); Put<uintptr_t>(Impl + PHBattleDragPointerOffset,held);
        Put<uint16_t>(held + 18,4); Put<uint8_t>(Impl + PHOrbFirstSwapPendingOffset,1);
        const bool entered = [engine finishInput:nil] && [engine read:&state frame:Frame() reason:nil] &&
            [engine stageCell:0 down:YES beginning:NO expected:&state frame:Frame() reason:nil];
        Check(entered,"the held token may enter the stable spinner for a single take");
        if (!entered) continue;
        NativeInputFrame(); AcceptFishingSwap(state,1,0);
        Put<uint16_t>(Impl + PHOrbRemainingOffset,change == HeldColor ? 300 : 24);
        Check([engine finishInput:nil] && [engine read:&state frame:Frame() reason:nil] &&
            state.board.tokens[0] == held && state.orbMotion[0] == 4 && state.orbMotion[1] == 3,
            "the final single take can have a moving displaced token");
        const auto release = [&] { return [engine stageCell:0 down:NO beginning:NO expected:&state frame:Frame() reason:nil]; };
        const unsigned before = writes;
        if (change == Disabled || change == NewInputAtCleanup) {
            auto disabled = Frame(); disabled.enabled = false;
            const auto cleanup = [&] { return [engine stageCell:0 down:NO beginning:NO expected:&state frame:disabled reason:nil]; };
            Check(!cleanup() && writes == before,"a disabled frame cannot complete a still-open fishing gesture");
            [engine allowSpinnerEntry:-1];
            if (change == NewInputAtCleanup) {
                changeFishingDuringCoordinateRead = NewInput;
                Check(!cleanup() && !changeFishingDuringCoordinateRead && writes == before &&
                    GlobalInput() == reinterpret_cast<uintptr_t>(newInput.data()),
                    "a replacement manager during an in-table cleanup cannot receive the old release");
            } else Check(cleanup() && [engine finishInput:nil] && GlobalInput() == Input,
                "the closed spinner permits cleanup at the same held cell on a disabled frame");
            continue;
        }
        if (change == Stable) {
            Put<uint16_t>(OrbCell(2) + 18,3);
            Check(!release() && writes == before,"a newly moving non-held token invalidates the checked release board");
            Put<uint16_t>(OrbCell(2) + 18,0);
            Check(release() && [engine finishInput:nil] && GlobalInput() == Input,
                "single-take release on the spinner accepts existing motion and exactly 0.40 seconds");
            continue;
        }
        if (change == HeldColor) {
            changeFishingDuringCoordinateRead = HeldColor;
            Check(![engine stageCell:0 down:YES beginning:NO expected:&state frame:Frame() reason:nil] &&
                !changeFishingDuringCoordinateRead && writes == before,
                "a spinner tick cannot change the held token's color while continuing a solo hold");
            Put<uint8_t>(held,state.board.types[0]);
        }
        changeFishingDuringCoordinateRead = change;
        Check(!release() && !changeFishingDuringCoordinateRead && writes == before,
            "a clock, held color or input change during conversion invalidates the completed solo release");
        [engine allowSpinnerEntry:-1];
        if (change == NewInput) {
            Check(!release() && writes == before && GlobalInput() == reinterpret_cast<uintptr_t>(newInput.data()),
                "closing the spinner cannot release into a replacement input manager");
        } else {
            Check([engine read:&state frame:Frame() reason:nil] && release() && [engine finishInput:nil] && GlobalInput() == Input,
                "a cancelled solo take retains cleanup on its held spinner token");
        }
    }
}

static void HazardReturnNativeTests() {
    ObservationFixture(); SpinnerFixture(6,5,{0},34);
    Put<uint8_t>(OrbCell(0),5); Put<uint8_t>(OrbCell(6),PHOrbBomb); Put<uint8_t>(OrbCell(7),PHOrbBomb);
    auto *engine = [FixtureSkillEngine new]; PHOrbSnapshot state{};
    const auto capture = [&] {
        return [engine readAutomation:&state frame:Frame() reason:nil] && state.valid && state.ordinary &&
            state.automation.valid && [engine readAssistRecovery:&state frame:Frame() reason:nil] &&
            [engine readEnemyCombo:&state frame:Frame() reason:nil];
    };
    const auto stage = [&](unsigned cell, BOOL down = YES) {
        return [engine stageCell:cell down:down beginning:NO expected:&state frame:Frame() reason:nil];
    };
    const auto input = realInput;
    const uintptr_t held = OrbCell(1), donor = OrbCell(6);
    [engine allowSpinnerEntry:0];
    const bool began = capture() && [engine stageCell:1 down:YES beginning:YES expected:&state frame:Frame() reason:nil];
    Check(began,"solo hazard fixture begins with ordinary team and enemy evidence");
    if (!began) return;
    NativeInputFrame(); Put<uintptr_t>(Impl + PHBattleDragPointerOffset,held);
    Put<uint16_t>(held + 18,4); Put<uint8_t>(Impl + PHOrbFirstSwapPendingOffset,1);
    const bool entered = [engine finishInput:nil] && capture() && stage(0);
    Check(entered,"a basic held orb can take the observed spinner color before the hazard grant");
    if (!entered) return;
    NativeInputFrame(); AcceptFishingSwap(state,1,0);
    Check([engine finishInput:nil] && capture() && !state.firstSwapPending && state.board.tokens[0] == held,
        "the native first swap places the original held token on the opened spinner");
    const unsigned before = writes;
    Check(!stage(6) && writes == before,"opening the spinner cannot authorize a hazard exit by itself");
    [engine allowHazardReturn:OrbCell(7)];
    Check(!stage(6) && writes == before,"a second bomb with the same color cannot replace the named donor");
    [engine allowHazardReturn:donor];
    Check(!stage(1) && writes == before,"the hazard grant cannot be spent on a different basic exit");
    [engine allowHazardReturn:donor];
    Check(capture() && !stage(6) && writes == before,"a new snapshot retires an unused exit grant");
    [engine allowHazardReturn:donor];
    Check(!stage(PHOrbMaxCells) && !stage(6) && writes == before,"even a rejected target consumes the exit grant");
    [engine allowHazardReturn:donor];
    changeSmartClockDuringTeamRead = true;
    Check(!stage(6) && !changeSmartClockDuringTeamRead && writes == before && GlobalInput() == Input,
        "an exit loses its timing reservation if the clock shortens during the team read");
    Put<uint16_t>(Impl + PHOrbRemainingOffset,300);
    Check(!stage(6) && writes == before,"restoring time does not restore a failed grant");
    [engine allowHazardReturn:donor];
    Check(stage(6) && [engine finishInput:nil] && capture() && state.moves == 1 && !stage(6),
        "an unacknowledged native exit remains at the prior position and needs another explicit grant");
    [engine allowHazardReturn:donor];
    const bool sent = stage(6);
    Check(sent,"a fresh token grant can retry the unchanged exit");
    if (!sent) return;
    NativeInputFrame(); AcceptFishingSwap(state,0,6);
    Check([engine finishInput:nil] && capture() && state.moves == 2 && state.dragged == held &&
        state.board.tokens[6] == held && state.board.tokens[0] == donor && state.board.types[0] == PHOrbBomb &&
        state.spinnerReadStatus == PHOrbSpinnerBadPhase && !PHOrbBoardValid(&state.board) && !PHOrbCanPreview(&state) &&
        !(state.obstacles & PHOrbObstacleBoardEffect),
        "an acknowledged moving bomb retains raw color and usable held-team evidence without preview authority");
    const unsigned afterExit = writes;
    [engine allowHazardReturn:OrbCell(7)];
    Check(!stage(7) && !stage(0) && !stage(6,NO) && writes == afterExit,
        "a pending return forbids replacement, movement, re-entry and normal release until conversion or cancellation");
    changeFishingDuringCoordinateRead = 2;
    Check(!stage(6) && !changeFishingDuringCoordinateRead && writes == afterExit,
        "a shortened move clock during coordinate conversion also revokes the next hold");
    Put<uint16_t>(Impl + PHOrbRemainingOffset,300);
    changeSmartClockDuringTeamRead = true;
    Check(!stage(6) && !changeSmartClockDuringTeamRead && writes == afterExit && GlobalInput() == Input,
        "a moving donor cannot retain a hold after losing reserved time during the team read");
    Put<uint16_t>(Impl + PHOrbRemainingOffset,300);
    changeAssistDuringCoordinateRead = true;
    Check(!stage(6) && !changeAssistDuringCoordinateRead && writes == afterExit,
        "a moving donor still requires the current team evidence after coordinate conversion");
    Put<uint16_t>(Impl + PHOrbObservationAssistVoidOffset,0x403);
    for (uint16_t motion : {3,0}) {
        Put<uint16_t>(donor + 18,motion);
        Protected(Impl + PHOrbSpinnerPeriodOffset + 16,motion ? 2 : 1,0x6a875a8b);
        Check(capture() && state.orbMotion[0] == motion && stage(6) && [engine finishInput:nil] &&
            GlobalInput() == Input && realInput == input,
            "the original held token may stay on its exit during motion 3 and while settled before the tick");
    }
    const unsigned settled = writes;
    Put<uint16_t>(donor + 18,3);
    Check(!stage(6) && writes == settled,"a settled donor cannot restart its moving wait before the hold");
    Put<uint16_t>(donor + 18,0); Put<uint16_t>(OrbCell(1) + 18,0);
    Protected(Impl + PHOrbSpinnerPeriodOffset + 16,30,0x6a875a8b);
    Check(!stage(6) && writes == settled,"a settled raw donor cannot stay unchanged across a countdown wrap");
    Put<uint8_t>(donor,1);
    Check(capture() && state.spinnerReadStatus == PHOrbSpinnerReady && PHOrbBoardValid(&state.board) &&
        state.board.tokens[0] == donor && state.board.types[0] == 1,
        "the sparse table's first enabled water tick converts the observed donor");
    state.verifyTeamRelease = true;
    changeSmartClockDuringTeamRead = true;
    Check(!stage(6,NO) && !changeSmartClockDuringTeamRead && writes == settled && GlobalInput() == Input,
        "the completed release rechecks its reserved time after the team and enemy reads");
    Put<uint16_t>(Impl + PHOrbRemainingOffset,300);
    Put<uint16_t>(Impl + PHOrbEnemyComboBypassOffset,1);
    // A delayed bypass keeps the team mask inactive before and after the
    // mutation. Only the independent Combo read can catch this change.
    Put<uint16_t>(Impl + PHOrbEnemyComboBypassOffset + 2,1);
    Check(capture() && state.enemyCombo.bypassTurns == 1 && !(state.automation.playerBypass & PHOrbEnemyComboAbsorb),
        "the manual release captures a pending Combo bypass");
    state.verifyTeamRelease = false; state.assistRecovery = {};
    changeComboDuringCoordinateRead = true;
    Check(!stage(6,NO) && !changeComboDuringCoordinateRead && writes == settled && GlobalInput() == Input,
        "a Combo-only solo release detects a change during coordinate conversion before writing input");
    Put<uint16_t>(Impl + PHOrbEnemyComboBypassOffset,1);
    Check(stage(6,NO) && [engine finishInput:nil] && GlobalInput() == Input,
        "the same Combo-only release succeeds with stable evidence");
    Put<uint16_t>(Impl + PHOrbEnemyComboBypassOffset,0);
    Put<uint16_t>(Impl + PHOrbEnemyComboBypassOffset + 2,0);
    Check(capture() && stage(0) && [engine finishInput:nil],"a confirmed water tick reopens normal fishing for the same drag");
    Put<uint8_t>(donor,PHOrbBomb);
    Check([engine read:&state frame:Frame() reason:nil] && !state.ordinary && !stage(6),
        "the native tick retires the grant even when the old hazard appears again at the same cell");
}

static void HazardReturnFailureNativeTests() {
    enum Fault { WrongSpinner, WrongClock, FirstSwap, Locked, Thorn, Taped, SourceBefore, FailedWrite, FailedRestore,
        GrantOnly, Revoked, Closed, ChangedMoves, ChangedType, ChangedToken, ChangedHeld, WrongMotion, EarlyTick,
        NoRawReceipt, WrongColor, OtherSpinner, ChangedTable, BadEffect, NoCountdown, ZeroClock, ChangedWave,
        ChangedInput, SourceAfter, Rollback, FaultCount };
    for (unsigned fault = 0; fault < FaultCount; ++fault) {
        Reset(); SpinnerFixture(6,5,{0,2}); id<PHOrbEngine> engine = PHCreateOrbEngine(); PHOrbSnapshot state{};
        const uintptr_t held = OrbCell(0), donor = OrbCell(6);
        Put<uintptr_t>(Impl + PHBattleDragPointerOffset,held); Put<uint16_t>(held + 18,4);
        Put<uint32_t>(Impl + PHOrbMoveSerialOffset,1); Put<uint8_t>(donor,PHOrbPoison);
        if (fault == FirstSwap) Put<uint8_t>(Impl + PHOrbFirstSwapPendingOffset,1);
        if (fault == Locked) Put<uint32_t>(donor + 4,PHOrbFlagLocked);
        if (fault == Thorn) Put<uint32_t>(OrbCell(3) + 4,PHOrbFlagThorn);
        if (fault == Taped) {
            Put<uint16_t>(Impl + PHOrbTapeRowDurationOffset,3);
            Protected(Impl + PHOrbTapeRowsOffset,2,0x6a875a8b);
            for (unsigned i = 6; i < 12; ++i) Put<uint32_t>(OrbCell(i) + 4,PHOrbFlagTape);
        }
        [engine allowSpinnerEntry:fault == WrongSpinner ? 2 : 0];
        Check([engine read:&state frame:Frame() reason:nil] && state.ordinary && PHOrbBoardValid(&state.board),
            "the refusal fixture starts with a readable held board");
        [engine allowHazardReturn:donor];
        const auto stage = [&](unsigned cell, BOOL down = YES) {
            return [engine stageCell:cell down:down beginning:NO expected:&state frame:Frame() reason:nil];
        };
        if (fault == WrongClock) changeFishingDuringCoordinateRead = 2;
        if (fault == SourceBefore) Put<uint16_t>(Header + PHSaveRVA + PHBattleSourceModeOffset,1);
        if (fault == FailedWrite) failWrite = 1;
        if (fault <= SourceBefore) {
            Check(!stage(6) && !writes && GlobalInput() == Input,
                "a wrong spinner, short clock, first-swap flag, lock, thorn, tape or foreign source blocks the hazard exit");
            continue;
        }
        if (fault == FailedWrite) Check(!stage(6) && writes == 1 && GlobalInput() == Input,
            "a refused manager write cannot bind an exit");
        else if (fault == FailedRestore) {
            failWrite = 2;
            Check(stage(6) && ![engine finishInput:nil] && [engine finishInput:nil] && GlobalInput() == Input,
                "a failed restore can retry the original input pointer after revoking its exit");
        } else if (fault != GrantOnly) {
            const bool staged = stage(6) && [engine finishInput:nil];
            Check(staged,"the chosen poison can be returned under its own one-step grant");
            if (!staged) continue;
        }
        AcceptFishingSwap(state,0,6);
        const unsigned before = writes;
        if (fault == Revoked) [engine allowHazardReturn:0];
        if (fault == Closed) [engine allowSpinnerEntry:-1];
        if (fault == ChangedMoves) Put<uint32_t>(Impl + PHOrbMoveSerialOffset,3);
        if (fault == ChangedType) Put<uint8_t>(donor,PHOrbMortalPoison);
        if (fault == ChangedToken) {
            const uintptr_t spare = Impl + PHOrbPoolOffset + 255 * 172;
            std::memcpy(reinterpret_cast<void *>(spare),reinterpret_cast<void *>(donor),172);
            Put<uintptr_t>(Impl + PHOrbTableOffset + 4 * 16 * sizeof(uintptr_t),spare);
        }
        if (fault == ChangedHeld) Put<uintptr_t>(Impl + PHBattleDragPointerOffset,OrbCell(7));
        if (fault == WrongMotion) Put<uint16_t>(donor + 18,4);
        if (fault == EarlyTick || fault == WrongColor)
            Check([engine read:&state frame:Frame() reason:nil] && state.ordinary && state.spinnerReadStatus == PHOrbSpinnerBadPhase,
                "the invalid tick fixture observes the original poison before its first color change");
        if (fault == EarlyTick || fault == NoRawReceipt || fault == WrongColor) {
            if (fault != EarlyTick) Put<uint16_t>(donor + 18,0);
            Put<uint8_t>(donor,fault == WrongColor ? 1 : 0);
        }
        if (fault == OtherSpinner) Put<uint8_t>(OrbCell(2),PHOrbBomb);
        if (fault == ChangedTable) Protected(Impl + PHOrbSpinnerColorsOffset,31,0x6a875a8b);
        if (fault == BadEffect) Put<uint16_t>(Impl + PHOrbTapeRowDurationOffset,512);
        if (fault == NoCountdown) Protected(Impl + PHOrbSpinnerPeriodOffset + 16,31,0x6a875a8b);
        if (fault == ZeroClock) Put<uint16_t>(Impl + PHOrbRemainingOffset,0);
        if (fault == ChangedWave) Protected(Impl + PHBattleWaveOffset,2,0x766cfc6d);
        if (fault == ChangedInput) Put<uintptr_t>(Header + PHBattleInputRVA,reinterpret_cast<uintptr_t>(newInput.data()));
        if (fault == SourceAfter) Put<uint16_t>(Header + PHSaveRVA + PHBattleSourceModeOffset,1);
        if (fault == Rollback) {
            Check([engine read:&state frame:Frame() reason:nil] && state.ordinary && state.moves == 2,
                "the first raw exit receipt is valid before the rollback fixture");
            AcceptFishingSwap(state,6,0);
            Put<uint32_t>(Impl + PHOrbMoveSerialOffset,1);
        }
        Check([engine read:&state frame:Frame() reason:nil] && state.valid && !state.ordinary &&
            (state.obstacles & PHOrbObstacleBoardEffect) && !stage(6) && writes == before && GlobalInput() == state.inputManager,
            "a grant without submission, revoked permission, wrong receipt, invalid timer or context cannot sustain a hold");
        if (fault == Revoked || fault == Closed) {
            if (fault == Revoked) {
                Check(!stage(6,NO) && writes == before,"a bad phase cannot bypass an open spinner's release checks");
                [engine allowSpinnerEntry:-1];
            } else {
                changeFishingDuringCoordinateRead = 7;
                Check(!stage(6,NO) && !changeFishingDuringCoordinateRead && writes == before &&
                    GlobalInput() == reinterpret_cast<uintptr_t>(newInput.data()),
                    "a replacement manager during cleanup cannot receive the old gesture's release");
                Put<uintptr_t>(Header + PHBattleInputRVA,Input);
            }
            Check(!stage(7,NO) && writes == before && stage(6,NO) && [engine finishInput:nil] && GlobalInput() == Input,
                "revocation retains only the exact held-cell cleanup release while a poison remains out of cycle");
        }
    }
}

static void OrbEffectNativeTests() {
    OrbMotionNativeTests();
    FirstSwapClockNativeTests();
    SoloFishingReleaseNativeTests();
    HazardReturnNativeTests();
    HazardReturnFailureNativeTests();
    PHOrbSnapshot state{}, previous{}; NSString *reason = nil;
    id<PHOrbEngine> engine;
    for (auto dimensions : {std::pair<unsigned, unsigned>{6,5}, {7,6}, {5,4}}) {
        const unsigned w = dimensions.first, h = dimensions.second, last = w * h - 1;
        Reset(w, h); engine = PHCreateOrbEngine(); SpinnerFixture(w, h, {0, last});
        Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) &&
            state.board.spinnerMask == (1 | (UINT64_C(1) << last)) && state.board.spinnerColors == 63 &&
            state.spinnerTurns == 4 && state.spinnerPeriodFrames == 30 && writes == 0,
            "spinner masks convert native bottom-first rows on every board size without mutation");
        previous = state;
        for (unsigned cell : {0u, last}) Put<uint8_t>(OrbCell(cell, w, h), uint8_t((state.board.types[cell] + 1) % 6));
        Check([engine read:&state frame:Frame() reason:&reason] && PHOrbSamePlanBoard(&previous.board, &state.board),
            "common spinner phase advances keep native route preflight valid");
        Check(![engine stageCell:0 down:YES beginning:YES expected:&previous frame:Frame() reason:&reason] && writes == 0,
            "native input independently refuses a spinner start");
        Check([engine stageCell:1 down:YES beginning:YES expected:&previous frame:Frame() reason:&reason] &&
            [engine finishInput:&reason], "fresh native preflight accepts a non-spinner start after an entire cycle advance");
        Reset(w, h); engine = PHCreateOrbEngine();
        Put<uint16_t>(Impl + PHOrbTapeRowDurationOffset, 0x402);
        Put<uint16_t>(Impl + PHOrbTapeColumnDurationOffset, 0x403);
        Protected(Impl + PHOrbTapeRowsOffset, 1, 0x6a875a8b);
        Protected(Impl + PHOrbTapeColumnsOffset, 1u << (w - 1), 0x6a875a8b);
        uint64_t expectedMask = 0;
        for (unsigned i = 0; i <= last; ++i) if (i < w || i % w == w - 1) {
            expectedMask |= UINT64_C(1) << i;
            Put<uint32_t>(OrbCell(i, w, h) + 4, PHOrbFlagTape);
        }
        Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) && state.board.tapeMask == expectedMask,
            "tape row bits are top-first and combine with column bits including the last cell");
        Check(![engine stageCell:last down:YES beginning:YES expected:&state frame:Frame() reason:&reason] && !writes,
            "native preflight refuses a taped start without writing input");
        Put<uint32_t>(OrbCell(last, w, h) + 4, 0);
        Check([engine read:&state frame:Frame() reason:&reason] && !PHOrbCanPreview(&state),
            "a tape mask that disagrees with native cell flags is never silently trusted");

        Reset(w, h); engine = PHCreateOrbEngine();
        Put<uint16_t>(Impl + PHOrbCloudDurationOffset, 0x405);
        Protected(Impl + PHOrbCloudXOffset, w - 2, 0x6a875a8b);
        Protected(Impl + PHOrbCloudYOffset, 0, 0x6a875a8b);
        Protected(Impl + PHOrbCloudWidthOffset, 3, 0x6a875a8b);
        Protected(Impl + PHOrbCloudHeightOffset, 2, 0x6a875a8b);
        const uint64_t cloud = (UINT64_C(3) << (last - 1)) | (UINT64_C(3) << (last - 1 - w));
        Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) && state.board.cloudMask == cloud,
            "cloud rectangle clips at the right edge and converts bottom-first Y while preserving real colors");
        Check([engine stageCell:last down:YES beginning:YES expected:&state frame:Frame() reason:&reason] &&
            [engine finishInput:&reason], "clouds are visible annotations and do not forbid native input");

        Reset(w, h); engine = PHCreateOrbEngine();
        Protected(Impl + PHOrbFixedStartOffset, w - 1, 0x6a875a8b);
        Protected(Impl + PHOrbFixedStartYOffset, 0, 0x6a875a8b);
        for (unsigned i = 0; i < last; ++i) Put<uint32_t>(OrbCell(i, w, h) + 4, PHOrbFlagStartDim);
        Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) && state.board.fixedStart == last + 1,
            "fixed native bottom-right start becomes a one-based preview cell");
        Check(![engine stageCell:0 down:YES beginning:YES expected:&state frame:Frame() reason:&reason] && !writes,
            "incorrect fixed start is rejected independently by the native input boundary");
        Check([engine stageCell:last down:YES beginning:YES expected:&state frame:Frame() reason:&reason], "correct fixed start can be staged");
        NativeInputFrame(); Put<uintptr_t>(Impl + PHBattleDragPointerOffset, state.board.tokens[last]);
        for (unsigned i = 0; i < last; ++i) Put<uint32_t>(OrbCell(i, w, h) + 4, 0);
        Check([engine finishInput:&reason] && [engine read:&previous frame:Frame() reason:&reason] &&
            PHOrbSamePlanBoard(&state.board, &previous.board), "native accepted start may clear dimming without changing the plan");
    }
    // Fishing: a held orb may enter only the spinner cell the session opened.
    Reset(); engine = PHCreateOrbEngine(); SpinnerFixture(6, 5, {0});
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) &&
        [engine stageCell:1 down:YES beginning:YES expected:&state frame:Frame() reason:&reason],
        "fishing fixture starts beside the spinner");
    NativeInputFrame(); Put<uintptr_t>(Impl + PHBattleDragPointerOffset, state.board.tokens[1]);
    Check([engine finishInput:&reason] && [engine read:&state frame:Frame() reason:&reason] &&
        state.dragged == state.board.tokens[1], "fishing fixture holds the orb beside the spinner");
    unsigned fishWrites = writes;
    [engine allowSpinnerEntry:6];
    Check(![engine stageCell:0 down:YES beginning:NO expected:&state frame:Frame() reason:&reason] && writes == fishWrites,
        "opening a cell that is not a spinner leaves the spinner closed");
    [engine allowSpinnerEntry:0];
    Check([engine stageCell:0 down:YES beginning:NO expected:&state frame:Frame() reason:&reason],
        "the opened spinner cell accepts the held orb");
    NativeInputFrame(); Check([engine finishInput:&reason], "the fishing step restores the input lease");
    [engine allowSpinnerEntry:-1]; fishWrites = writes;
    Check(![engine stageCell:0 down:YES beginning:NO expected:&state frame:Frame() reason:&reason] && writes == fishWrites,
        "closing the spinner cell refuses the step again");
    Check([engine stageCell:1 down:NO beginning:NO expected:&state frame:Frame() reason:&reason] && [engine finishInput:&reason],
        "the held orb can still be released after the cell closes");
    Reset(); engine = PHCreateOrbEngine();
    Put<uint32_t>(OrbCell(0) + 4, PHOrbFlagBlindTouch | PHOrbFlagEffectFresh);
    Put<uint32_t>(OrbCell(1) + 4, PHOrbFlagBlind | PHOrbFlagBlindFresh); Put<uint8_t>(OrbCell(1) + 1, 0x85);
    Put<uint32_t>(OrbCell(2) + 4, PHOrbFlagLocked | PHOrbFlagNail | PHOrbFlagCombo);
    Put<float>(OrbCell(2) + 8, -0.5f);
    Put<uint32_t>(OrbCell(3) + 4, PHOrbFlagThorn); Put<uint8_t>(OrbCell(3) + 12, 0x84);
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) &&
        state.board.types[1] == 1 && state.board.blindTurns[1] == 5 && state.board.thornDamage[3] == 4,
        "normal darkness, timed superdarkness, weak orbs, nails and thorns retain actual native metadata");
    Check([engine stageCell:3 down:YES beginning:YES expected:&state frame:Frame() reason:&reason] &&
        [engine finishInput:&reason], "starting on a thorn token causes no contact damage");
    Put<uint32_t>(OrbCell(0) + 4, PHOrbFlagEffectFresh);
    Check([engine stageCell:0 down:YES beginning:YES expected:&state frame:Frame() reason:&reason] &&
        [engine finishInput:&reason], "ordinary darkness clearing does not invalidate an otherwise identical guarded start");
    Put<float>(OrbCell(2) + 8, -1.01f); [engine read:&state frame:Frame() reason:&reason];
    Check(!PHOrbCanPreview(&state), "out-of-range negative enhancement remains rejected");
    Reset(); engine = PHCreateOrbEngine();
    Put<uint16_t>(Impl + PHOrbUnmatchableDurationOffset, 0x403);
    Protected(Impl + PHOrbUnmatchableColorsOffset, (1u << PHOrbPoison) | (1u << 5), 0x6a875a8b);
    Put<uint8_t>(Header + PHGameMainRVA + 92, 4);
    Put<uint16_t>(Impl + PHOrbMinMatchOffset, 5); Put<uint16_t>(Impl + PHOrbMinMatchExtraOffset, 6);
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) && state.board.minErase == 4 &&
        state.board.minMatch == 6 && state.board.unmatchableColors == 160,
        "unmatchable colors and both native match thresholds are read without disabling supported boards");
    for (unsigned fault = 0; fault < 6; ++fault) {
        Reset(); engine = PHCreateOrbEngine(); SpinnerFixture(6, 5, {0});
        if (fault == 0) Protected(Impl + PHOrbSpinnerCountOffset, 2, 0x6a875a8b);
        if (fault == 1) Protected(Impl + PHOrbSpinnerRowsOffset + 16 * 5, 1, 0x6a875a8b);
        if (fault == 2) Protected(Impl + PHOrbSpinnerPeriodOffset, 0, 0x6a875a8b);
        if (fault == 3) Protected(Impl + PHOrbSpinnerColorsOffset, 0x401, 0x6a875a8b);
        if (fault == 4) Put<uint32_t>(Impl + PHOrbSpinnerCountOffset, 1234);
        if (fault == 5) Put<uint16_t>(Impl + PHOrbSpinnerDurationOffset, 0x3ff);
        Check([engine read:&state frame:Frame() reason:&reason] && !PHOrbCanPreview(&state) && !writes,
            "bad spinner count, row mask, period, color, protected data or duration never enables input");
    }
    // Resize keeps native spinner rows in the 7-column / 6-row storage grid.
    // Only cells intersecting the current board belong in the solver mask.
    for (auto dimensions : {std::pair<unsigned,unsigned>{6,5}, {7,6}, {5,4}}) {
        unsigned w = dimensions.first, h = dimensions.second;
        Reset(w,h); engine = PHCreateOrbEngine(); SpinnerFixture(7,6,{0,6,35,41});
        Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) &&
              state.spinnerRawCount == 4 && state.spinnerStoredCells == 4 &&
              state.spinnerReadStatus == PHOrbSpinnerReady &&
              state.board.spinnerMask == (w == 7 ? (UINT64_C(1)|UINT64_C(1)<<6|UINT64_C(1)<<35|UINT64_C(1)<<41) :
                  UINT64_C(1) << ((h-1)*w)),
              "retained spinner rows and columns outside a resized board are counted then clipped");
    }
    Reset(5,4); engine = PHCreateOrbEngine(); SpinnerFixture(7,6,{0,6});
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) &&
          state.spinnerTurns == 4 && !state.board.spinnerMask && !state.board.spinnerColors && state.spinnerStoredCells == 2,
          "an active effect entirely outside the smaller board does not block ordinary input");
    Protected(Impl + PHOrbSpinnerRowsOffset, 128, 0x6a875a8b);
    [engine read:&state frame:Frame() reason:&reason];
    Check(!PHOrbCanPreview(&state) && state.spinnerReadStatus == PHOrbSpinnerBadRows,
          "clipping never accepts row bits outside the native seven-column capacity");
    Reset(); engine = PHCreateOrbEngine(); SpinnerFixture(6,5,{0});
    Put<uint16_t>(Impl + PHOrbUnmatchableDurationOffset, 0x401);
    Protected(Impl + PHOrbUnmatchableColorsOffset, 9, 0x6a875a8b);
    Protected(Impl + PHOrbSpinnerCountOffset, 2, 0x6a875a8b);
    Check([engine read:&state frame:Frame() reason:&reason] && state.unmatchableKnown &&
          state.board.unmatchableColors == 9 && state.spinnerReadStatus == PHOrbSpinnerCountMismatch,
          "a spinner failure preserves independently decoded fire/light unmatchable state for skill rules");
    for (unsigned fault = 0; fault < 11; ++fault) {
        Reset(); engine = PHCreateOrbEngine();
        if (fault < 2) {
            Put<uint16_t>(Impl + PHOrbUnmatchableDurationOffset, 0x403);
            Protected(Impl + PHOrbUnmatchableColorsOffset, fault ? 0x400 : 0, 0x6a875a8b);
        } else if (fault == 2) {
            Put<uint16_t>(Impl + PHOrbTapeRowDurationOffset, 0x402);
            Protected(Impl + PHOrbTapeRowsOffset, 1u << 5, 0x6a875a8b);
        } else if (fault == 3) {
            Put<uint16_t>(Impl + PHOrbTapeColumnDurationOffset, 0x402);
            Protected(Impl + PHOrbTapeColumnsOffset, 1u << 6, 0x6a875a8b);
        } else if (fault == 4 || fault == 5) {
            Put<uint16_t>(Impl + PHOrbCloudDurationOffset, 0x405);
            Protected(Impl + PHOrbCloudXOffset, 0, 0x6a875a8b);
            Protected(Impl + PHOrbCloudYOffset, fault == 4 ? 5 : 0, 0x6a875a8b);
            Protected(Impl + PHOrbCloudWidthOffset, fault == 5 ? 0 : 2, 0x6a875a8b);
            Protected(Impl + PHOrbCloudHeightOffset, 2, 0x6a875a8b);
        } else if (fault == 6) {
            Protected(Impl + PHOrbFixedStartOffset, 254, 0x6a875a8b);
        } else if (fault == 7) {
            Protected(Impl + PHOrbFixedStartOffset, 0, 0x6a875a8b);
            Protected(Impl + PHOrbFixedStartYOffset, 5, 0x6a875a8b);
        } else if (fault == 8) {
            Put<uint16_t>(Impl + PHOrbMinMatchOffset, 31);
        } else if (fault == 9) {
            Put<uint8_t>(Header + PHGameMainRVA + 92, 8);
        } else {
            Put<uint8_t>(OrbCell(0) + 1, 100); Put<uint32_t>(OrbCell(0) + 4, PHOrbFlagBlind);
        }
        Check([engine read:&state frame:Frame() reason:&reason] && !PHOrbCanPreview(&state) &&
            ![engine stageCell:0 down:YES beginning:YES expected:&state frame:Frame() reason:&reason] && !writes,
            "invalid unmatchable, tape, cloud, fixed-start, match-limit or darkness data rejects both preview and native input");
    }
    Reset(); engine = PHCreateOrbEngine(); SpinnerFixture(6, 5, {0}, (1u << 0) | (1u << PHOrbPoison));
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbCanPreview(&state) && PHOrbSpinnerVariants(&state.board) == 2,
        "custom poison-color spinner with stable zero metadata reaches hazard-aware planning");
    Put<uint8_t>(Header + PHOrbTapeProjectRVA, uint8_t(guest[PHOrbTapeProjectRVA] ^ 1));
    engine = PHCreateOrbEngine();
    Check(![engine read:&state frame:Frame() reason:&reason] && !writes, "new board-effect instruction guards are enforced");
}
