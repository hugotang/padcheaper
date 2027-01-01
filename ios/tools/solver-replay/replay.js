/* All imported values enter the DOM as text. No network, persistence or game APIs. */
(function () {
  'use strict';
  const M = window.PHSolverReplay, $ = id => document.getElementById(id);
  const isObject = value => value !== null && typeof value === 'object' && !Array.isArray(value);
  const list = value => Array.isArray(value) ? value : [];
  const value = v => v === undefined || v === null ? '未記錄' : typeof v === 'boolean' ? v ? '是' : '否' :
    typeof v === 'object' ? JSON.stringify(v) : String(v);
  const number = v => Number.isFinite(v) && v >= 0 ? v.toLocaleString('zh-Hant') : '未記錄';
  const bool = v => v === true ? '是' : v === false ? '否' : '未記錄';
  const text = (id, content) => { $(id).textContent = content; };
  function element(tag, content, className) {
    const e = document.createElement(tag); if (content !== undefined) e.textContent = content;
    if (className) e.className = className; return e;
  }
  function facts(id, rows) {
    $(id).replaceChildren(...rows.flatMap(([name, v]) => [element('dt', name), element('dd', value(v))]));
  }
  function option(select, key, title) { const o = element('option', title); o.value = key; select.append(o); }
  const tiers = {'recipe': '完整配方', 'leader-attack': '隊長攻擊與減傷', 'unshielded-attack': '已核對敵傷後進攻', 'shield': '最低隊長盾'};
  const kinds = {combo: 'Combo', colors: '種顏色', match: '連消', l: 'L 字', cross: '十字', t: 'T 字',
    square: '正方形', row: '橫排', column: '直行', four: '四連', exact: '精確顆數', pure_column: '獨立直行'};
  let records = [], current = null, importGeneration = 0;
  function resetView() { records = []; current = null; $('workspace').hidden = true; $('record').replaceChildren(); text('raw', ''); }
  function showError(error) { resetView(); text('error', error.message || String(error)); $('error').hidden = false; text('import-status', '未載入'); }
  function load(source) {
    try {
      const imported = M.parse(source); records = imported.records;
      $('record').replaceChildren(); records.forEach((r, i) => option($('record'), String(i), r.label + ' · ' + r.status));
      $('error').hidden = true; $('workspace').hidden = false;
      text('import-status', '已載入 ' + records.length + ' 筆。' + imported.warnings.join('；')); renderRecord();
    } catch (error) { showError(error); }
  }
  function phaseSource(record) {
    const phases = record.phases;
    if (phases.source === 'predicted-board') return '求路預測盤 · ';
    if (phases.source !== 'predicted-board-representative-takes') return '';
    const takes = list(phases.representativeTakes).map(color => M.COLORS[color] || '未知').join(' → ');
    return '求路預測盤 · 下表代表取色 ' + (takes || '未記錄') + ' · 共 ' + number(phases.takeCombinationCount) +
      ' 組取色，C++ 已核對 ' + number(record.search.cppVerifiedPhaseCount) + ' 組相位 · ';
  }
  function renderRecord() {
    current = records[Number($('record').value)]; if (!current) return;
    const r = current, e = r.evaluation, t = r.objectives;
    text('record-label', r.label); text('status', r.status); text('tier', tiers[t.teamTurnTier] || value(t.teamTurnTier));
    const incomplete = r.hazard && r.isExecution && !r.replay.items.length;
    const cleanup = incomplete && r.cancelled && r.raw.releaseConfirmed === true;
    text('goals-met', incomplete ? (r.cancelled ? '已中止' : '未確認') : bool(e.goalsMet));
    text('release', r.isExecution ? (cleanup ? '清理放手' : bool(r.raw.releaseConfirmed)) : '搜尋記錄');
    text('reason', [r.raw.reason, t.teamTurnReason].filter(v => typeof v === 'string').join('。'));
    $('warnings').replaceChildren(...r.warnings.map(w => element('li', w)));
    text('evaluation-scope', (r.isExecution ? '放手階段記錄的評估：' : r.isAttempt ? '這次候選的搜尋評估：' : '已選路線的搜尋評估：') +
      value(e.scope || r.raw.evaluationScope) + '。目標數值來自記錄，未在本頁重算。');
    $('goals').replaceChildren(...r.goals.map((g, i) => {
      if (!isObject(g)) return element('li', '目標資料無效');
      const title = g.kind === 'combo' ? 'Combo' : M.names(g.colors) + ' ' + (kinds[g.kind] || value(g.kind));
      return element('li', title + (['match', 'exact'].includes(g.kind) ? '（' + value(g.length) + ' 顆）' : '') +
        '：' + value(list(e.goalHits)[i]) + ' / ' + value(g.count));
    }));
    if (!r.goals.length) $('goals').append(element('li', '未記錄目標'));
    facts('evaluation', [['首消 Combo', e.firstWaveCombos], ['總 Combo', e.combos], ['危險珠驗收', bool(e.hazardsSafe)],
      ['首消心四', e.heartFours], ['首消心組', e.heartMatches], ['基礎回血估值', e.baselineHeartHealingEstimate],
      ['有效回血進度', e.healingPreferenceProgress], ['回血偏好目標', e.healingPreferenceTarget], ['攻擊消法分數', e.attackShapeHeuristic],
      ['敵傷／生存資料', t.teamTurnThreat]]);
    const phases = M.phaseRows(r);
    text('phase-scope', phases.length ? phaseSource(r) + value(r.phases.scope) + (r.phases.firstWaveOnly === true ? ' · 首消' : ' · 記錄的消除範圍') :
      r.phases.valid === true && r.phases.applicable === false ? '這筆記錄沒有適用的顏色條款' : '這筆記錄未附有效相位評估');
    $('phases').replaceChildren(...phases.map(p => { const row = element('div', undefined, 'phase');
      row.append(element('strong', p.label), element('p', p.message), element('span', '已消顏色：' + p.matched)); return row; }));
    renderBeam(r.beam);
    $('view').replaceChildren();
    let routeLabel = r.replay.items.length ? '路徑交換重播' : '原盤與路徑位置';
    if (r.hazard && r.replay.items.length) routeLabel = r.isExecution ? '實機換色重播' : '預測路徑重播';
    option($('view'), 'route', routeLabel);
    if (r.predicted) {
      const sources = {'representative-takes': '預測盤面（代表取色）', 'observed-takes': '預測盤面（已確認取色）',
        'observed-and-representative-takes': '預測盤面（部分取色已確認）'};
      option($('view'), 'predicted', sources[r.raw.predictedBoardSource] || '記錄的預測盤面');
    }
    if (r.observed) option($('view'), 'observed', '記錄的觀測盤面');
    $('step').max = String(Math.max(0, r.path.length - 1)); $('step').value = '0';
    text('route', r.path.join(' → ') + (r.exchanges.length ? '\n取色交換：\n' + JSON.stringify(r.exchanges, null, 2) : ''));
    text('raw', JSON.stringify(r.raw, null, 2)); renderBoard();
  }
  function renderBeam(b) {
    const known = b.known === true && b.scope === 'generic-beam-pruning-only';
    text('beam-note', known ? '一般 beam 選取統計（含單次取色搜尋）；不含專用引導與多次取色。最近最多 16 輪，較早略過 ' + number(b.omittedRounds) + ' 輪。' :
      '這筆記錄沒有可用的 beam 選取統計；舊版資料不會補成零或借用其他候選的數值。');
    facts('beam-stats', known ? [['選取輪數', number(b.rounds)], ['累計候選', number(b.candidates)], ['累計保留', number(b.kept)],
      ['保留／備選節點複製', number(b.nodeCopies)], ['選取累計耗時（微秒）', number(b.selectionMicros)], ['補足目標保留數', number(b.repairKept)]] : []);
    $('beam-rounds').replaceChildren(...(known ? list(b.samples).slice(-16) : []).filter(isObject).map(s => {
      const row = element('tr');
      const goals = Array.from({length: 6}, (_, i) => i).filter(i => M.bit(s.repairGoals, i)).map(i => i + 1).join('、');
      [value(s.round) + ' / ' + value(s.pass), value(s.depth), number(s.candidates) + ' → ' + number(s.kept), number(s.elite),
        number(s.repairKept) + (goals ? '（目標 ' + goals + '）' : ''), s.repairKept ? number(s.deepestRepairRank) : '—']
        .forEach(v => row.append(element('td', v))); return row;
    }));
  }
  function renderBoard() {
    if (!current) return;
    const r = current, step = Number($('step').value), mode = $('view').value, isRoute = mode === 'route';
    const b = isRoute ? r.replay.items[step] || r.board : r[mode];
    $('step-controls').hidden = !isRoute; $('step').disabled = !r.path.length;
    $('previous').disabled = !step; $('next').disabled = step >= r.path.length - 1;
    text('step-label', step + ' / ' + Math.max(0, r.path.length - 1) + ' 步');
    const board = $('board'); board.replaceChildren(); board.className = 'board';
    if (!b) { board.setAttribute('aria-label', '未記錄盤面'); text('board-note', '此記錄沒有有效盤面'); return; }
    board.classList.add('cols-' + b.width);
    const visited = new Set(isRoute ? r.path.slice(0, step + 1) : []), descriptions = [];
    b.types.forEach((type, i) => {
      const currentCell = isRoute && r.path[step] === i;
      const flags = b.flags[i], badges = [M.bit(b.spinnerMask, i) ? '圈' : '', flags & 0x800 ? '鎖' : '',
        flags & 0x80000 ? '棘' : '', M.bit(b.tapeMask, i) ? '帶' : '', M.bit(b.cloudMask, i) ? '雲' : ''].filter(Boolean).join('');
      const orb = element('div', undefined, 'orb' + (currentCell ? ' current' : visited.has(i) ? ' visited' : '') +
        (M.bit(b.spinnerMask, i) ? ' spinner' : ''));
      orb.dataset.type = type; orb.dataset.cell = i;
      orb.append(element('small', i), element('b', M.COLORS[type]), element('em', badges));
      orb.title = i + '：' + M.COLORS[type] + (badges ? '（' + badges + '）' : '') + (currentCell ? '，目前位置' : '');
      descriptions.push(orb.title); board.append(orb);
    });
    board.setAttribute('aria-label', b.width + '×' + b.height + '。' + descriptions.join('；'));
    text('board-note', isRoute ? r.replay.reason + (r.replay.items.length ? '。亮框為持珠位置。' : '。亮框僅表示路徑位置，珠色保持原盤。') :
      mode === 'observed' ? '觀測來源：' + value(r.raw.observedRead) + '；沿用較早快照：' + bool(r.raw.observedBoardPreserved) +
        '。時間點取決於原始記錄，不等於已確認戰果。' : '儲存的預測快照；轉轉相位與實際結果請對照評估記錄。');
  }
  $('load').addEventListener('click', () => { ++importGeneration; load($('input').value); });
  $('clear').addEventListener('click', () => { ++importGeneration; resetView(); $('input').value = ''; $('file').value = '';
    $('error').hidden = true; text('import-status', '已清除記錄'); });
  $('file').addEventListener('change', async () => {
    const file = $('file').files[0], generation = ++importGeneration; if (!file) return;
    try {
      if (file.size > M.MAX_BYTES) throw new Error('請使用 8 MiB 以內的診斷檔');
      const source = await file.text(); if (generation === importGeneration) { $('input').value = ''; load(source); }
    } catch (error) { if (generation === importGeneration) showError(error); }
  });
  $('record').addEventListener('change', renderRecord); $('view').addEventListener('change', renderBoard);
  $('step').addEventListener('input', renderBoard);
  $('previous').addEventListener('click', () => { $('step').value = String(Math.max(0, Number($('step').value) - 1)); renderBoard(); });
  $('next').addEventListener('click', () => { $('step').value = String(Math.min(Number($('step').max), Number($('step').value) + 1)); renderBoard(); });
})();
