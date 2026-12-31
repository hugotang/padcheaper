# PADCheaper 0.5.113-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。載入後在「設定」按「複製診斷」，確認版本為 `0.5.113-rust`。[目標版本](address-update-23.7.0.md)

## 首步扣時與連續撈珠

一般單人在求路和起手前會預留首次交換才扣除的時間。兩次取色的長路徑若超出預算，求路器會限制步數，Auto 可依本回合條件嘗試其他攻守方案。原生扣時生效後只採用即時剩餘幀，延長時間也等原生計數器更新後才計入。

留意 `searchTrace.timing` 的 `remainingFrames`、`firstSwapModifierTenths`、`firstSwapPending` 和 `moveBudgetFrames`。撈珠時可按同一 `generation` 在 `executionHistory` 查看抓珠的 `dragClock` 和首次交換的 `firstSwapClock`。途中因時間不足而停止時，`fishingTimeFailure` 會列出可用幀、剩餘路徑所需幀和待取色次數。

`spinnerHistory.predictedOriginalLeaderMet` 是完整路徑的預測。若 `status=cancelled-released`，`releaseConfirmed=true` 表示遊戲已接受中途放手，`originalLeaderMet` 會留空。確認整條路徑時請核對 `status=released`、`confirmedSteps`、`releaseEvaluation` 和 `releaseConfirmed`。

## Rust v5 不可消回復

在一般單人或固定隊 B2 有合資格的不可消回復潛覺時，Rust 按原生順序找出首個消除組，核對獨立四連和解除後的盤內連消。`colorPhases.phases` 會列出 `unmatchableRecoveryPredicted`、`recoveredColors` 和 `recoveryHeartFours`。下一次穩定讀盤的 `unmatchableRecovery.actualConfirmed` 用來確認實際解除。

`searchTrace.rustSimulation` 應顯示 `abiVersion=5`。每個相位都與 C++ 相符才會採用 Rust 摘要，並記錄 `summarySource=rust`、`matchedPhases` 和 `usedPhases`。任一相位有差異時整盤採用 C++。選路與放手安全檢查由 C++ 負責。[開發紀錄](development.md) · [實機驗收](device-testing.md)
