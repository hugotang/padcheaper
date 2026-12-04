static void PHProbeStageTarget(UIWindow *window, UIView *view) {
    [window layoutIfNeeded];
    CGRect rect=[view convertRect:view.bounds toView:window];
    UIView *hit=[window hitTest:CGPointMake(CGRectGetMidX(rect),CGRectGetMidY(rect)) withEvent:nil];
    BOOL isSwitch=[view isKindOfClass:UISwitch.class];
    CGSize intrinsic=view.intrinsicContentSize;
    CGRect row=[view.superview convertRect:view.superview.bounds toView:window];
    CGRect alignment=[view.superview convertRect:[view alignmentRectForFrame:view.frame] toView:window];
    // Coordinate conversion can turn an exact 44pt height into
    // 43.99999999999997pt. Ignore rounding noise, not sub-point shortfalls.
    const CGFloat sizeEpsilon=1e-6;
    BOOL sizeOK=CGRectGetWidth(rect)+sizeEpsilon>=44 && CGRectGetHeight(rect)+sizeEpsilon>=44;
    if (isSwitch) {
        // UISwitch uses the current SDK's native size (28pt high on iOS 26).
        // Its containing row still reserves a full 44pt control interval.
        // UIKit may draw the switch outside its Auto Layout alignment rect
        // (63pt frame versus 61pt intrinsic width on iOS26). Check alignment
        // against the row; the actual frame must still be visible/unclipped.
        sizeOK=intrinsic.width>0 && intrinsic.height>0 && CGRectGetWidth(rect)+sizeEpsilon>=44 &&
            CGRectGetWidth(rect)+0.5>=intrinsic.width && CGRectGetHeight(rect)+0.5>=intrinsic.height &&
            CGRectGetHeight(row)+sizeEpsilon>=44 && CGRectContainsRect(row,alignment) && CGRectContainsRect(window.bounds,row);
    }
    BOOL unclipped=YES;
    for (UIView *parent=view.superview; parent && parent!=window; parent=parent.superview)
        if (parent.clipsToBounds && !CGRectContainsRect([parent convertRect:parent.bounds toView:window],rect)) unclipped=NO;
    BOOL ownsHit=hit && (hit==view || [hit isDescendantOfView:view]);
    if (!PHProbeStageHits) PHProbeStageHits=[NSMutableArray array];
    [PHProbeStageHits addObject:@{@"control":view.accessibilityIdentifier ?: @"missing",@"frame":NSStringFromCGRect(rect),
        @"intrinsic":NSStringFromCGSize(intrinsic),@"row":NSStringFromCGRect(row),@"sizeOK":@(sizeOK),
        @"alignment":NSStringFromCGRect(alignment),@"alignmentInsets":NSStringFromUIEdgeInsets(view.alignmentRectInsets),
        @"unclipped":@(unclipped),@"hit":hit.accessibilityIdentifier ?: NSStringFromClass(hit.class) ?: @"nil",
        @"ownsHit":@(ownsHit)}];
    PHProbeCheck(view && !view.hidden && CGRectContainsRect(window.bounds,rect) &&
        sizeOK && unclipped && ownsHit,
        [NSString stringWithFormat:@"Stage target %@ stays fully visible and hittable",view.accessibilityIdentifier]);
}

