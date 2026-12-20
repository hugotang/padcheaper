# PADCheaper 0.5.100-orbs

## 4P 本場 Auto 與求解器改善

- **Offer 2 提前選滿 4 人收尾**：移除 `PHFourPolicy.h` 在第二批選滿 3 人時無條件換批的硬上限，改以邊際增益門檻 `2.5`（或補齊隊長必要 provider／三色以上隊伍補滿四色覆蓋）決定是否直接收尾進入原生 OK／確認視窗；低於門檻仍換批到第三批。以 0.5.99 真機 run 2／run 3 グラビス三批重播，可分別保留第二批的 CD5 六色洗版 `10002594` 與第二張 CD5 20% 回復技 `10002238`。
- **4P 首消 Combo 保護與一般隊長精煉**：在 `preferFirstWaveCombos && !preferLongMatchAttack` 下放寬 `comboRefinement` 至所有無轉轉盤 4P 盤面（不限精確珠數或 `preferHeartRecovery`），並於 `preferHeartFour` 已達標時保留首消四心目標與四心後的 Combo 上限；一般形狀替代方向則於篩選與啟動前帶入 `minimumFirstWaveCombos = retained.firstWaveCombos`，直接略過會降低首消 Combo 上限的無效形狀，避免將搜尋預算浪費在不可能翻盤的方向。
- **結算末盤歸檔與精簡診斷輸出**：4P 結算前補呼 `archiveBoard` 將致勝末盤寫入 `boardHistory`，滾動上限由 8 盤擴充至 16 盤以完整涵蓋一般 9–12 盤對局；`PHFourSession.snapshot[@"lastRun"]` 保持完整結構不變，複製文字診斷時若 `lastRun` 與頂層已結束紀錄完全相同，改輸出 `{"sameAsCurrent": true, "runID": ..., "phase": ...}` 以減半日誌體積。

## 編譯測試

2026-12-20 交付，建置來源 `f164c3e2154ca07d3df0808e5b5bdd765d99e8cc`。Windows 可攜回歸、九組 Python／JavaScript 資料與模型測試，以及 macOS 完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器與四輪 Simulator UI 均通過。Coral B4／B5 獨立驗證各 24 路徑／144 相位。[CI #297](https://github.com/hugotang/padcheaper/actions/runs/50616783422) · [驗證收據](../research/verification-0.5.100.json) · [開發及驗收紀錄](development.md)

## 手機驗收

載入後確認顯示 `0.5.100-orbs`，在 4P 大廳啟動「配對打一場」。本場結束後可從診斷核對 Offer 2 提前選滿 4 人時原生 OK／確認流程、完整 1..N 盤 `boardHistory`、`lastRun.sameAsCurrent` 精簡輸出、4P 替代方向耗時，以及先前未觸發的第六格額外技施放、type 176 固定圖案轉色、敗北後短倒數放珠與多人同步。手機驗收尚待進行。[4P 使用說明](four-player-auto.md)
