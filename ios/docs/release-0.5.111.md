# PADCheaper 0.5.111-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。[目標版本](address-update-23.7.0.md)

## Rust 逐相位統計

Rust 會計算首消與全部 Combo、連消波數、四消、各基本色最大消除組、首消心珠及回復係數分子。全部相位的分組、落珠及統計都與 C++ 相符後，轉轉盤診斷才採用這些數值。求路、隊長條件、回血估算與放手安全由 C++ 判定。

## 真機核對

1. 在「設定」確認 `0.5.111-rust`，進入「轉珠」選「讀盤並求路」，預覽完成後複製診斷。檢查 `searchTrace.rustSimulation.abiVersion=3`。
2. 普通六色轉轉盤有未鎖轉轉珠時，預期 `status=match`、`summarySource=rust`、`matchedPhases=6`、`usedPhases=6`。連撈取色格另有獨立相位。跳過或比對失敗時，整盤改用 C++，`usedPhases=0`。遇到差異請保留同一 `generation` 的 `path`、`predictedBoard`、`colorPhases` 和 `rustSimulation`。
3. 對照 `colorPhases.phases` 的 `firstWaveCombos`、`combos` 和 `cascadeWaves`。每次首消後的盤內連消計一波，一波可以消除多組。活動限首消時 `combos` 只計首波。心珠統計只計首消，實際放手看 `releaseConfirmed` 和 `releaseEvaluation`。
4. `stageTiming` 的攻擊補搜耗時、輪數、候選數及改善次數涵蓋同代所有嘗試。統計不完整時三項計數顯示 `null`。`comparisonMicros` 是求路結束後另計的 C++ 參照、Rust 模擬和比對時間。[開發紀錄](development.md) · [驗收流程](device-testing.md)
