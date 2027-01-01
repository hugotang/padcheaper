/* Diagnostic data and recorded swaps only; no search, match evaluator or native bridge. */
(function (root, factory) {
  'use strict';
  if (typeof module === 'object' && module.exports) module.exports = factory();
  else root.PHSolverReplay = factory();
})(typeof globalThis === 'object' ? globalThis : this, function () {
  'use strict';
  const MAX_BYTES = 8 * 1024 * 1024, MAX_RECORDS = 160;
  const COLORS = ['火', '水', '木', '光', '闇', '心', '邪', '毒', '猛毒', '炸彈'];
  const KEYS = ['searchTrace', 'lastFailedSearch', 'lastFishingSuccess', 'lastAssistRecoverySuccess',
    'lastUnmatchableRecoverySuccess', 'lastSpinnerSuccess', 'lastSpinnerFailure', 'slowestSpinnerFailure', 'executionHistory'];
  const object = value => value !== null && typeof value === 'object' && !Array.isArray(value);
  const integer = (value, min, max) => Number.isSafeInteger(value) && value >= min && value <= max;
  const has = (value, key) => Object.prototype.hasOwnProperty.call(value, key);
  const array = value => Array.isArray(value) ? value : [];
  // Number division preserves every cell of a 42-cell mask; JS bitwise ops do not.
  const bit = (mask, cell) => integer(mask, 0, Number.MAX_SAFE_INTEGER) &&
    integer(cell, 0, 41) && Math.floor(mask / (2 ** cell)) % 2 === 1;
  const names = mask => integer(mask, 0, 63) ?
    COLORS.slice(0, 6).filter((_, i) => bit(mask, i)).join('／') || '無' : '未記錄';

  function board(value) {
    if (!object(value)) throw new Error('未記錄盤面');
    const width = value.width, height = value.height, size = width * height;
    if (![[5, 4], [6, 5], [7, 6]].some(([w, h]) => width === w && height === h))
      throw new Error('盤面尺寸須為 5×4、6×5 或 7×6');
    function cells(key, max, required = false) {
      if (value[key] === undefined && !required) return Array(size).fill(0);
      if (!Array.isArray(value[key]) || value[key].length !== size ||
          !value[key].every(v => integer(v, 0, max))) throw new Error('盤面欄位無效：' + key);
      return value[key].slice();
    }
    function mask(key) {
      const v = value[key] === undefined ? 0 : value[key];
      if (!integer(v, 0, 2 ** size - 1)) throw new Error('盤面遮罩無效：' + key);
      return v;
    }
    return {width, height, types: cells('types', 9, true), flags: cells('flags', 0xffffffff),
      enhancementBits: cells('enhancementBits', 0xffffffff), thornPercent: cells('thornPercent', 127),
      blindTurns: cells('blindTurns', 255), spinnerMask: mask('spinnerMask'), tapeMask: mask('tapeMask'),
      cloudMask: mask('cloudMask'), spinnerColors: value.spinnerColors};
  }

  function path(value, initial, diagonal) {
    if (value === undefined || (Array.isArray(value) && !value.length)) return [];
    if (!initial) throw new Error('缺少有效起始盤面，無法定位路徑');
    if (!Array.isArray(value) || value.length > 49 ||
        !value.every(cell => integer(cell, 0, initial.types.length - 1))) throw new Error('路徑索引或長度無效');
    for (let i = 1; i < value.length; ++i) {
      const dx = Math.abs(value[i] % initial.width - value[i - 1] % initial.width);
      const dy = Math.abs(Math.floor(value[i] / initial.width) - Math.floor(value[i - 1] / initial.width));
      if (!dx && !dy || dx > 1 || dy > 1 || diagonal === false && dx + dy !== 1)
        throw new Error('第 ' + i + ' 步不是記錄模式下的相鄰交換');
    }
    return value.slice();
  }

  function hazardConversions(record, context) {
    const {raw, board: initial, fishCell, exchanges, isExecution} = record;
    const mode = context.multiplayer, table = initial.spinnerColors;
    if (!object(mode) || mode.kind !== 0 || mode.selector !== 0 || mode.sourceMode !== 0 || mode.disabled || mode.continuation ||
        !integer(mode.entryMode, -32768, 32767) || [7, 10, 11].includes(mode.entryMode))
      return {reason: '妨礙珠交換缺少有效的單人模式記錄'};
    // Older ordinary records may omit metadata. A donor needs positive evidence
    // that it is eligible for a type-only conversion on the spinner.
    const source = raw.startBoard || raw.board || context.board;
    const allowedFlags = 0x4 | 0x8 | 0x1000 | 0x2000 | 0x4000 | 0x8000 | 0x10000 | 0x20000;
    // Absolute IEEE-754 binary32 bit patterns preserve magnitude order. The
    // native board accepts values through 1.0, and only zero on hazards.
    const invalidEnhancement = (bits, cell) => (bits & 0x7fffffff) > (initial.types[cell] >= 6 ? 0 : 0x3f800000);
    if (!['flags', 'enhancementBits', 'blindTurns', 'thornPercent', 'tapeMask'].every(key => has(source, key)) ||
        !integer(table, 1, 63) || !(table & (table - 1)) || initial.enhancementBits.some(invalidEnhancement) ||
        (source.fixedStart !== 0 && source.fixedStart !== record.path[0] + 1) ||
        initial.flags.some((flags, cell) => (flags & ~allowedFlags) || initial.blindTurns[cell] > 99 ||
          ((flags & 0x2000) && !source.fixedStart) || !!(flags & 0x4000) !== bit(initial.tapeMask, cell) ||
          (bit(initial.spinnerMask, cell) && !bit(table, initial.types[cell]))))
      return {reason: '妨礙珠交換需要完整的珠子狀態及可用的基本色轉轉'};
    if (!exchanges.length || exchanges.length > 2 || raw.fishColor !== exchanges[0].take ||
        exchanges.some(e => !integer(e.leave, 6, 9) ||
        !integer(e.takeColors, 1, 63) || (e.takeColors & ~table) || !bit(e.takeColors, e.take)))
      return {reason: '妨礙珠交換的次數、交還珠或可取色範圍無效'};
    const first = COLORS.findIndex((_, i) => bit(table, i));
    if (!isExecution) {
      return {colors: exchanges.map(() => first), reason: '預測重播。交還的妨礙珠以色表首色「' + COLORS[first] + '」顯示'};
    }
    // Cleanup acknowledges a release too. Even after the last conversion,
    // the retained path may have an unexecuted suffix.
    const steps = record.path.length - 1;
    if (raw.status !== 'released' || raw.releaseConfirmed !== true || raw.confirmedSteps !== steps) {
      const state = record.cancelled ? '執行中止' : '全程與放手尚未確認';
      const progress = integer(raw.confirmedSteps, 0, steps) ? '，已確認 ' + raw.confirmedSteps + '／' + steps + ' 步' : '';
      return {reason: state + progress + '。僅顯示原盤與計畫路徑'};
    }
    const receipts = raw.fishEntries;
    if (!Array.isArray(receipts) || receipts.length !== exchanges.length)
      return {reason: '妨礙珠交換缺少逐次換色讀回'};
    for (const [i, entry] of receipts.entries()) {
      const exchange = exchanges[i];
      if (!object(entry) || entry.confirmed !== true || entry.exitConfirmed !== true || entry.exchange !== i ||
          entry.step !== exchange.entry || entry.cell !== fishCell || entry.color !== exchange.take || entry.convertedColor !== first)
        return {reason: '第 ' + (i + 1) + ' 次妨礙珠交換的取色、出口確認或換色讀回無效'};
    }
    return {colors: receipts.map(entry => entry.convertedColor), reason: '實機重播。交還的妨礙珠依各次出口後讀回的換色顯示'};
  }

  function frames(record, parent) {
    if (!record.board || !record.path.length) return {items: [], reason: '此記錄沒有可重播路徑'};
    const {board: initial, path: route, fishing, fishCell, fishColor, exchanges} = record;
    const clone = b => ({...b, types: b.types.slice(), flags: b.flags.slice(),
      enhancementBits: b.enhancementBits.slice(), thornPercent: b.thornPercent.slice(), blindTurns: b.blindTurns.slice()});
    const current = clone(initial), items = [clone(initial)];
    const allLocked = current.flags.every(flags => (flags & 0x800) !== 0);
    const dynamic = cell => bit(initial.spinnerMask, cell) && !allLocked;
    if (fishing && (!integer(fishCell, 0, initial.types.length - 1) || !dynamic(fishCell)))
      return {items: [], reason: '缺少有效取色格記錄，只顯示原盤與路徑'};
    if (exchanges.length > 6 || (!fishing && exchanges.length))
      return {items: [], reason: '取色交換記錄無效'};
    const hazard = record.hazard;
    let priorExit = 0;
    for (const e of exchanges) {
      if (!object(e) || !integer(e.entry, 1, route.length - 2) || e.exit !== e.entry + 1 ||
          e.entry <= priorExit || route[e.entry] !== fishCell || route[e.exit] === fishCell ||
          !integer(e.take, 0, 5) || !bit(initial.spinnerColors, e.take) ||
          (!hazard && (!integer(e.leave, 0, 5) || e.take === e.leave || !bit(initial.spinnerColors, e.leave))))
        return {items: [], reason: '取色交換的步數或顏色不完整，只顯示原盤與路徑'};
      priorExit = e.exit;
    }
    const conversion = hazard && hazardConversions(record, parent ? parent.raw : record.raw);
    if (hazard && !conversion.colors) return {items: [], reason: conversion.reason};
    if (dynamic(route[0]) || bit(initial.tapeMask, route[0]))
      return {items: [], reason: '起點位於動態轉轉或膠帶格，無法重播其珠色'};
    let entries = 0;
    for (let step = 1; step < route.length; ++step) {
      const from = route[step - 1], to = route[step];
      if (bit(initial.tapeMask, to)) return {items: [], reason: '記錄路徑進入膠帶格，只顯示原盤與路徑'};
      if (dynamic(to)) {
        const exchange = exchanges.find(e => e.entry === step);
        const take = exchanges.length ? exchange && exchange.take : fishColor;
        if (!fishing || to !== fishCell || !integer(take, 0, 5) ||
            !bit(initial.spinnerColors, take) || !bit(initial.spinnerColors, current.types[from]) ||
            (!exchanges.length && entries))
          return {items: [], reason: '這一步缺少取色記錄，只顯示原盤與路徑'};
        current.types[to] = take; ++entries;
      }
      if (fishing && from === fishCell) {
        const exchange = exchanges.find(e => e.exit === step);
        if (exchanges.length ? !exchange || current.types[to] !== exchange.leave :
            !bit(initial.spinnerColors, current.types[to]))
          return {items: [], reason: '離開轉轉格的記錄珠色不符，只顯示原盤與路徑'};
        if (hazard) {
          // Check the moving donor at exit, not the token originally at this cell.
          const comboOrNail = 0x8000 | 0x20000;
          if ((current.flags[to] & comboOrNail) || current.enhancementBits[to])
            return {items: [], reason: '交還的妨礙珠帶有無法換色的狀態'};
          current.types[to] = conversion.colors[entries - 1];
        }
      }
      for (const key of ['types', 'flags', 'enhancementBits', 'thornPercent', 'blindTurns'])
        [current[key][from], current[key][to]] = [current[key][to], current[key][from]];
      current.flags[from] &= ~0x4; current.flags[to] &= ~0x4;
      items.push(clone(current));
    }
    if (exchanges.length && (entries !== exchanges.length || route[route.length - 1] === fishCell) ||
        fishing && !entries) return {items: [], reason: '路徑與取色次數不符，只顯示原盤與路徑'};
    if (hazard) return {items, reason: conversion.reason + '。換色併入出口步顯示，後續相位未模擬'};
    return {items, reason: fishing ? '依記錄的取色值重播；未模擬轉轉等待或其他相位' :
      '依記錄逐步交換；未模擬轉轉相位、消除或天降'};
  }

  function normalize(raw, label, parent) {
    const search = object(raw.search) ? raw.search : raw;
    const suppliedExchanges = raw.fishingExchanges === undefined ? raw.exchanges : raw.fishingExchanges;
    const exchanges = array(suppliedExchanges);
    const warnings = [];
    const record = {raw, label, status: typeof raw.status === 'string' ? raw.status : '未記錄',
      isAttempt: !!parent, isExecution: has(raw, 'startBoard'),
      cancelled: raw.status === 'cancelled' || raw.status === 'cancelled-released',
      goals: array(raw.goals === undefined && parent ? parent.goals : raw.goals).slice(0, 6),
      objectives: object(search.turnObjectives) ? search.turnObjectives : parent ? parent.objectives : {},
      evaluation: has(raw, 'startBoard') ? (object(raw.releaseEvaluation) ? raw.releaseEvaluation : {}) :
        object(raw.evaluation) ? raw.evaluation : has(raw, 'goalHits') ? raw : {},
      phases: object(raw.colorPhases) ? raw.colorPhases : {},
      beam: object(search.beamSelection) ? search.beamSelection : {},
      search, warnings, diagonal: raw.diagonal === undefined ? search.diagonal : raw.diagonal,
      fishing: raw.fishing === true, fishCell: raw.fishCell, fishColor: raw.fishColor,
      exchanges, hazard: raw.hazardFishing === true || search.hazardFishingSelected === true ||
        exchanges.some(e => object(e) && has(e, 'takeColors'))};
    if (record.evaluation.valid === false) record.evaluation = {};
    try { record.board = board(raw.startBoard || raw.board || (parent && parent.raw.board)); }
    catch (error) { record.board = null; warnings.push(error.message); }
    try { record.path = path(raw.path, record.board, record.diagonal); }
    catch (error) { record.path = []; warnings.push(error.message); }
    for (const [key, field] of [['predictedBoard', 'predicted'], ['observedBoard', 'observed']]) {
      record[field] = null;
      if (raw[key]) {
        try { record[field] = board(raw[key]); } catch (error) { warnings.push(key + '：' + error.message); }
      }
    }
    record.replay = frames(record, parent);
    if (suppliedExchanges !== undefined && !Array.isArray(suppliedExchanges))
      record.replay = {items: [], reason: '取色交換記錄格式無效，只顯示原盤與路徑'};
    if (record.path.length && !record.replay.items.length) warnings.push(record.replay.reason);
    if (record.diagonal === undefined && record.path.length > 1) warnings.push('未記錄斜走設定；僅檢查相鄰格');
    return record;
  }

  function parse(text) {
    if (typeof text !== 'string' || text.length > MAX_BYTES || new TextEncoder().encode(text).length > MAX_BYTES)
      throw new Error('請使用 8 MiB 以內的診斷檔');
    const source = text.replace(/^\uFEFF/, '').trim();
    if (!source) throw new Error('請先選取檔案或貼上診斷內容');
    const records = [], warnings = [];
    let truncated = false, parsed;
    function add(raw, label, parent) {
      if (records.length >= MAX_RECORDS) { truncated = true; return; }
      const record = normalize(raw, label, parent); records.push(record);
      if (!parent) for (const [i, attempt] of array(raw.candidateAttempts).slice(0, MAX_RECORDS).entries()) {
        if (!object(attempt)) continue;
        add(attempt, label + ' › 候選 ' + (i + 1) + (raw.selectedAttemptIndex === i ? '（已選）' : ''), record);
      }
      if (!parent && array(raw.candidateAttempts).length > MAX_RECORDS) truncated = true;
    }
    function visit(value, label, depth = 0) {
      if (depth > 5) { warnings.push('略過過深的診斷封裝'); return; }
      if (Array.isArray(value)) {
        if (value.length > MAX_RECORDS) truncated = true;
        value.slice(0, MAX_RECORDS).forEach((item, i) => visit(item, label + ' [' + (i + 1) + ']', depth + 1));
      } else if (object(value)) {
        // orbState also contains a live UI board/path and manually configured
        // goals, which are not a saved search contract. Prefer its trace records.
        const wrapper = object(value.orbState) || KEYS.some(key => has(value, key));
        if (!wrapper && (object(value.startBoard) || object(value.board) || Array.isArray(value.path) ||
            typeof value.status === 'string' && Array.isArray(value.goals))) {
          add(value, label);
          if (object(value.capturedSearch) && object(value.capturedSearch.board) &&
              integer(value.generation, 0, Number.MAX_SAFE_INTEGER) && value.capturedSearch.generation === value.generation)
            add(value.capturedSearch, label + ' › 同次求路');
        }
        if (object(value.orbState)) visit(value.orbState, label + ' › orbState', depth + 1);
        for (const key of KEYS) if (has(value, key)) visit(value[key], label + ' › ' + key, depth + 1);
      }
    }
    try { parsed = JSON.parse(source); } catch (_) { /* Copied native diagnostics follow below. */ }
    if (parsed !== undefined) visit(parsed, 'JSON');
    else {
      const lines = source.split(/\r?\n/);
      let found = 0;
      for (const line of lines) {
        const match = /^Orb (\w+) \(row-major, zero-based path\):\s*(.+)$/.exec(line.trim());
        if (!match || !KEYS.includes(match[1])) continue;
        if (++found > MAX_RECORDS) { truncated = true; break; }
        let value;
        try { value = JSON.parse(match[2]); } catch (_) { warnings.push(match[1] + ' 的 JSON 不完整'); continue; }
        visit(value, match[1]);
      }
    }
    if (!records.length) throw new Error('找不到 searchTrace、候選或執行記錄；請貼上完整 JSON 或 Orb 診斷行');
    if (truncated) warnings.push('最多顯示 ' + MAX_RECORDS + ' 筆記錄，超出的部分已略過');
    return {records, warnings};
  }

  function phaseSummary(phase) {
    if (!integer(phase.firstWaveCombos, 0, 14)) return '';
    const outcome = value => value === true ? '達成' : value === false ? '未達成' : '未記錄';
    const groups = values => {
      if (!Array.isArray(values) || values.length !== 6 || !values.every(n => integer(n, 0, 14))) return '未記錄';
      return values.map((count, i) => count ? COLORS[i] + '×' + count : '').filter(Boolean).join('／') || '無';
    };
    const parts = ['首消 ' + phase.firstWaveCombos + 'C'];
    if (integer(phase.combos, 0, 14)) parts.push('總計 ' + phase.combos + 'C');
    parts.push('原隊長' + outcome(phase.originalLeaderMet), '所選目標' + outcome(phase.goalsMet),
      '獨立直列 ' + groups(phase.pureColumnGroups), '四消 ' + names(phase.firstWaveFourColors),
      '橫排 ' + groups(phase.rowGroups), '3×3 ' + groups(phase.squareGroups));
    if (integer(phase.firstWaveHeartOrbs, 0, 42)) parts.push('消心 ' + phase.firstWaveHeartOrbs + ' 顆');
    if (integer(phase.baselineHeartHealingEstimate, 0, Number.MAX_SAFE_INTEGER))
      parts.push('基礎回血估算 ' + phase.baselineHeartHealingEstimate);
    return parts.join(' · ');
  }

  function phaseRows(record) {
    const trace = record.phases;
    if (trace.valid !== true || trace.applicable !== true) return [];
    return array(trace.phases).slice(0, 100).map(phase => {
      if (!object(phase)) return {label: '無效相位', message: '資料不完整', matched: '未記錄'};
      const label = '共用 ' + String(phase.sharedPhase) +
        (integer(phase.independentPhase, 0, 63) ? '／取色格 ' + phase.independentPhase : '');
      const deficits = array(phase.deficits).slice(0, 6);
      const message = trace.colorClauseCount === 0 ? '' : !Array.isArray(phase.deficits) ? '缺少缺口資料' : !deficits.length ? '已記錄的顏色條款均達成' :
        deficits.map(d => !object(d) ? '缺口資料無效' : '目標 ' + (integer(d.goalIndex, 0, 5) ? d.goalIndex + 1 : '?') +
          (d.firstWaveOnly === true ? ' 首消還差 ' : ' 還差 ') + (integer(d.additionalColorsNeeded, 1, 6) ? d.additionalColorsNeeded : '?') +
          ' 種；可補選項：' + names(d.absentAllowedColors)).join('；');
      const mixed = trace.firstWaveHeartsRequired === true && trace.firstWaveOnly === false && integer(phase.firstWaveColors, 0, 63);
      const matched = names(phase.matchedColors) + (mixed ? '（首消 ' + names(phase.firstWaveColors) + '）' : '');
      return {label, message: [phaseSummary(phase), message].filter(Boolean).join('。'), matched};
    });
  }
  return {MAX_BYTES, MAX_RECORDS, COLORS, bit, names, board, parse, phaseRows};
});
