#include "PHOrbModel.h"
#include <math.h>
#include <string.h>

bool PHOrbDimensionsSupported(unsigned width, unsigned height) {
    return (width == 6 && height == 5) || (width == 7 && height == 6) || (width == 5 && height == 4);
}

bool PHOrbSpinnerSupported(const PHOrbBoard *board) {
    if (!board || !PHOrbDimensionsSupported(board->width, board->height)) return false;
    uint64_t mask = board->spinnerMask;
    if (!mask) return board->spinnerColors == 0;
    if ((mask >> (board->width * board->height)) || !board->spinnerColors || board->spinnerColors >= (1u << PHOrbTypes)) return false;
    for (unsigned i = 0; i < board->width * board->height; ++i) if (mask & (UINT64_C(1) << i)) {
        if (board->types[i] >= PHOrbTypes) return false;
        if (board->flags[i] & PHOrbFlagLocked) continue;
        // Wait for an out-of-cycle orb to enter the cycle. Hazard color changes
        // clear enhancement/combo/nail data natively; accept only already-zero
        // metadata so every enumerated phase preserves the observed token.
        if (!(board->spinnerColors & (1u << board->types[i]))) return false;
        if ((board->spinnerColors & ~63u) && (board->enhancement[i] ||
            (board->flags[i] & (PHOrbFlagCombo | PHOrbFlagNail)))) return false;
    }
    return true;
}

unsigned PHOrbSpinnerVariants(const PHOrbBoard *board) {
    if (!PHOrbSpinnerSupported(board)) return 0;
    bool dynamic = false;
    for (unsigned i = 0; i < board->width * board->height; ++i)
        dynamic |= (board->spinnerMask & (UINT64_C(1) << i)) && !(board->flags[i] & PHOrbFlagLocked);
    if (!dynamic) return 1;
    unsigned count = 0;
    for (unsigned color = 0; color < PHOrbTypes; ++color) count += (board->spinnerColors >> color) & 1u;
    return count;
}

uint8_t PHOrbSpinnerType(const PHOrbBoard *board, unsigned cell, unsigned phase) {
    if (!board || cell >= board->width * board->height || cell >= PHOrbMaxCells) return 255;
    unsigned type = board->types[cell];
    if (!(board->spinnerMask & (UINT64_C(1) << cell)) || (board->flags[cell] & PHOrbFlagLocked)) return (uint8_t)type;
    if (type >= PHOrbTypes || !board->spinnerColors) return 255;
    for (unsigned step = 0; step < phase; ++step) {
        for (unsigned next = 1; next <= PHOrbTypes; ++next) {
            unsigned candidate = (type + next) % PHOrbTypes;
            if (board->spinnerColors & (1u << candidate)) { type = candidate; break; }
        }
    }
    return (uint8_t)type;
}

static bool HazardTokenValid(const PHOrbBoard *board, unsigned cell) {
    if (!board || !PHOrbDimensionsSupported(board->width,board->height) || cell >= board->width * board->height) return false;
    const uint32_t blocked = PHOrbFlagLocked | PHOrbFlagCombo | PHOrbFlagNail | PHOrbFlagThorn | PHOrbFlagTape;
    return board->types[cell] >= PHOrbJammer && board->types[cell] <= PHOrbBomb &&
        !(board->flags[cell] & (blocked | ~PHOrbKnownFlags)) && !board->enhancement[cell] &&
        !(board->tapeMask & (UINT64_C(1) << cell)) && board->blindTurns[cell] <= 99 && board->thornDamage[cell] <= 127 &&
        (!(board->flags[cell] & PHOrbFlagStartDim) || board->fixedStart);
}

bool PHOrbCanReturnHazard(const PHOrbBoard *board, unsigned cell) {
    return HazardTokenValid(board,cell) && !(board->spinnerMask & (UINT64_C(1) << cell));
}

bool PHOrbProjectHazardReturn(const PHOrbBoard *board, unsigned cell, PHOrbBoard *result) {
    if (!result || !HazardTokenValid(board,cell) || !(board->spinnerMask & (UINT64_C(1) << cell)) ||
        (board->spinnerColors & ~63u) || !(board->spinnerColors & (board->spinnerColors - 1u))) return false;
    // JP 23.7.0 0x1005b5f8c advances the settled donor to the next enabled
    // color. Only this one token may be outside the table before the tick.
    PHOrbBoard projected = *board;
    projected.types[cell] = PHOrbSpinnerType(board,cell,1);
    if (!PHOrbBoardValid(&projected)) return false;
    *result = projected;
    return true;
}

uint64_t PHOrbBlockedCells(const PHOrbBoard *board) {
    if (!board || !PHOrbDimensionsSupported(board->width, board->height)) return UINT64_MAX;
    uint64_t blocked = board->spinnerMask | board->tapeMask;
    // 0x1005AB350 recolours by cell but skips 0x800 locked orbs (0x1005ABF34).
    // When every orb is locked, nothing entering a spinner cell can change.
    // With any unlocked orb the cell stays closed: that orb could be recoloured.
    if (board->spinnerMask) {
        bool allLocked = true;
        for (unsigned i = 0; i < (unsigned)board->width * board->height && allLocked; ++i)
            allLocked = (board->flags[i] & PHOrbFlagLocked) != 0;
        if (allLocked) blocked = board->tapeMask;
    }
    return blocked;
}

uint32_t PHOrbThornDamage(unsigned percent, uint32_t maximumHP) {
    if (!percent) return 0;
    if (percent > 127 || !maximumHP || maximumHP > INT32_MAX) return UINT32_MAX;
    // Native swap rounds float32 percent -> float64 HP. Ignore awakening
    // reductions so this is an upper bound, never optimistic damage.
    double damage = floor((double)((float)percent / 100.0f) * maximumHP + 0.5);
    return damage >= INT32_MAX ? INT32_MAX : damage < 1 ? 1 : (uint32_t)damage;
}

bool PHOrbCanEnterThorn(const PHOrbSnapshot *state, unsigned cell) {
    if (!state || cell >= state->board.width * state->board.height || cell >= PHOrbMaxCells) return false;
    if (!(state->board.flags[cell] & PHOrbFlagThorn) || !state->board.thornDamage[cell] ||
        !state->dragged || state->dragged == state->board.tokens[cell]) return true;
    if (!PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer)) return false;
    const PHOrbThornState *t = &state->thorns;
    return t->known && t->hp > 0 && t->hp <= t->maximumHP && t->maximumHP <= INT32_MAX &&
        (uint64_t)t->pendingDamage + PHOrbThornDamage(state->board.thornDamage[cell], t->maximumHP) < t->hp;
}

bool PHOrbRemainingThornBudget(const PHOrbBoard *board, const PHOrbRoute *route, unsigned confirmed,
    const PHOrbThornState *thorns, uint32_t *damage, uint8_t *contacts) {
    if (damage) *damage = 0;
    if (contacts) *contacts = 0;
    if (!PHOrbBoardValid(board) || !route || !thorns || !damage || !contacts || !route->count ||
        route->count > PHOrbMaxSteps + 1 || confirmed >= route->count ||
        route->cells[confirmed] >= board->width * board->height) return false;
    uint8_t percent[PHOrbMaxCells] = {0};
    for (unsigned i = 0; i < board->width * board->height; ++i)
        percent[i] = board->flags[i] & PHOrbFlagThorn ? board->thornDamage[i] : 0;
    uint64_t sum = 0;
    for (unsigned step = confirmed + 1; step < route->count; ++step) {
        const unsigned a = route->cells[step - 1], b = route->cells[step];
        if (!PHOrbMoveAdjacent(a,b,board->width,board->height,route->diagonal)) return false;
        if (percent[b]) { ++*contacts; sum += PHOrbThornDamage(percent[b],thorns->maximumHP); }
        const uint8_t held = percent[a]; percent[a] = percent[b]; percent[b] = held;
    }
    *damage = sum > UINT32_MAX ? UINT32_MAX : (uint32_t)sum;
    if (!*contacts) return true;
    return thorns->known && thorns->hp > 0 && thorns->hp <= thorns->maximumHP && thorns->maximumHP <= INT32_MAX &&
        (uint64_t)thorns->pendingDamage + sum < thorns->hp;
}

bool PHOrbCanStartAt(const PHOrbBoard *board, unsigned cell) {
    return board && cell < board->width * board->height && cell < PHOrbMaxCells &&
        !(PHOrbBlockedCells(board) & (UINT64_C(1) << cell)) && (!board->fixedStart || cell + 1 == board->fixedStart);
}

void PHOrbColorCountRange(const PHOrbBoard *board, unsigned color, unsigned *minimum, unsigned *maximum) {
    PHOrbColorCountRangeExcludingColumns(board, color, 0, minimum, maximum);
}

void PHOrbColorCountRangeExcludingColumns(const PHOrbBoard *board, unsigned color, unsigned excludedColumns,
    unsigned *minimum, unsigned *maximum) {
    if (!minimum || !maximum) return;
    *minimum = 0; *maximum = PHOrbMaxCells;
    unsigned variants = PHOrbSpinnerVariants(board);
    if (!variants || color >= PHOrbTypes || (excludedColumns >> board->width)) return;
    *minimum = PHOrbMaxCells; *maximum = 0;
    for (unsigned phase = 0; phase < variants; ++phase) {
        unsigned count = 0;
        for (unsigned i = 0; i < board->width * board->height; ++i)
            if (!(excludedColumns & (1u << (i % board->width)))) count += PHOrbSpinnerType(board, i, phase) == color;
        if (count < *minimum) *minimum = count;
        if (count > *maximum) *maximum = count;
    }
}