static void PHProbeStageControls(UIWindow *guest, UIWindow *overlay, UIWindow *window,
    PHStageController *controller, NSMutableDictionary *fixture, NSMutableArray *actions, BOOL *allowSave) {
    UIButton *start=(UIButton *)PHProbeFind(window,@"padcheaper.orbsStageStart");
    UILabel *status=(UILabel *)PHProbeFind(window,@"padcheaper.orbsStageStatus");
    UISwitch *sale=(UISwitch *)PHProbeFind(window,@"padcheaper.orbsStageSellDrops");
    UISwitch *team=(UISwitch *)PHProbeFind(window,@"padcheaper.orbsStageAutoTeams");
    UIScrollView *scroll=PHProbeScrollParent(sale);
    PHProbeCheck(guest.isKeyWindow && !window.isKeyWindow && start.enabled && !PHProbeScrollParent(start) &&
        [status.text containsString:@"完成 2 子關卡／1 地下城"] && [status.text containsString:@"測試套用隊伍"],
        @"Direct Stage panel keeps Start pinned, retained completion explicit and guest focus intact");
    PHProbeStageTarget(window,start);
    PHProbeCheck(!PHProbeFind(window,@"padcheaper.stageHelpText"),@"Long guide starts collapsed");
    PHProbeRender(guest,window,@"stage-quick-panel");
    [actions removeAllObjects]; [start sendActionsForControlEvents:UIControlEventTouchUpInside];
    UILabel *refusal=(UILabel *)PHProbeFind(window,@"padcheaper.stageStartNotice");
    PHProbeCheck([actions isEqual:@[@"orbsStageStart"]] && [overlay.rootViewController valueForKey:@"stageWindow"]==window &&
        !refusal.hidden && [refusal.text containsString:@"等待 Clear 更新"],@"Refused Start stays open with a visible native reason");
    for (UISwitch *toggle in @[team,sale]) {
        [scroll scrollRectToVisible:[toggle convertRect:toggle.bounds toView:scroll] animated:NO];
        [window layoutIfNeeded]; PHProbeStageTarget(window,toggle); PHProbeStageTarget(window,start);
        PHProbeCheck(toggle.enabled && !toggle.on,@"Stage options default off");
        toggle.on=YES; [toggle sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck(toggle.on,@"Option adopts the persisted snapshot before showing enabled");
    }
    PHProbeCheck([fixture[@"stageSellDrops"] boolValue] && [fixture[@"stageAutoTeams"] boolValue],
        @"Team and sale choices persist independently");
    *allowSave=NO;
    sale.on=NO; [sale sendActionsForControlEvents:UIControlEventValueChanged];
    team.on=NO; [team sendActionsForControlEvents:UIControlEventValueChanged];
    [controller refresh];
    PHProbeCheck(team.on && sale.on && !PHProbeFind(window,@"padcheaper.orbsStageSaleNotice").hidden &&
        !PHProbeFind(window,@"padcheaper.orbsStageTeamNotice").hidden,@"Save refusals revert both switches and survive periodic refresh");
    *allowSave=YES;
    NSDictionary *preview=fixture[@"stagePreview"];
    fixture[@"stagePreview"]=@{@"canStart":@NO,@"scope":@"尚未確認目前遊戲清單",@"message":@"正在切換畫面"};
    [actions removeAllObjects]; [start sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck(!actions.count && !start.enabled,@"A stale enabled Start rereads the live preview before dispatch");
    fixture[@"stagePreview"]=@{@"canStart":@YES,@"resume":@YES,@"scope":@"Stage 總清單 · ALL",
        @"message":@"可從目前樓層接續；保留開場進度及原推進範圍"};
    NSDictionary *priorStage=fixture[@"stageProgression"];
    fixture[@"stageProgression"]=@{@"active":@NO,@"phase":@"stopped",@"message":@"等待盤面穩定",@"lastStopReason":@"B6 · 屬性吸收 · 充能 2／CD 3"};
    [controller refresh]; [window layoutIfNeeded];
    PHProbeCheck(!status.hidden && [status.text containsString:@"B6 · 屬性吸收 · 充能 2／CD 3"],
        @"Stage panel shows the original stop alongside the current resume readiness");
    PHProbeCheck(start.enabled && [start.titleLabel.text isEqual:@"接續本場推進"],
        @"Stopped Stage offers an explicit resume label on the existing pinned button");
    PHProbeStageTarget(window,start);
    [actions removeAllObjects]; [start sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck([actions isEqual:@[@"orbsStageStart"]],@"Resume dispatches through the same fresh Stage start gate");
    fixture[@"stageProgression"]=priorStage; fixture[@"stagePreview"]=preview; [controller refresh]; [window layoutIfNeeded];
    PHProbeCheck([start.titleLabel.text isEqual:@"開始推進"],@"Leaving resume scope restores the ordinary start label");
    {
        PHOverlayAction original=[controller valueForKey:@"action"];
        NSDictionary *context=@{@"dungeon":@700,@"order":@[@7,@3,@9]}, *otherContext=@{@"dungeon":@701,@"order":@[@7,@3,@9]};
        NSArray *choices=@[@{@"floor":@7,@"title":@"第 1 關（#7）· 已 Clear",@"enabled":@NO},
            @{@"floor":@3,@"title":@"第 2 關（#3）· 體力 10",@"enabled":@YES},
            @{@"floor":@9,@"title":@"第 3 關（#9）· 未開放",@"enabled":@NO}];
        __block NSDictionary *currentContext=context;
        NSMutableArray *requests=[NSMutableArray array];
        [controller setValue:[^(NSString *action,id value) {
            if ([action isEqual:@"orbsStageInspect"]) {
                BOOL valid=value && [value[@"context"] isEqual:currentContext] && [value[@"floor"] isEqual:@3];
                fixture[@"stagePreview"]=@{@"canStart":@(valid),@"scope":@"Special · 僅本地下城",
                    @"floorContext":currentContext,@"floorChoices":choices,@"message":valid ? @"從所選關卡開始" : @"請重新選擇相符的關卡"};
                return;
            }
            if ([action isEqual:@"orbsStageStart"]) [requests addObject:value ?: NSNull.null];
            original(action,value);
        } copy] forKey:@"action"];
        [scroll setContentOffset:CGPointZero animated:NO]; [controller refresh]; [window layoutIfNeeded];
        UIButton *floor=(UIButton *)PHProbeFind(window,@"padcheaper.stageFloorSelect");
        PHProbeCheck(!floor.hidden && floor.enabled && !start.enabled && floor.menu.children.count==4,
            @"Special floor choice remains available when the first row does not match the strategy");
        PHProbeStageTarget(window,floor);
        NSArray<UIAction *> *items=(NSArray<UIAction *> *)floor.menu.children;
        PHProbeCheck((items[1].attributes & UIMenuElementAttributesDisabled) && !(items[2].attributes & UIMenuElementAttributesDisabled) &&
            (items[3].attributes & UIMenuElementAttributesDisabled),@"Clear and locked floors are disabled independently of the chosen row");
        UIButton *choose=[UIButton buttonWithType:UIButtonTypeSystem];
        [choose addAction:items[2] forControlEvents:UIControlEventTouchUpInside];
        [choose sendActionsForControlEvents:UIControlEventTouchUpInside]; [window layoutIfNeeded];
        PHProbeCheck(start.enabled && [floor.configuration.title containsString:@"#3"] &&
            ((UIAction *)floor.menu.children[2]).state==UIMenuElementStateOn,@"Selecting a subfloor updates its title and fresh start readiness");
        // Disabled Start deliberately rejects hit testing until a valid row
        // is chosen; verify its pinned touch target after it becomes enabled.
        PHProbeStageTarget(window,start);
        PHProbeRender(guest,window,@"stage-special-selected-floor");
        [actions removeAllObjects]; [start sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck([actions isEqual:@[@"orbsStageStart"]] && requests.count==1 &&
            [requests[0][@"context"] isEqual:context] && [requests[0][@"floor"] isEqual:@3],
            @"Start passes the exact chosen floor and observed list context");
        currentContext=otherContext; [actions removeAllObjects];
        [choose sendActionsForControlEvents:UIControlEventTouchUpInside];
        [start sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck(!start.enabled && !actions.count && requests.count==1 && [floor.configuration.title containsString:@"重新選擇"],
            @"A retained menu choice from another dungeon cannot turn into a fresh start");
        UIButton *automatic=[UIButton buttonWithType:UIButtonTypeSystem];
        [automatic addAction:(UIAction *)floor.menu.children[0] forControlEvents:UIControlEventTouchUpInside];
        [automatic sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck(![controller valueForKey:@"floorSelection"],@"Automatic selection explicitly clears the expired choice");
        [controller setValue:original forKey:@"action"]; fixture[@"stagePreview"]=preview; [controller refresh];
        PHProbeCheck(floor.hidden,@"Other categories keep the existing automatic start without a Special selector");
    }
    {
        PHOverlayAction original=[controller valueForKey:@"action"];
        NSDictionary *context=@{@"dungeon":@700,@"order":@[@7,@3]};
        NSMutableArray *requests=[NSMutableArray array];
        [controller setValue:[^(NSString *action,id value) {
            if ([action isEqual:@"orbsStageInspect"]) {
                BOOL repeat=[value[@"mode"] isEqual:@"repeat"];
                BOOL valid=repeat && [value[@"context"] isEqual:context] && [value[@"floor"] isEqual:@7] &&
                    [value[@"repeatCount"] unsignedIntegerValue]>=1 && [value[@"repeatCount"] unsignedIntegerValue]<=100;
                fixture[@"stagePreview"]=@{@"canStart":@(valid),@"mode":repeat ? @"repeat" : @"progression",
                    @"scope":@"Special · 單關周回",@"floorContext":context,@"message":valid ? @"就緒" : @"請選擇周回關卡",
                    @"floorChoices":@[@{@"floor":@7,@"title":@"第 1 關 · 已 Clear · 體力 10",@"enabled":@(repeat)},
                        @{@"floor":@3,@"title":@"第 2 關 · 未開放",@"enabled":@NO}]};
                return;
            }
            if ([action isEqual:@"orbsStageStart"]) [requests addObject:value ?: NSNull.null];
            original(action,value);
        } copy] forKey:@"action"];
        [controller refresh]; [scroll setContentOffset:CGPointZero animated:NO]; [window layoutIfNeeded];
        UISegmentedControl *mode=(UISegmentedControl *)PHProbeFind(window,@"padcheaper.stageRunMode");
        UIButton *floor=(UIButton *)PHProbeFind(window,@"padcheaper.stageFloorSelect");
        UIButton *count=(UIButton *)PHProbeFind(window,@"padcheaper.stageRepeatCount");
        PHProbeCheck(!mode.hidden && mode.enabled && mode.selectedSegmentIndex==0 && count.hidden,
            @"Single-floor repeat is opt-in on the Special subfloor list");
        PHProbeStageTarget(window,mode);
        mode.selectedSegmentIndex=1; [mode sendActionsForControlEvents:UIControlEventValueChanged];
        [window layoutIfNeeded];
        PHProbeCheck(!count.hidden && count.enabled && floor.menu.children.count==2 && !start.enabled &&
            [count.configuration.title containsString:@"5 次"] && [start.configuration.title isEqual:@"開始周回"] &&
            !(((UIAction *)floor.menu.children[0]).attributes & UIMenuElementAttributesDisabled),
            @"Repeat defaults to five but requires an explicit floor and enables eligible Clear rows");
        [scroll scrollRectToVisible:[count convertRect:count.bounds toView:scroll] animated:NO];
        PHProbeStageTarget(window,count);
        UIButton *choose=[UIButton buttonWithType:UIButtonTypeSystem], *times=[UIButton buttonWithType:UIButtonTypeSystem];
        [choose addAction:(UIAction *)floor.menu.children[0] forControlEvents:UIControlEventTouchUpInside];
        [times addAction:(UIAction *)count.menu.children[3] forControlEvents:UIControlEventTouchUpInside];
        [choose sendActionsForControlEvents:UIControlEventTouchUpInside]; [times sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck(start.enabled,@"A valid repeat floor and count enable Start before its hit test");
        PHProbeStageTarget(window,start);
        PHProbeRender(guest,window,@"stage-special-repeat-ready");
        [actions removeAllObjects]; [start sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck(requests.count==1 && [requests[0][@"context"] isEqual:context] && [requests[0][@"floor"] isEqual:@7] &&
            [requests[0][@"mode"] isEqual:@"repeat"] && [requests[0][@"repeatCount"] isEqual:@10],
            @"Repeat Start submits the exact floor, original context and chosen count together");
        NSDictionary *savedStage=fixture[@"stageProgression"];
        fixture[@"stageProgression"]=@{@"active":@YES,@"phase":@"battle",@"mode":@"repeat",@"repeatCount":@10,
            @"completed":@2,@"scope":@"Special · 單關周回",@"message":@"本場 Auto 執行中"};
        [controller refresh];
        PHProbeCheck(!mode.enabled && !count.enabled && !start.enabled && [status.text containsString:@"2／10 次周回"],
            @"Active repeat shows run progress and prevents duplicate starts or mode/count changes");
        [times sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck([[controller valueForKey:@"repeatCount"] unsignedIntegerValue]==10,
            @"A retained count menu cannot change an active run");
        fixture[@"stageProgression"]=savedStage; [controller refresh];
        mode.selectedSegmentIndex=0; [mode sendActionsForControlEvents:UIControlEventValueChanged];
        [choose sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck(![controller valueForKey:@"floorSelection"] && count.hidden && [start.configuration.title isEqual:@"開始推進"],
            @"Switching to progression clears the repeat floor and ignores its stale menu action");
        [controller setValue:original forKey:@"action"]; fixture[@"stagePreview"]=preview; [controller refresh];
        PHProbeCheck(mode.hidden && count.hidden,@"Repeat controls disappear outside Special subfloors");
    }
    fixture[@"busy"]=@YES;
    [actions removeAllObjects]; sale.on=NO; [sale sendActionsForControlEvents:UIControlEventValueChanged];
    PHProbeCheck(!actions.count && sale.on && !sale.enabled,@"A stale switch cannot interrupt a newly busy operation");
    fixture[@"stageProgression"]=@{@"active":@YES,@"scope":@"Stage總清單 · ALL",@"completed":@2,@"message":@"結算中"};
    [controller refresh];
    UIButton *stop=(UIButton *)PHProbeFind(window,@"padcheaper.orbsStageStop");
    PHProbeCheck(!start.enabled && !team.enabled && stop.enabled,@"Active progression locks duplicate start and preferences");
    PHProbeStageTarget(window,stop);
    [actions removeAllObjects]; [stop sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck([actions isEqual:@[@"orbsStop"]],@"Panel Stop shares the global cancellation action");
    fixture[@"busy"]=@NO; fixture[@"canStop"]=@NO;
    [controller refresh];
    UIButton *help=(UIButton *)PHProbeFind(window,@"padcheaper.stageHelp");
    [scroll scrollRectToVisible:[help convertRect:help.bounds toView:scroll] animated:NO];
    [help sendActionsForControlEvents:UIControlEventTouchUpInside];
    [scroll setContentOffset:CGPointMake(0,MAX(0,scroll.contentSize.height-scroll.bounds.size.height)) animated:NO];
    [window layoutIfNeeded];
    UILabel *helpText=(UILabel *)PHProbeFind(window,@"padcheaper.stageHelpText");
    PHProbeCheck([helpText.text containsString:@"Special"] && [helpText.text containsString:@"隊伍／關卡策略"],
        @"Expanded guide distinguishes Special selected-profile teams from Stage guide teams");
    PHProbeStageTarget(window,start);
    PHProbeRender(guest,window,@"stage-guide-pinned-start");
    [help sendActionsForControlEvents:UIControlEventTouchUpInside];
    [scroll setContentOffset:CGPointZero animated:NO];
}
