# PADCheaper 0.5.114-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。載入後在「設定」按「複製診斷」，確認版本為 `0.5.114-rust`。[目標版本](address-update-23.7.0.md)

## 單人轉轉自動補色

一般單人 Auto 和綁定當回合的智慧轉一次會合併隊長、配方、低血心珠、武裝回復 L 和可確認的 Combo 條件，再按當前轉轉色表和盤面缺額挑選火、水、木、光、闇、心。可在同一路徑連續取不同色。低血要求心四而固定只有兩心時，會連同攻擊條件一起找能補兩心的走法。

單次取色可以停在轉轉格。連續取色每次都要進出，起手握住的珠子會一直留在手上。求路器先預留首步扣時、等色、移動、穩定及放手時間，再比較各種可交還的珠子。需要獨立直行和另一色四連時，會一起搜尋兩種形狀的位置。

同一路徑使用一個轉轉入口，最多取六次。其他轉轉按原本的相對色序核對。搜尋會在設定的時限及候選數內進行。若原配方未達標，Auto 可依已確認的隊長條件重新求路，每一輪都要保留已觸發的低血條件。智慧轉一次也會保留手動指定的必要目標。

## 核對取色與放手

- 在 `searchTrace.turnObjectives.recoveryInventory` 查看保底心珠、完整目標所需珠數與缺額。`teamTurnFallback` 會列出前一輪的缺色、取色選項、可用幀與步數上限。
- 按同一 `generation` 比對 `searchTrace.fishingExchanges` 與 `executionHistory[].fishEntries`，檢查每次取色和交還。單次取色另見 `fishCell`、`fishColor`。
- 完成整條路徑時，核對 `status=released`、`confirmedSteps`、`releaseConfirmed` 和 `releaseEvaluation`，再看下次穩定讀盤的 HP 及武裝回復。

## Rust 起盤庫存

`searchTrace.rustInventory` 使用獨立的 ABI v1，逐色比對起盤珠數範圍、固定形狀、組數與最低總需求。整盤相符會顯示 `status=match` 及 `summarySource=rust`。若有差異，整盤採用 C++ 摘要，並記錄 `reason` 和 `mismatchColor`。放手後的逐相位預測使用 `rustSimulation` v5，選路與放手檢查由 C++ 負責。[開發紀錄](development.md) · [實機驗收](device-testing.md)