bool PHOrbBoardValid(const PHOrbBoard *board) {
    if (!PHOrbSpinnerSupported(board)) return false;
    const unsigned size = board->width * board->height;
    if (((board->tapeMask | board->cloudMask) >> size) || board->fixedStart > size ||
        (board->minErase && (board->minErase < 3 || board->minErase > 7)) || board->minMatch > size ||
        board->unmatchableColors >= (1u << PHOrbTypes)) return false;
    for (unsigned i = 0; i < board->width * board->height; ++i) {
        float enhancement;
        memcpy(&enhancement, &board->enhancement[i], sizeof(enhancement));
        if (board->types[i] >= PHOrbTypes || (board->flags[i] & ~PHOrbKnownFlags) || !isfinite(enhancement) ||
            enhancement < -1 || enhancement > 1 || (board->types[i] >= PHOrbBasicTypes && enhancement != 0) ||
            board->blindTurns[i] > 99 || board->thornDamage[i] > 127 ||
            ((board->flags[i] & PHOrbFlagTape) != 0) != ((board->tapeMask & (UINT64_C(1) << i)) != 0) ||
            ((board->flags[i] & PHOrbFlagStartDim) && !board->fixedStart)) return false;
    }
    return true;
}

static bool SameBoard(const PHOrbBoard *a, const PHOrbBoard *b, bool allowSpinner) {
    if (!a || !b || a->width != b->width || a->height != b->height ||
        a->width * a->height > PHOrbMaxCells || a->spinnerMask != b->spinnerMask || a->spinnerColors != b->spinnerColors ||
        a->tapeMask != b->tapeMask || a->cloudMask != b->cloudMask || a->fixedStart != b->fixedStart ||
        a->unmatchableColors != b->unmatchableColors || a->minErase != b->minErase || a->minMatch != b->minMatch) return false;
    if (allowSpinner && (!PHOrbSpinnerSupported(a) || !PHOrbSpinnerSupported(b))) return false;
    unsigned phases = allowSpinner ? PHOrbSpinnerVariants(a) : 1;
    bool phaseMatches = false;
    for (unsigned phase = 0; phase < phases && !phaseMatches; ++phase) {
        phaseMatches = true;
        for (unsigned i = 0; i < a->width * a->height; ++i)
            if ((allowSpinner ? PHOrbSpinnerType(a, i, phase) : a->types[i]) != b->types[i]) { phaseMatches = false; break; }
    }
    if (!phaseMatches) return false;
    for (unsigned i = 0; i < a->width * a->height; ++i) {
        uint32_t ignored = allowSpinner ? PHOrbFlagBlindTouch | (a->fixedStart ? PHOrbFlagStartDim : 0) : 0;
        if (a->tokens[i] != b->tokens[i] ||
            (a->flags[i] & ~ignored) != (b->flags[i] & ~ignored) || a->enhancement[i] != b->enhancement[i] ||
            a->blindTurns[i] != b->blindTurns[i] || a->thornDamage[i] != b->thornDamage[i] ||
            a->x[i] != b->x[i] || a->y[i] != b->y[i]) return false;
    }
    return true;
}

bool PHOrbSameBoard(const PHOrbBoard *a, const PHOrbBoard *b) { return SameBoard(a, b, false); }
bool PHOrbSamePlanBoard(const PHOrbBoard *a, const PHOrbBoard *b) {
    // Unsupported spinners can still obtain an exact, stable skill-remedy
    // snapshot. Only the supported variant may ignore a changing color.
    return SameBoard(a, b, PHOrbSpinnerSupported(a) && PHOrbSpinnerSupported(b));
}

bool PHOrbSameFishingPlanBoard(const PHOrbBoard *a, const PHOrbBoard *b, unsigned fishCell, uintptr_t heldToken) {
    if (!PHOrbBoardValid(a) || !PHOrbBoardValid(b) || a->width != b->width || a->height != b->height ||
        fishCell >= a->width * a->height || a->spinnerMask != b->spinnerMask || a->spinnerColors != b->spinnerColors ||
        !(a->spinnerMask & (UINT64_C(1) << fishCell)) || (a->spinnerColors & ~63u) ||
        (a->flags[fishCell] & PHOrbFlagLocked) || (b->flags[fishCell] & PHOrbFlagLocked) ||
        a->tapeMask != b->tapeMask || a->cloudMask != b->cloudMask || a->fixedStart != b->fixedStart ||
        a->unmatchableColors != b->unmatchableColors || a->minErase != b->minErase || a->minMatch != b->minMatch) return false;
    const unsigned size = a->width * a->height;
    // Match only the established native visual exceptions from SameBoard:
    // touching clears ordinary darkness, and accepted fixed-start selection
    // can clear dimming while retaining the exact fixed-start coordinate.
    // Neither exception permits super-darkness duration, gameplay flags,
    // enhancement or token identity to change during a spinner wait.
    const uint32_t ignored = PHOrbFlagBlindTouch | (a->fixedStart ? PHOrbFlagStartDim : 0);
    for (unsigned i = 0; i < size; ++i)
        if (a->tokens[i] != b->tokens[i] || (a->flags[i] & ~ignored) != (b->flags[i] & ~ignored) ||
            a->enhancement[i] != b->enhancement[i] ||
            a->blindTurns[i] != b->blindTurns[i] || a->thornDamage[i] != b->thornDamage[i] ||
            a->x[i] != b->x[i] || a->y[i] != b->y[i]) return false;
    if (heldToken && a->tokens[fishCell] == heldToken && a->types[fishCell] != b->types[fishCell]) return false;
    // Board validity already restricts both target colors to the current
    // table. Only this cell is independent; another spinner may not drift.
    for (unsigned phase = 0; phase < PHOrbSpinnerVariants(a); ++phase) {
        bool matches = true;
        for (unsigned i = 0; i < size; ++i)
            if (i != fishCell && PHOrbSpinnerType(a,i,phase) != b->types[i]) { matches = false; break; }
        if (matches) return true;
    }
    return false;
}

bool PHOrbNoSkyfallConfirmed(const PHOrbSnapshot *state) {
    return state && state->noSkyfall.known && state->multiplayer.kind == PHOrbMultiplayerNone &&
        PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer) &&
        (state->noSkyfall.stageFlag == 1 ||
            (state->noSkyfall.skillTurns > 0 && state->noSkyfall.skillTurns <= 511));
}

bool PHOrbSameNoSkyfall(const PHOrbSnapshot *a, const PHOrbSnapshot *b) {
    return PHOrbNoSkyfallConfirmed(a) && PHOrbNoSkyfallConfirmed(b) &&
        a->noSkyfall.stageFlag == b->noSkyfall.stageFlag && a->noSkyfall.skillTurns == b->noSkyfall.skillTurns;
}

bool PHOrbSameTurn(const PHOrbSnapshot *a, const PHOrbSnapshot *b) {
    return a && b && PHBattleSameIdentity(&a->identity, &b->identity) && a->wave == b->wave &&
        PHOrbSameMultiplayerTurn(&a->multiplayer, &b->multiplayer) &&
        a->inputManager == b->inputManager && a->minErase == b->minErase && a->freeMovement == b->freeMovement &&
        a->board.width == b->board.width && a->board.height == b->board.height;
}

PHOrbMultiplayerKind PHOrbMultiplayerMode(int16_t mode, uint32_t multiplayer) {
    if (PHBattleIsSinglePlayer(mode, multiplayer)) return PHOrbMultiplayerNone;
    if (multiplayer == 1) {
        if (mode == 7) return PHOrbMultiplayerThree;
        if (mode == 11) return PHOrbMultiplayerFour;
        if (mode == 10) return PHOrbMultiplayerEight;
    }
    if (mode == 7 && multiplayer == 2) return PHOrbMultiplayerThreeSolo;
    return PHOrbMultiplayerUnsupported;
}

bool PHOrbMultiplayerTransitionAllowed(PHOrbMultiplayerKind from, PHOrbMultiplayerKind to) {
    // Native co-op continuation is one-way within an entry. It is still an
    // explicit multiplayer one-shot context, never ordinary solo automation.
    return from == to || (from == PHOrbMultiplayerThree && to == PHOrbMultiplayerThreeSolo);
}

bool PHOrbSameMultiplayerTurn(const PHOrbMultiplayerState *a, const PHOrbMultiplayerState *b) {
    if (!a || !b || a->kind != b->kind) return false;
    if (a->kind == PHOrbMultiplayerNone) return true;
    return a->known && b->known && a->kind != PHOrbMultiplayerUnsupported &&
        a->turnSerial == b->turnSerial && a->teamCount == b->teamCount &&
        a->localSeat == b->localSeat && a->viewTeam == b->viewTeam &&
        (a->kind != PHOrbMultiplayerThreeSolo || (a->recoverySource == b->recoverySource &&
            a->continuationOwnerFlags == b->continuationOwnerFlags)) &&
        (a->kind == PHOrbMultiplayerThree || a->kind == PHOrbMultiplayerThreeSolo || a->clockStart == b->clockStart);
}

bool PHOrbBattleEnded(const PHOrbSnapshot *state) {
    // PAD 23.6.0: phase 28 prepares Dungeon Clear, 29..31 finish its
    // results/exit flow. Competitive result preparation/handling is 67/68.
    // See ios/research/orb-auto-readiness-stop-20261102.json.
    return state && state->present && state->valid &&
        ((state->phase >= 28 && state->phase <= 31) || state->phase == 67 || state->phase == 68);
}

static bool PHOrbMultiplayerRemoteExit(const PHOrbMultiplayerState *state);

bool PHOrbEightMatchReady(const PHOrbSnapshot *state) {
    if (!state || !state->valid || !state->present || state->multiplayerDisabled ||
        PHOrbBattleEnded(state) ||
        state->identity.sourceMode || state->multiplayer.kind != PHOrbMultiplayerEight ||
        PHOrbMultiplayerMode(state->identity.entryMode, state->identity.multiplayer) != PHOrbMultiplayerEight) return false;
    const PHOrbMultiplayerState *m = &state->multiplayer;
    return m->known && m->teamCount == 8 && m->localSeat < 8 && m->viewTeam == m->localSeat &&
        m->localStatus == 3 && (m->connectionState == 2 || m->connectionState == 3 ||
            m->connectionState == 6 || m->connectionState == 7) &&
        !(m->networkFlags & ~(0x23u | (PHOrbMultiplayerRemoteExit(m) ? 0x10000u : 0u))) &&
        m->clockKnown && m->clockStart && !m->finished &&
        m->countdownReady == 1 && (m->clockFlags & 0x36u) == 4u &&
        isfinite(m->remainingSeconds) && m->remainingSeconds > 0 && m->remainingSeconds <= 86400;
}

