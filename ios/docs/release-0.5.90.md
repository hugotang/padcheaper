# PADCheaper 0.5.90-orbs

2026-12-08 編譯測試通過並交付。[CI #269](https://github.com/hugotang/padcheaper/actions/runs/47814928184) 第 1 次，二進位來源 `e9629f30a5e128d32fb284ce87883c7812d201aa`。[驗證收據](../research/verification-0.5.90.json)

- 4P 隊長完整／攻擊條件納入 Combo 門檻、有效加算與減算；可使用已完整解析的轉色＋加 Combo 複合技。type160 覆蓋既有加算，純加 Combo、隊長及額外角色技能仍不自動使用。
- 珠數足夠先正常求路；首次觸控前若完整／攻擊 Combo 未達標，可交回本場流程檢查一次補救。沒有合適技能時沿用剩餘搜尋預算與原盤等待期限；收到精確技能回報並確認實際加算後，才以新盤重新規劃。
- 同場原生敗北／復活會改變時計起點。新增復活階段、計數加一、暫停時計及原生扣 30 秒的核對；20 秒內回到有效盤面且隊長／隊員／輸入來源一致，才重新求路。停止後不恢復，也不按復活或修改時計。
- schema8 保存逐員技能可用性、盤面 Combo 容量、補救理由、復活歷程及同場比對。選員的複合技評分與實際可用效果一致，開關說明同步更新。
- 保留巴マミ × なぎさ六份模板。0.5.89 已有完整 15 盤 Auto 結算紀錄；該成功場沒有技能使用紀錄，不能作為本版技能及復活驗收。

[4P 使用與限制](four-player-auto.md) · [本批研究](../research/four-player-combo-revival-20261207.json)

Windows 九組資料／模型、可攜 solver 與選員／Combo 補救 policy 通過；macOS 完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章通過。完整瀏覽器及 scene／legacy 首次啟動／重開四輪 UI 通過；技能補救／無技備案／停止撤銷、復活接續及 15 盤結算案例已執行，包含真實控制器交接。`deviceVerified=false`：隊員複合技原生回報、復活後新路徑、停止後不接續及手機同步仍待驗。
