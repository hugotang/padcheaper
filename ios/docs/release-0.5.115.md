# PADCheaper 0.5.115-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。載入後在「設定」按「複製診斷」，確認版本為 `0.5.115-rust`。[目標版本](address-update-23.7.0.md)

## 單人連續撈珠

第一次進入轉轉仍預留所有色相的等待時間。離開時交還的珠色會影響下一次等待。以六色、每 30 幀換色為例，交還木珠後再取心，依序會經過光、闇、心。能及時回到入口時，第二次預留 91 幀。若回程過長或交還的珠子遲遲未穩定，就恢復 157 幀的預留。

求路器會比較不同交還順序，先保留符合時間的方案。首步扣時、移動、珠子穩定和放手均計入預算。執行時會核對交還的珠子、轉轉顏色、倒數和剩餘時間，來不及完成時會停止並放開。3 人和單人續玩限手動一次，連撈採全色相預留。

## 在診斷中核對

- 同一 `generation` 下，查看 `searchTrace.multiFishingAttempts`。最少撈取次數的方案若時間不足，可從 `anyPlanTimeFits` 確認其他方案能否通過時間預檢。
- 查看 `executionHistory[].fishingTiming.waitFramesByTake` 了解每次預留，再對照 `fishEntries` 的進格和出格紀錄。出格時的剩餘幀數和轉轉倒數分別記在 `exitAvailableFrames` 和 `exitCountdown`。
- 若中途因時間不足停止，查看 `fishingTimeFailure` 的待取次數、下一次等待、所需幀數與剩餘幀數。完成時核對 `status=released`、`releaseConfirmed`、`releaseEvaluation` 和下一次穩定讀盤的 HP。

## Rust 時間比對

`rustFishingTiming` 使用 ABI v1，比對已重播的單人交換路徑。每次等待及整體預算都與 C++ 相符時，診斷會顯示 `status=match`、`summarySource=rust`。發生差異會採用整份 C++ 預算，並記下原因。C++ 負責選路，Session 核對現場操作與放手。[開發紀錄](development.md) · [實機驗收](device-testing.md)
