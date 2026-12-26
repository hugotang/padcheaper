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
