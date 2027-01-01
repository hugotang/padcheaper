# PADCheaper 0.5.116-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。載入後在「設定」按「複製診斷」，確認版本為 `0.5.116-rust`。[目標版本](address-update-23.7.0.md)

## 單人用轉轉處理妨礙珠

普通單人預覽、轉一次及 Auto 會優先處理爆彈，再考慮猛毒、毒和邪魔。求路器可在同一個轉轉格交還最多兩顆妨礙珠。每次進格先取出符合目標的基本色，接著把妨礙珠換進轉轉。此時會暫停移動、繼續持珠，等原本那顆妨礙珠換成色表的第一色。六色轉轉的第一色是火。

若盤面只有一顆爆彈，普通消除無法湊成一組，求路器會直接嘗試交還爆彈。已有安全普通路徑時，會先比較首消、Combo、心珠回復及攻擊條件，再決定是否值得繞路。盤面有鎖珠或荊棘、正在執行固定攻略、特殊回復或多人操作時，這項交換會停用。

## 實機核對

- 同一 `generation` 下查看 `searchTrace.hazardFishingSelected` 和 `fishingExchanges`。每次 `leave` 是交還珠的類型，9 為爆彈、8 為猛毒、7 為毒、6 為邪魔。`takeColors` 是可取色遮罩。
- `cppVerifiedPhaseCount` 包含所有允許的取色組合和放手相位。`colorPhases` 和 Rust v5 的相位詳表以 `representativeTakes` 為代表。Rust 時間比對另見 `rustFishingTiming` 的 `status`、`waitFramesByTake` 和 `requiredFrames`。
- `executionHistory[].fishEntries` 記錄實際取色、出口及換色。逐次核對 `confirmed`、`exitConfirmed`、`convertedColor`，再核對 `status=released`、`releaseConfirmed=true`、`releaseEvaluation` 和下一盤的 HP。若因時間不足停止，可查看 `fishingTimeFailure`。重播器將中止後的放手標為「清理放手」。[開發紀錄](development.md) · [實機驗收](device-testing.md)
