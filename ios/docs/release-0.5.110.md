# PADCheaper 0.5.110-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。[目標版本](address-update-23.7.0.md)

## 逐相位診斷

背景工作核對預測盤的每個相位。消除分組、落珠盤面、首波與全波消色及獨立直行全部符合 C++ 參照時，`colorPhases` 採用 Rust 摘要。遇到差異或首組消除可解除不可消色的策略，整盤沿用 C++ 診斷。求路、隊長條件、首消回血與放手安全由 C++ 判定。

## 真機核對

1. 在「設定」確認 `0.5.110-rust`，於「轉珠」選「讀盤並求路」。預覽完成後複製診斷，查看 `searchTrace.rustSimulation`。
2. 一般六色轉轉盤有未鎖轉轉珠時，預期 `status=match`、`summarySource=rust`、`matchedPhases=6`、`usedPhases=6`。連撈的取色格有獨立相位。普通盤只指定形狀時可見 `matchedPhases=1`、`usedPhases=0`。
3. 以 `generation` 核對 `executionHistory[].search.rustSimulation` 和 `spinnerHistory[].rustSimulation`。`comparisonMicros` 計入 C++ 參照與 Rust 比對，另於搜尋結束後量測。跳過比對時填 `null`。實際放手看 `releaseConfirmed` 與 `releaseEvaluation`。
4. 遇到 `mismatch` 時保留同代的 `path`、`predictedBoard`、`colorPhases` 和 `rustSimulation`。首處差異由 `reason`、`sharedPhase`、`independentPhase` 和 `wave` 定位。整盤回退時 `summarySource=cpp`、`usedPhases=0`。[開發紀錄](development.md) · [驗收流程](device-testing.md)