bool PHOrbSameEightMatch(const PHOrbSnapshot *a, const PHOrbSnapshot *b) {
    if (!a || !b || !a->valid || !b->valid || !a->present || !b->present ||
        a->multiplayerDisabled || b->multiplayerDisabled || !PHBattleSameIdentity(&a->identity, &b->identity) ||
        a->inputManager != b->inputManager) return false;
    const PHOrbMultiplayerState *x = &a->multiplayer, *y = &b->multiplayer;
    return x->known && y->known && x->kind == PHOrbMultiplayerEight && y->kind == PHOrbMultiplayerEight &&
        x->teamCount == 8 && y->teamCount == 8 && x->localSeat < 8 && x->localSeat == y->localSeat &&
        x->viewTeam == x->localSeat && y->viewTeam == y->localSeat &&
        x->clockKnown && y->clockKnown && x->clockStart && x->clockStart == y->clockStart;
}

bool PHOrbSameEightTeam(const PHOrbEightState *a, const PHOrbEightState *b) {
    // Readers clear all padding and collect twice before publishing.
    return a && b && a->valid && b->valid && !memcmp(a, b, sizeof(*a));
}

bool PHOrbEightSkillAcknowledged(const PHOrbSnapshot *before, const PHOrbSnapshot *after, unsigned slot) {
    if (slot >= 6 || !PHOrbSameEightMatch(before, after) || !before->automation.valid || !after->automation.valid ||
        !PHOrbSameEightTeam(&before->eight, &after->eight) || !before->eight.members[slot].skillKnown ||
        before->automation.skillUses >= 255 || after->automation.skillUses != before->automation.skillUses + 1) return false;
    const PHOrbEightSkillReceipt *r = &after->eightReceipt;
    return r->valid && r->source == 0 && r->slot == slot &&
        r->skill == before->eight.members[slot].activeSkill &&
        r->catalogID == before->eight.members[slot].catalogID;
}

static bool PHOrbMultiplayerRemoteExit(const PHOrbMultiplayerState *state) {
    // 0x10000DD10 records the affected seat and its disconnected/retired
    // status. A local departure or an unconfirmed seat is not a peer event.
    // 0x100011BEC (sub_100542B74(0): categories 10 and 11) runs the same
    // departure completion for 4P and 8P, so both accept the marker.
    return ((state->kind == PHOrbMultiplayerFour && state->teamCount == 4) ||
            (state->kind == PHOrbMultiplayerEight && state->teamCount == 8)) &&
        state->localSeat < state->teamCount && state->viewTeam == state->localSeat &&
        state->disconnectKnown && state->disconnectSeat < state->teamCount &&
        state->disconnectSeat != state->localSeat &&
        (state->disconnectStatus == 5 || state->disconnectStatus == 6);
}

bool PHOrbMultiplayerNetworkReady(const PHOrbMultiplayerState *state) {
    // 0x10001C5F8 / 0x10000C5EC clear the active network flags when native
    // local continuation finishes. Connection state is no longer its clock.
    if (state && state->kind == PHOrbMultiplayerThreeSolo) return state->networkFlags == 0;
    if (!state || (state->kind != PHOrbMultiplayerThree && state->kind != PHOrbMultiplayerFour &&
        state->kind != PHOrbMultiplayerEight)) return false;
    // Native release sets bit 1 in every multiplayer mode. In 4P the
    // 0x10001343c branch returns without clearing it, and later local boards
    // remain playable. 3P must finish its send/handoff; 8P clears the flags
    // and initializes the next board. Keep those modes' existing mask.
    uint32_t allowed = state->kind == PHOrbMultiplayerFour ? 0x23u : 0x21u;
    // 0x100011BEC returns competitive sync to 0 and leaves bit 16 set.
    // 0x100013C70 applies it to the recorded seat, not every local board.
    if (PHOrbMultiplayerRemoteExit(state)) allowed |= 0x10000u;
    return (state->networkFlags & 1u) && !(state->networkFlags & ~allowed);
}

bool PHOrbMultiplayerLocalReady(const PHOrbMultiplayerState *state) {
    if (state && state->kind == PHOrbMultiplayerThreeSolo)
        return state->known && state->localStatus == 3 && state->teamCount >= 2 && state->teamCount <= 3 &&
            state->localSeat < state->teamCount && state->viewTeam == state->localSeat &&
            state->continuationOwnerKnown && !state->continuationDialog && state->recoverySource <= 1 &&
            !(state->recoveryFlags & 0x40u) && !state->syncState && !state->syncStep &&
            PHOrbMultiplayerNetworkReady(state);
    if (!state || !state->known || state->localStatus != 3 ||
        (state->connectionState != 2 && state->connectionState != 3 &&
         state->connectionState != 6 && state->connectionState != 7) ||
        !PHOrbMultiplayerNetworkReady(state)) return false;
    if (state->syncState == 0) return true;
    // The competitive dispatcher (0x100012EB4 via sub_100542B74(0)) returns
    // nonblocking for sync 5/15 in both 4P and 8P.
    if (state->kind != PHOrbMultiplayerFour && state->kind != PHOrbMultiplayerEight) return false;
    // Competitive dispatch returns nonblocking for peer recovery (5) and
    // departure completion (15). Recovery entry clears the selected orb;
    // accept only its initialized step 2, which skips the co-op modal.
    // Keep unknown, local reconnect and terminal states closed.
    if (state->syncState == 5) return state->syncStep == 2;
    return state->syncState == 15 && (state->syncStep == 0 || state->syncStep == 2) &&
        PHOrbMultiplayerRemoteExit(state);
}

bool PHOrbMultiplayerWindow(const PHOrbSnapshot *state) {
    if (!state || !state->present || !state->valid || state->multiplayerDisabled || state->phase != 2 ||
        state->identity.sourceMode != 0 || state->boardTransition) return false;
    const PHOrbMultiplayerState *m = &state->multiplayer;
    if (!m->known || m->kind != PHOrbMultiplayerMode(state->identity.entryMode, state->identity.multiplayer) ||
        m->kind == PHOrbMultiplayerNone || m->kind == PHOrbMultiplayerUnsupported ||
        !m->teamCount || m->localSeat >= m->teamCount || m->viewTeam != m->localSeat ||
        m->turnSerial > INT32_MAX || !PHOrbMultiplayerLocalReady(m) || m->resolvePending)
        return false;
    // Selector 2 bypasses the native co-op input precheck and decision clock.
    // The ordinary move timer still bounds every explicitly armed gesture.
    if (m->kind == PHOrbMultiplayerThreeSolo)
        return state->fps >= 15 && state->fps <= 120 && state->remainingFrames > 0 && state->remainingFrames <= 30000;
    if (!m->clockKnown || !isfinite(m->remainingSeconds) || m->remainingSeconds <= 0 || m->remainingSeconds > 86400)
        return false;
    if (m->kind == PHOrbMultiplayerThree)
        // Native first swap pauses the co-op decision clock; the ordinary
        // move timer then bounds this already-selected gesture.
        return !(m->clockFlags & ~3u) && (!(m->clockFlags & 2u) || state->dragged) &&
            m->teamCount >= 2 && m->teamCount <= 3 &&
            m->turnSerial % m->teamCount == m->localSeat;
    return m->teamCount == (m->kind == PHOrbMultiplayerFour ? 4u : 8u) &&
        m->countdownReady == 1 && m->finished == 0 && m->clockStart != 0 && (m->clockFlags & 0x36u) == 4u;
}

bool PHOrbSmartPlanningMode(const PHOrbSnapshot *state) {
    if (!state || state->identity.sourceMode || state->multiplayerDisabled) return false;
    const PHOrbMultiplayerKind kind=PHOrbMultiplayerMode(state->identity.entryMode,state->identity.multiplayer);
    return kind==state->multiplayer.kind && (kind==PHOrbMultiplayerNone || kind==PHOrbMultiplayerThree ||
        kind==PHOrbMultiplayerThreeSolo || kind==PHOrbMultiplayerFour);
}

bool PHOrbInputContextReady(const PHOrbSnapshot *state) {
    if (!state || state->multiplayerDisabled) return false;
    if (PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer))
        return state->multiplayer.kind == PHOrbMultiplayerNone;
    return PHOrbMultiplayerWindow(state);
}

const char *PHOrbLeaderReadStatusName(PHOrbLeaderReadStatus status) {
    static const char *const names[] = {
        "not-attempted", "ready", "input-context", "catalog-header", "catalog-capacity", "local-owner",
        "skill-table", "protected-keys", "member-header", "protected-source", "source-card", "permanent-form",
        "temporary-form", "temporary-turns", "extra-helper-state", "extra-registry", "extra-selection",
        "extra-row", "extra-active-skill", "member-state", "transform-mismatch", "parameter-chain",
        "leader-skill", "duplicate-source", "pair-changed", "catalog-changed", "owner-changed",
        "skill-table-changed", "protected-keys-changed"
    };
    return (unsigned)status < sizeof(names) / sizeof(names[0]) ? names[status] : "unknown";
}

bool PHOrbLeaderContextReady(const PHOrbSnapshot *state) {
    if (!state || !state->present || !state->valid || state->multiplayerDisabled || !state->leadersValid ||
        !state->leaderNumbers[0] || !PHOrbInputContextReady(state)) return false;
    const bool solo = state->multiplayer.kind == PHOrbMultiplayerNone;
    if (solo && !state->leaderContext.known) return state->leaderNumbers[1] != 0;
    const PHOrbLeaderContext *c = &state->leaderContext;
    if (!c->known || (!solo && !c->teamBank) || !c->parameters[0] || !c->parameters[1] ||
        !c->catalogIDs[0] || !c->catalogIDs[1] || c->sourceSlots[0] >= 6 || c->sourceSlots[1] >= 6 ||
        c->sourceSlots[0] == c->sourceSlots[1] || !c->sourceCatalogIDs[0] || !c->sourceCatalogIDs[1] ||
        c->activeFlags[0] != 1 || (c->extraFlags[0] & 2u)) return false;
    if (!c->extraHelper) return state->leaderNumbers[1] && c->activeFlags[1] == 1 && !(c->extraFlags[1] & 2u);
    return state->multiplayer.kind == PHOrbMultiplayerFour && !state->leaderNumbers[1] &&
        c->catalogIDs[1] == 10000000u && c->sourceSlots[1] == 5 && !c->activeFlags[1] &&
        (c->extraFlags[1] & 2u) && c->sourceCatalogIDs[1] == (uint16_t)10000000u &&
        !c->formIDs[1] && !c->temporaryIDs[1] && !c->temporaryTurns[1] &&
        c->extraRows && c->extraCount && c->extraSkill;
}

