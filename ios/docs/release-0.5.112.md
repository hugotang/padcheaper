# PADCheaper 0.5.112-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。啟動後在「設定」按「複製診斷」，確認版本為 `0.5.112-rust`。[目標版本](address-update-23.7.0.md)

## 必要技能冷卻時的耐久預檢

單人 Auto 在策略中啟用等候必要技能後，會先檢查不可消是否令減傷、進攻或回血條件無法達成。可選珠色及有效的整段潛覺解除仍交由求路驗證。若條件衝突，停止訊息會列出位置、圖鑑編號、充能、不可消珠色和剩餘回合。

以小櫻 #14512 充能 3／4、光暗不可消 4 回合且減傷必須消光的荊棘盤為例，預期 `requiredSkillWait.lastPlan.blocker=unmatchable-goal`、`searchTrace.status=planning-blocked`、`solverStarted=false`。

## 轉轉盤首消形狀

在「轉珠」選「讀盤並求路」。預覽完成後查看 `searchTrace.rustSimulation`，確認 `abiVersion=4`。一般六色盤有未鎖轉轉珠時，預期 `status=match`、`summarySource=rust`、`matchedPhases=6` 和 `usedPhases=6`。連撈另有取色格的獨立相位。跳過比對或任一相位有差異時，整盤採用 C++ 診斷，`usedPhases=0`。

`colorPhases.phases` 新增 `lGroups`、`crossGroups`、`rowGroups` 和 `squareGroups`，依火、水、木、光、暗、心排列。L 字和十字要求整組五顆，九宮格要求完整九顆。同一消除組包含多條完整橫列也只算一組。C++ 負責路徑、隊長條件及放手安全。

## 攻擊補搜

一般單人 Auto 在安全達標、回血足夠且優先條件已處理的轉轉盤，可略過明確低於現有攻擊基準的重評。該候選仍可繼續換珠。補搜仍以連續兩個有候選的方向均無改善作為提早停止條件。

`stageTiming.attackDirections` 逐輪列出目標、候選數、略過重評數、耗時及改善結果。`pastOneStallStop=true` 標出若首輪停滯就結束會省略的後續方向。比較同一盤的 `totalElapsedMS`、`releaseConfirmed` 和 `releaseEvaluation` 可核對實際耗時及放手品質。[開發紀錄](development.md) · [驗收流程](device-testing.md)
