# 0.5.83-orbs：修正 4P Auto Match 入口

適用於日服 PAD 23.6.1／107553、iPhoneOS arm64、iOS 15.0 以上。2026-12-05 編譯測試通過並交付。[CI #256](https://github.com/hugotang/padcheaper/actions/runs/47518632241) 第 1 次執行，二進位來源 `ff2051412a7423b974e378a2abb4875669ae6c26`。後續完成文件提交與建置來源分開記錄。[完整收據](../research/verification-0.5.83.json) · [開發紀錄](development.md)

- 修正 0.5.82「4P 配對打一場」誤按 Room Match。原生大廳 `260/16` 改按 Auto Match `9627`，核對後續 `267/23`，配對及選人續用模式 `23`，拒絕 Room Match `266`。入口、原生 dispatch table、目的頁及模式必須一致。[原生證據](../research/four-player-auto-route-20261205.json)
- 診斷保留嘗試按鈕、來源及觀察到的頁碼／模式，讀取失敗仍保留部分觀察值。新增相鄰 Auto／Room 按鈕幾何、錯誤 tracking、缺少按鈕、錯誤目的頁／模式與隊列交接案例。
- 在遊戲「4人でガチ【対戦】」大廳或「オートマッチ」概覽頁開啟轉珠面板，按「4P 配對打一場」。目標仍是配對、選四名隊員、等待原生倒數、本機逐盤轉珠及本場結束停止；不重配、重抽、補體或使用 4P 技能／撈珠。[操作流程](four-player-auto.md)

完整非 UI、4P 與既有原生／Session、Profiles／規劃／solver、ASan／UBSan、iPhoneOS arm64 建置與嚴格簽章檢查通過。本批沒有介面控制項或佈局修改，CI 選擇 `ui_tests=none`。省略 UI 不代表通過 UI；0.5.82 的成功收據不驗證本次修正。

更新時使用本版 `PADCheaper.dylib` 替換舊版，關閉並重新啟動遊戲；LiveContainer 依既有流程重新簽署。確認診斷顯示 0.5.83-orbs，再回到大廳明確啟動一次。[安裝說明](../README.md)

`deviceVerified=false`。真機仍須確認正確進入 Auto Match、配對等待、四次選人、倒數、逐盤同步及結算停止；CI 與套件核對不等同手機上的完整一場驗收。
