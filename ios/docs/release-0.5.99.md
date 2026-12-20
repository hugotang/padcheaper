# PADCheaper 0.5.99-orbs

## 4P 本場 Auto

- 敵方行動結算後，依序檢查固定隊長、四名隊員及第六格的本體主動技。隊長條件取自第一格。第六格的充能資料暫時讀不到時，仍可評估其餘五格及轉珠。轉色與回血合計每盤最多嘗試一次，收到相符格位與技能的原生回報後再讀盤。
- 妖精王缺八連時，會評估隊長 `43628` 生成九木、隊員 `46322` 外周轉光或第六格 `45539` 火暗心洗版能否補足珠量。固定圖案轉色會逐格核對鎖珠和先行解鎖效果。當盤是否開技取決於實際充能、盤面、剩餘時間和設定。
- 選員計入固定隊長的轉色及回血能力。按妖精王實錄的三批 15 人重播，依序選出 `20004013、10004413、10002236、10003747`，湊齊五攻色、外周轉光、CD5 回復 20% 和四心回復覺醒。
- 短倒數時為起手、移動及放珠預留時間。以復活後剩 1.154846 秒的盤面為例，搜尋預算上限為 101 ms，步數上限由 1 步增至 4 步。
- 診斷 schema 15 用 `role` 及 `extraRecord` 辨識技能來源。`projectedHPGain` 記錄預估 HP 增量，`healingBenefit` 記錄本盤是否值得為了回血開技。用於轉色的技能也可能帶來 HP 增量。

## 求解器修正

- 修正 `PHOrbSolver.cpp`、`PHOrbModel.c`、`PHOrbSixFourGuide.inc`、`PHOrbAttackAlternatives.inc`、`PHOrbAssistFishing.inc` 與 `PHOrbTimedFishing.inc` 的邊界缺陷：包含無接觸備援誤觸提早中斷、單次取色鎖珠進出轉轉格與重播一致性、轉轉形狀補搜引導權重分數一致性、驗證無天降衍生 `cascadeShapes` 保留與 `firstWaveComboUpper`、膠帶隔絕模板過濾、`PHOrbPlanFishing` 策略檢查及多次取色毒珠四心條件。

## 編譯測試

2026-12-20 交付，建置來源 `971a582fe8f48fa584b165d14abbdc4fcb88f76c`。Windows 可攜回歸、九組 Python／JavaScript 資料與模型測試，以及 macOS 完整 native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章、瀏覽器與四輪 Simulator UI 均通過。Coral B4／B5 獨立驗證各 24 路徑／144 相位。[CI #295](https://github.com/hugotang/padcheaper/actions/runs/50602699434) · [驗證收據](../research/verification-0.5.99.json) · [開發及驗收紀錄](development.md)

## 手機驗收

載入後確認顯示 `0.5.99-orbs`，在 4P 大廳啟動「配對打一場」。本場結束後可從診斷核對各格充能、敵技結算後施放、實際盤面和 HP、短倒數放珠及多人同步。手機驗收尚待進行。[4P 使用說明](four-player-auto.md)
