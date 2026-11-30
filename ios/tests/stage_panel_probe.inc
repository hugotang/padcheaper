static void PHProbeStageTarget(UIWindow *window, UIView *view) {
    [window layoutIfNeeded];
    CGRect rect=[view convertRect:view.bounds toView:window];
    UIView *hit=[window hitTest:CGPointMake(CGRectGetMidX(rect),CGRectGetMidY(rect)) withEvent:nil];
    BOOL isSwitch=[view isKindOfClass:UISwitch.class];
    CGSize intrinsic=view.intrinsicContentSize;
    CGRect row=[view.superview convertRect:view.superview.bounds toView:window];
    CGRect alignment=[view.superview convertRect:[view alignmentRectForFrame:view.frame] toView:window];
    BOOL sizeOK=CGRectGetWidth(rect)>=44 && CGRectGetHeight(rect)>=44;
    if (isSwitch) {
        // UISwitch uses the current SDK's native size (28pt high on iOS 26).
        // Its containing row still reserves a full 44pt control interval.
        // UIKit may draw the switch outside its Auto Layout alignment rect
        // (63pt frame versus 61pt intrinsic width on iOS26). Check alignment
        // against the row; the actual frame must still be visible/unclipped.
        sizeOK=intrinsic.width>0 && intrinsic.height>0 && CGRectGetWidth(rect)>=44 &&
            CGRectGetWidth(rect)+0.5>=intrinsic.width && CGRectGetHeight(rect)+0.5>=intrinsic.height &&
            CGRectGetHeight(row)>=44 && CGRectContainsRect(row,alignment) && CGRectContainsRect(window.bounds,row);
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