bool PHOrbSameLeaders(const PHOrbSnapshot *a, const PHOrbSnapshot *b) {
    if (!a || !b || a->leadersValid != b->leadersValid) return false;
    if (!a->leadersValid) return true;
    if (a->leaderNumbers[0] != b->leaderNumbers[0] || a->leaderNumbers[1] != b->leaderNumbers[1] ||
        a->multiplayer.kind != b->multiplayer.kind) return false;
    const PHOrbLeaderContext *x = &a->leaderContext, *y = &b->leaderContext;
    const bool solo = a->multiplayer.kind == PHOrbMultiplayerNone;
    if (x->known != y->known) return false;
    if (solo && !x->known) return true;
    return PHOrbLeaderContextReady(a) && PHOrbLeaderContextReady(b) &&
        (solo || PHOrbSameMultiplayerTurn(&a->multiplayer, &b->multiplayer)) && x->teamBank == y->teamBank &&
        !memcmp(x->parameters, y->parameters, sizeof(x->parameters)) &&
        !memcmp(x->catalogIDs, y->catalogIDs, sizeof(x->catalogIDs)) &&
        !memcmp(x->skillIDs, y->skillIDs, sizeof(x->skillIDs)) &&
        !memcmp(x->parameterIDs, y->parameterIDs, sizeof(x->parameterIDs)) &&
        x->extraHelper == y->extraHelper && x->extraRows == y->extraRows && x->extraCount == y->extraCount &&
        x->extraSelection == y->extraSelection && x->extraRecord == y->extraRecord && x->extraSkill == y->extraSkill &&
        !memcmp(x->activeFlags, y->activeFlags, sizeof(x->activeFlags)) &&
        !memcmp(x->extraFlags, y->extraFlags, sizeof(x->extraFlags)) &&
        !memcmp(x->sourceSlots, y->sourceSlots, sizeof(x->sourceSlots)) &&
        !memcmp(x->sourceCatalogIDs, y->sourceCatalogIDs, sizeof(x->sourceCatalogIDs)) &&
        !memcmp(x->formIDs, y->formIDs, sizeof(x->formIDs)) &&
        !memcmp(x->temporaryIDs, y->temporaryIDs, sizeof(x->temporaryIDs)) &&
        !memcmp(x->temporaryTurns, y->temporaryTurns, sizeof(x->temporaryTurns));
}

bool PHOrbSameSkillState(const PHOrbAutomationState *before, const PHOrbAutomationState *after) {
    if (!before || !after || !before->valid || !after->valid || before->skillUses != after->skillUses) return false;
    for (unsigned slot = 0; slot < 6; ++slot) {
        const PHOrbSkillMember *old = &before->members[slot], *current = &after->members[slot];
        if (old->active != current->active || old->number != current->number || old->charge != current->charge ||
            old->state != current->state || old->bound != current->bound || old->selection != current->selection ||
            old->assistCatalogID != current->assistCatalogID || old->assistState != current->assistState ||
            memcmp(old->sourceCatalogIDs, current->sourceCatalogIDs, sizeof(old->sourceCatalogIDs)) ||
            memcmp(old->nativeCatalogIDs, current->nativeCatalogIDs, sizeof(old->nativeCatalogIDs)) ||
            old->identityNumber != current->identityNumber || old->identityAssist != current->identityAssist ||
            old->temporaryID != current->temporaryID || old->temporaryTurns != current->temporaryTurns ||
            old->temporaryKnown != current->temporaryKnown ||
            memcmp(old->skillLevel, current->skillLevel, sizeof(old->skillLevel)) ||
            memcmp(old->skillUses, current->skillUses, sizeof(old->skillUses)) ||
            memcmp(old->skillStage, current->skillStage, sizeof(old->skillStage))) return false;
        // Native can-use refreshes the derived stage bytes on explicit use.
        // Compare the protected stages above, not their mutable cache.
    }
    return true;
}

bool PHOrbSameAutomation(const PHOrbSnapshot *a, const PHOrbSnapshot *b) {
    if (!PHOrbSameTurn(a, b) || a->boardTransition || b->boardTransition || !PHOrbSameLeaders(a, b) || a->phase != b->phase ||
        a->moves != b->moves || a->obstacles != b->obstacles || a->ordinary != b->ordinary || a->unmatchableKnown != b->unmatchableKnown ||
        (a->unmatchableKnown && a->unmatchableTurns != b->unmatchableTurns) ||
        !PHOrbSamePlanBoard(&a->board, &b->board) || !PHOrbSamePlayerState(a, b)) return false;
    if (a->multiplayer.kind == PHOrbMultiplayerEight && (!PHOrbSameEightTeam(&a->eight, &b->eight) ||
        a->eightReceipt.valid != b->eightReceipt.valid || (a->eightReceipt.valid &&
        memcmp(&a->eightReceipt, &b->eightReceipt, sizeof(a->eightReceipt))))) return false;
    const PHOrbAutomationState *x = &a->automation, *y = &b->automation;
    return x->valid && y->valid && x->window == y->window && x->busy == y->busy && x->windowBlocksKnown == y->windowBlocksKnown &&
        x->windowBlocks == y->windowBlocks && x->enemiesKnown == y->enemiesKnown && x->boardKnown == y->boardKnown &&
        x->enemyEffects == y->enemyEffects && x->attributeAbsorbColors == y->attributeAbsorbColors && x->playerBypass == y->playerBypass &&
        x->activeEnemies == y->activeEnemies && x->partsMask == y->partsMask && !memcmp(x->parts, y->parts, sizeof(x->parts)) &&
        PHOrbSameSkillState(x, y);
}

bool PHOrbSamePlayerState(const PHOrbSnapshot *a, const PHOrbSnapshot *b) {
    if (!a || !b) return false;
    const PHOrbAutomationState *x = &a->automation, *y = &b->automation;
    return x->hpKnown == y->hpKnown && x->hp == y->hp && x->maximumHP == y->maximumHP &&
        x->statusKnown == y->statusKnown && x->playerEffects == y->playerEffects &&
        x->awakeningRestricted == y->awakeningRestricted;
}

bool PHOrbSameAutomationExceptWindow(const PHOrbSnapshot *a, const PHOrbSnapshot *b) {
    if (!a || !b) return false;
    PHOrbSnapshot comparison = *b;
    comparison.automation.window = a->automation.window;
    comparison.automation.busy = a->automation.busy;
    comparison.automation.windowBlocks = a->automation.windowBlocks;
    comparison.automation.windowBlocksKnown = a->automation.windowBlocksKnown;
    return PHOrbSameAutomation(a, &comparison);
}

uint32_t PHOrbBoardObstacles(const PHOrbSnapshot *state) {
    if (!state) return 0;
    uint32_t result = state->obstacles;
    if (!PHOrbDimensionsSupported(state->board.width, state->board.height)) return result;
    if (state->board.spinnerMask) result |= PHOrbObstacleSpinner;
    if (state->board.unmatchableColors) result |= PHOrbObstacleUnmatchable;
    if (state->board.cloudMask) result |= PHOrbObstacleCloud;
    if (state->board.tapeMask) result |= PHOrbObstacleTape;
    if (state->board.fixedStart) result |= PHOrbObstacleFixedStart;
    if (state->board.minErase > 3 || state->board.minMatch > 3) result |= PHOrbObstacleMatchRule;
    for (unsigned i = 0; i < state->board.width * state->board.height; ++i) {
        float enhancement;
        memcpy(&enhancement, &state->board.enhancement[i], sizeof(enhancement));
        if (isfinite(enhancement) && enhancement < 0) result |= PHOrbObstacleWeakened;
        if (state->board.types[i] > 5) result |= PHOrbObstacleSpecialOrbs;
        if (state->board.types[i] == PHOrbJammer) result |= PHOrbObstacleJammer;
        if (state->board.types[i] == PHOrbPoison) result |= PHOrbObstaclePoison;
        if (state->board.types[i] == PHOrbMortalPoison) result |= PHOrbObstacleMortalPoison;
        if (state->board.types[i] == PHOrbBomb) result |= PHOrbObstacleBomb;
        if (state->board.flags[i] & PHOrbFlagLocked) result |= PHOrbObstacleLocked;
        if (state->board.flags[i] & PHOrbFlagBlindTouch) result |= PHOrbObstacleBlind;
        if (state->board.flags[i] & PHOrbFlagBlind)
            result |= state->board.blindTurns[i] ? PHOrbObstacleSuperBlind : PHOrbObstacleBlind;
        if (state->board.flags[i] & PHOrbFlagNail) result |= PHOrbObstacleNail;
        if (state->board.flags[i] & PHOrbFlagThorn) result |= PHOrbObstacleThorn;
        if (state->board.flags[i] & PHOrbFlagCombo) result |= PHOrbObstacleCombo;
        if (state->board.flags[i] & ~PHOrbKnownFlags) result |= PHOrbObstacleOrbEffect;
    }
    return result;
}

bool PHOrbGoalsValid(const PHOrbGoalSet *goals) {
    if (!goals || goals->count > PHOrbMaxGoals || goals->minimumFirstWaveCombos > PHOrbMaxCells / 3) return false;
    for (unsigned i = 0; i < goals->count; ++i) {
        const PHOrbGoal *g = &goals->items[i];
        if (g->kind > PHOrbGoalPureColumn || !g->count || g->count > PHOrbMaxCells / 3) return false;
        if (g->kind == PHOrbGoalCombo) {
            if (g->colors || g->length) return false;
        } else {
            if (!g->colors || g->colors > 63) return false;
            if (g->kind == PHOrbGoalColors) {
                unsigned colors = 0;
                for (unsigned bit = 0; bit < 6; ++bit) colors += (g->colors >> bit) & 1u;
                if (g->count > colors) return false;
            }
            if (g->kind == PHOrbGoalMatch || g->kind == PHOrbGoalExact) {
                if (g->length < 3 || g->length > PHOrbMaxCells) return false;
            } else if (g->length) return false;
        }
        // Repeated requirements use a count, avoiding ambiguous double counting.
        for (unsigned j = 0; j < i; ++j) if (goals->items[j].kind == g->kind &&
            goals->items[j].colors == g->colors && goals->items[j].length == g->length) return false;
    }
    return true;
}

