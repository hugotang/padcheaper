# 單人未通關推進

**0.5.73已編譯測試並交付：** [CI 219](https://github.com/hugotang/padcheaper/actions/runs/46266922646)完整非UI、iPhoneOS／簽章及Stage專項UI通過；見 [0.5.73收據](../research/verification-0.5.73.json)。 使用「按 Stage 自動選隊」途中停止後，可手動處理該層；在同一場下一層盤面穩定時，按浮動 Auto，或打開推進面板按「接續本場推進」。會核對原策略、隊員來源與已確認開場進度，保留原推進範圍及出售設定，通關後接回結算與下一關；不重播開場、不重新套隊。停止不會自行恢復，離開本場、修改設定或開場尚未確認則不能接回。此批另修正雙轉轉單一光L搜尋，以及特殊等級關卡首次入場的Lv.1驗證；本輪自動測試通過、手機待驗，未包含在下述0.5.72交付，見 [待驗證紀錄](development.md)與 [研究證據](../research/stage-resume-special-level-20261129.json)。

**0.5.72已編譯測試並交付：** [CI 217](https://github.com/hugotang/padcheaper/actions/runs/46256035550)完整非UI及iPhoneOS編譯／簽章通過，瀏覽器與GUI略過；見 [0.5.72收據](../research/verification-0.5.72.json)。 報酬經驗值等數字滾動自動長按加速，隨「開始推進」使用，不另增開關。僅已核對的計數子頁6／8／9／10，每次最多1.25秒／90幀，同子頁只送一次；換頁、手動觸碰或Stop取消，之後仍走原有升級Skip、首次取得、出售／Next及Clear核對。內建光L r3也加入滿足目標即結束搜尋與光／心不可消限定解除。本輪自動測試已通過，手機尚未驗證，0.5.71交付物不包含；見 [開發紀錄](development.md)與 [來源證據](../research/stage-light-result-20261129.json)。

同批新增首次獲得的稀有蛋演出長按：每顆本場掉落最多一次、4秒／240幀，原生演出完成後另行點擊確認，再關閉怪物展示；普通蛋沿用原本就緒點擊。切到下一顆、詳細頁、出售或Next時取消舊長按；Stop或輸入還原失敗也會清除私有觸控的前幀紀錄，避免後續畫面收到殘留事件。本輪原生與Session回歸已通過，仍待手機驗證。

**前版0.5.71-orbs：** [CI 216](https://github.com/hugotang/padcheaper/actions/runs/46241968731)完整非UI、iPhoneOS、瀏覽器及四輪GUI通過，見 [0.5.71收據](../research/verification-0.5.71.json)。 新增浮動「轉珠 → 推進」快捷面板，開始／停止固定在底部，集中兩個開關、即時範圍與缺少設定提示；舊入口開同一面板。包含內建 r2 延遲抗性及保留進化素材／可堆疊怪物。已交付0.5.70不包含；詳見 [版本說明](release-0.5.71.md)及 [開發紀錄](development.md)。

**前版0.5.70-orbs：** [CI 211](https://github.com/hugotang/padcheaper/actions/runs/46226511015)完整非 UI、sanitizer、iPhoneOS編譯／簽章通過；本次瀏覽器與GUI略過，見 [0.5.70收據](../research/verification-0.5.70.json)。 已按0.5.69手機影片補上多次升級的右上Skip與本場首次獲得Monster演出／展示頁。這些處理沿用「開始未通關推進」，無須新增開關；詳見 [動畫研究與待驗](../research/stage-result-animations-20261129.json)。這批修正需0.5.70引擎；手機完整流程仍待驗證。

**前版0.5.69-orbs：** [CI 210](https://github.com/hugotang/padcheaper/actions/runs/46219758073)完整非UI、sanitizer、iPhoneOS、瀏覽器及四輪GUI通過並交付，見 [0.5.69收據](../research/verification-0.5.69.json)。 2026-11-29 已加入「按 Stage 自動選隊」及「推進時出售本場掉落」兩個預設關閉的開關，詳見 [使用方式、隊伍配方與限制](stage-teams.md)。下列0.5.68紀錄保留為歷史證據；新開關需0.5.69引擎。

**前版0.5.68-orbs：** [CI 208](https://github.com/hugotang/padcheaper/actions/runs/46171767471)、attempt 1 完整非 UI 回歸及 iPhoneOS 編譯／簽章通過，完成證據見 [0.5.68 收據](../research/verification-0.5.68.json)。 0.5.67 真機已觀察到「挑戰 → 套隊 → Auto → Dungeon CLEAR」，隨後停在戰鬥內 TIPS「OK」。來源已補上這個原生確認，等待動畫後只點一次，再交回既有結算及 Clear 核對；見 [TIPS 研究與待驗](../research/stage-clear-tips-20261129.json)。此修正已隨 0.5.68 編譯測試並交付，沒有 UI 變更而略過網頁與 GUI；手機 TIPS 至下一關完整推進仍待驗證。

前版 **0.5.67-orbs** 已完成潛入確認原生挑戰點擊修正，[CI 206](https://github.com/hugotang/padcheaper/actions/runs/46165823115)、attempt 1 通過完整非 UI 回歸、iPhoneOS 編譯與簽章；本批沒有 UI 變更，網頁與 GUI 略過。完成證據見 [0.5.67 收據](../research/verification-0.5.67.json)，後續0.5.67真機回報已確認挑戰、套隊、Auto及CLEAR；TIPS之後的推進待本版驗證。

0.5.66-orbs 已完成 Stage 分類、總清單及套用隊伍修正，[CI 205](https://github.com/hugotang/padcheaper/actions/runs/46160535795)、attempt 1 通過原生／Session／Stage／套隊、sanitizer、iPhoneOS 編譯／簽章與 Stage 專項 UI，並已交付。編隊網頁及完整四輪 GUI 本次略過；手機仍待驗證。完成證據見 [0.5.66 收據](../research/verification-0.5.66.json)。舊版 0.5.65 只支援普通／技術子關卡及原生隊伍，需更換新版引擎。

2026-11-29 真機回報已從總清單到達潛入確認，尚未按下挑戰。來源另已修正普通挑戰按鈕物件不存在的錯誤假設，改用遊戲原生繪製的點擊區域，詳見 [入場證據](../research/stage-entry-20261129.json)。**此後續修正已隨 0.5.67-orbs 編譯測試及交付；本批未改 UI，網頁與 GUI 略過。套隊、Auto 與通關尚未由這份 log 驗證。**

## 使用範圍與開始方式

可從兩種遊戲原生清單開始：

- **地下城總清單**：例如標題「ステージダンジョン」、一列是「巨人の塔」的畫面。依左側 ALL／Stage 篩選選第一個可進入且有未 Clear 子關卡的地下城，進入子關卡清單，完成後回同一分類選下一個。ALL 涵蓋目前分類的全部可選列；選特定 Stage 只處理該篩選。
- **子關卡清單**：點進一個地下城後，列出各關名稱與體力的畫面。直接從此頁開始，只處理這個地下城；全部 Clear 後結束。Stage category 12、普通 category 0 與技術 category 2 均納入來源。

先在遊戲內選好目前隊伍的自用助人。一般推進須儲存並選用適用的轉珠策略；若要按關卡配對，開啟「開始時自動配對」。要使用編隊頁的隊伍，先儲存並選中它，開啟「戰鬥隊員替換」與「入場自動套用隊伍」，且入口允許清單須包含目前分類。關閉自動套隊時使用遊戲原生隊伍。新增的「按 Stage 自動選隊」會在每次選關前選擇攻略隊伍與策略，仍需兩個套隊開關；光 L 隊須在遊戲選技能加速＋＋徽章。0.5.71起點浮動「轉珠 → 推進」，確認面板顯示的目前範圍後按底部「開始推進」，放開觸控後等待。缺少設定可直接前往對應設定，關閉後回推進；舊轉珠設定也開同一面板。0.5.70及以前仍由轉珠設定的「單人未通關推進」開始。

操作順序為：讀取原生樓層與 Clear → 選第一個可入場的未通關樓層 → 選目前隊伍的自用助人 → 按原生挑戰 → 核對實際戰鬥、隊伍與策略 → 啟動既有 Auto → 完成已確認可處理的結算頁 → 等待新的 Clear 記錄 → 下一樓層。

選關順序採用遊戲資料表的順序及當前可入場清單，不用樓層 ID 大小或畫面由上往下的顯示順序推測。總清單列可離開目前視窗範圍；會使用原生捲動後點選。原生結算已回總清單時直接核對；仍在已全部 Clear 的子關卡頁時才按一次原生「戻る」。不自行切換 ALL／Stage 或普通／技術分類。

一般套隊模式綁定開始時已儲存的完整配方，包含培養與武裝資料；Stage 自動選隊則在每個子關卡綁定暫用配方。每關都要求該次入場的套隊成功紀錄及新鮮隊員來源讀取。上一關套隊成功不能授權下一關；套用失敗、還原或來源被遊戲接管時停止。自動變身／開場仍由所選完整 plan 處理。徽章仍須在遊戲內選用。

策略的地城／樓層適用範圍在選關前確認，套隊時另比對已知的本體／武裝；實際隊伍與開場相容性在進入戰鬥後由既有策略解析器確認。固定攻略 plan 通常只涵蓋特定地下城，不會自動變成適用所有 Stage 的策略。實際隊伍／開場或套隊失敗可能已消耗本場體力，此時停止供手動處理。沒有適用策略時不會自行改用空白通用設定。

若入場時已有武裝無效，且策略已啟用武裝回復 L，會沿用一般 Auto 的專用讀取，確認武裝確實暫時無效、原武裝來源與隊員一致後再配對。資料缺失、來源不同或未啟用此政策仍停止，不會把缺少武裝直接當作隊伍相符。

## 結束與中斷

- 浮動「停止」取消整個推進，包括等待入場、求路、技能、結算與 Clear 更新。已被原生接受的入場或技能由遊戲完成，停止不會回復已消耗的體力。
- 子關卡起步在本地城全部 Clear 時完成；總清單起步在目前分類／篩選沒有可推進項目時完成。剩餘關卡未開放、體力不足、BOX 滿、缺少自用助人、策略或套隊不符、Auto 停止／死亡、未知視窗或逾時，均停止並顯示原因。
- 手動觸碰逐幀撤銷推進；切換帳號、隊伍、助人、設定，離開前景及登入 epoch 改變也會停止。停止後須再次明確按開始。
- 出售須明確開啟「推進時出售本場掉落」，只處理本場原生可出售的結算列；0.5.71起一律保留進化素材及可堆疊怪物。不自動補體力、接關、選任意好友、跨分類、進入協力／8 人或重新配對。原生額外確認或特殊獎勵頁尚未涵蓋時，由使用者處理。停止推進會取消導航及 Auto；Stage 暫用隊伍會撤銷，已送出而尚未套隊的該次入場也不改套保存隊伍。一般推進則保留獨立入場自動套隊設定。

開始按鈕本身的觸控最多等待 3 秒，且必須留在原清單；其他手動操作仍撤銷。一般轉場限時 60 秒，單場戰鬥限時 30 分鐘，結算總限時 180 秒、單頁 30 秒。每個選關、助人、入場、返回與結算頁只送一次點擊；原生沒有接受時不重送。捲動仍受同一轉場期限限制。

開始失敗的診斷保留實際選單／分類／場景、可操作與輸入條件。使用者已確認 0.5.65 的 `8a53a1b7` log 是從未 Clear 子關卡嘗試，不能由後來的總清單截圖判定操作錯頁。舊 log 的 `nativeMenu: 0` 是未保存失敗讀取的預設值；Stage 分類漏收是已確認的來源缺陷，但不能據此聲稱已唯一重現當次故障。

## 實作與證據

[PHStageSession](../src/PHStageSession.mm) 管理外層流程，[PHStageNative](../src/PHStageNative.mm) 只在主執行緒讀取原生資料，透過既有 drawFrame hook 提交按下／放開。每次提交前後重新核對帳號、場景、地城、隊伍、助人、體力、按鈕及結算入場識別；每個 native frame 結束即恢復原本輸入指標。恢復失敗會保留私有輸入記憶體、停止並隔離其他自動操作，繼續嘗試還原指標。

Clear 使用 [共用唯讀 reader](../src/PHClearRecord.h)，沿用原 BGM 選曲的有界 hash 讀法。資料不可讀、超界或循環不能當作未通關。有效體力呼叫原生 getter，包含目前折扣及首次零體力條件；先界定其活動鏈及時鐘記憶體，不以可能殘留的額外體力選項成本替代。

原生結算只對子階段 `16/20/21/24/33/40/85/88` 使用已分析的確認位置或按鈕；其中 rank-up 使用結果視窗的 `8193`，最終 Next 避開出售／再戰與掉落物圖示。未編譯來源另對計數子階段 `6/8/9/10` 使用有界長按，其餘動畫暫候，未知互動頁逾時停止。結算還要符合本次完整入場識別，回到清單後必須重新讀到該樓層 Clear 才計入完成。

0.5.70在升級子階段15／16／17／21／24看見完整顯示的Skip時，優先使用原生右上區域，綁定按下／放開與遊戲的Skip成功旗標。每場只提交一次，5秒未確認即停止；完成後仍處理升級總結。首次獲得演出則必須是本場drop index／instance／catalog、完整入場識別及return87相符的phase116／117；等待演出就緒後確認，並關閉已開啟的原生展示頁，再回結算。每隻怪物分別只處理一次。這些操作不修改Rank、首次獲得標記或物品資料。額外獎勵頁、非本場取得、短版面或變更的詳細頁仍停止供手動處理。

0.5.68 已編譯測試及交付的 TIPS 修正另涵蓋戰鬥 scene1／phase29／子階段14：只接受本場原生 TIPS 定義的 `9669` OK，沿用實際按鈕區域；同 ID 的其他獎勵／確認視窗不納入。等待動畫與戰鬥輸入清理，按下及放開均重新核對身分、視窗 serial及原生按下回報。單頁30秒、不重送，OK 本身不算 Clear。

日服 23.6.1／107553 的 [獨立 target](../targets/stage-23.6.1.json) 來源現含114個函式 guards；0.5.71已交付112個，本批新增2個輸入更新／按住時間函式，尚未編譯測試。總清單另核對 handler 的專用捲動視窗、分類、原生列與 ALL／Stage 篩選。循環／重複／失效列不當作空清單或 Clear。來源依據見 [原有研究](../research/stage-progression-20261128.json)、[總清單補充](../research/stage-progression-followup-20261128.json)、[挑戰入場補充](../research/stage-entry-20261129.json)、[TIPS 補充](../research/stage-clear-tips-20261129.json)、[素材保留研究](../research/stage-sale-preservation-20261129.json)及 [長按研究](../research/stage-light-result-20261129.json)。按鈕動畫、網路延遲與首次通關額外視窗仍需手機驗證，IDA 靜態分析及模擬記憶體不能證明這些流程已成功。

## 驗證狀態與手機待驗

出售與自動選隊已隨0.5.69編譯測試交付，見 [詳細狀態](stage-teams.md)。本次升級Skip與首次獲得修正已由[CI 211](https://github.com/hugotang/padcheaper/actions/runs/46226511015)通過原生／Session及既有完整非 UI 套件、sanitizer、iPhoneOS編譯／簽章，手機仍未驗證，見 [開發紀錄](development.md)。以下為已交付版本的歷史結果。

本版 [TIPS 原生案例](../tests/stage_clear_tips_native_fixtures.inc)及 [TIPS session 案例](../tests/stage_clear_tips_session_tests.inc)已由 [CI 208](https://github.com/hugotang/padcheaper/actions/runs/46171767471) 執行通過，完整非 UI 套件及 iPhoneOS 編譯／簽章亦通過。CI207 首輪因測試 phase 編碼未使用實際 key2 而失敗；修正 fixture 後重新完整驗證，原生一致性條件未放寬。本版沒有 UI 變更，網頁與 GUI 略過。手機仍須確認 TIPS OK 後的結算、Clear 更新及下一關，並驗手動停止不續點。

0.5.66 的 [總清單／套隊 session](../tests/stage_progression_followup_tests.inc)、[原生清單與直接 Stage 子關卡](../tests/stage_parent_native_fixtures.inc)、[真正套隊交易成功紀錄](../tests/battle_entry_receipt_tests.inc)及 Stage 專項 GUI 已由 [CI 205](https://github.com/hugotang/padcheaper/actions/runs/46160535795) 執行通過；完整原生／OrbSession 套件亦通過。新增 [挑戰實際版面案例](../tests/stage_entry_native_fixtures.inc)與 session 暫候／逾時案例已由 [CI 206](https://github.com/hugotang/padcheaper/actions/runs/46165823115) 執行通過，既有完整非 UI 套件亦通過。後續0.5.67手機回報已觀察到一次總清單、挑戰、套隊、Auto至CLEAR；跨兩個地城、每場套隊及變身開場、ALL／Stage 篩選、停止／返回與首次獎勵仍須驗證。

下列是 0.5.65 當時來源的歷史驗證範圍，不涵蓋本批修改：

- [外層 session 案例](../tests/stage_session_tests.mm)：非單調樓層 ID、反向清單、兩次獨立入場、延遲 Clear、全部 Clear 返回上層、漏過終局戰鬥 frame、失敗不重試、身份／設定改變、手動停止、時間倒退及恢復失敗。
- [原生記憶體案例](../tests/stage_native_tests.mm)：按鈕與捲動、體力折扣、無效活動鏈／Clear 鏈、助人、入場拒絕、結算入場識別改變、私有輸入指標租用／恢復／替換、函式 guard 不符。
- [真正 OrbSession 橋接案例](../tests/orb_stage_start_tests.inc)：指定策略、隊伍不符、重複開始、epoch／入場 hash／多人拒絕；武裝無效時的手選／自動配對、專用讀取失敗及錯誤來源拒絕。使用真正的策略解析與 Auto 綁定流程。
- [GUI probe](../tests/overlay_probe.m)：開始按鈕、捲動可達及命中、狀態與完成數、重複開始禁用、沿用全域 Stop；[打包連結案例](../tests/release_metadata_tests.py) 包含新 target。
- CI 204 已通過原有完整套件、以上新增案例、iPhoneOS 建置／簽章及四輪 GUI。手機仍至少需覆蓋普通／技術、首通零體力、rank-up、掉落物／Next 選項、兩關連續完成與全部 Clear 結束，再測缺體力／BOX／死亡／手動停止／背景中斷。
