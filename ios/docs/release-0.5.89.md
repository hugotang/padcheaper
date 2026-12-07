# PADCheaper 0.5.89-orbs

2026-12-07 編譯測試通過並交付。[CI #267](https://github.com/hugotang/padcheaper/actions/runs/47790729643) 第 1 次執行，二進位來源 `6b6cc2eaedbe7e91f0453606cbf7d3ff68775e70`。[驗證收據](../research/verification-0.5.89.json)

- 修正 4P Auto 接受盤面任務後，尚未送出首次觸控就遇到敵方動畫而停止：同場、同回合、同席位及輸入來源可確認時，被動等待 phase8／10／11／0；回到有效窗口後廢棄舊路徑並重新讀盤求路。
- 首盤沿用進場起 45 秒期限，後續盤面自提交起最多 45 秒，等待不續期。已開始的手勢不重播；停止、換場、換席、輸入／來源變動或未知阻擋仍撤銷操作。
- 選員計入固定隊長主攻色與有效覺醒，對破壞主攻色的轉珠／洗版扣分，降低手動技能的收益；只有現行補救能處理且隊長有珠色條件才計入 Auto 轉色價值。HOLD 比較綜合新增收益，重複轉色收益遞減。ネレ的純 Combo 條件不因此自動開技。
- schema7 分開保存提交、動畫等待、重新讀盤、首次觸控、原生確認持珠及放手，保留最近八盤摘要；停止後凍結，後續手動轉珠不會覆蓋本場證據。
- 巴マミ × なぎさ六份模板保留原樣。沒有新增技能種類、配對重開、計時器／封包修改或換隊權限。

[4P 使用與限制](four-player-auto.md) · [原生研究與記錄](../research/four-player-handoff-20261207.json)

Windows 九組資料／模型、可攜 solver 與三批記錄選員案例通過；macOS 完整非 UI／4P native／Session／solver、ASan／UBSan、iPhoneOS arm64 編譯及嚴格簽章通過。`ui_tests=full` 的瀏覽器及 scene／legacy 首次啟動／重開四輪通過；真實 owner／puzzle 控制器交接及首次出手前等待案例已執行。`deviceVerified=false`：真機首盤自動觸控、動畫恢復、選員效果、停止與整場結算仍待驗。0.5.88 的手動「轉一次」不作為 Auto 成功證據。