unsigned PHOrbRowColumnConflict(const PHOrbGoalSet *goals) {
    if (!goals || goals->count > PHOrbMaxGoals) return PHOrbMaxGoals;
    // A row intersects every column. With existing-orb gravity, removing
    // either first also leaves the other one short in every later wave.
    bool row = false;
    unsigned column = PHOrbMaxGoals, commonColors = 63;
    for (unsigned i = 0; i < goals->count; ++i) {
        const PHOrbGoal *g = &goals->items[i];
        if (g->kind == PHOrbGoalRow) row = true;
        else if (g->kind == PHOrbGoalColumn || g->kind == PHOrbGoalPureColumn) column = i;
        else continue;
        // All full lines must share one removed group of a common color.
        commonColors &= g->colors;
        if (g->count > 1 || PHOrbIsStrictColumn(goals,g->kind)) commonColors = 0;
        if (row && column < PHOrbMaxGoals && !commonColors) return column;
    }
    return PHOrbMaxGoals;
}

// A full line may be part of a larger group. It cannot share an L/T/cross,
// square, or an exact group just one orb longer than the line. A marked side
// branch needs at least two more orbs. Count each incompatible group once.
static unsigned LineGroupMinimum(unsigned length, unsigned count, const unsigned *shapes, const unsigned *exact) {
    unsigned groups = count + shapes[9];
    if (length <= 5) groups += shapes[5];
    if (exact[length + 1] > shapes[length + 1]) groups += exact[length + 1] - shapes[length + 1];
    return groups;
}

PHOrbGroupDemand PHOrbFixedGroupDemand(const PHOrbGoalSet *goals, unsigned color, unsigned height, unsigned minimum) {
    PHOrbGroupDemand demand = {0};
    if (!PHOrbGoalsValid(goals) || color >= PHOrbBasicTypes || (height && (height < 4 || height > 6))) return demand;
    unsigned shapes[PHOrbMaxCells + 1] = {0}, exact[PHOrbMaxCells + 1] = {0}, atLeast[PHOrbMaxCells + 1] = {0};
    const unsigned width = height ? height + 1 : 0; // 5x4, 6x5 and 7x6.
    unsigned rows = 0, columns = 0, strict = 0, longest = 0;
    for (unsigned i = 0; i < goals->count; ++i) {
        const PHOrbGoal *g = &goals->items[i];
        if (g->colors != (1u << color)) continue;
        const unsigned length = PHOrbGoalGroupLength(g, width, height);
        if (!length) continue;
        if (length > longest) longest = length;
        if (g->kind == PHOrbGoalExact) exact[length] = g->count;
        else if (g->kind == PHOrbGoalMatch) atLeast[length] = g->count;
        else if (g->kind == PHOrbGoalRow) rows = g->count;
        else if (g->kind == PHOrbGoalColumn || g->kind == PHOrbGoalPureColumn) {
            if (g->count > columns) columns = g->count;
            if (PHOrbIsStrictColumn(goals, g->kind) && g->count > strict) strict = g->count;
        } else shapes[length] += g->count;
    }
    if (!longest) return demand;
    demand.shapeOrbs = 4 * shapes[4] + 5 * shapes[5] + 9 * shapes[9];
    if (rows) {
        const unsigned groups = LineGroupMinimum(width, rows, shapes, exact);
        if (groups > atLeast[width]) atLeast[width] = groups;
        demand.shapeOrbs += width * rows;
    }
    if (columns) {
        const unsigned groups = LineGroupMinimum(height, columns, shapes, exact);
        if (groups > atLeast[height]) atLeast[height] = groups;
        // A vertical four can also be a full column on 5x4. A row and
        // ordinary column must meet in one group at their intersection.
        const unsigned shared = height == 4 ? shapes[4] : 0;
        if (rows) {
            const unsigned size = width + height - 1;
            demand.shapeOrbs += height - 1;
            if (!atLeast[size]) atLeast[size] = 1;
            if (size > longest) longest = size;
        } else if (columns > shared) demand.shapeOrbs += height * (columns - shared);
        if (strict > shared) shapes[height] += strict - shared;
    }

    // An exact-size clause can reuse any shape of that size. Longer groups
    // also satisfy shorter minimum links, so only add the unmet group count.
    for (unsigned length = longest; length >= 3; --length) {
        unsigned count = exact[length];
        if (shapes[length] > count) count = shapes[length];
        if (demand.groups + count < atLeast[length]) count = atLeast[length] - demand.groups;
        demand.groups += count;
        demand.orbs += count * (length < minimum ? minimum : length);
    }
    return demand;
}

unsigned PHOrbRequiredShapeOrbsForHeight(const PHOrbGoalSet *goals, unsigned color, unsigned height) {
    return PHOrbFixedGroupDemand(goals, color, height, 3).shapeOrbs;
}

unsigned PHOrbRequiredShapeOrbs(const PHOrbGoalSet *goals, unsigned color) {
    return PHOrbRequiredShapeOrbsForHeight(goals, color, 0);
}

unsigned PHOrbAssistRecoveryTargetTurns(const PHOrbAssistRecoveryState *recovery) {
    if (!recovery || !recovery->valid || !recovery->turns) return 0;
    // Credit only the verified normal end-of-turn decrement, never an L
    // awakening or an equipment stat restored later. Still require an L.
    return recovery->turns - (recovery->turnEndTickKnown && !recovery->fresh && recovery->turns > 1 ? 1u : 0u);
}

bool PHOrbSetAssistL(PHOrbGoalSet *goals, unsigned colors, unsigned count) {
    if (!goals || !colors || colors > 31 || !count || count > PHOrbMaxCells / 5) return false;
    for (unsigned i = 0; i < goals->count; ++i) {
        PHOrbGoal *goal = &goals->items[i];
        if (goal->kind != PHOrbGoalL || goal->colors != colors) continue;
        if (count > goal->count) goal->count = (uint8_t)count;
        return true;
    }
    if (goals->count == PHOrbMaxGoals) return false;
    goals->items[goals->count++] = (PHOrbGoal){PHOrbGoalL,(uint8_t)colors,(uint8_t)count,0};
    return true;
}

PHOrbSharedL PHOrbSharedRecoveryL(const PHOrbBoard *board, const PHOrbGoalSet *goals, const PHOrbAssistRecoveryState *recovery) {
    PHOrbSharedL shared = {.namedColors = {1,2,4,8,16}};
    if (!board || !PHOrbDimensionsSupported(board->width,board->height) || !PHOrbGoalsValid(goals) ||
        !recovery || !recovery->valid || !recovery->turns || (recovery->dungeonFlags & 8u)) return shared;
    const unsigned capacity = board->width * board->height / 5u;
    unsigned colors = 0, minimum = UINT16_MAX, maximum = 0;
    for (unsigned index = 0; index < goals->count; ++index) {
        const PHOrbGoal *goal = &goals->items[index];
        if (goal->kind != PHOrbGoalL) continue;
        if (colors || goal->count > capacity || !(goal->colors & (goal->colors - 1u)) || (goal->colors & ~31u)) return shared;
        colors = goal->colors;
        shared.index = index;
    }
    if (!colors || (colors & board->unmatchableColors)) return shared;
    for (unsigned color = 0; color < 5; ++color) if (colors & (1u << color)) {
        if (!recovery->providers[color] || (recovery->providers[color] & ~63u) || !recovery->perColor[color]) return shared;
        if (recovery->perColor[color] < minimum) minimum = recovery->perColor[color];
        if (recovery->perColor[color] > maximum) maximum = recovery->perColor[color];
    }
    shared.colors = colors;
    shared.mandatory = goals->items[shared.index].count;
    const bool covered = shared.mandatory * minimum >= recovery->turns;
    if (!covered) {
        const unsigned maximumGroups = (recovery->turns + minimum - 1u) / minimum;
        shared.maxExtra = (maximumGroups < capacity ? maximumGroups : capacity) - shared.mandatory;
    }
    PHOrbGoalSet trial = *goals;
    PHOrbGoal *goal = &trial.items[shared.index];
    // The strongest colors are always available in the original slot. If
    // a weaker group helps, keep equal-rate alternatives together as well.
    // This allows (fire OR water) + dark regardless of which rate is higher.
    if (covered) memset(shared.namedColors,0,sizeof(shared.namedColors));
    for (unsigned c = 0; c < 5; ++c) if (colors & (1u << c)) {
        shared.namedColors[c] = 0;
        if (!covered && recovery->perColor[c] < maximum) {
            unsigned first = c;
            for (unsigned other = 0; other < c; ++other)
                if ((colors & (1u << other)) && recovery->perColor[other] == recovery->perColor[c]) {
                    first = other; break;
                }
            shared.namedColors[first] |= (uint8_t)(1u << c);
        }
        goal->colors = (uint8_t)(1u << c);
        for (unsigned n = 0; n < shared.mandatory + shared.maxExtra; ++n) {
            goal->count = (uint8_t)(n + 1);
            shared.required[c][n] = PHOrbFixedGroupDemand(&trial,c,board->height,board->minMatch > 3 ? board->minMatch : 3).orbs;
        }
    }
    return shared;
}

unsigned PHOrbNamedLCapacity(const PHOrbSharedL *shared, unsigned color, unsigned capacity) {
    const unsigned mask = shared->namedColors[color];
    if (mask == (1u << color)) return capacity;
    // No one color needs to be guaranteed across all phases of an OR.
    return mask ? shared->mandatory + shared->maxExtra - 1u : 0;
}

