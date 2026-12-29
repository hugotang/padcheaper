# PADCheaper 0.5.109-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。[目標版本](address-update-23.7.0.md)

## 核對 Rust 消珠模擬

啟用 `rust_shadow` 建置後，選出路徑並通過重播核對時，背景工作會將同一個預測放手盤交給 Rust 和 C++，按各個轉轉相位比較珠色、每波消除組和落珠後的位置。連撈的取色格獨立枚舉相位。C++ 負責選路、目標與放手安全判定。

在「設定」複製診斷，核對版本 `0.5.109-rust`。在「轉珠」預覽一盤後查看 `searchTrace.rustSimulation`。普通盤應見 `status=match`、`matchedPhases=1`。六色轉轉且有未鎖的轉轉珠時，普通搜尋應核對六個相位。判斷實際放手情況時另看 `releaseEvaluation`。[真機驗收](device-testing.md)

遇到 `mismatch` 時，保留該次診斷的 `predictedBoard`、`path`、`colorPhases` 和 `rustSimulation`。首處差異記在 `reason`、`sharedPhase`、`independentPhase` 及 `wave`。首組消除可解除不可消色的策略或缺少已核對的重播時，狀態為 `skipped`。

## 求路引導

普通多色及形狀補搜會在進度相同時考慮游標到修補位置的距離。總 Combo 補搜會估算盤面落定後各色剩餘的可用珠量，並對每個轉轉相位獨立計算。實際達標仍須重播確認。[開發紀錄](development.md)
