# PADCheaper 0.5.70-orbs

日服 PAD 23.6.1／107553、arm64、最低 iOS 15.0。[CI 211](https://github.com/hugotang/padcheaper/actions/runs/46226511015)、attempt 1 完整非 UI 範圍通過並交付，來源 `7a38f19db91bf6a131466bfbfd0a89d7ea4bc72c`。完成證據見 [開發紀錄](development.md)及 [驗證收據](../research/verification-0.5.70.json)，手機尚未驗證。

補上未通關推進中的多次升級 Skip，以及本場首次獲得 Monster 的演出與展示關閉。沿用「開始未通關推進」，沒有新開關；原有「按 Stage 自動選隊」與「推進時出售本場掉落」照既有設定使用。

升級時等待右上原生 Skip 完整顯示，再按原生區域；核對按下／放開及遊戲成功標記，5秒內未確認即停止，不重送。仍會處理升級總結。首次獲得只接受本場掉落的 instance／catalog／順序與入場識別，等一般或稀有演出就緒後確認，再於原生展示完全開啟時關閉；多隻新怪物分別只處理一次。額外獎勵、換珠外觀及未知子頁仍須手動處理。

手動輸入、停止、背景、身分或掉落資料變更均撤銷；保留單頁30秒及結算總計180秒期限。若開啟出售，展示後接回本場出售並核對成功記錄，再 Next；只有重新讀到 Clear 才計入完成並選下一關。詳見 [推進說明](stage-progression.md)與 [原生研究](../research/stage-result-animations-20261129.json)。

本次已通過完整原生／Stage／BattleSession／OrbSession、求解器、ASan/UBSan、iPhoneOS編譯與簽章。新增案例覆蓋 Skip 回報／不重送、一般與稀有演出、兩隻新怪物、來源／版面變更、停止／逾時，以及 Skip→首次獲得→出售→Next→Clear→下一關。沒有 overlay 版面變更，採 ui_tests=none；瀏覽器與 GUI 略過，不列為通過。CI仍只手動觸發。

完整退出 PAD，替換新版 dylib，依既有 LiveContainer 流程重新簽署，重開確認0.5.70-orbs。從原本 Stage 清單開始，手機驗證上述連續流程與手動停止。使用者影片與0.5.69診斷建立了待處理的動畫頁，沒有驗證新版展示關閉或出售成功；模擬記憶體測試不代表手機計時、技能、傷害或通關。