bool PHOrbSharedLSupplied(const PHOrbSharedL *shared, const unsigned inventory[PHOrbTypes], const PHOrbGoalSet *goals) {
    for (unsigned i = 0; i < goals->count; ++i) {
        const PHOrbGoal goal = goals->items[i];
        if (goal.kind != PHOrbGoalL || !(goal.colors & shared->colors)) continue;
        unsigned groups = goal.count;
        if (groups > shared->mandatory + shared->maxExtra || (goal.colors & ~shared->colors)) return false;
        for (unsigned c = 0; c < 5 && groups; ++c) if (goal.colors & (1u << c)) {
            unsigned n = groups;
            while (n && inventory[c] < shared->required[c][n - 1]) --n;
            groups -= n;
        }
        if (groups) return false;
    }
    return true;
}

bool PHOrbCanShareSingleL(const PHOrbGoalSet *goals) {
    unsigned common = 31;
    for (unsigned i = 0; i < goals->count; ++i) {
        const PHOrbGoal *goal = &goals->items[i];
        if (goal->kind != PHOrbGoalL) continue;
        if (goal->count > 1) return false;
        common &= goal->colors;
    }
    return common != 0;
}

bool PHOrbAllocateAssistL(const PHOrbBoard *board, const PHOrbGoalSet *base, const PHOrbAssistRecoveryState *recovery,
    const PHOrbSharedL *shared, const unsigned existing[5], const uint8_t counts[5], unsigned extra, unsigned target,
    bool minimal, PHOrbAssistLAllocation *allocation) {
    *allocation = (PHOrbAssistLAllocation){.goals = *base};
    if (extra > shared->maxExtra || target > recovery->turns || target < PHOrbAssistRecoveryTargetTurns(recovery)) return false;
    unsigned named = 0, smallestAddition = UINT32_MAX;
    unsigned splitGroups = 0, smallestSplit = UINT32_MAX;
    for (unsigned c = 0; c < 5; ++c) {
        if (counts[c] < existing[c] || counts[c] > PHOrbMaxCells / 5) return false;
        if (!counts[c]) continue;
        if (!recovery->perColor[c] || (board->unmatchableColors & (1u << c))) {
            if (counts[c] > existing[c]) return false;
            continue;
        }
        const unsigned mask = shared->namedColors[c];
        if (!mask || !recovery->providers[c] || (recovery->providers[c] & ~63u)) return false;
        named |= mask;
        allocation->groups += counts[c];
        allocation->predictedTurns += counts[c] * recovery->perColor[c];
        if (mask == (1u << c)) allocation->providers |= recovery->providers[c];
        if (mask & shared->colors) {
            splitGroups += counts[c];
            if (recovery->perColor[c] < smallestSplit) smallestSplit = recovery->perColor[c];
        } else if (counts[c] > existing[c]) {
            allocation->addedGroups += counts[c] - existing[c];
            if (recovery->perColor[c] < smallestAddition) smallestAddition = recovery->perColor[c];
        }
    }
    if (shared->colors) {
        // Require only the rate still needed from the original choice. For
        // five turns, two 3-turn Ls work even if only a 4-turn color could
        // pay for the one-group fallback. Keep interchangeable colors together.
        if (splitGroups >= shared->mandatory + extra) return false;
        const unsigned groups = shared->mandatory + extra - splitGroups;
        const unsigned left = target > allocation->predictedTurns ? target - allocation->predictedTurns : 0;
        const unsigned rate = (left + groups - 1u) / groups;
        unsigned colors = 0, minimum = UINT16_MAX;
        for (unsigned c = 0; c < 5; ++c) if ((shared->colors & (1u << c)) && recovery->perColor[c] >= rate) {
            colors |= 1u << c;
            if (recovery->perColor[c] < minimum) minimum = recovery->perColor[c];
        }
        // A named color in this set belongs in the shared count instead.
        // Disjoint masks ensure each L contributes exactly once.
        if (!colors || (colors & named)) return false;
        PHOrbGoal *goal = &allocation->goals.items[shared->index];
        goal->colors = (uint8_t)colors;
        goal->count = (uint8_t)groups;
        if (!(colors & (colors - 1u))) allocation->providers |= recovery->providers[__builtin_ctz(colors)];
        allocation->sharedGroups = groups;
        allocation->groups += groups;
        allocation->addedGroups += extra;
        allocation->predictedTurns += groups * minimum;
        if (extra) {
            if (minimum < smallestAddition) smallestAddition = minimum;
            if (smallestSplit < smallestAddition) smallestAddition = smallestSplit;
        }
    }
    // Minimize separately at each threshold. Removing a four-turn group
    // from eight crosses a five-turn target even when a tick is verified.
    const unsigned amount = allocation->predictedTurns;
    if (allocation->groups * 5 > (unsigned)board->width * board->height) return false;
    if (target < recovery->turns && amount >= recovery->turns) return false;
    if (amount < target || (minimal && amount - target >= smallestAddition)) return false;
    for (unsigned c = 0; c < 5; ++c) if (counts[c] > existing[c] &&
        !PHOrbSetAssistL(&allocation->goals,shared->namedColors[c],counts[c])) {
        allocation->goalLimit = true; return false;
    }
    return true;
}

bool PHOrbShapeInventoryAvailable(const PHOrbBoard *board, const PHOrbGoalSet *goals) {
    if (!PHOrbBoardValid(board) || !PHOrbGoalsValid(goals)) return false;
    if (PHOrbRowColumnConflict(goals) < PHOrbMaxGoals) return false;
    const unsigned run = board->minErase ? board->minErase : 3;
    const unsigned group = board->minMatch > run ? board->minMatch : run;
    for (unsigned color = 0; color < PHOrbBasicTypes; ++color) {
        const PHOrbGroupDemand demand = PHOrbFixedGroupDemand(goals, color, board->height, group);
        if (!demand.shapeOrbs) continue;
        unsigned minimum = 0, maximum = 0;
        PHOrbColorCountRange(board, color, &minimum, &maximum);
        if (demand.orbs > minimum) return false;
    }
    return true;
}

bool PHOrbSameEnemyTurnBound(const PHOrbEnemyTurnBound *a, const PHOrbEnemyTurnBound *b) {
    return a && b && a->known && b->known && a->enemies == b->enemies &&
        a->damageUpper == b->damageUpper && a->pendingDamage == b->pendingDamage &&
        a->oneHeartHealLower == b->oneHeartHealLower && !memcmp(a->source,b->source,sizeof(a->source));
}

bool PHOrbCanTakeEnemyTurn(const PHOrbSnapshot *s, bool firstWaveHearts) {
    if (!s || !s->automation.valid || !s->automation.hpKnown || !s->enemyTurn.known ||
        !s->enemyTurn.enemies || s->enemyTurn.enemies > 8 || !s->automation.hp ||
        s->automation.hp > s->automation.maximumHP || s->automation.maximumHP > INT32_MAX ||
        s->enemyTurn.pendingDamage >= s->automation.hp) return false;
    uint64_t hp = s->automation.hp;
    if (firstWaveHearts) hp += s->enemyTurn.oneHeartHealLower;
    if (hp > s->automation.maximumHP) hp = s->automation.maximumHP;
    // Deduct after the cap as well as checking the pre-heal lethal boundary.
    return hp > (uint64_t)s->enemyTurn.pendingDamage + s->enemyTurn.damageUpper;
}

static bool SameAttackScale(const PHOrbAttackScale *a, const PHOrbAttackScale *b) {
    return a->base == b->base && a->step == b->step && a->colors == b->colors &&
        a->minimum == b->minimum && a->maximum == b->maximum;
}

static bool SameAttackRoster(const PHOrbAttackRoster *a, const PHOrbAttackRoster *b) {
    // Captures can have identical fields with different struct padding after
    // C++ aggregate assignment. Padding must never revoke a held gesture.
    if (a->known != b->known || a->signature != b->signature || a->colors != b->colors ||
        a->scaleCount != b->scaleCount) return false;
    for (unsigned c = 0; c < 5; ++c)
        if (a->rowBonus[c] != b->rowBonus[c]) return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!SameAttackScale(&a->scales[i], &b->scales[i])) return false;
    for (unsigned i = 0; i < 6; ++i) {
        const PHOrbAttackMember *x = &a->members[i], *y = &b->members[i];
        if (x->number != y->number || x->four != y->four || x->ell != y->ell || x->tee != y->tee ||
            x->cross != y->cross || x->square != y->square || x->combo7 != y->combo7 ||
            x->combo10 != y->combo10 || x->combo14 != y->combo14 || x->combo15 != y->combo15 ||
            x->link12 != y->link12 || x->masterRainbow != y->masterRainbow) return false;
        for (unsigned c = 0; c < 5; ++c)
            if (x->attribute[c] != y->attribute[c] || x->column[c] != y->column[c]) return false;
        for (unsigned c = 0; c < 3; ++c)
            if (x->rainbow[c] != y->rainbow[c] || x->paired[c] != y->paired[c]) return false;
    }
    return true;
}

