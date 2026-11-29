# PADCheaper 0.5.72-orbs

日服 PAD 23.6.1／107553、arm64、最低 iOS 15.0。[CI 217](https://github.com/hugotang/padcheaper/actions/runs/46256035550)、attempt 1已通過完整非UI、sanitizer、iPhoneOS編譯及簽章並交付，來源`6b59c981ad0ce4501e7b1d70bc37babf2d6fcaa2`。瀏覽器及GUI因無介面變更而略過；手機尚未驗證。見 [驗證收據](../research/verification-0.5.72.json)及 [開發紀錄](development.md)。

內建Stage光 L配方更新為r3。只需一個實際Combo、且盤面沒有轉轉或荊棘時，找到符合完整目標及危險珠條件的光L路線便結束搜尋。有額外Combo吸收需求仍走原有搜尋；原生加Combo可降低實際需要的Combo數。這不要求恰好1Combo，也不保證全域最短、必殺或生存。只在光／心不可消時要求解除技能，其餘不可消顏色仍按原生限制處理。

推進結算的EXP等數字滾動會送出有界原生長按；首次取得的稀有蛋演出也可長按，完成後等原生延遲，再另點一次確認並關閉展示。一般蛋保留就緒點擊。每個計數子頁／每顆蛋只送一次，換頁、手動觸碰或停止取消；輸入還原故障時清除兩份私有觸控及前幀held標記，避免殘留事件傳到後續畫面。原有升級Skip、保留素材、可選出售、Next與新Clear核對均保留。

**已知限制：Stage5-2第5子關卡B4仍可能因解屬性吸收冷卻不足停止。** 0.5.71診斷顯示第2格在B2開38610，效果2回合、CD3，到B4充能僅2／3。該紀錄未保存吸收顏色，不能判定能否直接攻擊；本版沒有改此對策、補冷卻或自動蓄技。

完整退出PAD，替換dylib並依既有LiveContainer流程重新簽署，重開確認0.5.72-orbs。沿用「轉珠 → 推進」與「按Stage自動選隊」，不需重新匯入JSON或另開動畫設定；仍需自用助人及遊戲內選好的技能加速＋＋徽章。

手機重點驗火不可消時光L繼續、低難度路徑及額外Combo需求，接著驗EXP長按→多次升級Skip→連續蛋演出／確認／展示關閉→出售或Next→Clear／下一關，以及途中停止。模擬記憶體與Session測試不證明手機原生動畫、傷害、生存或通關。見 [推進說明](stage-progression.md)、[隊伍與限制](stage-teams.md)及 [來源研究](../research/stage-light-result-20261129.json)。
