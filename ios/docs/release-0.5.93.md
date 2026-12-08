# PADCheaper 0.5.93-orbs

2026-12-08 已授權編譯測試，驗證進行中。

- 本場 4P Auto 的必要條件含八顆以上、盤面珠數足夠且有有效橫排／3×3／12 連覺醒時，保留危險珠、隊長必要條件、額外傷害與低血量四心優先序，再比較隊員輸出及額外首消 Combo。一般隊長與純 Combo 備案維持既有政策。
- 長連珠的有效形狀在既有最多四個搜尋方向內優先，可用原有時間延伸已保留合法路線；維持原盤 deadline、步數與原生時計。3×3 須九顆獨立群，六顆橫排不可取代八連條件。
- 一般模式補記首消橫排、方形、長連與最大群，跨轉轉相位採保守值；逐盤保留本次偏好。
- 原生復活扣時歸零時，明確記錄「復活扣時後時間已耗盡」並停止。schema11 保留形狀政策與停止原因，不送出新盤或誤稱已觀察結算。

[4P 使用與限制](four-player-auto.md) · [三場來源與本批研究](../research/four-player-long-match-20261208.json)

預定驗證 Windows 資料／模型、可攜 solver 及 4P policy，macOS 完整 native／Session／真實交接／solver、ASan／UBSan、iPhoneOS arm64／簽章，以及完整瀏覽器和 scene／legacy 首次啟動／重開 UI。`deviceVerified=false`：實際形狀、必要 Combo、低 HP 四心取捨與復活耗時停止仍待手機驗收；形狀偏好不代表保證找到路線、最終傷害或原生 4P 得分。
