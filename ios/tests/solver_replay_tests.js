'use strict';
const assert = require('node:assert/strict');
const M = require('../tools/solver-replay/model.js');
const F = require('./solver_replay_fixture.js');
const parse = value => M.parse(JSON.stringify(value));
const one = value => parse(value).records[0];
{
  const fixture = F.trace(), before = JSON.stringify(fixture);
  const result = parse({orbState: {board: F.board(), path: [0, 1], goals: [],
    searchTrace: fixture, executionHistory: [F.fishing()]}});
  assert.equal(result.records.length, 3);
  const [selected, attempt, executed] = result.records;
  assert.deepEqual(selected.replay.items[1].types.slice(0, 2), [1, 0]);
  assert.equal(selected.replay.items[2].types[7], 0);
  assert.equal(selected.replay.items[2].flags[7], 0x80000);
  assert.equal(selected.replay.items[2].thornPercent[7], 7);
  assert.equal(selected.replay.items[2].enhancementBits[7], 1065353216);
  assert.equal(selected.replay.items[0].flags[0], 0x80004, 'snapshots do not mutate prior frames');
  assert.equal(JSON.stringify(fixture), before, 'imported diagnostic remains unchanged');
  assert.equal(attempt.isAttempt, true);
  assert.equal(attempt.goals[0].kind, 'four');
  assert.deepEqual(attempt.path, [0, 6, 7]);
  assert.deepEqual(attempt.beam, {}, 'old candidates never inherit the selected beam statistics');
  assert.deepEqual(attempt.phases, {}, 'selected-route phase evidence is not applied to another path');
  assert.deepEqual(attempt.evaluation.goalHits, [0]);
  assert.equal(executed.replay.items.length, 3);
  assert.equal(executed.replay.items[1].types[40], 1);
  assert.equal(executed.replay.items[2].types[34], 2);
  assert.equal(executed.replay.items[2].types[41], 4);
  assert.equal(executed.replay.items[2].flags[34], 0x80000);
  assert.equal(executed.replay.items[2].spinnerMask, 2 ** 41, 'spinner position stays fixed');
  assert.equal(M.bit(executed.board.spinnerMask, 41), true);
  assert.equal(M.bit(executed.board.spinnerMask, 9), false, 'high cell masks never wrap to 32 bits');
  assert.equal(M.bit(executed.board.cloudMask, 35), true);
  const phase = M.phaseRows(selected)[0];
  assert.match(phase.message, /還差 1 種；可補選項：水／木/);
  assert.match(M.phaseRows(selected)[1].message, /顏色條款均達成/);
  const mixed = M.phaseRows({phases: {valid: true, applicable: true, firstWaveHeartsRequired: true, firstWaveOnly: false,
    phases: [{matchedColors: 35, firstWaveColors: 1, deficits: [
      {goalIndex: 1, firstWaveOnly: true, additionalColorsNeeded: 1, absentAllowedColors: 32}]}]}})[0];
  assert.match(mixed.message, /首消還差 1 種.*心/);
  assert.match(mixed.matched, /心.*首消 火/);
}
{
  const log = '\uFEFFNative heading\nOrb searchTrace (row-major, zero-based path): ' + JSON.stringify(F.trace()) +
    '\nOrb lastFailedSearch (row-major, zero-based path): {broken\n' +
    'Orb executionHistory (row-major, zero-based path): ' + JSON.stringify([F.fishing()]);
  const imported = M.parse(log);
  assert.equal(imported.records.length, 3); assert.match(imported.warnings.join(), /不完整/);
  const old = F.fishing(); delete old.fishCell; delete old.fishColor;
  assert.equal(one(old).replay.items.length, 0, 'old incomplete fishing data cannot fabricate colours');
  assert.match(one(old).replay.reason, /取色格/);
  const single = F.fishing(); single.fishingExchanges = [];
  assert.equal(one(single).replay.items[1].types[40], 1, 'complete one-entry fishing is replayable');
  const mismatch = F.fishing(); mismatch.fishingExchanges[0].leave = 0;
  assert.equal(one(mismatch).replay.items.length, 0, 'an inconsistent exchange is not partly presented as a full replay');
  const unknown = F.trace(); unknown.path = [0, 1, 7, 13]; unknown.board.spinnerMask = 2 ** 13;
  assert.equal(one(unknown).replay.items.length, 0, 'dynamic colours require a recorded exchange');
}
{
  // 0.5.115-rust G30, df4553e21324 line 820. The path and readbacks below
  // are synthetic: the original phone search stopped before the first swap.
  const board = F.board();
  board.types = [9, 2, 5, 6, 2, 2, 2, 5, 4, 2, 2, 2, 5, 3, 2, 2, 4, 5, 4, 3, 5, 5, 3, 5, 2, 3, 3, 2, 2, 3];
  for (const i of [4, 6, 7, 9, 10, 16, 18, 22, 25, 27]) board.enhancementBits[i] = 1031127695;
  board.spinnerMask = 2 ** 17;
  const path = [7, 0, 1, 8, 7, 2, 9, 8, 15, 10, 9, 16, 10, 11, 17, 16,
    10, 3, 9, 2, 1, 8, 2, 9, 16, 17, 10, 5, 11, 10, 9, 16, 15, 22];
  const exchanges = [{entry: 14, exit: 15, take: 4, leave: 9, takeColors: 63},
    {entry: 25, exit: 26, take: 3, leave: 6, takeColors: 63}];
  const multiplayer = {kind: 0, selector: 0, entryMode: 1, sourceMode: 0};
  const route = {path, diagonal: true, fishing: true, fishCell: 17, fishColor: 4};
  const trace = {...route, board, multiplayer, hazardFishingSelected: true, fishingExchanges: exchanges};
  const [predicted, candidate] = parse({...trace, candidateAttempts: [{...route, hazardFishing: true, exchanges}]}).records;
  assert.equal(predicted.replay.items.length, 34);
  assert.match(predicted.replay.reason, /預測.*首色.*火/);
  assert.equal(predicted.replay.items[14].types[16], 9);
  assert.equal(predicted.replay.items[15].types[17], 0);
  assert.equal(predicted.replay.items[25].types[10], 6);
  assert.equal(predicted.replay.items[26].types[17], 0);
  assert.deepEqual(candidate.replay, predicted.replay, 'a candidate uses its own exchanges with the search board and mode');

  const actual = {path, fishing: true, fishCell: 17, startBoard: board, multiplayer, fishColor: 5,
    status: 'released', releaseConfirmed: true, confirmedSteps: 33, search: {hazardFishingSelected: true, diagonal: true},
    fishingExchanges: [{...exchanges[0], take: 5}, {...exchanges[1], take: 2}],
    fishEntries: [{exchange: 0, step: 14, cell: 17, color: 5, confirmed: true, exitConfirmed: true, convertedColor: 0},
      {exchange: 1, step: 25, cell: 17, color: 2, confirmed: true, exitConfirmed: true, convertedColor: 0}]};
  const replay = one(actual).replay;
  assert.match(replay.reason, /實機.*讀回/);
  assert.equal(replay.items[15].types[17], 0);
  assert.equal(replay.items[25].types[16], 2, 'a later entry uses its recorded take after the conversion');
  assert.equal(replay.items[33].types[5], 5);
  assert.equal(replay.items[33].types[9], 2);
  assert.equal(replay.items[33].types[17], 0);
  assert.equal(replay.items[33].enhancementBits[22], 1031127695, 'held token metadata follows the hand');

  // All conversions have receipts by step 26. A stop there still retains the
  // entire planned suffix, and a stop at release can retain a valid evaluation.
  for (const confirmedSteps of [26, 33]) {
    const interrupted = {...actual, status: 'cancelled-released', confirmedSteps,
      releaseEvaluation: confirmedSteps === 33 ? {valid: true, goalsMet: true} : {},
      predictedBoard: replay.items[33], predictedBoardSource: 'observed-takes', generation: 30,
      capturedSearch: {...trace, generation: 30}};
    const [cleanup, search] = parse({lastSpinnerFailure: interrupted}).records;
    assert.equal(cleanup.cancelled, true);
    assert.equal(cleanup.replay.items.length, 0, 'a cleanup release never certifies the entire path');
    assert.match(cleanup.replay.reason, /執行中止/);
    assert.ok(cleanup.replay.reason.includes(confirmedSteps + '／33'));
    assert.equal(cleanup.raw.predictedBoardSource, 'observed-takes');
    assert.deepEqual(cleanup.predicted, replay.items[33], 'the prediction remains available separately');
    assert.deepEqual(search.replay, predicted.replay, 'the captured search retains its own representative takes');
  }
  const waiting = one({...actual, status: 'dragging', confirmedSteps: 26, releaseConfirmed: false});
  assert.equal(waiting.replay.items.length, 0);
  assert.match(waiting.replay.reason, /尚未確認/);

  for (const leave of [6, 7, 8, 9]) {
    const donor = JSON.parse(JSON.stringify(board));
    donor.spinnerColors = 60;
    donor.types[0] = leave; donor.flags[0] = 0x1004; donor.blindTurns[0] = 3;
    const single = one({...trace, board: donor, path: path.slice(0, 16), fishingExchanges: [{...exchanges[0], leave, takeColors: 60}]});
    const converted = single.replay.items[15];
    assert.equal(converted.types[17], 2, 'projection uses the first enabled colour');
    assert.equal(converted.flags[17], 0x1000);
    assert.equal(converted.blindTurns[17], 3);
  }

  function reject(record, change) {
    const copy = JSON.parse(JSON.stringify(record));
    change(copy);
    assert.equal(one(copy).replay.items.length, 0, 'inconsistent hazard data must suppress the entire replay');
  }
  reject(trace, r => { delete r.multiplayer; });
  reject(trace, r => { delete r.multiplayer.sourceMode; });
  reject(trace, r => { r.multiplayer.sourceMode = 1; });
  reject(trace, r => { r.multiplayer.entryMode = 7; });
  reject(trace, r => { r.multiplayer.selector = 2; });
  reject(trace, r => { r.board.spinnerColors = 127; });
  reject(trace, r => { r.board.spinnerColors = 59; });
  reject(trace, r => { r.board.spinnerMask += 2 ** 3; });
  reject(trace, r => { r.board.flags[24] = 0x800; });
  reject(trace, r => { r.board.flags[24] = 0x80000; });
  reject(trace, r => { r.board.tapeMask = 2 ** 24; });
  reject(trace, r => { delete r.fishColor; });
  reject(trace, r => { r.fishColor = 3; });
  reject(trace, r => { delete r.board.flags; });
  reject(trace, r => { r.board.fixedStart = 2; });
  reject(trace, r => { r.fishingExchanges.forEach(e => { delete e.takeColors; }); });
  reject(trace, r => { delete r.fishingExchanges[0].takeColors; });
  reject(trace, r => { r.fishingExchanges[0].takeColors = 32; });
  reject(trace, r => { r.fishingExchanges[1].leave = 5; });
  reject(trace, r => { r.board.types[0] = 8; });
  for (const flag of [0x800, 0x4000, 0x8000, 0x20000, 0x80000, 0x800000]) reject(trace, r => { r.board.flags[0] = flag; });
  reject(trace, r => { r.board.enhancementBits[3] = 1031127695; });
  reject(trace, r => { r.board.enhancementBits[24] = 0x7fc00000; });
  reject(trace, r => { r.board.types[24] = 7; r.board.enhancementBits[24] = 1031127695; });
  const weakened = JSON.parse(JSON.stringify(trace));
  weakened.board.enhancementBits[24] = 0xbf800000;
  assert.equal(one(weakened).replay.items[33].enhancementBits[24], 0xbf800000,
    'ordinary weakened orbs retain their signed enhancement bits');
  for (const field of ['status', 'confirmedSteps', 'releaseConfirmed']) reject(actual, r => { delete r[field]; });
  reject(actual, r => { r.confirmedSteps = 26; });
  reject(actual, r => { r.releaseConfirmed = false; });
  reject(actual, r => { r.status = 'cancelled'; });
  reject(actual, r => {
    delete r.fishingExchanges;
    r.path = path.slice(0, 15);
    r.confirmedSteps = 14;
  });
  reject(actual, r => { delete r.fishEntries; });
  reject(actual, r => { r.fishEntries.pop(); });
  for (const field of ['exchange', 'step', 'cell', 'color', 'confirmed', 'exitConfirmed', 'convertedColor'])
    reject(actual, r => { delete r.fishEntries[1][field]; });
  reject(actual, r => { r.fishEntries[1].confirmed = false; });
  reject(actual, r => { r.fishEntries[0].exitConfirmed = false; });
  reject(actual, r => { r.fishEntries[0].color = 4; });
  reject(actual, r => { r.fishEntries[0].step = 25; });
  reject(actual, r => { r.fishEntries[1].convertedColor = 6; });
  reject(actual, r => { r.fishEntries[1].convertedColor = 4; });
  reject(trace, r => {
    r.board.types[23] = 8;
    r.path.push(17, 23);
    r.fishingExchanges.push({entry: 34, exit: 35, take: 3, leave: 8, takeColors: 63});
  });
}
{
  const prediction = {valid: true, applicable: true, source: 'predicted-board', colorClauseCount: 0,
    phases: [{sharedPhase: 1, independentPhase: 0, firstWaveCombos: 4, combos: 5, goalsMet: true,
      originalLeaderMet: false, pureColumnGroups: [0, 0, 1, 0, 0, 0], rowGroups: [0, 1, 0, 0, 0, 0],
      squareGroups: [0, 0, 0, 0, 0, 0], firstWaveFourColors: 32, firstWaveHeartOrbs: 4,
      baselineHeartHealingEstimate: 0, deficits: []}]};
  const success = {...F.fishing(), generation: 7, colorPhases: prediction};
  success.capturedSearch = {board: success.startBoard, generation: 7, status: 'solved', colorPhases: prediction};
  const failure = {...F.trace(), generation: 6};
  const lines = ['Orb lastSpinnerSuccess (row-major, zero-based path): ' + JSON.stringify(success),
    'Orb lastSpinnerFailure (row-major, zero-based path): ' + JSON.stringify(failure),
    'Orb spinnerHistory (row-major, zero-based path): [{"generation":7,"status":"released"}]'];
  const entries = M.parse(lines.join('\n')).records;
  assert.equal(entries.length, 4, 'a summary does not become a second release');
  assert.equal(entries[0].isExecution, true);
  assert.equal(entries[1].isExecution, false);
  assert.match(entries[1].label, /同次求路/);
  assert.equal(entries[2].status, 'goals-unmet');
  assert.equal(entries[3].isAttempt, true);
  const row = M.phaseRows(entries[0])[0];
  assert.match(row.label, /共用 1.*取色格 0/);
  assert.match(row.message, /首消 4C.*總計 5C.*原隊長未達成.*所選目標達成.*直列 木×1.*四消 心.*橫排 水×1.*回血估算 0/);
  assert.doesNotMatch(row.message, /顏色條款均達成/);
  success.capturedSearch.generation = 6;
  prediction.phases[0].originalLeaderMet = null; prediction.phases[0].baselineHeartHealingEstimate = null;
  const stale = parse({lastSpinnerSuccess: success});
  assert.equal(stale.records.length, 1, 'a mismatched generation cannot supply a captured search');
  assert.match(M.phaseRows(stale.records[0])[0].message, /原隊長未記錄/);
  assert.doesNotMatch(M.phaseRows(stale.records[0])[0].message, /回血估算/);
}
{
  const slow = {...F.trace(), generation: 4, totalElapsedMS: 5550, stageTiming: {ordinaryMS: 5550}};
  slow.board.spinnerMask = 2 ** 26;
  const recent = {generation: 18, board: F.board(), status: 'insufficient-orbs', totalElapsedMS: 2};
  recent.board.spinnerMask = 2 ** 13;
  const copied = 'Orb slowestSpinnerFailure (row-major, zero-based path): ' + JSON.stringify(slow);
  const [search, attempt] = M.parse(copied).records;
  assert.equal(search.label, 'slowestSpinnerFailure');
  assert.equal(search.isExecution, false);
  assert.deepEqual(search.search.stageTiming, slow.stageTiming);
  assert.deepEqual(search.replay.items[0].types, slow.board.types);
  assert.equal(attempt.isAttempt, true);
  assert.equal(attempt.board.spinnerMask, slow.board.spinnerMask);
  const wrapped = parse({orbState: {lastSpinnerFailure: recent, slowestSpinnerFailure: slow}});
  assert.deepEqual(wrapped.records.map(r => r.search.totalElapsedMS), [2, 5550, undefined]);
  assert.equal(parse({lastSpinnerFailure: recent, slowestSpinnerFailure: {}}).records.length, 1);
}
{
  const invalid = F.trace(); invalid.path = [0, 29];
  assert.equal(one(invalid).path.length, 0); assert.match(one(invalid).warnings.join(), /相鄰/);
  invalid.path = [0, 7]; assert.equal(one(invalid).path.length, 0, 'explicit non-diagonal mode is enforced');
  invalid.diagonal = true; assert.equal(one(invalid).path.length, 2);
  invalid.path = Array(50).fill(0); assert.equal(one(invalid).path.length, 0);
  invalid.board.types[0] = 10; assert.equal(one(invalid).board, null);
  assert.throws(() => M.board({...F.board(), spinnerMask: 2 ** 42}), /遮罩/);
  assert.throws(() => M.board({...F.board(), width: 1000}), /尺寸/);
  const noRoute = one({status: 'planning-blocked', goals: [], board: F.board()});
  assert.equal(noRoute.replay.items.length, 0); assert.deepEqual(noRoute.evaluation, {});
  const invalidEvaluation = F.fishing(); invalidEvaluation.releaseEvaluation = {valid: false, goalsMet: true};
  assert.deepEqual(one(invalidEvaluation).evaluation, {}, 'invalid evaluation cannot become a successful goal badge');
  delete invalidEvaluation.releaseEvaluation; invalidEvaluation.evaluation = {goalsMet: true};
  assert.deepEqual(one(invalidEvaluation).evaluation, {}, 'a search evaluation cannot substitute for missing release evidence');
  assert.equal(M.names(0), '無'); assert.equal(M.names(undefined), '未記錄');
  const invalidExchanges = F.fishing(); invalidExchanges.fishingExchanges = 'missing';
  assert.equal(one(invalidExchanges).replay.items.length, 0);
  assert.throws(() => M.parse('unrelated log'), /找不到/);
  assert.throws(() => M.parse('{"status":'), /找不到/);
  assert.throws(() => M.parse(' '.repeat(M.MAX_BYTES + 1)), /8 MiB/);
  assert.throws(() => M.parse('水'.repeat(Math.floor(M.MAX_BYTES / 3) + 1)), /8 MiB/);
  const capped = parse(Array.from({length: M.MAX_RECORDS + 5}, () => ({status: 'failed', goals: []})));
  assert.equal(capped.records.length, M.MAX_RECORDS); assert.match(capped.warnings.join(), /略過/);
  const hostile = M.parse('{"status":"failed","goals":[],"__proto__":{"polluted":true}}');
  assert.equal({}.polluted, undefined); assert.equal(hostile.records.length, 1);
}
console.log('solver replay model checks passed');
