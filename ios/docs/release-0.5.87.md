# PADCheaper 0.5.87-orbs

2026-12-07 編譯測試通過並交付。[CI #263](https://github.com/hugotang/padcheaper/actions/runs/47750537626) 第 1 次執行，二進位來源 `b46532b78736b13b40bded5a62154bc35f3e11cf`。[驗證收據](../research/verification-0.5.87.json)

- 修正 0.5.86 首次選員的隊長讀取：固定關卡隊長與額外技能角色是獨立來源，移除錯誤的相等比對，保留原生關卡、完整卡片 ID、技能及輸入重讀核對。
- 修正 4P 大廳沿用上一頁 category 時被誤拒。Auto Match 後續頁面仍要求正確 category、dispatch、視窗及輸入來源。
- 診斷 schema 5 保留上一個已接受流程的停止／完成記錄；再次按入口遭拒不再清掉原紀錄。新增讀取階段、候選與 HOLD 四格、停止時輸入狀態及本次實際讀到的隊長來源。
- 新增獨立額外技能角色、host/client 首次選員、真實戰鬥名單交接及拒絕重啟保留記錄的回歸案例。三批候選／兩次換批、依隊長與技能覺醒選人、host 開始及一場結算停止沿用既有流程。

[4P 使用與限制](four-player-auto.md) · [去識別 log 及原生研究](../research/four-player-stop-20261207.json)

Windows 可攜／資料模型、macOS 完整非 UI／4P 原生／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章均通過；`ui_tests=none`，沒有面板控制項或佈局改動，瀏覽器與模擬器 UI 刻意省略。`deviceVerified=false`：真機首次選員、三批 HOLD／換批、host 開始、戰鬥同步及結算停止仍待驗。舊 schema4 沒有讀取子項，來源錯誤已確認，但不能排除同次失敗還有其他原因。
