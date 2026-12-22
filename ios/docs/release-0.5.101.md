# PADCheaper 0.5.101-orbs

## 4P 長連補搜與低血四心改善

- **長連供珠橫排與供珠色補搜**：在 `PHOrbSolver.cpp` 新增 `Context::matchSupplyColors` 記錄無轉轉盤／無取色盤面上庫存達標的長連色，並於存在可由供珠色滿足的 8 連以上 `PHOrbGoalMatch` 目標時預留半程預算；若主搜尋未達標（`!met()`）且無 `longMatchColors` 補搜，先以窄 beam（`128`）執行 `{PHOrbGoalRow, suppliedLinkColors, 1, 0}` 橫排模板補搜，未達標再以完整 `options.beam` 執行單次評估的供珠色長連補搜，不改動一般主搜尋與 8P 評估規則。0.5.100 真機 run 2（`8030/4`）第 6 盤由 `goals-unmet` 修正為 `396 ms` 內 `firstCombo=5 / link=8 / 48 steps`。
- **低血量四心聯合引導放寬 `heartMatches < 2` 門檻**：`preferHeartFour && missingHeartGroup()` 改為不論既有路線是否已有兩組心，均先以 `{PHOrbGoalFour, 32, 1, 0}`（`firstWaveHearts=true`、`beam=128`）執行全起點聯合搜尋（`heartMatches < 2` 時以 `PHOrbMaxGoals` 兼顧隊長條件與四心），若仍缺四心且尚有餘時再補跑一次 `joint.guideHeartMatch = true` 及既有純心起點備援。實錄 run 2 第 13 盤（HP 794）於 `396 ms` 內穩定達標 `firstCombo=4 / heartFour=1 / link=8 / 39 steps`。
- **攻擊替代方向全面保留四心與長連首方向預算調整**：`preferHeartFour && retained.heartFours > 0` 時，將首消四心配對至 `AttackAlternatives` 的全部形狀分支（含 3×3 方塊與橫排等 `longMatchShape`），同時保留首個長連方向最多一半剩餘時間並在已保留路徑超過步數上限 3/4 時將延續種子時間縮減為 1/4。實錄 run 2 第 12 盤（HP 2920）維持 `heartFour=1` 且提升至 `firstCombo=5 / link=9 / atk=20416.7 / 34 steps`。

## 編譯測試

2026-12-22 交付，建置來源 `0526804a5cb6c14b5663d90c9da71edd2b79fd1a`。Windows 可攜回歸、九組 Python／JavaScript 資料與模型測試，以及 macOS 完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器與四輪 Simulator UI 均通過。Coral B4／B5 獨立驗證各 24 路徑／144 相位。[CI #300](https://github.com/hugotang/padcheaper/actions/runs/50959079148) · [驗證收據](../research/verification-0.5.101.json) · [開發及驗收紀錄](development.md)

## 手機驗收

載入後確認顯示 `0.5.101-orbs`，在 4P 大廳啟動「配對打一場」。本場結束後可從診斷核對長連任意色無覺醒盤面是否減少 `goals-unmet`、低血量盤面於 `heartMatches == 1` 時能否穩定拉出首消四心、木／各色 3×3 與橫排替代方向是否保留既有四心，以及先前仍待實測的第六格額外技施放、type 176 固定圖案轉色與多人同步。手機驗收尚待進行。[4P 使用說明](four-player-auto.md)
