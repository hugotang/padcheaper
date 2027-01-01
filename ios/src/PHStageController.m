#import "PHStageController.h"
#import "PHOrbEditorUI.h"

@interface PHStageController ()
@property(nonatomic, copy) PHOverlaySnapshot snapshot;
@property(nonatomic, copy) PHOverlayAction action;
@property(nonatomic, copy) void (^close)(void);
@property(nonatomic, strong) NSDictionary *state;
@property(nonatomic, strong) UILabel *scope, *status, *readiness, *saleNotice, *teamNotice, *startNotice;
@property(nonatomic, strong) UIButton *startButton, *stopButton, *settingsButton;
@property(nonatomic, strong) UIButton *floorButton, *repeatCountButton;
@property(nonatomic, strong) UISegmentedControl *runMode;
@property(nonatomic) BOOL repeatMode;
@property(nonatomic) NSUInteger repeatCount;
@property(nonatomic, copy) NSDictionary *floorSelection;
@property(nonatomic, strong) UISwitch *sellDrops, *autoTeams;
@property(nonatomic, copy) NSString *saleFailure, *teamFailure, *startFailure;
@property(nonatomic, strong) NSTimer *timer;
@end

@implementation PHStageController
- (instancetype)initWithSnapshot:(PHOverlaySnapshot)snapshot action:(PHOverlayAction)action close:(void (^)(void))close {
    if ((self=[super init])) { _snapshot=[snapshot copy]; _action=[action copy]; _close=[close copy]; _repeatCount=5; }
    return self;
}
- (UILabel *)label:(NSString *)text identifier:(NSString *)identifier {
    UILabel *label=[UILabel new]; label.text=text; label.numberOfLines=0;
    label.font=[UIFont systemFontOfSize:14]; label.textColor=UIColor.labelColor;
    label.accessibilityIdentifier=identifier; return label;
}
- (UIButton *)button:(NSString *)title selector:(SEL)selector identifier:(NSString *)identifier {
    UIButton *button=[UIButton buttonWithType:UIButtonTypeSystem]; PHOrbStyleButton(button,title,NO);
    button.accessibilityIdentifier=identifier;
    [button.heightAnchor constraintGreaterThanOrEqualToConstant:44].active=YES;
    [button addTarget:self action:selector forControlEvents:UIControlEventTouchUpInside]; return button;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.overrideUserInterfaceStyle=UIUserInterfaceStyleDark;
    self.view.backgroundColor=UIColor.systemBackgroundColor;
    self.view.accessibilityIdentifier=@"padcheaper.stagePanel";
    UILabel *title=[self label:@"單人推進／周回" identifier:nil]; title.font=[UIFont boldSystemFontOfSize:22];
    UIButton *close=[self button:@"返回" selector:@selector(finish) identifier:@"padcheaper.stageClose"];
    UIStackView *header=[[UIStackView alloc] initWithArrangedSubviews:@[title,close]];
    PHOrbStyleHeader(header,title,close); header.spacing=12;
    header.translatesAutoresizingMaskIntoConstraints=NO; [self.view addSubview:header];
    self.scope=[self label:@"" identifier:@"padcheaper.stageScope"];
    self.scope.font=[UIFont systemFontOfSize:16 weight:UIFontWeightSemibold];
    self.readiness=[self label:@"" identifier:@"padcheaper.stageReadiness"];
    self.status=[self label:@"" identifier:@"padcheaper.orbsStageStatus"];
    self.settingsButton=[self button:@"前往設定" selector:@selector(configure) identifier:@"padcheaper.stageSettings"];
    self.floorButton=[UIButton buttonWithType:UIButtonTypeSystem];
    self.floorButton.accessibilityIdentifier=@"padcheaper.stageFloorSelect";
    self.floorButton.showsMenuAsPrimaryAction=YES;
    NSLayoutConstraint *floorHeight=[self.floorButton.heightAnchor constraintGreaterThanOrEqualToConstant:44];
    floorHeight.priority=UILayoutPriorityDefaultHigh; floorHeight.active=YES;
    self.runMode=[[UISegmentedControl alloc] initWithItems:@[@"未通關推進",@"單關周回"]];
    self.runMode.accessibilityIdentifier=@"padcheaper.stageRunMode";
    self.runMode.accessibilityLabel=@"推進模式"; self.runMode.selectedSegmentIndex=0;
    [self.runMode addTarget:self action:@selector(changeMode) forControlEvents:UIControlEventValueChanged];
    NSLayoutConstraint *modeHeight=[self.runMode.heightAnchor constraintGreaterThanOrEqualToConstant:44];
    // Outrank UISegmentedControl's intrinsic-height preference while still
    // allowing the stack's required zero-height constraint when hidden.
    modeHeight.priority=UILayoutPriorityRequired-1; modeHeight.active=YES;
    self.repeatCountButton=[UIButton buttonWithType:UIButtonTypeSystem];
    self.repeatCountButton.accessibilityIdentifier=@"padcheaper.stageRepeatCount";
    self.repeatCountButton.showsMenuAsPrimaryAction=YES;
    NSLayoutConstraint *repeatHeight=[self.repeatCountButton.heightAnchor constraintGreaterThanOrEqualToConstant:44];
    repeatHeight.priority=UILayoutPriorityDefaultHigh; repeatHeight.active=YES;
    UIStackView *scope=[[UIStackView alloc] initWithArrangedSubviews:@[self.scope,self.runMode,self.floorButton,self.repeatCountButton,self.readiness,self.settingsButton,self.status]];

    self.autoTeams=[UISwitch new]; self.autoTeams.accessibilityIdentifier=@"padcheaper.orbsStageAutoTeams";
    self.autoTeams.accessibilityLabel=@"按 Stage 自動選隊";
    [self.autoTeams addTarget:self action:@selector(changeTeams) forControlEvents:UIControlEventValueChanged];
    UILabel *teamTitle=[self label:@"按 Stage 自動選隊" identifier:nil];
    UILabel *teamHelp=[self label:@"Stage 會按子關卡選攻略隊；光 L 隊需在遊戲選技能加速＋＋徽章。Special 一律用目前選用的「隊伍／關卡策略」，不用切換此開關。" identifier:nil];
    teamHelp.textColor=UIColor.secondaryLabelColor;
    self.teamNotice=[self label:@"" identifier:@"padcheaper.orbsStageTeamNotice"]; self.teamNotice.textColor=UIColor.systemRedColor;
    self.sellDrops=[UISwitch new]; self.sellDrops.accessibilityIdentifier=@"padcheaper.orbsStageSellDrops";
    self.sellDrops.accessibilityLabel=@"推進時出售本場掉落";
    [self.sellDrops addTarget:self action:@selector(changeSale) forControlEvents:UIControlEventValueChanged];
    UILabel *saleTitle=[self label:@"結算後出售一般掉落" identifier:nil];
    UILabel *saleHelp=[self label:@"保留進化素材、可堆疊、鎖定及禁止出售的怪物。其餘本場掉落出售後無法復原。" identifier:nil];
    saleHelp.textColor=UIColor.secondaryLabelColor;
    self.saleNotice=[self label:@"" identifier:@"padcheaper.orbsStageSaleNotice"]; self.saleNotice.textColor=UIColor.systemRedColor;
    UIStackView *options=[[UIStackView alloc] initWithArrangedSubviews:@[
        PHOrbSwitchRow(teamTitle,self.autoTeams),teamHelp,self.teamNotice,
        PHOrbSwitchRow(saleTitle,self.sellDrops),saleHelp,self.saleNotice]];
    UILabel *help=[self label:@"先在遊戲選好目前隊伍的自用助人。從總清單開始只跑目前篩選，從子關卡清單開始只完成該地下城。\n\nSpecial 子關卡清單可選「起始關卡」，再按開始推進；從選定關卡起依序處理後續未 Clear 關卡，不回頭補前面的關卡。\n\n切換「單關周回」後，選擇固定子關卡及次數，再按「開始周回」。已 Clear 的關卡也能選；每場通關結算後重新進入同一關，完成指定次數便停止。若返回總清單，會重新打開同一地下城。模式、關卡與次數只用於本次，關閉面板後重新選擇。\n\nSpecial 只走一般單人入口，不點限時排程列、協力或額外確認。先在「隊伍／關卡策略」儲存並選用策略；完整策略用它綁定的隊伍，需開啟戰鬥隊員替換與入場自動套隊。下一關不適用時停止，不會另選攻略隊。\n\nStage 自動選隊依 GameWith 549596：至 4-2-4 用固定傷害隊，4-2-5～5-10 用四之宮光 L 隊；其餘 Stage／闘技場需指定地城的完整 plan。\n\n推進每關等待新的 Clear；周回每次核對本場通關結算。體力不足、BOX 滿、缺少策略或未知視窗時停止，不補體力或失敗重試。浮動「停止」可取消整個流程；已送出的遊戲操作仍由遊戲完成。" identifier:@"padcheaper.stageHelpText"];
    UIStackView *helpBody=[[UIStackView alloc] initWithArrangedSubviews:@[help]];
    UIStackView *body=[[UIStackView alloc] initWithArrangedSubviews:@[
        PHOrbEditorSection(@"目前推進範圍",scope,NO,nil),
        PHOrbEditorSection(@"每次推進設定",options,NO,nil),
        PHOrbEditorSection(@"範圍與攻略說明",helpBody,YES,@"padcheaper.stageHelp")]];
    body.axis=UILayoutConstraintAxisVertical; body.spacing=12; body.translatesAutoresizingMaskIntoConstraints=NO;
    UIScrollView *scroll=[UIScrollView new]; scroll.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:scroll]; [scroll addSubview:body];

    self.startButton=[self button:@"開始推進" selector:@selector(start) identifier:@"padcheaper.orbsStageStart"];
    PHOrbStyleButton(self.startButton,@"開始推進",YES);
    self.stopButton=[self button:@"停止" selector:@selector(stop) identifier:@"padcheaper.orbsStageStop"];
    self.stopButton.tintColor=UIColor.systemRedColor;
    [self.stopButton.widthAnchor constraintEqualToConstant:88].active=YES;
    UIStackView *actions=[[UIStackView alloc] initWithArrangedSubviews:@[self.startButton,self.stopButton]];
    actions.spacing=12;
    self.startNotice=[self label:@"" identifier:@"padcheaper.stageStartNotice"];
    self.startNotice.textColor=UIColor.systemRedColor;
    // Refusals remain visible above the pinned actions, including after scroll.
    self.startNotice.numberOfLines=3;
    UIStackView *footer=[[UIStackView alloc] initWithArrangedSubviews:@[self.startNotice,actions]];
    footer.axis=UILayoutConstraintAxisVertical; footer.spacing=6; footer.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:footer];
    UILayoutGuide *safe=self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [header.topAnchor constraintEqualToAnchor:safe.topAnchor constant:12],
        [header.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
        [header.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
        [footer.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-12],
        [footer.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
        [footer.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
        [scroll.topAnchor constraintEqualToAnchor:header.bottomAnchor constant:10],
        [scroll.bottomAnchor constraintEqualToAnchor:footer.topAnchor constant:-10],
        [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [body.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor constant:4],
        [body.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-16],
        [body.centerXAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.centerXAnchor],
        [body.leadingAnchor constraintGreaterThanOrEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor constant:20],
        [body.trailingAnchor constraintLessThanOrEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor constant:-20],
        [body.widthAnchor constraintLessThanOrEqualToConstant:480]
    ]];
    NSLayoutConstraint *width=[body.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor constant:-40];
    width.priority=UILayoutPriorityDefaultHigh; width.active=YES;
    [self refresh];
}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskAll; }
- (BOOL)shouldAutorotate { return YES; }
- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated]; [self.timer invalidate];
    self.timer=[NSTimer timerWithTimeInterval:0.5 target:self selector:@selector(refresh) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:self.timer forMode:NSRunLoopCommonModes];
}
- (void)viewWillDisappear:(BOOL)animated { [super viewWillDisappear:animated]; [self.timer invalidate]; self.timer=nil; }
- (NSDictionary *)stageSelection {
    if (!self.repeatMode) return self.floorSelection;
    NSMutableDictionary *selection=self.floorSelection ? [self.floorSelection mutableCopy] : [NSMutableDictionary dictionary];
    selection[@"mode"]=@"repeat"; selection[@"repeatCount"]=@(self.repeatCount);
    return selection;
}
- (void)changeMode {
    BOOL repeat=self.runMode.selectedSegmentIndex==1;
    [self refresh]; if (!self.runMode.enabled) return;
    self.repeatMode=repeat; self.floorSelection=nil; self.startFailure=nil; [self refresh];
}
- (void)chooseRepeatCount:(NSUInteger)count {
    [self refresh]; if (!self.repeatCountButton.enabled || count < 1 || count > 100) return;
    self.repeatCount=count; self.startFailure=nil; [self refresh];
}
- (void)chooseFloor:(NSDictionary *)selection {
    // A menu may outlive its page. Keep its original context so the fresh
    // preview can refuse it; never reinterpret an old row in a new dungeon.
    [self refresh]; if (!self.floorButton.enabled) return;
    self.floorSelection=selection; self.startFailure=nil; [self refresh];
}
- (void)refreshFloorChoice:(NSDictionary *)preview active:(BOOL)active busy:(BOOL)busy fault:(BOOL)fault {
    NSDictionary *context=preview[@"floorContext"];
    NSArray *choices=preview[@"floorChoices"];
    BOOL repeat=self.repeatMode;
    BOOL visible=!active && (context || self.floorSelection || repeat);
    self.floorButton.hidden=!visible;
    self.floorButton.enabled=visible && !busy && !fault && ![preview[@"resume"] boolValue];
    self.runMode.hidden=!visible; self.runMode.enabled=self.floorButton.enabled;
    self.runMode.selectedSegmentIndex=repeat ? 1 : 0;
    self.repeatCountButton.hidden=!visible || !repeat;
    self.repeatCountButton.enabled=visible && repeat && self.floorButton.enabled;
    if (!visible) { self.floorButton.menu=nil; self.repeatCountButton.menu=nil; return; }
    __weak PHStageController *weakSelf=self;
    NSMutableArray *counts=[NSMutableArray array];
    for (NSNumber *count in @[@1,@3,@5,@10,@20,@50,@100]) {
        UIAction *item=[UIAction actionWithTitle:[NSString stringWithFormat:@"%@ 次",count] image:nil identifier:nil handler:^(__kindof UIAction *action) {
            [weakSelf chooseRepeatCount:count.unsignedIntegerValue];
        }];
        item.state=count.unsignedIntegerValue==self.repeatCount ? UIMenuElementStateOn : UIMenuElementStateOff;
        [counts addObject:item];
    }
    NSString *countTitle=[NSString stringWithFormat:@"周回次數：%lu 次",(unsigned long)self.repeatCount];
    PHOrbStyleButton(self.repeatCountButton,countTitle,NO); self.repeatCountButton.accessibilityLabel=countTitle;
    UIButtonConfiguration *countStyle=self.repeatCountButton.configuration;
    countStyle.image=[UIImage systemImageNamed:@"chevron.down"]; countStyle.imagePlacement=NSDirectionalRectEdgeTrailing;
    countStyle.imagePadding=8; self.repeatCountButton.configuration=countStyle;
    self.repeatCountButton.menu=[UIMenu menuWithTitle:@"完成指定次數後停止" children:counts];
    UIAction *automatic=[UIAction actionWithTitle:@"自動選第一個未 Clear 關卡" image:nil identifier:nil handler:^(__kindof UIAction *action) {
        if (!weakSelf.repeatMode) [weakSelf chooseFloor:nil];
    }];
    automatic.state=self.floorSelection ? UIMenuElementStateOff : UIMenuElementStateOn;
    NSMutableArray *items=repeat ? [NSMutableArray array] : [NSMutableArray arrayWithObject:automatic];
    NSString *prefix=repeat ? @"周回關卡：" : @"起始關卡：";
    NSString *title=[prefix stringByAppendingString:self.floorSelection ? @"請重新選擇" : repeat ? @"請選擇" : @"自動選第一個未 Clear"];
    for (NSDictionary *choice in choices) {
        NSDictionary *selection=@{@"context":context,@"floor":choice[@"floor"]};
        UIAction *item=[UIAction actionWithTitle:choice[@"title"] image:nil identifier:nil handler:^(__kindof UIAction *action) {
            if (weakSelf.repeatMode==repeat) [weakSelf chooseFloor:selection];
        }];
        BOOL selected=[selection isEqual:self.floorSelection];
        item.state=selected ? UIMenuElementStateOn : UIMenuElementStateOff;
        if (![choice[@"enabled"] boolValue]) item.attributes=UIMenuElementAttributesDisabled;
        if (selected) title=[prefix stringByAppendingString:choice[@"title"]];
        [items addObject:item];
    }
    PHOrbStyleButton(self.floorButton,title,NO);
    UIButtonConfiguration *style=self.floorButton.configuration;
    style.image=[UIImage systemImageNamed:@"chevron.down"]; style.imagePlacement=NSDirectionalRectEdgeTrailing;
    style.imagePadding=8; self.floorButton.configuration=style;
    self.floorButton.accessibilityLabel=title;
    self.floorButton.menu=[UIMenu menuWithTitle:repeat ? @"只周回所選子關卡" : @"從所選關卡起推進後續未 Clear 關卡" children:items];
}
- (void)refresh {
    if (!self.isViewLoaded) return;
    self.action(@"orbsStageInspect",[self stageSelection]);
    self.state=self.snapshot()[@"orbState"] ?: @{};
    NSDictionary *stage=self.state[@"stageProgression"], *preview=self.state[@"stagePreview"];
    BOOL active=[stage[@"active"] boolValue], busy=[self.state[@"busy"] boolValue], fault=[self.state[@"inputFault"] boolValue];
    [self refreshFloorChoice:preview active:active busy:busy fault:fault];
    self.scope.text=active ? stage[@"scope"] : preview[@"scope"];
    if (!self.scope.text.length) self.scope.text=@"尚未確認目前遊戲清單";
    self.startButton.enabled=[self.state[@"canStartStage"] boolValue] && [preview[@"canStart"] boolValue] && !active && !busy && !fault;
    self.readiness.text=active ? ([stage[@"repeatCount"] unsignedIntegerValue] ? @"周回中 · 可隨時停止" : @"推進中 · 可隨時停止") : preview[@"message"] ?: @"等待清單檢查";
    if ((active || self.startButton.enabled) && [self.state[@"ignoreSkillCooldown"] boolValue])
        self.readiness.text=[self.readiness.text stringByAppendingString:@"\n單人技能忽略 CD（除錯）已開啟"];
    self.readiness.textColor=active || [preview[@"canStart"] boolValue] ? UIColor.systemGreenColor : UIColor.systemOrangeColor;
    NSString *team=[stage[@"teamMode"] isEqual:@"applied"] ?
        [NSString stringWithFormat:@"套用隊伍：%@",stage[@"teamName"] ?: @""] : @"遊戲目前隊伍";
    NSString *statusMessage=[stage[@"lastStopReason"] length] ? stage[@"lastStopReason"] : stage[@"message"] ?: @"尚未開始";
    self.status.text=[NSString stringWithFormat:@"%@：%@\n%@ · 完成 %@ 子關卡／%@ 地下城",
        active ? @"本次" : @"上次",statusMessage,team,stage[@"completed"] ?: @0,stage[@"completedDungeons"] ?: @0];
    if ([stage[@"repeatCount"] unsignedIntegerValue]) self.status.text=[NSString stringWithFormat:@"%@：%@\n%@ · 已完成 %@／%@ 次周回",
        active ? @"本次" : @"上次",statusMessage,team,stage[@"completed"] ?: @0,stage[@"repeatCount"]];
    self.status.hidden=!active && (![stage[@"phase"] length] || [stage[@"phase"] isEqual:@"idle"]);
    if ([stage[@"sellDrops"] boolValue]) self.status.text=[self.status.text stringByAppendingFormat:@"\n已出售 %@ 個一般掉落",stage[@"soldDrops"] ?: @0];
    if ([stage[@"stageGroup"] unsignedIntegerValue]) self.status.text=[self.status.text stringByAppendingFormat:
        @"\nStage %@-%@ · 子關卡 %@",stage[@"stageGroup"],stage[@"stageIndex"] ?: @0,stage[@"stageOrdinal"] ?: @0];
    NSString *startTitle=[preview[@"resume"] boolValue] ? @"接續本場推進" : self.repeatMode ? @"開始周回" : @"開始推進";
    if (![self.startButton.configuration.title isEqual:startTitle]) PHOrbStyleButton(self.startButton,startTitle,YES);
    self.stopButton.enabled=active || busy || [self.state[@"canStop"] boolValue];
    self.settingsButton.enabled=!active && !busy && !fault;
    NSString *destination=preview[@"destination"];
    PHOrbStyleButton(self.settingsButton,[destination isEqual:@"formation"] ? @"前往隊伍編成" :
        [destination isEqual:@"orbs"] ? @"前往策略設定" : @"前往總開關／套隊設定",NO);
    self.autoTeams.enabled=self.sellDrops.enabled=[self.state[@"canSetQuality"] boolValue] && !active && !busy && !fault;
    self.autoTeams.on=[self.state[@"stageAutoTeams"] boolValue]; self.sellDrops.on=[self.state[@"stageSellDrops"] boolValue];
    self.teamNotice.text=[self.state[@"stageTeamMessage"] length] ? self.state[@"stageTeamMessage"] : self.teamFailure;
    self.saleNotice.text=[self.state[@"stageSaleMessage"] length] ? self.state[@"stageSaleMessage"] : self.saleFailure;
    self.teamNotice.hidden=!self.teamNotice.text.length; self.saleNotice.hidden=!self.saleNotice.text.length;
    self.startNotice.text=self.startFailure; self.startNotice.hidden=!self.startFailure.length;
}
- (void)start {
    self.startFailure=nil; [self refresh];
    if (!self.startButton.enabled) return;
    PHOverlayHaptic(NO); self.action(@"orbsStageStart",[self stageSelection]); [self refresh];
    if ([self.state[@"stageProgression"][@"active"] boolValue]) [self finish];
    else {
        self.startFailure=self.state[@"stageProgression"][@"message"] ?: @"遊戲尚未接受開始，請確認目前清單";
        self.startNotice.text=self.startFailure; self.startNotice.hidden=NO;
    }
}
- (void)stop {
    [self refresh]; if (!self.stopButton.enabled) return;
    PHOverlayHaptic(YES); self.action(@"orbsStop",nil); [self refresh];
}
- (void)changeSale {
    BOOL wanted=self.sellDrops.on; self.saleFailure=nil; [self refresh];
    if (!self.sellDrops.enabled) return;
    self.action(@"orbsStageSellDrops",@(wanted)); [self refresh];
    if (self.sellDrops.on != wanted) self.saleFailure=@"出售設定未能儲存，仍保留原設定。";
    [self refresh];
}
- (void)changeTeams {
    BOOL wanted=self.autoTeams.on; self.teamFailure=nil; [self refresh];
    if (!self.autoTeams.enabled) return;
    self.action(@"orbsStageAutoTeams",@(wanted)); [self refresh];
    if (self.autoTeams.on != wanted) self.teamFailure=@"自動選隊設定未能儲存，仍保留原設定。";
    [self refresh];
}
- (void)configure {
    [self refresh]; if (!self.settingsButton.enabled) return;
    if (self.openSettings) self.openSettings(self.state[@"stagePreview"][@"destination"] ?: @"settings");
}
- (void)finish { [self.timer invalidate]; self.timer=nil; if (self.close) self.close(); }
@end
