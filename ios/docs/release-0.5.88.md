# PADCheaper 0.5.88-orbs

2026-12-07 編譯測試通過並交付。[CI #265](https://github.com/hugotang/padcheaper/actions/runs/47770168903) 第 1 次執行，二進位來源 `2185f47123692dbce6fd7703c5772bc7b140c60a`。[驗證收據](../research/verification-0.5.88.json)

- 四名隊員選滿後按原生 OK 及本流程的確認視窗，再接 host 開始。三批候選提高多色覆蓋、通用 Combo 覺醒與相容轉色技的評分。
- 新增預設開啟的「4P 本場 Auto 缺色先用合適轉色技」：只在明確啟動的這一場，檢查四名隊員的就緒本體轉色，每盤最多嘗試一次。完全解析且預測能改善缺珠才使用，確認精確原生回報後重讀真實盤面。
- 新增預設開啟的「4P 條件不足時改求攻擊／高 Combo」：完整隊長條件 → 可達攻擊條件 → 首消 Combo 優先。各層共用本盤時限，下一盤重新評估完整條件。
- 手動智慧「轉一次」可使用備案但不開技；必要手動目標與總 Combo 下限保留，嚴格設定維持指定條件。
- 同場戰鬥交接對暫時窗口／隊員未就緒作有界等待；schema6 記錄戰鬥、技能來源與停止子項。0.5.87 的手動轉珠不計為 Auto 成功。

[4P 使用與限制](four-player-auto.md) · [原生研究與 log](../research/four-player-recovery-20261207.json)

Windows 資料／可攜測試、macOS 完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯及嚴格簽章均通過；`ui_tests=full` 的瀏覽器、scene／legacy 首次啟動／重開四輪與兩個新控制項驗證均通過。`deviceVerified=false`：真機 OK／選員、host／client 交接、轉色回報與停止、缺色備案及整場結算仍待驗。

附件 13 火／17 闇盤以原 800ms／48 步／斜轉設定，獨立 solver 找到首消 9 Combo、16 步、實測 91ms，另以獨立消除檢查核對。此回放未帶隊員輸出基準；不代表 Session、原生技能或真機 Auto 已驗收。完整路徑及範圍見驗證收據的 `recordedFourBoard`。
