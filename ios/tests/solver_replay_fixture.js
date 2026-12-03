// Synthetic diagnostic schema fixtures, not solver acceptance boards.
'use strict';
function board(width = 6, height = 5) {
  const n = width * height;
  return {width, height, types: Array.from({length: n}, (_, i) => i % 6), flags: Array(n).fill(0),
    enhancementBits: Array(n).fill(0), thornPercent: Array(n).fill(0), blindTurns: Array(n).fill(0),
    spinnerMask: 0, spinnerColors: 63, tapeMask: 0, cloudMask: 0, fixedStart: 0, minErase: 3, minMatch: 0};
}
function trace() {
  const b = board(); b.flags[0] = 0x80004; b.thornPercent[0] = 7; b.enhancementBits[0] = 1065353216;
  return {board: b, path: [0, 1, 7], diagonal: false, status: 'goals-unmet',
    goals: [{kind: 'colors', colors: 7, count: 2, length: 0}],
    turnObjectives: {teamTurnTier: 'leader-attack', teamTurnReason: 'fixture'},
    evaluation: {valid: true, scope: 'all-shared-spinner-phases', goalsMet: false, goalHits: [1], hazardsSafe: true},
    colorPhases: {valid: true, applicable: true, scope: 'all-shared-spinner-phases', phases: [
      {sharedPhase: 0, independentPhase: -1, matchedColors: 1, deficits: [
        {goalIndex: 0, additionalColorsNeeded: 1, absentAllowedColors: 6, absentAllowedColorNames: ['水', '木']}]},
      {sharedPhase: 1, independentPhase: -1, matchedColors: 3, deficits: []}]},
    beamSelection: {known: true, scope: 'generic-beam-pruning-only', rounds: 20, omittedRounds: 4,
      candidates: 200, kept: 32, nodeCopies: 35, selectionMicros: 250, repairKept: 1,
      samples: [{round: 20, pass: 2, depth: 8, candidates: 100, kept: 16, elite: 12,
        repairKept: 1, repairGoals: 1, deepestRepairRank: 50}]},
    selectedAttemptIndex: 0, candidateAttempts: [
      {status: 'goals-unmet', goals: [{kind: 'four', colors: 2, count: 1, length: 0}],
        path: [0, 6, 7], diagonal: false, goalHits: [0], goalsMet: false, hazardsSafe: true}]};
}
function fishing() {
  const b = board(7, 6); b.spinnerMask = 2 ** 41; b.cloudMask = 2 ** 35;
  b.types[40] = 2; b.types[34] = 4; b.flags[40] = 0x80004; b.thornPercent[40] = 5;
  return {startBoard: b, path: [40, 41, 34], fishing: true, fishCell: 41, fishColor: 1,
    fishingExchanges: [{entry: 1, exit: 2, take: 1, leave: 4}], status: 'released',
    search: {diagonal: false, beamSelection: {}}, releaseConfirmed: true, releaseEvaluation: {goalsMet: true}};
}
module.exports = {board, trace, fishing};