bool PHOrbSameAssistRecovery(const PHOrbAssistRecoveryState *a, const PHOrbAssistRecoveryState *b) {
    if (!a || !b || !a->valid || !b->valid || a->turns != b->turns || a->fresh != b->fresh ||
        a->dungeonFlags != b->dungeonFlags || a->retainedAssists != b->retainedAssists ||
        a->unknownMembers != b->unknownMembers || a->leaderSignature != b->leaderSignature ||
        memcmp(a->leaderSkillIDs,b->leaderSkillIDs,sizeof(a->leaderSkillIDs)) ||
        a->leaderGoalsKnown != b->leaderGoalsKnown || a->leaderGoalsPartial != b->leaderGoalsPartial ||
        a->leaderGoalOverflow != b->leaderGoalOverflow || a->leaderMinimumTotalCombo != b->leaderMinimumTotalCombo ||
        a->leaderMinimumSkillUses != b->leaderMinimumSkillUses ||
        a->leaderRecoverySkillUses != b->leaderRecoverySkillUses ||
        a->leaderRecoveryGoals.count != b->leaderRecoveryGoals.count ||
        memcmp(a->leaderRecoveryGoals.items,b->leaderRecoveryGoals.items,sizeof(a->leaderRecoveryGoals.items)) ||
        a->leaderShieldMinimumCombo != b->leaderShieldMinimumCombo ||
        a->leaderAttackMinimumCombo != b->leaderAttackMinimumCombo || a->leaderAttackGoalsKnown != b->leaderAttackGoalsKnown ||
        a->leaderAttackGoals.count != b->leaderAttackGoals.count ||
        memcmp(a->leaderAttackGoals.items,b->leaderAttackGoals.items,sizeof(a->leaderAttackGoals.items)) ||
        a->leaderAttackFloorKnown != b->leaderAttackFloorKnown ||
        a->leaderShieldKnown != b->leaderShieldKnown || a->leaderAttackUnavailable != b->leaderAttackUnavailable ||
        a->leaderShieldUnavailable != b->leaderShieldUnavailable ||
        a->leaderShieldGoals.count != b->leaderShieldGoals.count ||
        memcmp(a->leaderShieldGoals.items, b->leaderShieldGoals.items, sizeof(a->leaderShieldGoals.items)) ||
        a->leaderGoals.count != b->leaderGoals.count ||
        a->leaderGoals.comboFirstWave != b->leaderGoals.comboFirstWave ||
        a->leaderGoals.bonusFirstWave != b->leaderGoals.bonusFirstWave ||
        a->leaderGoals.minimumFirstWaveCombos != b->leaderGoals.minimumFirstWaveCombos ||
        memcmp(a->leaderGoals.items, b->leaderGoals.items, sizeof(a->leaderGoals.items)) ||
        a->heartFourProviders != b->heartFourProviders ||
        a->heartFourKnown != b->heartFourKnown || a->turnEndTickKnown != b->turnEndTickKnown ||
        a->healing.known != b->healing.known || a->healing.signature != b->healing.signature ||
        a->healing.normal != b->healing.normal || a->healing.four != b->healing.four ||
        a->oneHeartHealLower != b->oneHeartHealLower || a->heartFloorSignature != b->heartFloorSignature ||
        a->attackAwakeningsKnown != b->attackAwakeningsKnown ||
        !SameAttackRoster(&a->attackRoster,&b->attackRoster) ||
        a->leaderAttackScaleCount!=b->leaderAttackScaleCount ||
        memcmp(a->attackFour,b->attackFour,sizeof(a->attackFour)) ||
        memcmp(a->attackColumn,b->attackColumn,sizeof(a->attackColumn))) return false;
    for (unsigned i = 0; i < 4; ++i)
        if (!SameAttackScale(&a->leaderAttackScales[i], &b->leaderAttackScales[i])) return false;
    return !memcmp(a->perColor, b->perColor, sizeof(a->perColor)) &&
        !memcmp(a->providers, b->providers, sizeof(a->providers)) &&
        !memcmp(a->blockers, b->blockers, sizeof(a->blockers)) &&
        !memcmp(a->numbers, b->numbers, sizeof(a->numbers)) &&
        !memcmp(a->sourceAssists, b->sourceAssists, sizeof(a->sourceAssists)) &&
        !memcmp(a->activeAssists, b->activeAssists, sizeof(a->activeAssists)) &&
        !memcmp(a->assistStates, b->assistStates, sizeof(a->assistStates)) &&
        !memcmp(a->temporaryIDs, b->temporaryIDs, sizeof(a->temporaryIDs)) &&
        !memcmp(a->temporaryTurns, b->temporaryTurns, sizeof(a->temporaryTurns)) &&
        !memcmp(a->colors, b->colors, sizeof(a->colors)) &&
        !memcmp(a->awakenings, b->awakenings, sizeof(a->awakenings)) &&
        !memcmp(a->latents, b->latents, sizeof(a->latents));
}

bool PHOrbSameFixedPlan(const PHOrbFixedPlanState *a, const PHOrbFixedPlanState *b) {
    if (!a || !b || !a->valid || !b->valid || a->count!=b->count || a->count>8 ||
        a->aliveMask!=b->aliveMask || a->partsMask!=b->partsMask || a->targetKnown!=b->targetKnown ||
        a->target!=b->target) return false;
    // Sprite animation and closing the target tap window during our drag do
    // not change the plan. Target taps separately compare their full capture.
    for (unsigned i=0;i<a->count;++i) {
        const PHOrbFixedPlanEnemy *x=&a->enemies[i], *y=&b->enemies[i];
        if (x->hp!=y->hp || x->maximumHP!=y->maximumHP || x->parameter!=y->parameter ||
            x->catalogID!=y->catalogID || x->hpKnown!=y->hpKnown || x->identityKnown!=y->identityKnown ||
            x->attributeAbsorbKnown!=y->attributeAbsorbKnown || x->attributeAbsorbTurns!=y->attributeAbsorbTurns ||
            x->attributeAbsorbColors!=y->attributeAbsorbColors ||
            x->flags!=y->flags || memcmp(&x->part,&y->part,sizeof(x->part))) return false;
    }
    return true;
}

bool PHOrbStageAttributeAvoidanceAllowed(const PHOrbSnapshot *state, uint8_t colors) {
    if (!state || !colors || (colors & 8u) || colors > 31 || !state->present || !state->valid || !state->ordinary ||
        state->phase != 2 || state->boardTransition || (!state->settled && !state->dragged) || !PHInputIsQuiet(&state->input) ||
        state->multiplayerDisabled || state->multiplayer.kind != PHOrbMultiplayerNone || state->identity.sourceMode ||
        !PHBattleIsSinglePlayer(state->identity.entryMode,state->identity.multiplayer) || !state->unmatchableKnown ||
        state->board.unmatchableColors || state->board.spinnerMask || !PHOrbBoardValid(&state->board)) return false;
    const PHOrbAutomationState *automation = &state->automation;
    const unsigned uncovered = automation->enemyEffects & ~automation->playerBypass;
    if (!automation->valid || automation->busy || !automation->activeEnemies || !automation->enemiesKnown ||
        !automation->boardKnown || automation->partsMask || colors != automation->attributeAbsorbColors ||
        !(uncovered & PHOrbEnemyAttributeAbsorb) || (uncovered & (PHOrbEnemyDamageAbsorb | PHOrbEnemyDamageVoid))) return false;
    for (unsigned cell = 0; cell < (unsigned)state->board.width * state->board.height; ++cell)
        if (state->board.types[cell] >= PHOrbBasicTypes || (state->board.flags[cell] & (PHOrbFlagNail | PHOrbFlagThorn | PHOrbFlagCombo))) return false;
    return true;
}

bool PHOrbSameEnemyCombo(const PHOrbEnemyComboState *a, const PHOrbEnemyComboState *b) {
    return a && b && a->valid && b->valid && a->enemyCount == b->enemyCount && a->aliveMask == b->aliveMask &&
        a->avoidAttributeColors == b->avoidAttributeColors && a->bypassTurns == b->bypassTurns && a->bypassDelay == b->bypassDelay &&
        a->adjustmentTurns == b->adjustmentTurns && a->adjustment == b->adjustment &&
        a->subtractTurns == b->subtractTurns && a->subtract == b->subtract &&
        !memcmp(a->parts, b->parts, sizeof(a->parts)) &&
        !memcmp(&a->bonus,&b->bonus,sizeof(a->bonus)) &&
        !memcmp(a->upperTurns,b->upperTurns,sizeof(a->upperTurns)) &&
        !memcmp(a->hp, b->hp, sizeof(a->hp)) && !memcmp(a->flags, b->flags, sizeof(a->flags)) &&
        !memcmp(a->turns, b->turns, sizeof(a->turns)) && !memcmp(a->thresholds, b->thresholds, sizeof(a->thresholds));
}

#include "PHOrbComboBonusModel.inc"

bool PHOrbEnemyComboRequirement(const PHOrbEnemyComboState *state, unsigned *minimum) {
    if (minimum) *minimum = 0;
    if (!state || !minimum || !state->valid || !state->enemyCount || state->enemyCount > 8 ||
        !state->aliveMask || (unsigned)state->aliveMask >= (1u << state->enemyCount)) return false;
    const bool bypass = (int16_t)(uint16_t)(state->bypassTurns << 6) > 0 &&
        (int16_t)(uint16_t)(state->bypassDelay << 6) <= 0;
    for (unsigned slot = 0; slot < state->enemyCount; ++slot) {
        const bool alive = state->hp[slot] && state->hp[slot] <= INT64_MAX;
        const PHOrbEnemyPartState *part = &state->parts[slot];
        if (state->flags[slot] & 0x100u) {
            if (!part->known || part->hp != state->hp[slot] ||
                (part->mode < 0 && part->hp != UINT64_MAX)) return false;
            if (alive && (part->owner < 0 || (unsigned)part->owner >= state->enemyCount ||
                (state->flags[(unsigned)part->owner] & 0x100u) ||
                !state->hp[(unsigned)part->owner] || state->hp[(unsigned)part->owner] > INT64_MAX)) return false;
        } else if (part->known) return false;
        if (alive != ((state->aliveMask & (1u << slot)) != 0)) return false;
        if (alive && (int16_t)state->upperTurns[slot] > 0) return false; // Requires a maximum and bounded bonuses/skyfall.
        if (!alive || bypass || (int16_t)state->turns[slot] <= 0 || (int16_t)state->thresholds[slot] < 1) continue;
        const unsigned needed = state->thresholds[slot] + 1u;
        if (needed > *minimum) *minimum = needed;
    }
    if (*minimum) {
        // Raw target before credits. General solo planning deducts confirmed
        // bonuses afterwards; 8P keeps its independently validated policy.
        if ((int16_t)(uint16_t)(state->adjustmentTurns << 6) > 0 && state->adjustment < 0)
            *minimum += (unsigned)-(int)state->adjustment;
        if ((int16_t)(uint16_t)(state->subtractTurns << 6) > 0) *minimum += state->subtract;
    }
    return true;
}

bool PHOrbAdjacent(unsigned a, unsigned b, unsigned width, unsigned height) {
    if (!width || !height || width * height > PHOrbMaxCells || a >= width * height || b >= width * height) return false;
    return (a / width == b / width && (a + 1 == b || b + 1 == a)) ||
        (a % width == b % width && (a + width == b || b + width == a));
}

