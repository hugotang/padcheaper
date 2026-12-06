# PADCheaper 0.5.86-orbs

2026-12-06 編譯測試通過並交付。[CI #262](https://github.com/hugotang/padcheaper/actions/runs/47630798082) 第 1 次執行，二進位來源 `abcb04cc457fcad1dd4aa6c20f6c0871ff43a01a`。[驗證收據](../research/verification-0.5.86.json)

- 4P 使用初始候選及兩次原生換批。首批最多保留兩名、第二批累計最多三名，第三批比較剩餘組合補滿四名；HOLD 以獨立完整 catalog ID 重讀。
- 依固定隊長的屬性／覺醒提供者、Combo 與指定色形狀比較隊員；已解析的加 Combo、時間、供珠／洗版與屬性增傷技能作次要手動使用價值。本流程不自動開 4P 技能，也不保證未知候選中的最強隊伍。
- host 在原生就緒條件成立時按開始一次；client 等待倒數。換批及開始用原生自繪控制項、tracking 與成對觸控，資料或來源改變即停止，不重送。
- 修正換批後 state 1 已停穩卡片被拒絕，以及首盤逾時沿用最後選人時間的問題。首盤期限從首次觀察戰鬥 scene 起算，更新畫面不能續期。
- 首消 Combo 要求直接顯示首消數，避免首消 7、盤內合計 8 的提示看似矛盾。求路及目標驗收條件維持。

[4P 使用與限制](four-player-auto.md) · [去識別 log 及原生研究](../research/four-player-draft-20261206.json)

Windows 可攜／資料模型、macOS 完整非 UI／4P 原生／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章均通過；`ui_tests=none`，瀏覽器與模擬器 UI 刻意省略。`deviceVerified=false`：真機換批 HOLD、選人動畫、host 開始、完整一場同步與結算停止待驗。
