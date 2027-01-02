# PADCheaper 0.5.118-rust 實驗版

適用日服 PAD 23.7.0（108626），iPhoneOS arm64，最低 iOS 15.0。在「設定」按「複製診斷」，確認載入版本為 `0.5.118-rust`。[目標版本](address-update-23.7.0.md)

## 自動按武裝無效回合補 L

在「轉珠與技能」→「策略選用」→「隊伍／關卡策略」選定一般單人策略，到「技能與回復」啟用「武裝無效時補 L」，確認策略已儲存，再按「開始連續轉珠」或快捷列的「自動」。已開啟這項設定的策略會直接套用新規則。

每組有效 L 可解 4 回合時，依剩餘回合決定首消目標。備案只適用於舊效果且已確認回合末會自然扣減 1 的情況。

| 剩餘回合 | 優先首消 | 可用備案 |
| --- | --- | --- |
| 4 | 1 組 L | 仍需 1 組 L |
| 5 | 2 組 L | 1 組 L 加自然扣減 1 |
| 6 | 2 組 L | 仍需 2 組 L |
| 9 | 3 組 L | 2 組 L 加自然扣減 1 |

可用同色或不同色的獨立 L，按各色有效回復量累計。新掛效果或扣減時機未知時，須靠 L 解完全部回合。盤面、轉轉色表和時間符合條件時，會嘗試撈珠補足 L。[武裝回復規則](assist-recovery.md)

一般策略會核對隊長條件並依 HP 安排回血。雙隊長、HP 和有效覺醒資料齊備時，可暫時簡化部分單組輸出消法。固定攻略按各步驟的 `board.assistRecoveryL` 決定是否補 L，保留該步驟的必要條件。限定單 L 的步驟只選合格單組。

## 核對實際結果

在「轉珠與技能」→「說明與診斷」按「複製診斷」。搜尋 `Orb lastAssistRecoverySuccess`，核對最近一次成功紀錄的 `wave`（從 0 起算）、`turn` 和 `generation`。其中 `assistRecovery` 的 `choice.predictedTurns` 是所選 L 的預計回復量，`targetLTurns` 是交給 L 處理的回合數，`naturalTickCredit` 是自然扣減。剩 5 回合且每組解 4 時，雙 L 應顯示 8、5、0，單 L 備案應顯示 4、4、1。

在同筆紀錄核對 `releaseConfirmed` 和 `releaseEvaluation`。下一個穩定回合讀到 `assistRecovery.observedTurns=0` 才會記錄 `assistRecovery.actualConfirmed=true` 並繼續。這次讀回可能包含自然扣減或其他原生效果，L 單獨的實際回復量仍未知。

若尚未確認解除，按 `generation` 查 `Orb executionHistory` 內的 `assistRecovery.reason`。尚在求路或缺少放手紀錄時，可查當盤的 `Assist recovery decision`（內部欄位 `assistRecoveryTrace`）。[原盤與驗證結果](development.md) · [驗證收據](../research/verification-0.5.118.json) · [裝置驗收](device-testing.md)
