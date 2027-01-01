# PADCheaper 0.5.117-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。在「設定」按「複製診斷」，確認載入版本為 `0.5.117-rust`。[目標版本](address-update-23.7.0.md)

## 測試連續覺醒無效

1. 在「轉珠與技能」選好單人策略。確認「技能與回復」已有能解除覺醒無效的規則，位置、技能來源和觸發條件與隊伍相符。若要連續兩回合開同一招，將間隔設為 1，關閉「本場一次」，並核對同組規則的間隔。
2. 在開始 Auto 或 Stage 推進前，開啟「技能與回復」內的「單人技能忽略 CD（除錯）」。技能卡摘要會顯示「忽略 CD」。開關預設關閉，僅本次啟動有效，切換策略時沿用。要結束測試，可先停止 Auto 再關閉開關。
3. 在單人關卡啟動 Auto。例如小櫻 #14512 的本體技 67884 需要 4 回合充能，若兩次覺醒無效發生時只有 1／4 和 3／4，可逐回合確認是否選對技能、解除狀態，以及下一回合的實際充能。

## 技能選擇與診斷

- 一般規則、全新開場、固定攻略及 Stage 綁定的單人戰鬥可提前開技。充能不足時，自動、本體及本體優先均補到本體 CD。提前使用武裝技須明確指定武裝。技能封印、隊員綁定、珠數、使用次數和規則間隔仍由原本條件判斷。
- 手動變身後接續開場會依原生 CD 略過未就緒步驟，開場完成後的一般規則再套用開關。手動「轉一次」、3 人含單人續玩、4 人及 8 人均排除。
- 在 `skillUseHistory[].nativeDecision.cooldownDebug` 核對 `originalCharge`、`targetCharge`、`restored`、`skill` 與 `nativeStartCalled`。暫充只供原生判定，啟動前會還原並核對原充能和副本。再比對同筆紀錄的 `before` 與 `after`，確認狀態變化。
- 若停在必要技能，查看 `requiredSkillStop.nativeDecision`。開場和固定攻略可另查 `opening.lastCooldownDebug` 和 `fixedPlanProgress.lastCooldownDebug`。啟動結果或還原狀態不明時，會攔截同回合重送。[開發紀錄](development.md) · [實機驗收](device-testing.md)
