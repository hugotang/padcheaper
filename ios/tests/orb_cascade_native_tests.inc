static void CascadeNativeTests() {
    Reset(); id<PHOrbEngine> engine = PHCreateOrbEngine(); PHOrbSnapshot state{}; NSString *reason = nil;
    Check([engine read:&state frame:Frame() reason:&reason] && state.noSkyfall.known && !PHOrbNoSkyfallConfirmed(&state),
        "optional no-skyfall reader does not infer absent sources");
    Put<uint16_t>(Impl + PHOrbNoSkyfallDurationOffset,0x4001);
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbNoSkyfallConfirmed(&state) && state.noSkyfall.skillTurns == 1,
        "native positive signed ten-bit duration is sufficient, ignoring unrelated high bits");
    Put<uint16_t>(Impl + PHOrbNoSkyfallDurationOffset,512);
    Check([engine read:&state frame:Frame() reason:&reason] && !state.noSkyfall.known,
        "negative duration remains unknown without breaking ordinary board reads");
    Put<uint16_t>(Impl + PHOrbNoSkyfallDurationOffset,0);
    Put<uint8_t>(Impl + PHOrbStageNoSkyfallOffset,1);
    Check([engine read:&state frame:Frame() reason:&reason] && PHOrbNoSkyfallConfirmed(&state),
        "guarded native stage flag supplies no-skyfall evidence");
    state.verifyCascadeShapes = true;
    clearNoSkyfallDuringCoordinateRead = true;
    const unsigned before = writes;
    Check(![engine stageCell:0 down:YES beginning:YES expected:&state frame:Frame() reason:&reason] && writes == before && GlobalInput() == Input,
        "no-skyfall revocation during coordinate conversion prevents the first input lease");
    Put<uint8_t>(Impl + PHOrbStageNoSkyfallOffset,1);
    Check([engine read:&state frame:Frame() reason:&reason],"refresh the revoked no-skyfall source");
    state.verifyCascadeShapes = true;
    Check([engine stageCell:0 down:YES beginning:YES expected:&state frame:Frame() reason:&reason],"verified cascade gesture may begin");
    NativeInputFrame(); Put<uintptr_t>(Impl + PHBattleDragPointerOffset,state.board.tokens[0]);
    Check([engine finishInput:&reason] && [engine read:&state frame:Frame() reason:&reason],"own cascade drag is readable");
    state.verifyCascadeShapes = true;
    clearNoSkyfallDuringCoordinateRead = true;
    Check(![engine stageCell:0 down:NO beginning:NO expected:&state frame:Frame() reason:&reason] && GlobalInput() == Input,
        "no-skyfall revocation cannot be recorded as a successful completion release");
    state.verifyCascadeShapes = false;
    Check([engine stageCell:0 down:NO beginning:NO expected:&state frame:Frame() reason:&reason] && [engine finishInput:&reason],
        "revoked policy still permits cleanup release of the owned token");
    Reset(); engine = PHCreateOrbEngine();
    Put<uint8_t>(Impl + PHOrbStageNoSkyfallOffset,1);
    Put<uint8_t>(Header + PHOrbStageAbsorbTextGuards[0].rva,0);
    Check([engine read:&state frame:Frame() reason:&reason] && !state.noSkyfall.known,
        "optional guard mismatch disables cascade proof without disabling ordinary reads");
}