bool PHOrbMoveAdjacent(unsigned a, unsigned b, unsigned width, unsigned height, bool diagonal) {
    if (!diagonal) return PHOrbAdjacent(a, b, width, height);
    if (!width || !height || width > PHOrbMaxCells || height > PHOrbMaxCells ||
        width * height > PHOrbMaxCells || a >= width * height || b >= width * height || a == b) return false;
    unsigned dx = a % width > b % width ? a % width - b % width : b % width - a % width;
    unsigned dy = a / width > b / width ? a / width - b / width : b / width - a / width;
    return dx <= 1 && dy <= 1;
}

static bool FishingListValid(const PHOrbBoard *board, const PHOrbRoute *route) {
    if (!PHOrbBoardValid(board) || !route || !route->fishing || !route->fishingExchangeCount ||
        route->fishingExchangeCount > PHOrbRouteMaxFishingExchanges || route->count < 3 || route->count > PHOrbMaxSteps + 1 ||
        route->fishCell >= board->width * board->height || (board->spinnerColors & ~63u) ||
        PHOrbSpinnerVariants(board) < 2 || !(board->spinnerMask & (UINT64_C(1) << route->fishCell)) ||
        (board->tapeMask & (UINT64_C(1) << route->fishCell))) return false;
    const bool returningHazards = route->hazardTakeColors[0] != 0;
    if (returningHazards && (route->allowThornFishing || route->fishingExchangeCount > PHOrbRouteMaxHazardReturns ||
        route->fishColor != route->fishingExchanges[0].take)) return false;
    if (route->hazardTakeColors[1] && (!returningHazards || route->fishingExchangeCount != 2)) return false;
    const unsigned size = board->width * board->height;
    for (unsigned i = 0; i < size; ++i)
        if ((board->flags[i] & PHOrbFlagLocked) ||
            (!route->allowThornFishing && (board->flags[i] & PHOrbFlagThorn))) return false;
    const uint64_t blocked = board->tapeMask | (board->spinnerMask & ~(UINT64_C(1) << route->fishCell));
    if (route->cells[0] >= size || route->cells[0] == route->fishCell ||
        (blocked & (UINT64_C(1) << route->cells[0]))) return false;
    for (unsigned i = 0; i < route->fishingExchangeCount; ++i) {
        const PHOrbFishingExchange *exchange = &route->fishingExchanges[i];
        if (!exchange->entry || exchange->exit != exchange->entry + 1 || exchange->exit >= route->count ||
            (i && exchange->entry <= route->fishingExchanges[i - 1].exit) ||
            exchange->take >= PHOrbBasicTypes || !(board->spinnerColors & (1u << exchange->take)) ||
            route->cells[exchange->entry] != route->fishCell || route->cells[exchange->exit] == route->fishCell) return false;
        if (returningHazards) {
            const unsigned colors = route->hazardTakeColors[i];
            if ((colors & ~board->spinnerColors) || !(colors & (1u << exchange->take)) ||
                exchange->leave < PHOrbJammer || exchange->leave > PHOrbBomb) return false;
        } else if (exchange->leave >= PHOrbBasicTypes || exchange->take == exchange->leave ||
                   !(board->spinnerColors & (1u << exchange->leave))) return false;
    }
    unsigned visits = 0;
    for (unsigned step = 1; step < route->count; ++step) {
        const unsigned from = route->cells[step - 1], to = route->cells[step];
        if (!PHOrbMoveAdjacent(from,to,board->width,board->height,route->diagonal) ||
            (blocked & (UINT64_C(1) << to))) return false;
        if (to == route->fishCell) {
            if (visits >= route->fishingExchangeCount || route->fishingExchanges[visits].entry != step) return false;
            ++visits;
        } else if (from == route->fishCell && (!visits || route->fishingExchanges[visits - 1].exit != step)) return false;
    }
    return visits == route->fishingExchangeCount && route->cells[route->count - 1] != route->fishCell;
}

static void SwapFishingFields(PHOrbBoard *board, unsigned a, unsigned b) {
#define PH_FISH_SWAP(field, type) do { type value = board->field[a]; board->field[a] = board->field[b]; board->field[b] = value; } while (0)
    PH_FISH_SWAP(types, uint8_t); PH_FISH_SWAP(flags, uint32_t); PH_FISH_SWAP(enhancement, uint32_t);
    PH_FISH_SWAP(tokens, uintptr_t); PH_FISH_SWAP(blindTurns, uint8_t); PH_FISH_SWAP(thornDamage, uint8_t);
#undef PH_FISH_SWAP
    board->flags[a] &= ~PHOrbFlagBlindTouch; board->flags[b] &= ~PHOrbFlagBlindTouch;
}

static bool ApplyFishingStep(PHOrbBoard *board, const PHOrbRoute *route, unsigned step, bool observed) {
    const unsigned from = route->cells[step - 1], to = route->cells[step];
    for (unsigned i = 0; i < route->fishingExchangeCount; ++i) {
        const PHOrbFishingExchange *exchange = &route->fishingExchanges[i];
        if (step == exchange->entry) {
            if (board->types[from] >= PHOrbBasicTypes || !(board->spinnerColors & (1u << board->types[from])) ||
                (observed && board->types[to] != exchange->take)) return false;
            board->types[to] = exchange->take;
        }
        if (step == exchange->exit && (board->types[to] != exchange->leave ||
            (route->hazardTakeColors[0] && !PHOrbCanReturnHazard(board,to)))) return false;
    }
    SwapFishingFields(board,from,to);
    if (!observed && route->hazardTakeColors[0] && from == route->fishCell)
        return PHOrbProjectHazardReturn(board,from,board);
    return true;
}

static bool ReplayFishingList(const PHOrbBoard *board, const PHOrbRoute *route, unsigned through, PHOrbBoard *result) {
    if (!result || !FishingListValid(board,route) || through >= route->count || !PHOrbCanStartAt(board,route->cells[0])) return false;
    PHOrbBoard replay = *board, prefix = *board;
    for (unsigned step = 1; step < route->count; ++step) {
        if (!ApplyFishingStep(&replay,route,step,false)) return false;
        if (step == through) prefix = replay;
    }
    *result = prefix; return true;
}

bool PHOrbReplayFishingStep(const PHOrbBoard *board, const PHOrbRoute *route, unsigned step, PHOrbBoard *result) {
    if (!result || !FishingListValid(board,route) || !step || step >= route->count) return false;
    PHOrbBoard replay = *board;
    if (!ApplyFishingStep(&replay,route,step,true)) return false;
    *result = replay; return true;
}

bool PHOrbReplay(const PHOrbBoard *board, const PHOrbRoute *route, unsigned through, PHOrbBoard *result) {
    if (route && route->fishingExchangeCount) return ReplayFishingList(board,route,through,result);
    if (!PHOrbBoardValid(board) || !route || !result || route->hazardTakeColors[0] || route->hazardTakeColors[1] || route->count < 1 ||
        route->count > PHOrbMaxSteps + 1 || through >= route->count || route->cells[0] >= board->width * board->height) return false;
    if (!PHOrbCanStartAt(board, route->cells[0])) return false;
    const uint64_t blocked = PHOrbBlockedCells(board);
    if (route->fishing && (route->fishCell >= board->width * board->height ||
        !(blocked & board->spinnerMask & (UINT64_C(1) << route->fishCell)) ||
        (board->flags[route->fishCell] & (PHOrbFlagLocked | PHOrbFlagTape)) || route->fishColor >= PHOrbBasicTypes ||
        !(board->spinnerColors & (1u << route->fishColor)))) return false;
    bool fished = false;
    *result = *board;
    for (unsigned i = 1; i <= through; ++i) {
        unsigned a = route->cells[i - 1], b = route->cells[i];
        if (!PHOrbMoveAdjacent(a, b, board->width, board->height, route->diagonal)) return false;
        if (blocked & (UINT64_C(1) << b)) {
            // One entry only. Orbs entering the cell must be in its colour
            // table and unlocked, or the native read rejects or freezes it.
            if (!route->fishing || b != route->fishCell || fished ||
                !(board->spinnerColors & (1u << result->types[a])) ||
                (result->flags[a] & PHOrbFlagLocked)) return false;
            fished = true; result->types[b] = route->fishColor;
        } else if (route->fishing && a == route->fishCell &&
            (!(board->spinnerColors & (1u << result->types[b])) ||
             (result->flags[b] & PHOrbFlagLocked))) return false;
#define PH_ORB_SWAP(field, type) do { type temp = result->field[a]; result->field[a] = result->field[b]; result->field[b] = temp; } while (0)
        PH_ORB_SWAP(types, uint8_t);
        PH_ORB_SWAP(flags, uint32_t);
        PH_ORB_SWAP(enhancement, uint32_t);
        PH_ORB_SWAP(tokens, uintptr_t);
        PH_ORB_SWAP(blindTurns, uint8_t);
        PH_ORB_SWAP(thornDamage, uint8_t);
#undef PH_ORB_SWAP
        result->flags[a] &= ~PHOrbFlagBlindTouch;
        result->flags[b] &= ~PHOrbFlagBlindTouch;
    }
    return true;
}

unsigned PHOrbAvailableMoveFrames(const PHOrbSnapshot *state) {
    if (!state || state->fps < 15 || state->fps > 120 || state->remainingFrames > 30000) return 0;
    // JP 23.7.0 applies the signed tenths at the first swap. Reserve a debit
    // in advance, and credit an extension only once the live counter shows it.
    if (!state->firstSwapPending || state->firstSwapModifierTenths <= 0 ||
        !PHBattleIsSinglePlayer(state->identity.entryMode, state->identity.multiplayer)) return state->remainingFrames;
    const float seconds = (float)state->firstSwapModifierTenths / 10.0f;
    const unsigned debit = (unsigned)fmaf(seconds, (float)state->fps, 0.5f);
    return debit < state->remainingFrames ? state->remainingFrames - debit : 0;
}

bool PHOrbCanPreview(const PHOrbSnapshot *state) {
    return state && state->present && state->valid && state->settled && state->ordinary &&
        !state->boardTransition &&
        PHOrbInputContextReady(state) &&
        state->identity.sourceMode == 0 && state->phase == 2 && !state->dragged && PHInputIsQuiet(&state->input) &&
        (!(state->obstacles & PHOrbObstacleSpinner) || state->board.spinnerMask || state->spinnerReadStatus == PHOrbSpinnerReady) &&
        PHOrbBoardValid(&state->board);
}
