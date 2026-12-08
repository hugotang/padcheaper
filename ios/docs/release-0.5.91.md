# PADCheaper 0.5.91-orbs

2026-12-08 編譯測試通過並交付。[CI #272](https://github.com/hugotang/padcheaper/actions/runs/47985709225) 第 1 次，二進位來源 `48c0caa754f31e63e996332910d0258243f5d92f`。[驗證收據](../research/verification-0.5.91.json)

- 修正 4P 無武裝固定隊員初始技能選擇 `0` 被誤拒；`0/-1` 仍須通過本體技／CD、原生可用性與來源零重讀，不改寫選擇值。
- schema9 保存具體開技拒絕原因、selection／state／charge／CD、原生可用性是否呼叫及結果、選定來源與是否送出 start，並保留於盤面歷程。舊 log 缺少這些欄位，不能斷言每次未開技都是選擇值造成。
- 補上上一盤歸檔後、下一盤仍等隊員資料時的原生復活接續；保留完成數及新盤來源，繼續核對復活序號、原生扣 30 秒、名單／輸入與新盤。停止後不恢復。
- 同盤尚未出手且隊長 Combo 求路失敗後，容許一次保守容量嚴格改善、隊長層級不降且實消要求不增加的普通轉色；精確回報後讀實盤重新求路。相同／較差容量、損失必要色、未知效果、純 Combo 或低時間不可因此開技。
- 每盤一次技能嘗試，不連續洗盤；保留既有單場、停止及結算界線。巴マミ × なぎさ六份模板保持原樣。

[4P 使用與限制](four-player-auto.md) · [本批研究](../research/four-player-recovery-fixes-20261208.json)

Windows 九組資料／模型、可攜 solver 及 4P policy 通過；macOS 完整 native／Session／真實交接／solver、ASan／UBSan、iPhoneOS arm64 編譯與嚴格簽章通過，完整瀏覽器和 scene／legacy 首次啟動／重開四輪 UI 通過。初始選擇、拒絕原因保留、同盤容量正負例、實盤回報與兩盤間復活／停止／輸入／名單變更案例已執行。`deviceVerified=false`：初次技能原生回報、實盤重新求路、兩盤間復活、停止後不接續與手機同步仍待驗。
