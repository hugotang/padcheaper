#import "PHOrbEditorUI.h"
#import "PHOrbController.h"
#import "PHOrbPlanning.h"
#import "PHOrbRules.h"
#import "PHOrbProfiles.h"
#import "PHOrbEight.h"
#import "PHOrbProfileEditor.h"
#import "PHFormationModel.h"
#import "PHOrbRuleEditor.h"
#import "PHOrbRecoveryEditor.h"
#include "PHOrbModel.h"
#include <math.h>

@interface PHOrbGoalEditor : UIViewController
@property(nonatomic, strong) NSMutableArray<NSMutableDictionary *> *draft;
@property(nonatomic, copy) NSString *(^saveGoals)(NSArray *goals);
@property(nonatomic, strong) UIStackView *rows;
@property(nonatomic, strong) UILabel *notice;
- (instancetype)initWithGoals:(NSArray *)goals save:(NSString *(^)(NSArray *))save;
- (void)rebuild;
- (void)change:(NSUInteger)index field:(NSString *)field value:(id)value;
@end

@implementation PHOrbGoalEditor
- (instancetype)initWithGoals:(NSArray *)goals save:(NSString *(^)(NSArray *))save {
    if ((self = [super init])) {
        _draft = [NSMutableArray array];
        for (NSDictionary *goal in goals) [_draft addObject:goal.mutableCopy];
        _saveGoals = [save copy];
    }
    return self;
}
- (UILabel *)label:(NSString *)text {
    UILabel *label = [UILabel new]; label.text = text; label.numberOfLines = 0;
    label.font = [UIFont systemFontOfSize:15]; label.textColor = UIColor.labelColor; return label;
}
- (UIButton *)button:(NSString *)title {
    UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
    PHOrbStyleButton(button, title, NO);
    [button.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
    return button;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
    self.view.backgroundColor = UIColor.systemBackgroundColor;
    self.view.accessibilityIdentifier = @"padcheaper.orbsGoalEditor";
    UILabel *title = [self label:@"指定盤面目標"]; title.font = [UIFont boldSystemFontOfSize:22];
    UIButton *cancel = [self button:@"取消"];
    cancel.accessibilityIdentifier = @"padcheaper.orbsGoalCancel";
    [cancel addTarget:self action:@selector(cancel) forControlEvents:UIControlEventTouchUpInside];
    UIStackView *header = [[UIStackView alloc] initWithArrangedSubviews:@[title, cancel]];
    PHOrbStyleHeader(header, title, cancel);
    header.spacing = 12; header.translatesAutoresizingMaskIntoConstraints = NO; [self.view addSubview:header];
    UIScrollView *scroll = [UIScrollView new]; scroll.translatesAutoresizingMaskIntoConstraints = NO; [self.view addSubview:scroll];
    self.rows = [UIStackView new]; self.rows.axis = UILayoutConstraintAxisVertical; self.rows.spacing = 16;
    self.rows.translatesAutoresizingMaskIntoConstraints = NO; [scroll addSubview:self.rows];
    UIButton *save = [self button:@"儲存目標"];
    save.accessibilityIdentifier = @"padcheaper.orbsGoalSave";
    PHOrbStyleButton(save, @"儲存目標", YES);
    [save addTarget:self action:@selector(save) forControlEvents:UIControlEventTouchUpInside];
    self.notice = [self label:@""]; self.notice.textColor = UIColor.systemRedColor;
    self.notice.accessibilityIdentifier = @"padcheaper.orbsGoalNotice";
    UIStackView *footer = [[UIStackView alloc] initWithArrangedSubviews:@[self.notice, save]];
    footer.axis = UILayoutConstraintAxisVertical; footer.spacing = 8; footer.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:footer];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [header.topAnchor constraintEqualToAnchor:safe.topAnchor constant:16],
        [header.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
        [header.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
        [footer.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
        [footer.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
        [footer.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-12],
        [scroll.topAnchor constraintEqualToAnchor:header.bottomAnchor constant:16],
        [scroll.bottomAnchor constraintEqualToAnchor:footer.topAnchor constant:-12],
        [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [self.rows.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor],
        [self.rows.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-20],
        [self.rows.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor constant:20],
        [self.rows.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor constant:-20],
        [self.rows.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor constant:-40]
    ]];
    [self rebuild];
}
- (void)change:(NSUInteger)index field:(NSString *)field value:(id)value {
    if (index >= self.draft.count) return;
    NSMutableDictionary *goal = self.draft[index]; goal[field] = value;
    if ([field isEqual:@"kind"]) {
        goal[@"count"] = @1;
        goal[@"colors"] = [value isEqual:@"combo"] ? @0 : [goal[@"colors"] unsignedIntegerValue] ? goal[@"colors"] : @63;
        goal[@"length"] = [value isEqual:@"match"] ? @6 : [value isEqual:@"exact"] ? @5 : @0;
    }
    if ([goal[@"kind"] isEqual:@"colors"]) {
        NSUInteger colors = 0;
        for (NSUInteger bit = 0; bit < 6; ++bit) colors += ([goal[@"colors"] unsignedIntegerValue] >> bit) & 1u;
        goal[@"count"] = @(MIN([goal[@"count"] unsignedIntegerValue], colors));
    }
    [self rebuild];
}
- (UIButton *)menu:(NSUInteger)index field:(NSString *)field values:(NSArray *)values titles:(NSArray *)titles {
    id selected = self.draft[index][field]; NSUInteger selectedIndex = [values indexOfObject:selected];
    NSString *title = selectedIndex == NSNotFound ? PHOrbColorTitle([selected unsignedIntegerValue]) : titles[selectedIndex];
    UIButton *button = [self button:title]; button.showsMenuAsPrimaryAction = YES;
    button.accessibilityIdentifier = [NSString stringWithFormat:@"padcheaper.orbsGoal%@%lu", field, (unsigned long)index];
    NSMutableArray *actions = [NSMutableArray array]; __weak PHOrbGoalEditor *weakSelf = self;
    for (NSUInteger i = 0; i < values.count; ++i) {
        id value = values[i];
        UIAction *action = [UIAction actionWithTitle:titles[i] image:nil identifier:nil handler:^(__kindof UIAction *sender) {
            [weakSelf change:index field:field value:value];
        }];
        action.state = [value isEqual:selected] ? UIMenuElementStateOn : UIMenuElementStateOff; [actions addObject:action];
    }
    button.menu = [UIMenu menuWithTitle:@"" children:actions]; return button;
}
- (UIStackView *)stepper:(NSUInteger)index field:(NSString *)field title:(NSString *)title minimum:(NSUInteger)minimum maximum:(NSUInteger)maximum {
    UIStepper *stepper = [UIStepper new]; stepper.minimumValue = minimum; stepper.maximumValue = maximum;
    stepper.value = [self.draft[index][field] doubleValue];
    stepper.accessibilityIdentifier = [NSString stringWithFormat:@"padcheaper.orbsGoal%@%lu", field, (unsigned long)index];
    stepper.accessibilityLabel = title;
    __weak PHOrbGoalEditor *weakSelf = self; __weak UIStepper *weakStepper = stepper;
    [stepper addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
        [weakSelf change:index field:field value:@((NSUInteger)weakStepper.value)];
    }] forControlEvents:UIControlEventValueChanged];
    UILabel *label = [self label:[NSString stringWithFormat:@"%@：%@", title, self.draft[index][field]]];
    UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:@[label, stepper]]; row.spacing = 12; row.alignment = UIStackViewAlignmentCenter;
    [row.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES; return row;
}
- (void)rebuild {
    self.notice.text = @"";
    for (UIView *view in self.rows.arrangedSubviews) { [self.rows removeArrangedSubview:view]; [view removeFromSuperview]; }
    __weak PHOrbGoalEditor *weakSelf = self;
    for (NSUInteger i = 0; i < self.draft.count; ++i) {
        NSDictionary *goal = self.draft[i]; NSString *kind = goal[@"kind"];
        UIStackView *card = [UIStackView new]; card.axis = UILayoutConstraintAxisVertical; card.spacing = 8;
        card.backgroundColor = UIColor.secondarySystemBackgroundColor; card.layer.cornerRadius = 12;
        card.layoutMargins = UIEdgeInsetsMake(12, 12, 12, 12); card.layoutMarginsRelativeArrangement = YES;
        UIButton *remove = [self button:@"刪除"]; remove.tintColor = UIColor.systemRedColor;
        [remove addAction:[UIAction actionWithHandler:^(__kindof UIAction *action) {
            PHOrbGoalEditor *editor = weakSelf;
            if (editor && i < editor.draft.count) { [editor.draft removeObjectAtIndex:i]; [editor rebuild]; }
        }] forControlEvents:UIControlEventTouchUpInside];
        UIStackView *heading = [[UIStackView alloc] initWithArrangedSubviews:@[[self label:[NSString stringWithFormat:@"條件 %lu", (unsigned long)i + 1]], remove]];
        heading.spacing = 12; [card addArrangedSubview:heading];
        NSArray *kinds = @[@"l", @"cross", @"t", @"square", @"row", @"column", @"pure_column", @"four", @"match", @"exact", @"combo", @"colors"];
        NSMutableArray *titles = [NSMutableArray array]; for (NSString *value in kinds) [titles addObject:PHOrbGoalTitle(value)];
        [card addArrangedSubview:[self menu:i field:@"kind" values:kinds titles:titles]];
        if (![kind isEqual:@"combo"]) {
            NSArray *masks = @[@63, @31, @1, @2, @4, @8, @16, @32];
            NSMutableArray *colorTitles = [NSMutableArray array]; for (NSNumber *mask in masks) [colorTitles addObject:PHOrbColorTitle(mask.unsignedIntegerValue)];
            [card addArrangedSubview:[self menu:i field:@"colors" values:masks titles:colorTitles]];
        }
        NSUInteger maximum = [kind isEqual:@"combo"] || [kind isEqual:@"match"] || [kind isEqual:@"exact"] ? 14 : 3;
        if ([kind isEqual:@"colors"]) {
            maximum = 0; for (NSUInteger bit = 0; bit < 6; ++bit) maximum += ([goal[@"colors"] unsignedIntegerValue] >> bit) & 1u;
        }
        [card addArrangedSubview:[self stepper:i field:@"count" title:[kind isEqual:@"combo"] ? @"最低 Combo" :
            [kind isEqual:@"colors"] ? @"顏色數" : @"獨立消除組數" minimum:1 maximum:MAX(maximum, [goal[@"count"] unsignedIntegerValue])]];
        if ([kind isEqual:@"match"]) [card addArrangedSubview:[self stepper:i field:@"length" title:@"每組最少珠數" minimum:3 maximum:PHOrbMaxCells]];
        if ([kind isEqual:@"exact"]) [card addArrangedSubview:[self stepper:i field:@"length" title:@"每組剛好珠數" minimum:3 maximum:PHOrbMaxCells]];
        [self.rows addArrangedSubview:card];
    }
    UIButton *add = [self button:@"＋ 新增條件"]; add.enabled = self.draft.count < PHOrbMaxGoals;
    add.accessibilityIdentifier = @"padcheaper.orbsGoalAdd";
    [add addTarget:self action:@selector(add) forControlEvents:UIControlEventTouchUpInside]; [self.rows addArrangedSubview:add];
    [self.rows addArrangedSubview:[self label:@"整直行、整橫排只要同一消除群組包含完整一列或一排，可連同色旁枝。智慧攻守可把單組整直行改作輸出偏好。\n\n追打或縱列覺醒請選「獨立整直行」。消除群組須剛好一整列，併入同色旁枝或相鄰直列便不算。未消除的同色鄰珠可保留。需要以首批消除確認加算 Combo 時，整直行也須獨立。"]];
    [self.rows addArrangedSubview:[self label:@"所有條件需同時達成。相同條件請增加組數，最多 6 項。\n\nL／十字／T 須獨立 5 顆，3×3 須獨立 9 顆，四連須剛好 4 顆排成獨立直線。未消除的同色鄰珠可保留。精確顆數須實際消除一組剛好指定數量的珠子，不限形狀。形狀與精確顆數預設以首批消除為準。開啟「允許盤內掉落形狀」的普通單人盤，也可計入盤內既有珠子掉落後的預測形狀。預測不含新天降珠，新珠可能改變實際消除。多組目標需分成不同 Combo。\n\nCombo、多色與最少連消可包含盤內連鎖，不含天降或隊長加算。"]];
}
- (void)add {
    if (self.draft.count >= PHOrbMaxGoals) return;
    [self.draft addObject:[@{@"kind":@"l", @"colors":@63, @"count":@1, @"length":@0} mutableCopy]]; [self rebuild];
}
- (void)save {
    PHOrbGoalSet goals = {0};
    if (!PHOrbReadGoals(self.draft, &goals) || !goals.count) {
        self.notice.text = @"請至少設定一項有效條件；相同形狀與珠色請合併成組數。"; return;
    }
    NSString *error = self.saveGoals(PHOrbGoalsJSON(&goals));
    if (error.length) { self.notice.text = error; return; }
    [self dismissViewControllerAnimated:YES completion:nil];
}
- (void)cancel { [self dismissViewControllerAnimated:YES completion:nil]; }
@end

@interface PHOrbBoardView : UIView
@property(nonatomic, copy) NSDictionary *board;
@property(nonatomic, copy) NSArray<NSNumber *> *path;
@property(nonatomic) NSUInteger step;
@end

@implementation PHOrbBoardView
- (void)drawRect:(CGRect)rect {
    NSUInteger width = [self.board[@"width"] unsignedIntegerValue], height = [self.board[@"height"] unsignedIntegerValue];
    NSArray *source = self.board[@"types"], *enhanced = self.board[@"enhanced"], *locked = self.board[@"locked"];
    const NSUInteger cells = width * height;
    if (!PHOrbDimensionsSupported((unsigned)width, (unsigned)height) || source.count != cells || enhanced.count != cells) {
        NSString *text = @"讀取盤面後顯示預覽";
        [text drawAtPoint:CGPointMake(16, 24) withAttributes:@{NSFontAttributeName:[UIFont systemFontOfSize:16],
            NSForegroundColorAttributeName:UIColor.secondaryLabelColor}];
        return;
    }
    NSMutableArray *types = source.mutableCopy, *plus = enhanced.mutableCopy;
    NSMutableArray *locks = [NSMutableArray array], *weak = [NSMutableArray array], *effects = [NSMutableArray array];
    NSMutableArray *blindTurns = [NSMutableArray array];
    NSArray *rawWeak = self.board[@"weakened"], *rawEffects = self.board[@"effects"], *rawBlind = self.board[@"blindTurns"];
    NSArray *spinners = self.board[@"spinners"], *tape = self.board[@"tape"], *cloud = self.board[@"cloud"];
    unsigned unmatchable = [self.board[@"unmatchableColors"] unsignedIntValue];
    NSUInteger fixedStart = [self.board[@"fixedStart"] unsignedIntegerValue];
    for (NSUInteger i = 0; i < cells; ++i) {
        [locks addObject:locked.count == cells ? locked[i] : @NO];
        [weak addObject:rawWeak.count == cells ? rawWeak[i] : @NO];
        [effects addObject:rawEffects.count == cells ? rawEffects[i] : @0];
        [blindTurns addObject:rawBlind.count == cells ? rawBlind[i] : @0];
    }
    NSUInteger through = MIN(self.step, self.path.count ? self.path.count - 1 : 0);
    for (NSUInteger i = 1; i <= through; ++i) {
        NSUInteger a = self.path[i - 1].unsignedIntegerValue, b = self.path[i].unsignedIntegerValue;
        if (a >= cells || b >= cells) return;
        [types exchangeObjectAtIndex:a withObjectAtIndex:b]; [plus exchangeObjectAtIndex:a withObjectAtIndex:b];
        [locks exchangeObjectAtIndex:a withObjectAtIndex:b];
        [weak exchangeObjectAtIndex:a withObjectAtIndex:b]; [effects exchangeObjectAtIndex:a withObjectAtIndex:b];
        [blindTurns exchangeObjectAtIndex:a withObjectAtIndex:b];
        effects[a] = @([effects[a] unsignedIntValue] & ~PHOrbFlagBlindTouch);
        effects[b] = @([effects[b] unsignedIntValue] & ~PHOrbFlagBlindTouch);
    }
    NSArray *colors = @[[UIColor colorWithRed:0.91 green:0.24 blue:0.27 alpha:1],
        [UIColor colorWithRed:0.15 green:0.56 blue:0.95 alpha:1], [UIColor colorWithRed:0.13 green:0.66 blue:0.40 alpha:1],
        [UIColor colorWithRed:0.98 green:0.77 blue:0.22 alpha:1], [UIColor colorWithRed:0.55 green:0.35 blue:0.80 alpha:1],
        [UIColor colorWithRed:0.94 green:0.40 blue:0.64 alpha:1], UIColor.systemGrayColor,
        [UIColor colorWithRed:0.50 green:0.20 blue:0.58 alpha:1], [UIColor colorWithRed:0.29 green:0.09 blue:0.35 alpha:1],
        [UIColor colorWithRed:0.32 green:0.22 blue:0.16 alpha:1]];
    NSArray *names = @[@"火", @"水", @"木", @"光", @"暗", @"心", @"邪", @"毒", @"猛", @"爆"];
    CGFloat cell = MIN(self.bounds.size.width / width, self.bounds.size.height / height);
    CGPoint origin = CGPointMake((self.bounds.size.width - width * cell) / 2, (self.bounds.size.height - height * cell) / 2);
    for (NSUInteger i = 0; i < cells; ++i) {
        NSUInteger type = [types[i] unsignedIntegerValue];
        CGRect square = CGRectMake(origin.x + i % width * cell, origin.y + i / width * cell, cell, cell);
        [[UIColor colorWithWhite:(i % width + i / width) % 2 ? 0.20 : 0.16 alpha:1] setFill]; UIRectFill(square);
        UIColor *color = type < colors.count ? colors[type] : UIColor.grayColor;
        [color setFill]; [[UIBezierPath bezierPathWithOvalInRect:CGRectInset(square, 4, 4)] fill];
        NSString *label = type < names.count ? names[type] : @"?";
        NSDictionary *attributes = @{NSFontAttributeName:[UIFont systemFontOfSize:MAX(12, cell * 0.30) weight:UIFontWeightBold],
            NSForegroundColorAttributeName:type == 3 ? UIColor.blackColor : UIColor.whiteColor};
        CGSize size = [label sizeWithAttributes:attributes];
        [label drawAtPoint:CGPointMake(CGRectGetMidX(square) - size.width / 2, CGRectGetMidY(square) - size.height / 2) withAttributes:attributes];
        NSString *modifier = [weak[i] boolValue] ? @"−" : [plus[i] boolValue] ? @"+" : @"";
        [modifier drawAtPoint:CGPointMake(CGRectGetMaxX(square) - 15, square.origin.y + 3)
            withAttributes:@{NSFontAttributeName:[UIFont boldSystemFontOfSize:14], NSForegroundColorAttributeName:UIColor.whiteColor}];
        if ([locks[i] boolValue]) [@"鎖" drawAtPoint:CGPointMake(square.origin.x + 4, square.origin.y + 3)
            withAttributes:@{NSFontAttributeName:[UIFont boldSystemFontOfSize:11], NSForegroundColorAttributeName:UIColor.whiteColor}];
        NSMutableArray *markers = [NSMutableArray array];
        unsigned flags = [effects[i] unsignedIntValue];
        if (spinners.count == cells && [spinners[i] boolValue]) [markers addObject:@"轉"];
        if (tape.count == cells && [tape[i] boolValue]) [markers addObject:@"封"];
        if (cloud.count == cells && [cloud[i] boolValue]) [markers addObject:@"雲"];
        if (flags & PHOrbFlagBlindTouch) [markers addObject:@"闇"];
        if (flags & PHOrbFlagBlind) [markers addObject:[blindTurns[i] unsignedIntValue] ? @"超闇" : @"闇"];
        if (flags & PHOrbFlagThorn) [markers addObject:@"刺"];
        if (flags & PHOrbFlagNail) [markers addObject:@"釘"];
        if (flags & PHOrbFlagCombo) [markers addObject:@"C"];
        if (type < PHOrbTypes && (unmatchable & (1u << type))) [markers addObject:@"禁消"];
        if (fixedStart == i + 1) [markers addObject:@"起"];
        NSString *marker = [markers componentsJoinedByString:@"·"];
        CGFloat markerSize = 10;
        NSDictionary *markerAttributes = @{NSFontAttributeName:[UIFont boldSystemFontOfSize:markerSize],
            NSForegroundColorAttributeName:UIColor.whiteColor};
        CGFloat markerWidth = [marker sizeWithAttributes:markerAttributes].width;
        if (markerWidth > cell - 4) markerSize *= (cell - 4) / markerWidth;
        [marker drawAtPoint:CGPointMake(square.origin.x + 2, CGRectGetMaxY(square) - 13)
            withAttributes:@{NSFontAttributeName:[UIFont boldSystemFontOfSize:markerSize], NSForegroundColorAttributeName:UIColor.whiteColor}];
        if ((tape.count == cells && [tape[i] boolValue]) || (flags & PHOrbFlagThorn)) {
            [UIColor.systemOrangeColor setStroke];
            UIBezierPath *border = [UIBezierPath bezierPathWithRect:CGRectInset(square, 1, 1)];
            border.lineWidth = 2; [border stroke];
        }
    }
    if (!self.path.count || self.path[0].unsignedIntegerValue >= cells) return;
    // At step 0 show the full planned trajectory on the initial board; while
    // scrubbing (through > 0) draw the traversed prefix matching the swapped orbs.
    const NSUInteger totalSteps = self.path.count - 1;
    const NSUInteger drawSteps = through > 0 ? through : totalSteps;
    CGPoint (^cellCenter)(NSUInteger) = ^CGPoint(NSUInteger idx) {
        return CGPointMake(origin.x + (idx % width + 0.5) * cell, origin.y + (idx / width + 0.5) * cell);
    };
    UIColor *(^segmentColor)(CGFloat) = ^UIColor *(CGFloat t) {
        // High-luminance spectrum: emerald green (130°) -> gold -> orange -> rose (335°).
        CGFloat deg = 130.0 - t * 155.0;
        if (deg < 0.0) deg += 360.0;
        return [UIColor colorWithHue:deg / 360.0 saturation:0.88 brightness:1.0 alpha:0.95];
    };
    const CGFloat minX = origin.x + 3.0, maxX = origin.x + width * cell - 3.0;
    const CGFloat minY = origin.y + 3.0, maxY = origin.y + height * cell - 3.0;
    CGPoint (^shiftedPoint)(CGPoint, CGFloat) = ^CGPoint(CGPoint base, CGFloat shift) {
        return CGPointMake(MIN(maxX, MAX(minX, base.x + shift)), MIN(maxY, MAX(minY, base.y + shift)));
    };
    // Validate every drawn waypoint upfront before stroking.
    for (NSUInteger i = 0; i <= drawSteps; ++i) if (self.path[i].unsignedIntegerValue >= cells) return;
    const CGFloat shadowWidth = MAX(5.0, cell * 0.14);
    const CGFloat strokeWidth = MAX(2.8, cell * 0.085);
    const CGFloat arrowLen = MAX(5.5, MIN(10.0, cell * 0.17));
    const CGFloat maxShift = cell * 0.14;
    CGFloat (^waypointShift)(NSUInteger) = ^CGFloat(NSUInteger step) {
        if (drawSteps == 0) return 0.0;
        return ((CGFloat)step / (CGFloat)drawSteps - 0.5) * maxShift;
    };
    // Pass 1: dark outline halo for every segment so shadows never bisect colored lines.
    [[UIColor colorWithWhite:0 alpha:0.72] setStroke];
    for (NSUInteger i = 0; i < drawSteps; ++i) {
        CGPoint p1 = shiftedPoint(cellCenter(self.path[i].unsignedIntegerValue), waypointShift(i));
        CGPoint p2 = shiftedPoint(cellCenter(self.path[i + 1].unsignedIntegerValue), waypointShift(i + 1));
        UIBezierPath *halo = [UIBezierPath bezierPath];
        [halo moveToPoint:p1]; [halo addLineToPoint:p2];
        halo.lineWidth = shadowWidth; halo.lineCapStyle = kCGLineCapRound; halo.lineJoinStyle = kCGLineJoinRound;
        [halo stroke];
    }
    // Pass 2: gradient-colored segments, midpoint direction arrows, and diagonal markers.
    for (NSUInteger i = 0; i < drawSteps; ++i) {
        const NSUInteger a = self.path[i].unsignedIntegerValue, b = self.path[i + 1].unsignedIntegerValue;
        const CGFloat t = drawSteps > 1 ? (CGFloat)i / (CGFloat)(drawSteps - 1) : 0.0;
        CGPoint p1 = shiftedPoint(cellCenter(a), waypointShift(i));
        CGPoint p2 = shiftedPoint(cellCenter(b), waypointShift(i + 1));
        UIColor *segColor = segmentColor(t);
        [segColor setStroke];
        UIBezierPath *seg = [UIBezierPath bezierPath];
        [seg moveToPoint:p1]; [seg addLineToPoint:p2];
        seg.lineWidth = strokeWidth; seg.lineCapStyle = kCGLineCapRound; seg.lineJoinStyle = kCGLineJoinRound;
        [seg stroke];
        CGPoint mid = CGPointMake((p1.x + p2.x) * 0.5, (p1.y + p2.y) * 0.5);
        const CGFloat angle = atan2(p2.y - p1.y, p2.x - p1.x);
        const CGFloat wing = 0.54;
        UIBezierPath *arrow = [UIBezierPath bezierPath];
        [arrow moveToPoint:CGPointMake(mid.x + arrowLen * 0.45 * cos(angle), mid.y + arrowLen * 0.45 * sin(angle))];
        [arrow addLineToPoint:CGPointMake(mid.x - arrowLen * 0.55 * cos(angle - wing), mid.y - arrowLen * 0.55 * sin(angle - wing))];
        [arrow addLineToPoint:CGPointMake(mid.x - arrowLen * 0.55 * cos(angle + wing), mid.y - arrowLen * 0.55 * sin(angle + wing))];
        [arrow closePath];
        [[UIColor colorWithWhite:0 alpha:0.65] setStroke];
        arrow.lineWidth = 1.4; [arrow stroke];
        [segColor setFill]; [arrow fill];
        const NSInteger dr = (NSInteger)(b / width) - (NSInteger)(a / width);
        const NSInteger dc = (NSInteger)(b % width) - (NSInteger)(a % width);
        if ((dr == 1 || dr == -1) && (dc == 1 || dc == -1)) {
            const CGFloat dR = MAX(2.8, cell * 0.065);
            UIBezierPath *dot = [UIBezierPath bezierPathWithOvalInRect:CGRectMake(mid.x - dR, mid.y - dR, 2 * dR, 2 * dR)];
            [UIColor.whiteColor setFill]; [dot fill];
            [[UIColor colorWithWhite:0 alpha:0.75] setStroke]; dot.lineWidth = 1.2; [dot stroke];
        }
    }
    // Start marker (green "起") and end/current marker (rose "終" or cyan "現").
    void (^drawMarker)(CGPoint, CGFloat, UIColor *, NSString *) = ^(CGPoint center, CGFloat radius, UIColor *fillColor, NSString *glyph) {
        UIBezierPath *circle = [UIBezierPath bezierPathWithOvalInRect:CGRectMake(center.x - radius, center.y - radius, 2 * radius, 2 * radius)];
        [fillColor setFill]; [circle fill];
        [UIColor.whiteColor setStroke]; circle.lineWidth = 2.0; [circle stroke];
        NSDictionary *attrs = @{NSFontAttributeName:[UIFont systemFontOfSize:MAX(9.5, radius * 1.05) weight:UIFontWeightBold],
            NSForegroundColorAttributeName:UIColor.whiteColor};
        CGSize glyphSize = [glyph sizeWithAttributes:attrs];
        [glyph drawAtPoint:CGPointMake(center.x - glyphSize.width * 0.5, center.y - glyphSize.height * 0.5) withAttributes:attrs];
    };
    const CGFloat startR = MAX(9.0, MIN(16.0, cell * 0.21));
    drawMarker(shiftedPoint(cellCenter(self.path[0].unsignedIntegerValue), waypointShift(0)), startR,
        [UIColor colorWithRed:0.08 green:0.74 blue:0.36 alpha:0.95], @"起");
    if (drawSteps > 0) {
        const BOOL atFinal = (through == 0 || through == totalSteps);
        UIColor *endColor = atFinal ? [UIColor colorWithRed:0.92 green:0.18 blue:0.44 alpha:0.95] :
            [UIColor colorWithRed:0.10 green:0.68 blue:0.90 alpha:0.95];
        drawMarker(shiftedPoint(cellCenter(self.path[drawSteps].unsignedIntegerValue), waypointShift(drawSteps)),
            MAX(8.5, MIN(15.0, cell * 0.19)), endColor, atFinal ? @"終" : @"現");
    }
}
@end

@interface PHOrbAccordionCard : UIStackView
@property(nonatomic, copy) NSString *sectionKey;
@property(nonatomic, strong) UIButton *headerButton;
@property(nonatomic, strong) UILabel *titleLabel;
@property(nonatomic, strong) UILabel *summaryLabel;
@property(nonatomic, strong) UIImageView *chevronView;
@property(nonatomic, strong) UIView *divider;
@property(nonatomic, strong) UIStackView *bodyStack;
@property(nonatomic) BOOL expanded;
- (instancetype)initWithKey:(NSString *)key title:(NSString *)title views:(NSArray<UIView *> *)views
                     target:(id)target action:(SEL)action;
- (void)setSummary:(NSString *)text color:(UIColor *)color;
@end

@implementation PHOrbAccordionCard
- (instancetype)initWithKey:(NSString *)key title:(NSString *)title views:(NSArray<UIView *> *)views
                     target:(id)target action:(SEL)action {
    if ((self = [super initWithFrame:CGRectZero])) {
        _sectionKey = [key copy];
        self.axis = UILayoutConstraintAxisVertical;
        self.spacing = 10;
        self.layoutMargins = UIEdgeInsetsMake(8, 12, 8, 12);
        self.layoutMarginsRelativeArrangement = YES;
        self.backgroundColor = UIColor.secondarySystemBackgroundColor;
        self.layer.cornerRadius = 14;
        self.layer.cornerCurve = kCACornerCurveContinuous;
        self.layer.borderWidth = 1.0;

        _headerButton = [UIButton buttonWithType:UIButtonTypeCustom];
        _headerButton.accessibilityIdentifier = [NSString stringWithFormat:@"padcheaper.orbsSection-%@", key];
        _headerButton.accessibilityLabel = title;
        _headerButton.accessibilityTraits = UIAccessibilityTraitButton | UIAccessibilityTraitHeader;
        [_headerButton.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
        [_headerButton addTarget:target action:action forControlEvents:UIControlEventTouchUpInside];

        _titleLabel = [UILabel new];
        _titleLabel.text = title;
        _titleLabel.font = [UIFont systemFontOfSize:14 weight:UIFontWeightSemibold];
        _titleLabel.textColor = UIColor.labelColor;
        _titleLabel.numberOfLines = 1;
        [_titleLabel setContentHuggingPriority:UILayoutPriorityDefaultHigh forAxis:UILayoutConstraintAxisHorizontal];
        [_titleLabel setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];

        _summaryLabel = [UILabel new];
        _summaryLabel.font = [UIFont systemFontOfSize:12 weight:UIFontWeightMedium];
        _summaryLabel.textColor = UIColor.secondaryLabelColor;
        _summaryLabel.textAlignment = NSTextAlignmentRight;
        _summaryLabel.lineBreakMode = NSLineBreakByTruncatingTail;
        _summaryLabel.numberOfLines = 1;
        _summaryLabel.accessibilityIdentifier = [NSString stringWithFormat:@"padcheaper.orbsSectionSummary-%@", key];
        [_summaryLabel setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];

        _chevronView = [UIImageView new];
        _chevronView.tintColor = UIColor.secondaryLabelColor;
        _chevronView.contentMode = UIViewContentModeScaleAspectFit;
        [_chevronView setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [_chevronView setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];

        UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:@[_titleLabel, _summaryLabel, _chevronView]];
        row.axis = UILayoutConstraintAxisHorizontal;
        row.alignment = UIStackViewAlignmentCenter;
        row.spacing = 8;
        row.userInteractionEnabled = NO;
        row.translatesAutoresizingMaskIntoConstraints = NO;
        [_headerButton addSubview:row];
        [NSLayoutConstraint activateConstraints:@[
            [row.topAnchor constraintEqualToAnchor:_headerButton.topAnchor constant:4],
            [row.bottomAnchor constraintEqualToAnchor:_headerButton.bottomAnchor constant:-4],
            [row.leadingAnchor constraintEqualToAnchor:_headerButton.leadingAnchor],
            [row.trailingAnchor constraintEqualToAnchor:_headerButton.trailingAnchor]
        ]];

        _divider = [UIView new];
        _divider.backgroundColor = [UIColor colorWithWhite:1 alpha:0.08];
        [_divider.heightAnchor constraintEqualToConstant:1.0 / MAX(1.0, UIScreen.mainScreen.scale)].active = YES;

        _bodyStack = [[UIStackView alloc] initWithArrangedSubviews:views];
        _bodyStack.axis = UILayoutConstraintAxisVertical;
        _bodyStack.spacing = 10;

        [self addArrangedSubview:_headerButton];
        [self addArrangedSubview:_divider];
        [self addArrangedSubview:_bodyStack];
        _expanded = YES;
        self.expanded = NO;
    }
    return self;
}
- (void)setExpanded:(BOOL)expanded {
    if (_expanded == expanded && self.chevronView.image != nil) return;
    _expanded = expanded;
    if (self.divider.hidden != !expanded) self.divider.hidden = !expanded;
    if (self.bodyStack.hidden != !expanded) self.bodyStack.hidden = !expanded;
    UIImageSymbolConfiguration *cfg = [UIImageSymbolConfiguration configurationWithPointSize:12 weight:UIFontWeightSemibold];
    self.chevronView.image = [UIImage systemImageNamed:expanded ? @"chevron.up" : @"chevron.down" withConfiguration:cfg];
    self.layer.borderColor = expanded ? [UIColor.systemTealColor colorWithAlphaComponent:0.42].CGColor :
        [UIColor colorWithWhite:1 alpha:0.08].CGColor;
    self.headerButton.accessibilityValue = expanded ? @"已展開" : @"已收合";
}
- (void)setSummary:(NSString *)text color:(UIColor *)color {
    self.summaryLabel.text = text ?: @"";
    self.summaryLabel.textColor = color ?: UIColor.secondaryLabelColor;
}
@end

@interface PHOrbController () <UIAdaptivePresentationControllerDelegate, UIScrollViewDelegate>
@property(nonatomic, copy) PHOverlaySnapshot snapshot;
@property(nonatomic, copy) PHOverlayAction action;
@property(nonatomic, copy) void (^close)(void);
@property(nonatomic, strong) NSDictionary *state;
@property(nonatomic, strong) PHOrbBoardView *boardView;
@property(nonatomic, strong) UILabel *status;
@property(nonatomic, strong) UILabel *position;
@property(nonatomic, strong) UILabel *availability;
@property(nonatomic, strong) UISegmentedControl *qualityControl;
@property(nonatomic, strong) UISegmentedControl *workerControl;
@property(nonatomic, strong) UILabel *qualityDescription;
@property(nonatomic, strong) UISwitch *thornPriority;
@property(nonatomic, strong) UILabel *thornDescription;
@property(nonatomic, strong) UISwitch *thornsWithHeartMatch;
@property(nonatomic, strong) UISwitch *thornFishing;
@property(nonatomic, strong) UILabel *thornFishingDescription;
@property(nonatomic, strong) UILabel *thornRecoveryDescription;
@property(nonatomic, strong) UISwitch *poisonWithHeartFour;
@property(nonatomic, strong) UILabel *poisonDescription;
@property(nonatomic, strong) UISwitch *diagonal;
@property(nonatomic, strong) UILabel *diagonalDescription;
@property(nonatomic, strong) UISwitch *cascadeShapes;
@property(nonatomic, strong) UILabel *cascadeShapesDescription;
@property(nonatomic, strong) UISwitch *assistRecoveryL;
@property(nonatomic, strong) UILabel *assistRecoveryDescription;
@property(nonatomic, strong) UISwitch *ignoreComboAbsorb;
@property(nonatomic, strong) UISwitch *waitRequiredSkill;
@property(nonatomic, strong) UILabel *waitRequiredSkillDescription;
@property(nonatomic, strong) UISwitch *ignoreSkillCooldown;
@property(nonatomic, strong) UILabel *ignoreSkillCooldownDescription;
@property(nonatomic, strong) UILabel *comboAbsorbDescription;
@property(nonatomic, strong) UISegmentedControl *goalMode;
@property(nonatomic, strong) UISegmentedControl *onceSource;
@property(nonatomic, strong) UILabel *onceSourceNote;
@property(nonatomic, strong) UIButton *editGoals;
@property(nonatomic, strong) UILabel *goalDescription;
@property(nonatomic, strong) NSLayoutConstraint *boardAspect;
@property(nonatomic) NSUInteger boardWidth, boardHeight;
@property(nonatomic, strong) UISlider *slider;
@property(nonatomic, strong) UIButton *readButton;
@property(nonatomic, strong) UIButton *executeButton;
@property(nonatomic, strong) UIButton *stopButton;
@property(nonatomic, strong) UIButton *startButton;
@property(nonatomic, strong) UIButton *fourButton;
@property(nonatomic, strong) UILabel *fourStatus;
@property(nonatomic, strong) UISwitch *fourComboFallback;
@property(nonatomic, strong) UISwitch *fourSkillRecovery;
@property(nonatomic, strong) UISwitch *fourHPRecovery;
@property(nonatomic, strong) UIButton *editRules;
@property(nonatomic, strong) UILabel *ruleDescription;
@property(nonatomic, strong) UILabel *playerDescription;
@property(nonatomic, strong) UILabel *decisionDescription;
@property(nonatomic, strong) UILabel *battleObservationDescription;
@property(nonatomic, strong) UIButton *dungeonCaptureButton, *dungeonExportButton, *dungeonCompareButton;
@property(nonatomic, strong) UILabel *dungeonDescription, *dungeonNotice;
@property(nonatomic, strong) NSURL *dungeonShareDirectory;
@property(nonatomic, strong) UIButton *editRecovery;
@property(nonatomic, strong) UILabel *recoveryDescription;
@property(nonatomic, strong) UIButton *editProfiles;
@property(nonatomic, strong) UILabel *profileDescription;
@property(nonatomic, strong) UISwitch *eightAutoStart;
@property(nonatomic, strong) UILabel *autoStartNotice;
@property(nonatomic, strong) UILabel *eightDescription, *helpNote;
@property(nonatomic, strong) UIButton *helpButton, *diagnosticsCopyButton;
@property(nonatomic, strong) UIStackView *actionBar;
@property(nonatomic, strong) PHOrbAccordionCard *fourCard, *eightCard, *boardCard, *skillCard, *dungeonCard, *helpCard;
@property(nonatomic, strong) NSArray<PHOrbAccordionCard *> *accordionCards;
@property(nonatomic, weak) UIScrollView *scrollView;
@property(nonatomic, strong) NSTimer *timer;
@property(nonatomic) NSUInteger generation;
- (void)editGoalSettings;
- (void)editGoalSettingsForManualSelection:(BOOL)manualSelection;
- (void)changeGoalMode;
@end

// One glanceable 8P summary built from eightProgress; the detailed JSON
// stays in the copied diagnostics.
static NSString *PHOrbEightProgressDescription(NSDictionary *state) {
    NSDictionary *p = state[@"eightProgress"];
    if (![p isKindOfClass:NSDictionary.class] || (![state[@"eightAutomatic"] boolValue] && ![p[@"sameMatch"] boolValue])) return @"";
    NSMutableArray *lines = [NSMutableArray array];
    NSString *floor = [p[@"floor"] unsignedIntegerValue] ? [NSString stringWithFormat:@"B%@ · ", p[@"floor"]] : @"";
    [lines addObject:[NSString stringWithFormat:@"8 人進度：%@第 %@ 回合 · 轉珠 %@ · 技能 %@", floor,
        state[@"autoTurn"] ?: @0, state[@"autoMoves"] ?: @0, state[@"autoSkills"] ?: @0]];
    NSArray *sequence = [p[@"sequence"] isKindOfClass:NSArray.class] ? p[@"sequence"] : @[];
    if (sequence.count) [lines addObject:[NSString stringWithFormat:@"%@技能 %@（已完成 %@／%lu）",
        [p[@"guideSequence"] boolValue] ? @"攻略" : @"救援", [sequence componentsJoinedByString:@"→"],
        p[@"sequenceStep"] ?: @0, (unsigned long)sequence.count]];
    if ([p[@"skillPending"] boolValue]) [lines addObject:[NSString stringWithFormat:@"等待位置 %@ 技能由遊戲確認", p[@"pendingSlot"]]];
    NSDictionary *preparation = [p[@"preparation"] isKindOfClass:NSDictionary.class] ? p[@"preparation"] : @{};
    NSString *status = [preparation[@"status"] isKindOfClass:NSString.class] ? preparation[@"status"] : @"";
    NSString *preparationText = @{@"planning":@"留珠準備：求路中", @"release-committed":@"留珠準備：已放手，等下一回合",
        @"next-turn-confirmed":@"留珠準備：已確認，按保存的轉色技能輸出",
        @"priority-declined":@"留珠準備：限時內無合格路徑，已改直接輸出"}[status];
    if (preparationText) [lines addObject:preparationText];
    NSDictionary *blocked = [p[@"lastBlocked"] isKindOfClass:NSDictionary.class] ? p[@"lastBlocked"] : @{};
    NSString *blockedMessage = [blocked[@"decision"] isKindOfClass:NSDictionary.class] ? blocked[@"decision"][@"message"] : nil;
    if ([blockedMessage isKindOfClass:NSString.class] && blockedMessage.length)
        [lines addObject:[NSString stringWithFormat:@"最近卡住（B%u）：%@", [blocked[@"wave"] unsignedIntValue] + 1, blockedMessage]];
    NSDictionary *lastStop = [p[@"lastStop"] isKindOfClass:NSDictionary.class] ? p[@"lastStop"] : @{};
    NSString *stop = lastStop[@"reason"];
    if (![state[@"automatic"] boolValue] && [stop isKindOfClass:NSString.class] && stop.length)
        [lines addObject:[NSString stringWithFormat:@"上次停止：%@", stop]];
    return [lines componentsJoinedByString:@"\n"];
}

@implementation PHOrbController
- (instancetype)initWithSnapshot:(PHOverlaySnapshot)snapshot action:(PHOverlayAction)action close:(void (^)(void))close {
    if ((self = [super init])) { _snapshot = snapshot; _action = action; _close = close; _generation = NSUIntegerMax; }
    return self;
}
- (UILabel *)label:(CGFloat)size weight:(UIFontWeight)weight {
    UILabel *label = [UILabel new]; label.font = [UIFont systemFontOfSize:size weight:weight];
    label.textColor = UIColor.labelColor; label.numberOfLines = 0; return label;
}
- (UIButton *)button:(NSString *)title selector:(SEL)selector identifier:(NSString *)identifier {
    UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
    UIButtonConfiguration *configuration = [UIButtonConfiguration tintedButtonConfiguration];
    configuration.title = title; configuration.cornerStyle = UIButtonConfigurationCornerStyleMedium;
    button.configuration = configuration; button.accessibilityIdentifier = identifier;
    [button.heightAnchor constraintGreaterThanOrEqualToConstant:48].active = YES;
    [button addTarget:self action:selector forControlEvents:UIControlEventTouchUpInside];
    return button;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
    self.view.backgroundColor = UIColor.systemBackgroundColor;
    self.view.accessibilityIdentifier = @"padcheaper.orbs";
    UIScrollView *scroll = [UIScrollView new]; scroll.translatesAutoresizingMaskIntoConstraints = NO;
    scroll.delegate = self;
    self.scrollView = scroll;
    scroll.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    [self.view addSubview:scroll];
    UILabel *title = [self label:26 weight:UIFontWeightBold]; title.text = @"自動轉珠";
    UILabel *subtitle = [self label:14 weight:UIFontWeightRegular];
    subtitle.text = @"6×5／7×6／5×4 · 單人／4 人／8 人本場 Auto";
    self.status = [self label:17 weight:UIFontWeightSemibold]; self.status.accessibilityIdentifier = @"padcheaper.orbsStatus";
    self.boardView = [PHOrbBoardView new];
    self.boardView.layer.cornerRadius = 12; self.boardView.clipsToBounds = YES;
    self.boardView.accessibilityIdentifier = @"padcheaper.orbsBoard";
    self.boardView.isAccessibilityElement = YES;
    self.boardWidth = 6; self.boardHeight = 5;
    self.boardAspect = [self.boardView.heightAnchor constraintEqualToAnchor:self.boardView.widthAnchor multiplier:5.0 / 6.0];
    self.boardAspect.active = YES;
    self.slider = [UISlider new]; self.slider.accessibilityIdentifier = @"padcheaper.orbsStep";
    self.slider.accessibilityLabel = @"路徑預覽步驟";
    [self.slider addTarget:self action:@selector(changeStep) forControlEvents:UIControlEventValueChanged];
    [self.slider.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
    self.position = [self label:14 weight:UIFontWeightMedium];
    self.readButton = [self button:@"讀盤並求路" selector:@selector(readBoard) identifier:@"padcheaper.orbsRead"];
    self.executeButton = [self button:@"執行一次" selector:@selector(execute) identifier:@"padcheaper.orbsExecute"];
    PHOrbStyleButton(self.executeButton, @"執行一次", NO);
    self.stopButton = [self button:@"停止" selector:@selector(stop) identifier:@"padcheaper.orbsStop"];
    self.stopButton.tintColor = UIColor.systemRedColor;
    [self.stopButton.widthAnchor constraintEqualToConstant:96].active = YES;
    self.startButton = [self button:@"開始連續轉珠" selector:@selector(startAutomatic) identifier:@"padcheaper.orbsStart"];
    UIButton *stageOpen = [self button:@"開啟推進面板" selector:@selector(showStage) identifier:@"padcheaper.orbsStageOpen"];
    self.fourButton = [self button:@"4P 配對打一場" selector:@selector(startFour) identifier:@"padcheaper.orbsFourStart"];
    self.fourStatus = [self label:13 weight:UIFontWeightRegular];
    self.fourStatus.accessibilityIdentifier=@"padcheaper.orbsFourStatus";
    UILabel *fourHelp=[self label:13 weight:UIFontWeightRegular];
    fourHelp.text=@"先開啟 4 人對戰大廳。Auto 比較三批候選，選四名隊員。房主等全員就緒後開始，結算即停止。\n"
        @"敵方行動結束後重讀盤面與 HP。缺珠或 Combo 不足時檢查轉色技。HP ≤ 50% 時評估可補至少 10% 最大 HP 的回復技。若 HP 高於 25% 且能消有效四心，先求四心路線，隊長條件求路失敗再評估回血。\n"
        @"每盤最多嘗試一技。手動「轉一次」只轉珠。可隨時停止。";
    self.fourComboFallback=[UISwitch new]; self.fourSkillRecovery=[UISwitch new];
    self.fourComboFallback.accessibilityIdentifier=@"padcheaper.orbsFourComboFallback";
    self.fourSkillRecovery.accessibilityIdentifier=@"padcheaper.orbsFourSkillRecovery";
    UILabel *fourComboTitle=[self label:14 weight:UIFontWeightMedium]; fourComboTitle.text=@"4P 條件不足時改求攻擊／高 Combo";
    UILabel *fourSkillTitle=[self label:14 weight:UIFontWeightMedium]; fourSkillTitle.text=@"4P 本場 Auto 條件不足先用轉色技";
    self.fourComboFallback.accessibilityLabel=fourComboTitle.text; self.fourSkillRecovery.accessibilityLabel=fourSkillTitle.text;
    [self.fourComboFallback addTarget:self action:@selector(changeFourComboFallback) forControlEvents:UIControlEventValueChanged];
    [self.fourSkillRecovery addTarget:self action:@selector(changeFourSkillRecovery) forControlEvents:UIControlEventValueChanged];
    UIStackView *fourComboRow=PHOrbSwitchRow(fourComboTitle,self.fourComboFallback);
    UIStackView *fourSkillRow=PHOrbSwitchRow(fourSkillTitle,self.fourSkillRecovery);
    self.fourHPRecovery=[UISwitch new];
    self.fourHPRecovery.accessibilityIdentifier=@"padcheaper.orbsFourHPRecovery";
    UILabel *fourHPTitle=[self label:14 weight:UIFontWeightMedium]; fourHPTitle.text=@"4P 本場 Auto 低血量使用回復技";
    self.fourHPRecovery.accessibilityLabel=fourHPTitle.text;
    [self.fourHPRecovery addTarget:self action:@selector(changeFourHPRecovery) forControlEvents:UIControlEventValueChanged];
    UIStackView *fourHPRow=PHOrbSwitchRow(fourHPTitle,self.fourHPRecovery);
    self.editRules = [self button:@"編輯自動技能規則" selector:@selector(editSkillRules) identifier:@"padcheaper.orbsRuleEdit"];
    self.ruleDescription = [self label:13 weight:UIFontWeightRegular];
    self.ruleDescription.accessibilityIdentifier = @"padcheaper.orbsRuleDescription";
    self.playerDescription = [self label:13 weight:UIFontWeightMedium];
    self.playerDescription.accessibilityIdentifier = @"padcheaper.orbsPlayerStatus";
    self.decisionDescription = [self label:13 weight:UIFontWeightRegular];
    self.decisionDescription.accessibilityIdentifier = @"padcheaper.orbsDecisions";
    self.battleObservationDescription = [self label:13 weight:UIFontWeightRegular];
    self.battleObservationDescription.accessibilityIdentifier = @"padcheaper.orbsBattleObservation";
    self.dungeonCaptureButton = [self button:@"收集全層資料" selector:@selector(captureDungeon) identifier:@"padcheaper.orbsDungeonCapture"];
    self.dungeonExportButton = [self button:@"匯出關卡 JSON…" selector:@selector(exportDungeon:) identifier:@"padcheaper.orbsDungeonExport"];
    self.dungeonCompareButton = [self button:@"隊伍對比" selector:@selector(openDungeonComparison) identifier:@"padcheaper.orbsDungeonCompare"];
    self.dungeonDescription = [self label:13 weight:UIFontWeightRegular];
    self.dungeonDescription.accessibilityIdentifier = @"padcheaper.orbsDungeonDescription";
    self.dungeonNotice = [self label:13 weight:UIFontWeightRegular];
    self.dungeonNotice.accessibilityIdentifier = @"padcheaper.orbsDungeonNotice";
    self.editRecovery = [self button:@"低血時的心珠目標" selector:@selector(editRecoverySettings) identifier:@"padcheaper.orbsRecoveryEdit"];
    self.recoveryDescription = [self label:13 weight:UIFontWeightRegular];
    self.recoveryDescription.accessibilityIdentifier = @"padcheaper.orbsRecoveryDescription";
    self.editProfiles = [self button:@"隊伍／關卡策略" selector:@selector(editProfileSettings) identifier:@"padcheaper.orbsProfileEdit"];
    self.profileDescription = [self label:13 weight:UIFontWeightRegular];
    self.profileDescription.accessibilityIdentifier = @"padcheaper.orbsProfileDescription";
    self.eightAutoStart = [UISwitch new]; self.eightAutoStart.accessibilityIdentifier = @"padcheaper.orbsEightAutoStart";
    self.eightAutoStart.accessibilityLabel = @"8 人倒數後自動開始";
    [self.eightAutoStart addTarget:self action:@selector(changeEightAutoStart) forControlEvents:UIControlEventValueChanged];
    UILabel *autoStartTitle = [self label:15 weight:UIFontWeightMedium]; autoStartTitle.text = @"8 人倒數後自動開始";
    UIStackView *autoStartRow = PHOrbSwitchRow(autoStartTitle, self.eightAutoStart);
    UILabel *autoStartHelp = [self label:13 weight:UIFontWeightRegular]; autoStartHelp.textColor = UIColor.secondaryLabelColor;
    autoStartHelp.text = @"全域設定，切換後儲存。每場只啟動一次；手動停止後，本場不再自動開始。只接續目前這場，不會入場或再戰。";
    self.autoStartNotice = [self label:13 weight:UIFontWeightRegular]; self.autoStartNotice.textColor = UIColor.systemRedColor;
    self.autoStartNotice.accessibilityIdentifier = @"padcheaper.orbsAutoStartNotice";
    UILabel *qualityTitle = [self label:15 weight:UIFontWeightMedium]; qualityTitle.text = @"求路品質";
    self.qualityControl = [[UISegmentedControl alloc] initWithItems:@[@"快速", @"均衡", @"深入"]];
    self.qualityControl.accessibilityIdentifier = @"padcheaper.orbsQuality";
    self.qualityControl.accessibilityLabel = @"求路品質";
    [self.qualityControl.heightAnchor constraintGreaterThanOrEqualToConstant:36].active = YES;
    [self.qualityControl addTarget:self action:@selector(changeQuality) forControlEvents:UIControlEventValueChanged];
    self.qualityDescription = [self label:13 weight:UIFontWeightRegular];
    self.qualityDescription.accessibilityIdentifier = @"padcheaper.orbsQualityDescription";
    UILabel *workerTitle = [self label:15 weight:UIFontWeightMedium];
    workerTitle.text = @"求路執行緒上限（本次啟動）";
    NSMutableArray *workerTitles = [NSMutableArray array];
    for (NSNumber *limit in PHOrbSolverThreadChoices())
        [workerTitles addObject:limit.unsignedIntegerValue ? limit.stringValue : @"自動"];
    self.workerControl = [[UISegmentedControl alloc] initWithItems:workerTitles];
    self.workerControl.accessibilityIdentifier = @"padcheaper.orbsWorkers";
    self.workerControl.accessibilityLabel = workerTitle.text;
    [self.workerControl.heightAnchor constraintGreaterThanOrEqualToConstant:36].active = YES;
    [self.workerControl addTarget:self action:@selector(changeWorkers) forControlEvents:UIControlEventValueChanged];
    UILabel *diagonalTitle = [self label:15 weight:UIFontWeightMedium]; diagonalTitle.text = @"允許斜向轉珠";
    self.diagonal = [UISwitch new];
    self.diagonal.accessibilityIdentifier = @"padcheaper.orbsDiagonal";
    self.diagonal.accessibilityLabel = diagonalTitle.text;
    [self.diagonal addTarget:self action:@selector(changeDiagonal) forControlEvents:UIControlEventValueChanged];
    UIStackView *diagonalRow = PHOrbSwitchRow(diagonalTitle, self.diagonal);
    self.diagonalDescription = [self label:13 weight:UIFontWeightRegular];
    self.diagonalDescription.accessibilityIdentifier = @"padcheaper.orbsDiagonalDescription";
    UILabel *cascadeTitle = [self label:15 weight:UIFontWeightMedium]; cascadeTitle.text = @"允許盤內掉落形狀";
    self.cascadeShapes = [UISwitch new];
    self.cascadeShapes.accessibilityIdentifier = @"padcheaper.orbsCascadeShapes";
    self.cascadeShapes.accessibilityLabel = cascadeTitle.text;
    [self.cascadeShapes addTarget:self action:@selector(changeCascadeShapes) forControlEvents:UIControlEventValueChanged];
    UIStackView *cascadeRow = PHOrbSwitchRow(cascadeTitle,self.cascadeShapes);
    self.cascadeShapesDescription = [self label:13 weight:UIFontWeightRegular];
    self.cascadeShapesDescription.accessibilityIdentifier = @"padcheaper.orbsCascadeShapesDescription";
    UILabel *thornTitle = [self label:15 weight:UIFontWeightMedium]; thornTitle.text = @"荊棘盤優先 Combo";
    self.thornPriority = [UISwitch new];
    self.thornPriority.accessibilityIdentifier = @"padcheaper.orbsThornPriority";
    self.thornPriority.accessibilityLabel = thornTitle.text;
    [self.thornPriority addTarget:self action:@selector(changeThornPriority) forControlEvents:UIControlEventValueChanged];
    UIStackView *thornRow = PHOrbSwitchRow(thornTitle, self.thornPriority);
    self.thornDescription = [self label:13 weight:UIFontWeightRegular];
    self.thornDescription.accessibilityIdentifier = @"padcheaper.orbsThornDescription";
    UILabel *thornRecoveryTitle = [self label:15 weight:UIFontWeightMedium]; thornRecoveryTitle.text = @"荊棘盤心三連即可";
    self.thornsWithHeartMatch = [UISwitch new];
    self.thornsWithHeartMatch.accessibilityIdentifier = @"padcheaper.orbsThornsWithHeartMatch";
    self.thornsWithHeartMatch.accessibilityLabel = thornRecoveryTitle.text;
    [self.thornsWithHeartMatch addTarget:self action:@selector(changeThornRecovery) forControlEvents:UIControlEventValueChanged];
    UIStackView *thornRecoveryRow = PHOrbSwitchRow(thornRecoveryTitle, self.thornsWithHeartMatch);
    self.thornRecoveryDescription = [self label:13 weight:UIFontWeightRegular];
    self.thornRecoveryDescription.accessibilityIdentifier = @"padcheaper.orbsThornRecoveryDescription";
    UILabel *thornFishingTitle = [self label:15 weight:UIFontWeightMedium]; thornFishingTitle.text = @"荊棘盤允許取色";
    self.thornFishing = [UISwitch new];
    self.thornFishing.accessibilityIdentifier = @"padcheaper.orbsThornFishing";
    self.thornFishing.accessibilityLabel = thornFishingTitle.text;
    [self.thornFishing addTarget:self action:@selector(changeThornFishing) forControlEvents:UIControlEventValueChanged];
    UIStackView *thornFishingRow = PHOrbSwitchRow(thornFishingTitle,self.thornFishing);
    self.thornFishingDescription = [self label:13 weight:UIFontWeightRegular];
    self.thornFishingDescription.accessibilityIdentifier = @"padcheaper.orbsThornFishingDescription";
    UILabel *poisonTitle = [self label:15 weight:UIFontWeightMedium]; poisonTitle.text = @"心四連時允許消毒／猛毒";
    self.poisonWithHeartFour = [UISwitch new];
    self.poisonWithHeartFour.accessibilityIdentifier = @"padcheaper.orbsPoisonWithHeartFour";
    self.poisonWithHeartFour.accessibilityLabel = poisonTitle.text;
    [self.poisonWithHeartFour addTarget:self action:@selector(changePoisonPolicy) forControlEvents:UIControlEventValueChanged];
    UIStackView *poisonRow = PHOrbSwitchRow(poisonTitle, self.poisonWithHeartFour);
    self.poisonDescription = [self label:13 weight:UIFontWeightRegular];
    self.poisonDescription.accessibilityIdentifier = @"padcheaper.orbsPoisonDescription";
    UILabel *assistTitle = [self label:15 weight:UIFontWeightMedium]; assistTitle.text = @"武裝無效時補 L";
    self.assistRecoveryL = [UISwitch new];
    self.assistRecoveryL.accessibilityIdentifier = @"padcheaper.orbsAssistRecoveryL";
    self.assistRecoveryL.accessibilityLabel = assistTitle.text;
    [self.assistRecoveryL addTarget:self action:@selector(changeAssistRecovery) forControlEvents:UIControlEventValueChanged];
    UIStackView *assistRow = PHOrbSwitchRow(assistTitle, self.assistRecoveryL);
    self.assistRecoveryDescription = [self label:13 weight:UIFontWeightRegular];
    self.assistRecoveryDescription.accessibilityIdentifier = @"padcheaper.orbsAssistRecoveryDescription";
    UILabel *comboTitle = [self label:15 weight:UIFontWeightMedium]; comboTitle.text = @"無視 Combo 吸收";
    self.ignoreComboAbsorb = [UISwitch new];
    self.ignoreComboAbsorb.accessibilityIdentifier = @"padcheaper.orbsIgnoreComboAbsorb";
    self.ignoreComboAbsorb.accessibilityLabel = comboTitle.text;
    [self.ignoreComboAbsorb addTarget:self action:@selector(changeComboAbsorbPolicy) forControlEvents:UIControlEventValueChanged];
    UIStackView *comboRow = PHOrbSwitchRow(comboTitle, self.ignoreComboAbsorb);
    self.comboAbsorbDescription = [self label:13 weight:UIFontWeightRegular];
    self.comboAbsorbDescription.accessibilityIdentifier = @"padcheaper.orbsComboAbsorbDescription";
    UILabel *waitTitle = [self label:15 weight:UIFontWeightMedium]; waitTitle.text = @"必要技能冷卻時嘗試耐久";
    self.waitRequiredSkill = [UISwitch new];
    self.waitRequiredSkill.accessibilityIdentifier = @"padcheaper.orbsWaitRequiredSkill";
    self.waitRequiredSkill.accessibilityLabel = waitTitle.text;
    [self.waitRequiredSkill addTarget:self action:@selector(changeRequiredSkillWait) forControlEvents:UIControlEventValueChanged];
    UIStackView *waitRow = PHOrbSwitchRow(waitTitle,self.waitRequiredSkill);
    self.waitRequiredSkillDescription = [self label:13 weight:UIFontWeightRegular];
    self.waitRequiredSkillDescription.accessibilityIdentifier = @"padcheaper.orbsWaitRequiredSkillDescription";
    UILabel *cooldownTitle = [self label:15 weight:UIFontWeightMedium];
    cooldownTitle.text = @"單人技能忽略 CD（除錯）";
    self.ignoreSkillCooldown = [UISwitch new];
    self.ignoreSkillCooldown.accessibilityIdentifier = @"padcheaper.orbsIgnoreSkillCooldown";
    self.ignoreSkillCooldown.accessibilityLabel = cooldownTitle.text;
    [self.ignoreSkillCooldown addTarget:self action:@selector(changeIgnoreSkillCooldown) forControlEvents:UIControlEventValueChanged];
    UIStackView *cooldownRow = PHOrbSwitchRow(cooldownTitle, self.ignoreSkillCooldown);
    self.ignoreSkillCooldownDescription = [self label:13 weight:UIFontWeightRegular];
    self.ignoreSkillCooldownDescription.accessibilityIdentifier = @"padcheaper.orbsIgnoreSkillCooldownDescription";
    self.ignoreSkillCooldownDescription.textColor = UIColor.secondaryLabelColor;
    self.goalMode = [[UISegmentedControl alloc] initWithItems:@[@"高 Combo", @"指定形狀", @"隊長盤面"]];
    UILabel *onceTitle = [self label:15 weight:UIFontWeightMedium]; onceTitle.text = @"手動「轉一次」的目標";
    self.onceSource = [[UISegmentedControl alloc] initWithItems:@[@"嚴格設定", @"智慧攻守", @"跟隨模板"]];
    self.onceSource.accessibilityIdentifier = @"padcheaper.orbsOnceSource"; self.onceSource.accessibilityLabel = onceTitle.text;
    [self.onceSource addTarget:self action:@selector(changeOnceSource) forControlEvents:UIControlEventValueChanged];
    self.onceSourceNote = [self label:13 weight:UIFontWeightRegular];
    self.goalMode.accessibilityIdentifier = @"padcheaper.orbsGoalMode"; self.goalMode.accessibilityLabel = @"求路目標";
    [self.goalMode.heightAnchor constraintGreaterThanOrEqualToConstant:36].active = YES;
    [self.goalMode addTarget:self action:@selector(changeGoalMode) forControlEvents:UIControlEventValueChanged];
    self.editGoals = [self button:@"編輯形狀與珠色" selector:@selector(editGoalSettings) identifier:@"padcheaper.orbsGoalEdit"];
    self.goalDescription = [self label:13 weight:UIFontWeightRegular];
    self.goalDescription.accessibilityIdentifier = @"padcheaper.orbsGoalDescription";
    self.availability = [self label:13 weight:UIFontWeightRegular];
    self.availability.accessibilityIdentifier = @"padcheaper.orbsAvailability";
    UILabel *note = [self label:13 weight:UIFontWeightRegular]; note.textColor = UIColor.secondaryLabelColor;
    note.accessibilityIdentifier = @"padcheaper.orbsHelpNote"; note.hidden = YES; self.helpNote = note;
    self.helpButton = [self button:@"顯示使用說明" selector:@selector(toggleHelp) identifier:@"padcheaper.orbsHelp"];
    self.diagnosticsCopyButton = [self button:@"複製診斷" selector:@selector(copyDiagnostics) identifier:@"padcheaper.orbsCopyDiagnostics"];
    for (UIButton *secondary in @[self.editProfiles, self.editRules, self.editRecovery, self.editGoals,
            self.dungeonExportButton, self.dungeonCompareButton, self.helpButton, self.diagnosticsCopyButton])
        PHOrbStyleButton(secondary, secondary.configuration.title, NO);
    PHOrbStyleButton(self.startButton, @"開始連續轉珠", YES);
    // SF Symbols (all iOS 13+) make the actions distinguishable at a glance.
    // Keep titles and symbols together when the button style changes.
    NSDictionary<NSString *, NSArray *> *symbols = @{
        @"viewfinder":@[self.readButton,@"讀盤並求路"], @"play.fill":@[self.executeButton,@"執行一次"],
        @"stop.fill":@[self.stopButton,@"停止"], @"repeat":@[self.startButton,@"開始連續轉珠"],
        @"wand.and.stars":@[self.editRules,@"編輯自動技能規則"], @"tray.and.arrow.down":@[self.dungeonCaptureButton,@"收集全層資料"],
        @"square.and.arrow.up":@[self.dungeonExportButton,@"匯出關卡 JSON…"], @"chart.bar":@[self.dungeonCompareButton,@"隊伍對比"],
        @"heart":@[self.editRecovery,@"低血時的心珠目標"], @"slider.horizontal.3":@[self.editProfiles,@"隊伍／關卡策略"],
        @"questionmark.circle":@[self.helpButton,@"顯示使用說明"], @"doc.on.doc":@[self.diagnosticsCopyButton,@"複製診斷"]};
    [symbols enumerateKeysAndObjectsUsingBlock:^(NSString *name, NSArray *entry, BOOL *stop) {
        UIButton *button = entry[0]; UIButtonConfiguration *configuration = button.configuration;
        configuration.title = entry[1]; configuration.image = [UIImage systemImageNamed:name];
        configuration.imagePadding = 6;
        configuration.preferredSymbolConfigurationForImage =
            [UIImageSymbolConfiguration configurationWithTextStyle:UIFontTextStyleSubheadline];
        button.configuration = configuration;
    }];
    self.eightDescription = [self label:13 weight:UIFontWeightMedium];
    self.eightDescription.accessibilityIdentifier = @"padcheaper.orbsEightProgress"; self.eightDescription.hidden = YES;
    note.text = @"單人 Auto 依技能規則處理；8 人 Auto 依選用的活動策略核對固定隊伍、開技及樓層目標，通用設定只轉珠。每次技能生效後重新讀盤。只處理目前這場，結算、離場或手動操作即停止。\n\n浮動按鈕在求路、技能動畫與等待回合時都可停止；已啟動的技能由遊戲完成。\n\n預覽顯示雲及暗闇下的真實珠色；路徑避開封條與轉轉。荊棘可在目前 HP 足以承受且首消有心四連時接觸；回復足夠的隊伍可開啟「心三連即可」。上方另可設定優先 Combo 或較少傷害。轉轉按全部可能色序核對目標；不可消及最少消珠限制按遊戲規則處理。毒／猛毒預設避開消除；可為回復足夠的隊伍開啟心四連消毒。邪魔可消，爆彈須首批全消。留在盤上的毒不會爆炸。\n\n一般預計 Combo 不含天降、隊長及 Combo 珠加算；8 人活動另列已核對的隊長加算。弱化珠照常判定消除，不估算傷害、回復量或精確總分。未知珠型或尚未核對的效果仍會停止。\n\n3／4／8 人與已確認的 3 人單人續玩支援浮動「轉一次」，需在自己的操作窗口按下，完成後停止。8 人另可按 Auto 接續本場；3／4 人保持轉一次。多人避開有傷害的荊棘；單人技能規則、開場、低血補心與武裝 L 回復不套用至 8 人活動。";
    UIButton *close = [self button:@"返回遊戲" selector:@selector(closePage) identifier:@"padcheaper.orbsClose"];
    PHOrbStyleButton(close, @"返回遊戲", NO);
    [close.widthAnchor constraintEqualToConstant:100].active = YES;
    UIStackView *header = [[UIStackView alloc] initWithArrangedSubviews:@[title, close]];
    header.axis = UILayoutConstraintAxisHorizontal; header.spacing = 12; header.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:header];
    UIStackView *manualActions = [[UIStackView alloc] initWithArrangedSubviews:@[self.readButton, self.executeButton]];
    manualActions.axis = UILayoutConstraintAxisHorizontal; manualActions.spacing = 10;
    manualActions.distribution = UIStackViewDistributionFillEqually;
    UIStackView *autoActions = [[UIStackView alloc] initWithArrangedSubviews:@[self.startButton, self.stopButton]];
    autoActions.spacing = 10;
    UIStackView *actions = [[UIStackView alloc] initWithArrangedSubviews:@[autoActions, manualActions]];
    actions.axis = UILayoutConstraintAxisVertical; actions.spacing = 10; actions.translatesAutoresizingMaskIntoConstraints = NO;
    self.actionBar = actions; // One row in compact height; see -viewWillLayoutSubviews.
    [self.view addSubview:actions];
    UIStackView *dungeonActions = [[UIStackView alloc] initWithArrangedSubviews:@[self.dungeonExportButton,self.dungeonCompareButton]];
    dungeonActions.spacing = 10; dungeonActions.distribution = UIStackViewDistributionFillEqually;
    UIStackView *helpActions = [[UIStackView alloc] initWithArrangedSubviews:@[self.helpButton,self.diagnosticsCopyButton]];
    helpActions.spacing = 10; helpActions.distribution = UIStackViewDistributionFillEqually;
    // What matters during a battle (state, preview, why it stopped) comes
    // first; settings that are changed between battles fold into single-open
    // accordion cards with live summary badges to keep scrolling compact.
    self.fourCard = [self accordion:@"four" title:@"4 人オートマッチ · 一場"
                              views:@[self.fourButton,fourSkillRow,fourHPRow,fourComboRow,fourHelp,self.fourStatus]];
    self.eightCard = [self accordion:@"eight" title:@"8 人自動開始 · 全域"
                               views:@[autoStartRow, autoStartHelp, self.autoStartNotice]];
    self.boardCard = [self accordion:@"board" title:@"盤面與求路" views:@[qualityTitle, self.qualityControl,
        self.qualityDescription, workerTitle, self.workerControl, diagonalRow, self.diagonalDescription,
        cascadeRow, self.cascadeShapesDescription, thornRow, self.thornDescription,
        thornRecoveryRow, self.thornRecoveryDescription, thornFishingRow, self.thornFishingDescription, poisonRow,
        self.poisonDescription, comboRow, self.comboAbsorbDescription, self.goalMode, self.editGoals, self.goalDescription,
        onceTitle, self.onceSource, self.onceSourceNote]];
    self.skillCard = [self accordion:@"skill" title:@"技能與回復" views:@[self.editRules, self.ruleDescription,
        cooldownRow, self.ignoreSkillCooldownDescription, waitRow,
        self.waitRequiredSkillDescription, self.editRecovery, self.recoveryDescription, self.playerDescription, assistRow,
        self.assistRecoveryDescription]];
    self.dungeonCard = [self accordion:@"dungeon" title:@"關卡資料" views:@[self.dungeonCaptureButton, dungeonActions,
        self.dungeonDescription, self.dungeonNotice, self.battleObservationDescription]];
    self.helpCard = [self accordion:@"help" title:@"說明與診斷" views:@[helpActions, note]];
    self.accordionCards = @[self.fourCard, self.eightCard, self.boardCard, self.skillCard, self.dungeonCard, self.helpCard];
    UIStackView *stack = [[UIStackView alloc] initWithArrangedSubviews:@[subtitle,
        [self section:@"本場" views:@[self.status, self.boardView, self.slider, self.position, self.availability,
            self.eightDescription, self.decisionDescription]],
        [self section:@"策略選用" views:@[self.editProfiles, self.profileDescription]],
        [self section:@"單人未通關推進" views:@[stageOpen]],
        self.fourCard, self.eightCard, self.boardCard, self.skillCard, self.dungeonCard, self.helpCard]];
    stack.axis = UILayoutConstraintAxisVertical; stack.spacing = 16; stack.translatesAutoresizingMaskIntoConstraints = NO;
    [scroll addSubview:stack];
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [header.topAnchor constraintEqualToAnchor:safe.topAnchor constant:12],
        [header.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
        [header.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
        [actions.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:20],
        [actions.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20],
        [actions.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-12],
        [scroll.topAnchor constraintEqualToAnchor:header.bottomAnchor constant:10],
        [scroll.bottomAnchor constraintEqualToAnchor:actions.topAnchor constant:-12],
        [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor], [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [stack.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor constant:8],
        [stack.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-24],
        [stack.centerXAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.centerXAnchor],
        [stack.leadingAnchor constraintGreaterThanOrEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor constant:20],
        [stack.trailingAnchor constraintLessThanOrEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor constant:-20],
        [stack.widthAnchor constraintLessThanOrEqualToConstant:440]
    ]];
    NSLayoutConstraint *width = [stack.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor constant:-40];
    width.priority = UILayoutPriorityDefaultHigh; width.active = YES;
    [self refresh];
}
// A rounded inset-grouped card with a small heading; hidden rows collapse.
- (UIStackView *)section:(NSString *)title views:(NSArray<UIView *> *)views {
    UILabel *heading = [self label:13 weight:UIFontWeightSemibold];
    heading.text = title; heading.textColor = UIColor.secondaryLabelColor; heading.accessibilityTraits = UIAccessibilityTraitHeader;
    UIStackView *card = [[UIStackView alloc] initWithArrangedSubviews:[@[heading] arrayByAddingObjectsFromArray:views]];
    card.axis = UILayoutConstraintAxisVertical; card.spacing = 10;
    card.layoutMargins = UIEdgeInsetsMake(12, 12, 14, 12); card.layoutMarginsRelativeArrangement = YES;
    card.backgroundColor = UIColor.secondarySystemBackgroundColor;
    card.layer.cornerRadius = 14; card.layer.cornerCurve = kCACornerCurveContinuous;
    return card;
}
- (PHOrbAccordionCard *)accordion:(NSString *)key title:(NSString *)title views:(NSArray<UIView *> *)views {
    return [[PHOrbAccordionCard alloc] initWithKey:key title:title views:views target:self action:@selector(toggleAccordion:)];
}
- (void)toggleAccordion:(UIButton *)sender {
    PHOrbAccordionCard *tapped = nil;
    for (PHOrbAccordionCard *card in self.accordionCards) {
        if (card.headerButton == sender) { tapped = card; break; }
    }
    if (!tapped) return;
    const BOOL willExpand = !tapped.expanded;
    void (^apply)(void) = ^{
        for (PHOrbAccordionCard *card in self.accordionCards) card.expanded = (card == tapped && willExpand);
        [self.view layoutIfNeeded];
    };
    if (self.view.window) {
        [UIView animateWithDuration:0.20 delay:0 options:UIViewAnimationOptionBeginFromCurrentState | UIViewAnimationOptionCurveEaseInOut
                         animations:apply completion:nil];
    } else {
        apply();
    }
}
- (void)viewWillLayoutSubviews {
    [super viewWillLayoutSubviews];
    // Landscape iPhones have little height: keep the four actions on one row
    // so the scrolling content is not squeezed under two button rows.
    const BOOL compact = self.traitCollection.verticalSizeClass == UIUserInterfaceSizeClassCompact;
    self.actionBar.axis = compact ? UILayoutConstraintAxisHorizontal : UILayoutConstraintAxisVertical;
    self.actionBar.distribution = compact ? UIStackViewDistributionFillEqually : UIStackViewDistributionFill;
}
- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    self.timer = [NSTimer timerWithTimeInterval:0.15 target:self selector:@selector(refreshIfIdle) userInfo:nil repeats:YES];
    // A snapshot serializes Orb history on the main thread. Keep this timer
    // out of touch tracking and refresh once when scroll motion settles.
    [NSRunLoop.mainRunLoop addTimer:self.timer forMode:NSDefaultRunLoopMode];
}
- (void)viewWillDisappear:(BOOL)animated { [super viewWillDisappear:animated]; [self.timer invalidate]; self.timer = nil; }
- (void)refreshIfIdle {
    if (self.scrollView.tracking || self.scrollView.dragging || self.scrollView.decelerating) return;
    [self refresh];
}
- (void)refresh {
    NSDictionary *state = self.snapshot()[@"orbState"] ?: @{};
    self.state = state;
    if (!self.isViewLoaded) return;
    self.status.text = [state[@"multiplayerMessage"] length] ? [NSString stringWithFormat:@"%@\n%@",
        state[@"message"] ?: @"等待初始化", state[@"multiplayerMessage"]] : state[@"message"] ?: @"等待初始化";
    // Phase colour reads at a glance: working, needs attention, or fault.
    NSString *phase = [state[@"phase"] isKindOfClass:NSString.class] ? state[@"phase"] : @"";
    self.status.textColor = ([state[@"inputFault"] boolValue] || [phase isEqual:@"fault"]) ? UIColor.systemRedColor :
        [phase isEqual:@"blocked"] ? UIColor.systemOrangeColor :
        ([@[@"reading",@"solving",@"preview",@"arming",@"running",@"releasing"] containsObject:phase] ||
            [state[@"automatic"] boolValue]) ? UIColor.systemGreenColor : UIColor.labelColor;
    self.readButton.enabled = [state[@"canRead"] boolValue]; self.executeButton.enabled = [state[@"canExecute"] boolValue];
    self.stopButton.enabled = [state[@"canStop"] boolValue];
    self.startButton.enabled = [state[@"canStart"] boolValue];
    self.fourButton.enabled = [state[@"canStartFour"] boolValue];
    NSDictionary *four=state[@"fourPlayerAuto"] ?: @{};
    self.fourStatus.text=[four[@"selectionReason"] length] ? [NSString stringWithFormat:@"%@\n%@",four[@"message"],four[@"selectionReason"]] : four[@"message"];
    self.editProfiles.enabled = [state[@"canSetProfiles"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSDictionary *profiles = state[@"profiles"] ?: PHOrbDefaultProfiles();
    self.fourComboFallback.enabled=self.fourSkillRecovery.enabled=self.fourHPRecovery.enabled=self.editProfiles.enabled;
    self.fourComboFallback.on=!profiles[@"fourComboFallback"] || [profiles[@"fourComboFallback"] boolValue];
    self.fourSkillRecovery.on=!profiles[@"fourSkillRecovery"] || [profiles[@"fourSkillRecovery"] boolValue];
    self.fourHPRecovery.on=!profiles[@"fourHPRecovery"] || [profiles[@"fourHPRecovery"] boolValue];
    self.onceSource.enabled = self.editProfiles.enabled;
    self.onceSource.selectedSegmentIndex = [profiles[@"onceFollowsTemplate"] boolValue] ? 2 : [profiles[@"onceSmartPlanning"] boolValue] ? 1 : 0;
    self.onceSourceNote.text = self.onceSource.selectedSegmentIndex == 2 ?
        @"單人固定攻略停在求路時，只轉已確認步驟的這一盤。不開技、不續跑；無法確認步驟就不出手。" : self.onceSource.selectedSegmentIndex == 1 ?
        @"一般單人及 3 人（含單人續玩）：依當前隊長、HP、隊員攻擊與有效覺醒規劃。4 人依單邊隊長與五位隊員比較首批輸出，尚未估算特殊消珠分數。只轉這一盤、不開技，不追加吸收或解除目標。8 人請選嚴格設定。" :
        @"照上方高 Combo、指定形狀或隊長盤面求路，保留必要目標；不自動改求攻守或帶入固定樓層步驟。";
    self.eightAutoStart.enabled = self.editProfiles.enabled;
    self.eightAutoStart.on = [profiles[@"eightAutoStart"] boolValue];
    self.autoStartNotice.text = state[@"autoStartMessage"] ?: @"";
    self.autoStartNotice.hidden = !self.autoStartNotice.text.length;
    NSDictionary *profile = [state[@"automatic"] boolValue] ? state[@"activeProfile"] : PHOrbProfileNamed(profiles, profiles[@"selected"]);
    BOOL activity = profile[@"activity"] != nil;
    BOOL eight = [state[@"eightAutomatic"] boolValue] || [state[@"multiplayer"][@"kind"] unsignedIntValue] == PHOrbMultiplayerEight;
    const BOOL solo = !eight && ![state[@"multiplayerActive"] boolValue] &&
        ![four[@"active"] boolValue] && ![four[@"inputStaged"] boolValue];
    const BOOL ignoreCooldown = solo && [state[@"ignoreSkillCooldown"] boolValue];
    NSString *profileMessage = state[@"profileMessage"];
    self.profileDescription.text = profileMessage.length ? profileMessage : [NSString stringWithFormat:@"%@%@",
        profile[@"name"] ?: @"通用設定", [profiles[@"autoSelect"] boolValue] ? @" · 開始時自動配對" : @""];
    self.profileDescription.textColor = profileMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    if (activity) self.profileDescription.text = [self.profileDescription.text stringByAppendingFormat:@"\n%@ · B1 高 Combo 優先",
        PHOrbEightGuideEnabled(profile[@"activity"]) ? @"按攻略先開技" : @"現盤優先，缺珠才開技"];
    if (activity && [profiles[@"autoSelect"] boolValue] && ignoreCooldown)
        self.profileDescription.text = [self.profileDescription.text stringByAppendingString:@"\n單人 Auto 會忽略技能 CD（除錯）"];
    if ([state[@"opening"][@"count"] unsignedIntegerValue]) self.profileDescription.text =
        [self.profileDescription.text stringByAppendingFormat:@"\n開場進度 %@／%@%@", state[@"opening"][@"completed"],
            state[@"opening"][@"count"], [state[@"opening"][@"inFlight"] boolValue] ? @" · 等待確認" : @""];
    self.editRules.enabled = !activity && !eight && [state[@"canSetRules"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSMutableArray *ruleLines = [NSMutableArray array];
    if (activity) [ruleLines addObject:@"技能依活動設定的樓層序列處理；每次生效後重讀盤面。"];
    else if (eight) [ruleLines addObject:@"8 人通用設定只轉珠；匯入並選用活動策略後才自動開技。"];
    else if ([state[@"rules"] count]) {
        NSUInteger enabled = 0;
        for (NSDictionary *rule in state[@"rules"]) if ([rule[@"enabled"] boolValue]) ++enabled;
        [ruleLines addObject:[NSString stringWithFormat:@"%lu 條規則，已啟用 %lu 條 · 點入查看順序與條件",
            (unsigned long)[state[@"rules"] count], (unsigned long)enabled]];
    }
    if (!ruleLines.count) [ruleLines addObject:@"尚無一般技能規則。開場與固定攻略依所選策略開技。"];
    if ([state[@"automatic"] boolValue]) [ruleLines addObject:[NSString stringWithFormat:@"連續第 %@ 回合 · 已轉珠 %@ 次 · 已確認技能 %@ 次",
        state[@"autoTurn"], state[@"autoMoves"], state[@"autoSkills"]]];
    for (NSDictionary *rule in state[@"rules"]) if ([rule[@"enabled"] boolValue] && [rule[@"intervalMode"] isEqual:@"accepted"]) {
        if ([state[@"automatic"] boolValue] && [state[@"ruleTiming"][@"observedTurn"] unsignedIntegerValue]) [ruleLines addObject:[NSString stringWithFormat:
            @"同場策略已觀察至第 %@ 回合；施放間隔在停止重開後保留", state[@"ruleTiming"][@"observedTurn"]]];
        break;
    }
    if ([state[@"obstacles"] length]) [ruleLines addObject:[NSString stringWithFormat:@"目前盤面：%@", state[@"obstacles"]]];
    NSString *ruleMessage = state[@"ruleMessage"];
    self.ruleDescription.text = ruleMessage.length ? ruleMessage : [ruleLines componentsJoinedByString:@"\n"];
    self.ruleDescription.textColor = ruleMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.playerDescription.text = state[@"playerStatus"] ?: @"";
    self.playerDescription.hidden = !self.playerDescription.text.length;
    self.battleObservationDescription.text = state[@"battleObservationDescription"] ?: @"";
    self.battleObservationDescription.hidden = !self.battleObservationDescription.text.length;
    NSDictionary *dungeon = state[@"dungeonReport"] ?: @{};
    self.dungeonCaptureButton.enabled = ![state[@"multiplayerActive"] boolValue];
    self.dungeonExportButton.enabled = [dungeon[@"available"] boolValue] && !self.dungeonShareDirectory;
    self.dungeonCompareButton.enabled = [dungeon[@"available"] boolValue] && self.compareDungeon != nil && !self.presentedViewController;
    if ([dungeon[@"available"] boolValue]) {
        NSString *progress = [dungeon[@"allDefinitionsCaptured"] boolValue] ? @"全層行動定義已收集" :
            [dungeon[@"allFloorsCaptured"] boolValue] ? @"部分行動定義缺失，已標記" : @"等待穩定盤面繼續收集";
        self.dungeonDescription.text = [NSString stringWithFormat:@"關卡 %@－%@：%@／%@ 層 · %@\n已保存 %@ 筆實戰狀態。離場後可匯出；再進新一場會更換紀錄。",
            dungeon[@"dungeon"], dungeon[@"floor"], dungeon[@"capturedFloors"], dungeon[@"totalFloors"], progress, dungeon[@"samples"]];
    } else self.dungeonDescription.text = @"進入單人關卡後收集本次載入的所有樓層、敵人與行動定義。轉珠及技能操作會暫停收集；資料保留至下一場或程式關閉。";
    self.dungeonNotice.hidden = !self.dungeonNotice.text.length;
    NSMutableArray *decisions = [NSMutableArray array];
    NSArray *rows = eight ? @[] : state[@"ruleDecisions"] ?: @[];
    if (rows.count) [decisions addObject:[NSString stringWithFormat:@"最近技能判斷 · 第 %@ 回合", state[@"decisionTurn"] ?: @0]];
    if (rows.count && state[@"decisionContextCurrent"] && ![state[@"decisionContextCurrent"] boolValue])
        [decisions addObject:@"以下保留先前技能判斷；目前戰鬥尚未確認或隊長已變更。"];
    NSArray *details = state[@"ruleDecisionDetails"] ?: @[];
    for (NSUInteger i = 0; i < rows.count; ++i) {
        NSUInteger rule = i < details.count ? [details[i][@"rule"] unsignedIntegerValue] : i + 1;
        NSString *position = i < details.count ? [NSString stringWithFormat:@"（位置 %@）", details[i][@"slot"]] : @"";
        [decisions addObject:[NSString stringWithFormat:@"規則 %lu%@：%@", (unsigned long)rule, position, rows[i]]];
    }
    if ([state[@"automationLog"] count]) {
        [decisions addObject:@"近期事件"];
        [decisions addObjectsFromArray:state[@"automationLog"]];
    }
    self.decisionDescription.text = [decisions componentsJoinedByString:@"\n"];
    self.decisionDescription.hidden = !decisions.count;
    // Solo skill rules, low-HP hearts and assist L never apply to 8P or an
    // activity profile, and dungeon capture is solo-only: hide those cards
    // instead of showing a page of disabled controls during a match.
    self.skillCard.hidden = activity || eight;
    self.dungeonCard.hidden = [state[@"multiplayerActive"] boolValue] && ![dungeon[@"available"] boolValue];
    self.eightDescription.text = eight ? PHOrbEightProgressDescription(state) : @"";
    self.eightDescription.hidden = !self.eightDescription.text.length;
    self.editRecovery.enabled = !activity && !eight && [state[@"canSetRecovery"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *recoveryMessage = state[@"recoveryMessage"];
    NSMutableArray *recoveryLines = [NSMutableArray arrayWithObject:PHOrbRecoveryDescription(state[@"recovery"] ?: PHOrbDefaultRecovery())];
    if ([state[@"recoveryStatus"] length]) {
        if ([state[@"recoveryTurn"] unsignedIntegerValue])
            [recoveryLines addObject:[NSString stringWithFormat:@"最近心珠判斷 · 第 %@ 回合", state[@"recoveryTurn"]]];
        [recoveryLines addObject:state[@"recoveryStatus"]];
    }
    self.recoveryDescription.text = recoveryMessage.length ? recoveryMessage : [recoveryLines componentsJoinedByString:@"\n"];
    self.recoveryDescription.textColor = recoveryMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    NSArray *qualities = @[@"fast", @"balanced", @"thorough"];
    NSUInteger quality = [qualities indexOfObject:state[@"quality"] ?: @"balanced"];
    if (quality == NSNotFound) quality = 1;
    self.qualityControl.selectedSegmentIndex = (NSInteger)quality;
    self.qualityControl.enabled = [state[@"canSetQuality"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSUInteger workerIndex = [PHOrbSolverThreadChoices() indexOfObject:state[@"solverThreads"] ?: @0];
    self.workerControl.selectedSegmentIndex = workerIndex == NSNotFound ? 0 : (NSInteger)workerIndex;
    self.workerControl.enabled = [state[@"canSetSolverThreads"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *qualityMessage = state[@"qualityMessage"];
    self.qualityDescription.text = qualityMessage.length ? qualityMessage :
        @[@"較快取得路徑，適合一般回合。", @"兼顧求路速度與搜尋範圍。", @"搜尋更多候選路徑，需要等候較久；不保證 Combo 一定較高。"][quality];
    self.qualityDescription.textColor = qualityMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.diagonal.on = [state[@"diagonal"] boolValue];
    self.diagonal.enabled = [state[@"canSetDiagonal"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *diagonalMessage = state[@"diagonalMessage"];
    self.diagonalDescription.text = diagonalMessage.length ? diagonalMessage : self.diagonal.on ?
        @"求路可使用相鄰斜格，可能縮短路徑或減少荊棘接觸；搜尋方向增加，同樣時間內不保證更快達標。每步確認遊戲實際交換後才繼續。" :
        @"預設只走上下左右。開啟後可走八方向，消除與形狀仍按橫直規則；設定會與目前策略一同儲存。";
    self.diagonalDescription.textColor = diagonalMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.cascadeShapes.on = [state[@"allowCascadeShapes"] boolValue];
    self.cascadeShapes.enabled = [state[@"canSetCascadeShapes"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *cascadeMessage = state[@"cascadeShapesMessage"];
    self.cascadeShapesDescription.text = cascadeMessage.length ? cascadeMessage :
        @"預設關閉。單人普通盤可依既有珠預測掉落後的形狀／剛好顆數；不預測新天降，新珠可能改變實際形狀。首消回復、加算、固定計畫及轉轉盤維持原規則，設定隨策略儲存。";
    self.cascadeShapesDescription.textColor = cascadeMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.thornPriority.on = [state[@"thornComboPriority"] boolValue];
    self.thornPriority.enabled = [state[@"canSetThornPolicy"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *thornMessage = state[@"thornPolicyMessage"];
    self.thornDescription.text = thornMessage.length ? thornMessage : self.thornPriority.on ?
        @"優先較高 Combo，同 Combo 再選較少傷害。仍需符合下方回復條件，且目前 HP 撐得過整條路徑；不預支消心回血。" :
        @"目前優先較少荊棘傷害。開啟後可用承受範圍內的接觸換取更多 Combo，適合能充分回血的隊伍。";
    self.thornDescription.textColor = thornMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.thornsWithHeartMatch.on = [state[@"allowThornsWithHeartMatch"] boolValue];
    self.thornsWithHeartMatch.enabled = self.thornPriority.enabled;
    self.thornRecoveryDescription.text = thornMessage.length ? thornMessage : self.thornsWithHeartMatch.on ?
        @"全部轉轉相位都需首消有效心珠組（三顆以上，依遊戲最少消珠限制）。採用你確認的隊伍回復能力；整條路徑仍不可致死，消毒及指定心四連要求不變。" :
        @"目前碰荊棘要求首消心四連。確認這隊心三連已能充分回血後開啟；設定會與目前策略一同儲存，不會自動估算回復量。";
    self.thornRecoveryDescription.textColor = thornMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.thornFishing.on = [state[@"allowThornFishing"] boolValue];
    self.thornFishing.enabled = self.thornPriority.enabled;
    self.thornFishingDescription.text = thornMessage.length ? thornMessage :
        @"僅單人。確認這隊能充分回血後開啟，允許在荊棘盤等待轉轉取色；碰荊棘仍需符合上方心珠政策，且目前 HP 撐得過整條路徑。";
    self.thornFishingDescription.textColor = thornMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.poisonWithHeartFour.on = [state[@"allowPoisonWithHeartFour"] boolValue];
    self.poisonWithHeartFour.enabled = [state[@"canSetPoisonPolicy"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *poisonMessage = state[@"poisonPolicyMessage"];
    self.poisonDescription.text = poisonMessage.length ? poisonMessage : self.poisonWithHeartFour.on ?
        @"全部轉轉相位都有首消心四連時允許消毒／猛毒，優先目標及較高 Combo。採用你確認的隊伍回復能力；邪魔可消，爆彈須首消全消。" :
        @"目前避免一般毒及猛毒消除。確認這隊首消心四連可充分回血後開啟；設定會與目前策略一同儲存。";
    self.poisonDescription.textColor = poisonMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.assistRecoveryL.on = [state[@"assistRecoveryL"] boolValue];
    self.assistRecoveryL.enabled = !activity && !eight && [state[@"canSetAssistRecovery"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *assistMessage = state[@"assistRecoveryMessage"];
    NSString *assistStatus = state[@"assistRecoveryStatus"];
    self.assistRecoveryDescription.text = assistMessage.length ? assistMessage : assistStatus.length ? assistStatus :
        @"單人武裝回復：按有效潛覺與 L 覺醒選色；完整確認雙隊長條件時暫時簡化一般輸出目標，受傷時優先配合有效心四回復。固定攻略保留必要條件；解除後恢復原目標。";
    self.assistRecoveryDescription.textColor = assistMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.ignoreComboAbsorb.on = [state[@"ignoreComboAbsorb"] boolValue];
    self.ignoreComboAbsorb.enabled = !activity && !eight && !profile[@"fixedPlan"] &&
        ![state[@"multiplayerActive"] boolValue] && [state[@"canSetComboAbsorbPolicy"] boolValue] &&
        ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    NSString *comboMessage = state[@"comboAbsorbPolicyMessage"];
    self.comboAbsorbDescription.text = comboMessage.length ? comboMessage :
        @"僅一般單人 Auto：略過 Combo 吸收的額外求路條件與停止判斷，保留指定形狀及自訂 Combo 目標。敵人仍可能吸收傷害；固定樓層計畫及多人不適用。設定隨目前策略儲存。";
    self.comboAbsorbDescription.textColor = comboMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    self.ignoreSkillCooldown.on = !activity && ignoreCooldown;
    self.ignoreSkillCooldown.enabled = !activity && solo && [state[@"canSetIgnoreSkillCooldown"] boolValue] &&
        ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    if (!solo) self.ignoreSkillCooldownDescription.text = @"多人及 3 人續玩期間停用，回到單人後沿用本次設定。";
    else if ([state[@"inputFault"] boolValue]) self.ignoreSkillCooldownDescription.text = @"輸入異常，請完整重啟遊戲後再設定。";
    else if (!self.ignoreSkillCooldown.enabled) self.ignoreSkillCooldownDescription.text = @"目前鎖定，請在單人 Auto 開始前調整。";
    else self.ignoreSkillCooldownDescription.text = @"僅本次啟動有效。單人 Auto 可依一般規則、開場或固定攻略提前開技。"
        @"手動接續開場仍按原生 CD。提前使用武裝技須指定武裝。";
    self.waitRequiredSkill.on = [state[@"waitRequiredSkill"] boolValue];
    self.waitRequiredSkill.enabled = self.ignoreComboAbsorb.enabled;
    NSString *waitMessage = state[@"requiredSkillWaitMessage"];
    self.waitRequiredSkillDescription.text = waitMessage.length ? waitMessage :
        @"僅一般單人 Auto。必要的解吸收、傷害無效、覺醒無效或不可消本體技冷卻時，依當下有效隊長減傷與回復來源嘗試耐久，每回合重查；就緒後優先施放。不可消可用有效二體攻擊＋回復潛覺處理。預設關閉，隨策略儲存；減傷發動不保證能承受所有敵招。";
    self.waitRequiredSkillDescription.textColor = waitMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    NSString *mode = state[@"goalMode"] ?: @"combo";
    NSUInteger modeIndex = [@[@"combo", @"manual", @"leaders"] indexOfObject:mode];
    self.goalMode.selectedSegmentIndex = modeIndex == NSNotFound ? 0 : (NSInteger)modeIndex;
    self.goalMode.enabled = !activity && [state[@"canSetGoals"] boolValue] && ![state[@"busy"] boolValue] && ![state[@"inputFault"] boolValue];
    BOOL leaderMode = [mode isEqual:@"leaders"];
    BOOL liveLeaders = leaderMode && [state[@"multiplayerActive"] boolValue] && ![state[@"busy"] boolValue];
    NSDictionary *plan = (liveLeaders ? state[@"liveLeaderPlan"] : state[@"goalPlan"]) ?: @{};
    NSArray *editableGoals = plan[@"baseGoals"] ?: plan[@"enemyCounterBaseGoals"] ?: plan[@"assistRecoveryBaseGoals"] ?: plan[@"goals"];
    self.editGoals.hidden = ![mode isEqual:@"manual"] && !(leaderMode && [plan[@"available"] boolValue] && editableGoals.count);
    self.editGoals.enabled = self.goalMode.enabled;
    UIButtonConfiguration *editConfig = self.editGoals.configuration;
    editConfig.title = leaderMode ? @"用這些條件自訂" : @"編輯形狀與珠色"; self.editGoals.configuration = editConfig;
    NSArray *activeGoals = plan[@"goals"], *hits = state[@"goalHits"];
    BOOL hasGoalResults = !liveLeaders && [state[@"path"] count] && activeGoals.count && hits.count == activeGoals.count;
    NSMutableArray *goalLines = [NSMutableArray array];
    if ([plan[@"teamTurnFallback"] count] && [plan[@"teamTurnReason"] length])
        [goalLines addObject:plan[@"teamTurnReason"]];
    if (activity && !hasGoalResults) {
        [goalLines addObject:plan[@"message"] ?: @"盤面目標依活動設定的樓層處理；開始後核對本層狀態。"];
    } else if (leaderMode) {
        [goalLines addObjectsFromArray:plan[@"leaders"] ?: @[]];
        if (!hasGoalResults) [goalLines addObject:plan[@"message"] ?: @"讀盤後，從目前隊長／助人帶入可辨識的盤面條件。"];
        [goalLines addObjectsFromArray:plan[@"unsupported"] ?: @[]];
    } else if (!hasGoalResults) [goalLines addObject:PHOrbGoalsDescription([mode isEqual:@"manual"] ? state[@"goals"] : @[])];
    if (hasGoalResults) {
        for (NSUInteger i = 0; i < activeGoals.count; ++i) {
            BOOL met = [hits[i] unsignedIntegerValue] >= [activeGoals[i][@"count"] unsignedIntegerValue];
            [goalLines addObject:[NSString stringWithFormat:@"%@ %@（%@／%@）", met ? @"✓" : @"未達成：",
                PHOrbGoalDescriptionForScope(activeGoals[i],[state[@"cascadeShapesEffective"] boolValue]), hits[i], activeGoals[i][@"count"]]];
        }
    }
    if ([state[@"allowCascadeShapes"] boolValue]) [goalLines addObject:[state[@"cascadeShapesEffective"] boolValue] ?
        ([state[@"cascadeRefillPossible"] boolValue] ? @"盤內堆疊已啟用：依既有珠預測掉落形狀；新天降可能接上或改變形狀，不保證實際結果。" :
        @"盤內堆疊已啟用：本盤已確認無天降，可計入既有珠掉落後的形狀。") :
        @"本盤未符合盤內掉落條件，形狀仍只算首消。"];
    if ([state[@"enemyCounterStatus"] length]) [goalLines addObject:state[@"enemyCounterStatus"]];
    if ([plan[@"totalComboMessage"] length]) [goalLines addObject:plan[@"totalComboMessage"]];
    else if ([state[@"minimumTotalCombo"] unsignedIntValue]) [goalLines addObject:[NSString stringWithFormat:
        @"總 Combo 至少 %@（讀盤後核對隊長、徽章及技能加減算）",state[@"minimumTotalCombo"]]];
    if ([plan[@"warning"] length]) [goalLines addObject:plan[@"warning"]];
    else if (leaderMode) [goalLines addObject:@"僅規劃珠型與最低門檻，不代表完整隊長技已發動。"];
    NSString *goalMessage = state[@"goalMessage"];
    self.goalDescription.text = goalMessage.length ? goalMessage : [goalLines componentsJoinedByString:@"\n"];
    self.goalDescription.textColor = goalMessage.length ? UIColor.systemRedColor : UIColor.secondaryLabelColor;
    // Update live summary badges on all collapsible accordion cards.
    if ([four[@"active"] boolValue]) {
        [self.fourCard setSummary:@"執行中" color:UIColor.systemGreenColor];
    } else {
        NSMutableArray *fourTags = [NSMutableArray array];
        if (self.fourSkillRecovery.on) [fourTags addObject:@"補技"];
        if (self.fourHPRecovery.on) [fourTags addObject:@"回血"];
        if (self.fourComboFallback.on) [fourTags addObject:@"備案"];
        [self.fourCard setSummary:fourTags.count ? [fourTags componentsJoinedByString:@"·"] : @"全關" color:UIColor.secondaryLabelColor];
    }
    if (self.autoStartNotice.text.length) {
        [self.eightCard setSummary:self.eightAutoStart.on ? @"已開 · 提示" : @"已關 · 提示" color:UIColor.systemOrangeColor];
    } else {
        [self.eightCard setSummary:self.eightAutoStart.on ? @"已開啟" : @"已關閉"
                             color:self.eightAutoStart.on ? UIColor.systemGreenColor : UIColor.secondaryLabelColor];
    }
    const BOOL boardError = qualityMessage.length || diagonalMessage.length || cascadeMessage.length ||
        thornMessage.length || poisonMessage.length || comboMessage.length || goalMessage.length;
    if (boardError) {
        [self.boardCard setSummary:@"未能儲存" color:UIColor.systemRedColor];
    } else {
        NSArray *qNames = @[@"快速", @"平衡", @"深入"];
        NSArray *mNames = @[@"高 C", @"自訂", @"隊長"];
        NSMutableArray *boardTags = [NSMutableArray arrayWithObjects:qNames[quality], mNames[modeIndex == NSNotFound ? 0 : modeIndex], nil];
        if (self.diagonal.on) [boardTags addObject:@"斜轉"];
        if (self.cascadeShapes.on) [boardTags addObject:@"掉落"];
        if (self.poisonWithHeartFour.on) [boardTags addObject:@"毒4心"];
        if (self.ignoreComboAbsorb.on) [boardTags addObject:@"無視C吸"];
        [self.boardCard setSummary:[boardTags componentsJoinedByString:@" · "] color:UIColor.secondaryLabelColor];
    }
    const BOOL skillError = ruleMessage.length || recoveryMessage.length || assistMessage.length || waitMessage.length;
    if (skillError) {
        [self.skillCard setSummary:self.ignoreSkillCooldown.on ? @"忽略 CD · 策略未能儲存" : @"未能儲存" color:UIColor.systemRedColor];
    } else {
        NSUInteger enabledRules = 0;
        for (NSDictionary *rule in state[@"rules"]) if ([rule[@"enabled"] boolValue]) ++enabledRules;
        NSMutableArray *skillTags = [NSMutableArray arrayWithObject:enabledRules ?
            [NSString stringWithFormat:@"%lu 條啟用", (unsigned long)enabledRules] : @"無規則"];
        if (self.ignoreSkillCooldown.on) [skillTags insertObject:@"忽略 CD" atIndex:0];
        if (self.assistRecoveryL.on) [skillTags addObject:@"補 L"];
        if (self.waitRequiredSkill.on) [skillTags addObject:@"耐久"];
        [self.skillCard setSummary:[skillTags componentsJoinedByString:@" · "]
                            color:self.ignoreSkillCooldown.on ? UIColor.systemOrangeColor : UIColor.secondaryLabelColor];
    }
    if ([dungeon[@"available"] boolValue]) {
        [self.dungeonCard setSummary:[NSString stringWithFormat:@"%@／%@ 層", dungeon[@"capturedFloors"] ?: @0, dungeon[@"totalFloors"] ?: @0]
                               color:[dungeon[@"allDefinitionsCaptured"] boolValue] ? UIColor.systemGreenColor : UIColor.secondaryLabelColor];
    } else {
        [self.dungeonCard setSummary:@"待收集" color:UIColor.secondaryLabelColor];
    }
    [self.helpCard setSummary:self.helpNote.hidden ? @"說明 · 複製診斷" : @"說明展開中" color:UIColor.secondaryLabelColor];
    self.availability.text = [state[@"inputFault"] boolValue] ? @"輸入恢復未通過，請完整重啟遊戲後再試。" :
        ![state[@"canRead"] boolValue] && ![state[@"busy"] boolValue] ? @"等待遊戲校驗與登入後即可讀盤。" :
        ![state[@"enabled"] boolValue] ? @"預覽可使用；執行需要先開啟 PC 面板的功能總開關。" :
        [state[@"phase"] isEqual:@"preview"] && state[@"hazardsSafe"] && ![state[@"hazardsSafe"] boolValue] ?
            @"這條路徑未通過目前消毒、爆彈或荊棘條件，只供預覽；請查看上方原因。" :
        [state[@"phase"] isEqual:@"preview"] && [state[@"goalCount"] unsignedIntegerValue] && ![state[@"goalsMet"] boolValue] ?
            @"這條路徑未達成全部目標，只供預覽；提高品質或調整條件後重新讀盤。" :
        [state[@"multiplayer"][@"kind"] unsignedIntValue] == PHOrbMultiplayerEight ?
            @"8 人可按 Auto 連續處理本場；選用活動策略後會核對固定隊伍並開技，結算時停止。" :
        [state[@"multiplayerActive"] boolValue] ? @"3／4 人請使用浮動「轉一次」；每次重新讀取本機盤面，完成後停止。" :
        [state[@"phase"] isEqual:@"preview"] && ![state[@"canExecute"] boolValue] ? @"目前無法執行，請重新讀盤並確認操作時間。" : @"";
    NSUInteger generation = [state[@"generation"] unsignedIntegerValue];
    NSDictionary *board = state[@"board"] ?: @{};
    NSArray *path = state[@"path"] ?: @[];
    const BOOL boardChanged = ![self.boardView.board isEqualToDictionary:board] ||
        ![self.boardView.path isEqualToArray:path];
    const BOOL generationChanged = generation != self.generation;
    if (boardChanged) {
        self.boardView.board = board; self.boardView.path = path;
        NSUInteger width = [board[@"width"] unsignedIntegerValue], height = [board[@"height"] unsignedIntegerValue];
        if (PHOrbDimensionsSupported((unsigned)width, (unsigned)height) && (width != self.boardWidth || height != self.boardHeight)) {
            self.boardAspect.active = NO;
            self.boardAspect = [self.boardView.heightAnchor constraintEqualToAnchor:self.boardView.widthAnchor multiplier:(CGFloat)height / width];
            self.boardAspect.active = YES; self.boardWidth = width; self.boardHeight = height;
        }
        self.slider.maximumValue = path.count > 0 ? path.count - 1 : 0;
        self.slider.enabled = path.count > 1;
    }
    if (generationChanged) { self.generation = generation; self.slider.value = 0; }
    if (boardChanged || generationChanged) [self changeStep];
    else self.boardView.accessibilityValue = state[@"obstacles"] ?: @"";
}
- (void)refreshAfterScrolling {
    if (!self.timer.valid) return;
    [self refresh];
    // The default-mode timer may already be overdue after a long drag.
    self.timer.fireDate = [NSDate dateWithTimeIntervalSinceNow:self.timer.timeInterval];
}
- (void)scrollViewDidEndDragging:(UIScrollView *)scrollView willDecelerate:(BOOL)decelerate {
    if (!decelerate) [self refreshAfterScrolling];
}
- (void)scrollViewDidEndDecelerating:(UIScrollView *)scrollView { [self refreshAfterScrolling]; }
- (void)scrollViewDidEndScrollingAnimation:(UIScrollView *)scrollView { [self refreshAfterScrolling]; }
- (void)changeStep {
    self.slider.value = roundf(self.slider.value);
    self.boardView.step = (NSUInteger)self.slider.value;
    NSArray *path = self.boardView.path;
    NSUInteger width = [self.boardView.board[@"width"] unsignedIntegerValue], height = [self.boardView.board[@"height"] unsignedIntegerValue];
    if (PHOrbDimensionsSupported((unsigned)width, (unsigned)height) && path.count && self.boardView.step < path.count) {
        NSUInteger start = [path[0] unsignedIntegerValue], current = [path[self.boardView.step] unsignedIntegerValue];
        self.position.text = [NSString stringWithFormat:@"第 %lu／%lu 步 · 起點：上起 %lu 列、左起 %lu 格\n目前：上起 %lu 列、左起 %lu 格",
            (unsigned long)self.boardView.step, (unsigned long)(path.count - 1), (unsigned long)(start / width + 1),
            (unsigned long)(start % width + 1), (unsigned long)(current / width + 1), (unsigned long)(current % width + 1)];
    } else self.position.text = @"由畫面頂部向下、左邊向右讀取";
    self.boardView.accessibilityLabel = self.position.text;
    self.boardView.accessibilityValue = self.state[@"obstacles"] ?: @"";
    [self.boardView setNeedsDisplay];
}
- (void)readBoard { self.action(@"orbsRead", nil); [self refresh]; }
- (void)captureDungeon {
    self.action(@"orbsDungeonCapture",nil);
    self.dungeonNotice.text = @"已開始收集。停在可轉珠的盤面即可收集全層，不需要逐層通關。";
    [self refresh];
}
- (void)clearDungeonShare {
    if (self.dungeonShareDirectory) [NSFileManager.defaultManager removeItemAtURL:self.dungeonShareDirectory error:NULL];
    self.dungeonShareDirectory = nil;
}
- (void)openDungeonComparison {
    if (!self.dungeonCompareButton.enabled || self.presentedViewController || !self.compareDungeon) return;
    NSString *request = NSUUID.UUID.UUIDString;
    self.action(@"orbsDungeonCompare",request);
    NSDictionary *result = self.snapshot()[@"orbState"][@"dungeonComparisonResult"];
    self.action(@"orbsDungeonComparisonTaken",request);
    if (![result[@"requestID"] isEqual:request] || ![result[@"ok"] boolValue] || ![result[@"report"] isKindOfClass:NSDictionary.class]) {
        self.dungeonNotice.text = [result[@"requestID"] isEqual:request] ? result[@"message"] : @"尚未取得對比資料，請稍後重試。";
        [self refresh]; return;
    }
    void (^open)(NSDictionary *) = [self.compareDungeon copy];
    open(result[@"report"]);
}
- (void)dealloc {
    if (_dungeonShareDirectory) [NSFileManager.defaultManager removeItemAtURL:_dungeonShareDirectory error:NULL];
}
- (void)exportDungeon:(UIButton *)sender {
    if (self.presentedViewController) return;
    NSString *request = NSUUID.UUID.UUIDString;
    self.action(@"orbsDungeonExport",request);
    NSDictionary *result = self.snapshot()[@"orbState"][@"dungeonExportResult"];
    if (![result[@"requestID"] isEqual:request] || ![result[@"ok"] boolValue]) {
        self.dungeonNotice.text = [result[@"requestID"] isEqual:request] ? result[@"message"] : @"關卡匯出尚未完成，請稍後重試。";
        [self refresh]; return;
    }
    [self clearDungeonShare];
    self.dungeonShareDirectory = [NSURL fileURLWithPath:result[@"directoryPath"] isDirectory:YES];
    NSURL *file = [NSURL fileURLWithPath:result[@"filePath"]];
    self.dungeonNotice.text = result[@"message"];
    UIActivityViewController *activity = [[UIActivityViewController alloc] initWithActivityItems:@[file] applicationActivities:nil];
    activity.view.accessibilityIdentifier = @"padcheaper.orbsDungeonShareSheet";
    activity.popoverPresentationController.sourceView = sender;
    activity.popoverPresentationController.sourceRect = sender.bounds;
    __weak PHOrbController *weakSelf = self;
    activity.completionWithItemsHandler = ^(UIActivityType type, BOOL completed, NSArray *items, NSError *error) {
        (void)type; (void)items;
        PHOrbController *controller = weakSelf; [controller clearDungeonShare];
        controller.dungeonNotice.text = error ? @"分享未完成，可重新匯出。" : completed ? @"關卡資料已分享。" : @"已取消分享，收集的資料仍保留。";
        [controller refresh];
    };
    activity.presentationController.delegate = self;
    [self presentViewController:activity animated:YES completion:nil];
    [self refresh];
}
- (void)presentationControllerDidDismiss:(UIPresentationController *)presentationController {
    if ([presentationController.presentedViewController isKindOfClass:UIActivityViewController.class]) {
        [self clearDungeonShare]; [self refresh];
    }
}
- (void)changeQuality {
    NSInteger index = self.qualityControl.selectedSegmentIndex;
    if (index >= 0 && index < 3 && self.qualityControl.enabled) self.action(@"orbsQuality", @[@"fast", @"balanced", @"thorough"][(NSUInteger)index]);
    [self refresh];
}
- (void)changeWorkers {
    NSInteger index = self.workerControl.selectedSegmentIndex;
    NSArray<NSNumber *> *limits = PHOrbSolverThreadChoices();
    if (index >= 0 && (NSUInteger)index < limits.count && self.workerControl.enabled)
        self.action(@"orbsWorkers", limits[(NSUInteger)index]);
    [self refresh];
}
- (void)changeThornPriority {
    if (self.thornPriority.enabled) self.action(@"orbsThornPriority", @(self.thornPriority.on));
    [self refresh];
}
- (void)changeThornFishing {
    if (self.thornFishing.enabled) self.action(@"orbsThornFishing", @(self.thornFishing.on));
    [self refresh];
}
- (void)changeThornRecovery {
    if (self.thornsWithHeartMatch.enabled) self.action(@"orbsThornsWithHeartMatch", @(self.thornsWithHeartMatch.on));
    [self refresh];
}
- (void)changeDiagonal {
    if (self.diagonal.enabled) self.action(@"orbsDiagonal", @(self.diagonal.on));
    [self refresh];
}
- (void)changeCascadeShapes {
    if (self.cascadeShapes.enabled) self.action(@"orbsCascadeShapes",@(self.cascadeShapes.on));
    [self refresh];
}
- (void)changeAssistRecovery {
    if (self.assistRecoveryL.enabled) self.action(@"orbsAssistRecoveryL", @(self.assistRecoveryL.on));
    [self refresh];
}
- (void)changeComboAbsorbPolicy {
    if (self.ignoreComboAbsorb.enabled) self.action(@"orbsIgnoreComboAbsorb", @(self.ignoreComboAbsorb.on));
    [self refresh];
}
- (void)changeRequiredSkillWait {
    if (self.waitRequiredSkill.enabled) self.action(@"orbsWaitRequiredSkill",@(self.waitRequiredSkill.on));
    [self refresh];
}
- (void)changeIgnoreSkillCooldown {
    if (self.ignoreSkillCooldown.enabled) self.action(@"orbsIgnoreSkillCooldown", @(self.ignoreSkillCooldown.on));
    [self refresh];
}
- (void)changePoisonPolicy {
    if (self.poisonWithHeartFour.enabled) self.action(@"orbsPoisonWithHeartFour", @(self.poisonWithHeartFour.on));
    [self refresh];
}
- (void)changeGoalMode {
    NSInteger index = self.goalMode.selectedSegmentIndex;
    if (index < 0 || index > 2) return;
    [self refresh];
    if (!self.goalMode.enabled) return;
    NSString *mode = @[@"combo", @"manual", @"leaders"][(NSUInteger)index];
    NSArray *goals = self.state[@"goals"] ?: @[];
    if ([mode isEqual:@"manual"] && !goals.count) { [self editGoalSettingsForManualSelection:YES]; return; }
    self.action(@"orbsGoals", @{@"mode":mode, @"goals":goals}); [self refresh];
}
- (void)editGoalSettings {
    [self editGoalSettingsForManualSelection:NO];
}
- (void)editGoalSettingsForManualSelection:(BOOL)manualSelection {
    // A tap can arrive between periodic refreshes. Copy only the current
    // available leader plan; a new manual draft does not depend on it.
    [self refresh];
    if (!self.goalMode.enabled || self.presentedViewController) return;
    BOOL copyLeaders = !manualSelection && [self.state[@"goalMode"] isEqual:@"leaders"];
    BOOL liveLeaders = copyLeaders && [self.state[@"multiplayerActive"] boolValue];
    NSDictionary *plan = liveLeaders ? self.state[@"liveLeaderPlan"] : self.state[@"goalPlan"];
    NSArray *baseGoals = plan[@"baseGoals"] ?: plan[@"enemyCounterBaseGoals"] ?: plan[@"assistRecoveryBaseGoals"] ?: plan[@"goals"];
    if (copyLeaders && (![plan[@"available"] boolValue] || !baseGoals.count)) return;
    NSArray *goals = copyLeaders ? baseGoals : self.state[@"goals"];
    if (!goals.count) goals = @[@{@"kind":@"l", @"colors":@63, @"count":@1, @"length":@0}];
    __weak PHOrbController *weakSelf = self;
    PHOrbGoalEditor *editor = [[PHOrbGoalEditor alloc] initWithGoals:goals save:^NSString *(NSArray *saved) {
        PHOrbController *controller = weakSelf;
        if (!controller) return @"頁面已關閉，請重新開啟後儲存。";
        controller.action(@"orbsGoals", @{@"mode":@"manual", @"goals":saved}); [controller refresh];
        NSDictionary *state = controller.state;
        if ([state[@"canSetGoals"] boolValue] && [state[@"goalMode"] isEqual:@"manual"] && [state[@"goals"] isEqual:saved]) return nil;
        NSString *message = state[@"goalMessage"];
        return message.length ? message : @"目標尚未確認儲存，請稍後重試。";
    }];
    editor.modalPresentationStyle = UIModalPresentationPageSheet;
    editor.sheetPresentationController.detents = @[[UISheetPresentationControllerDetent largeDetent]];
    // Editors save explicitly; a stray swipe must not discard the draft (Cancel stays available).
    editor.sheetPresentationController.prefersGrabberVisible = YES; editor.modalInPresentation = YES;
    [self presentViewController:editor animated:YES completion:nil];
}
- (void)execute {
    if (![self.state[@"canExecute"] boolValue]) return;
    PHOverlayHaptic(NO);
    self.action(@"orbsExecute", self.state[@"generation"]); self.close();
}
- (void)startAutomatic {
    if (![self.state[@"canStart"] boolValue]) return;
    PHOverlayHaptic(NO);
    self.action(@"orbsStart", nil); [self refresh];
    if ([self.state[@"automatic"] boolValue]) self.close();
}
- (void)startFour {
    if (![self.state[@"canStartFour"] boolValue]) return;
    PHOverlayHaptic(NO); self.action(@"orbsFourStart",nil); [self refresh];
    if ([self.state[@"fourPlayerAuto"][@"active"] boolValue]) self.close();
}
- (void)showStage { if (self.openStage && !self.presentedViewController) self.openStage(); }
- (void)showStrategySelection {
    [self loadViewIfNeeded]; [self refresh]; [self.view layoutIfNeeded];
    UIView *view=self.editProfiles;
    for (UIView *parent=view.superview;parent;parent=parent.superview) {
        if ([parent isKindOfClass:UIScrollView.class]) {
            UIScrollView *scroll=(UIScrollView *)parent;
            [scroll scrollRectToVisible:[view convertRect:view.bounds toView:scroll] animated:NO]; break;
        }
    }
}
- (void)editSkillRules {
    if (!self.editRules.enabled || self.presentedViewController) return;
    __weak PHOrbController *weakSelf = self;
    PHOrbRuleEditor *editor = [[PHOrbRuleEditor alloc] initWithRules:self.state[@"rules"] ?: @[] save:^NSString *(NSArray *rules) {
        PHOrbController *controller = weakSelf;
        if (!controller) return @"頁面已關閉，請重新開啟後儲存。";
        controller.action(@"orbsRules", rules); [controller refresh];
        NSDictionary *state = controller.state;
        if ([state[@"canSetRules"] boolValue] && [state[@"rules"] isEqual:rules]) return nil;
        NSString *message = state[@"ruleMessage"];
        return message.length ? message : @"規則尚未確認儲存，請稍後重試。";
    }];
    editor.modalPresentationStyle = UIModalPresentationPageSheet;
    editor.sheetPresentationController.detents = @[[UISheetPresentationControllerDetent largeDetent]];
    // Editors save explicitly; a stray swipe must not discard the draft (Cancel stays available).
    editor.sheetPresentationController.prefersGrabberVisible = YES; editor.modalInPresentation = YES;
    [self presentViewController:editor animated:YES completion:nil];
}
- (void)stop {
    if ([self.state[@"canStop"] boolValue]) PHOverlayHaptic(YES);
    self.action(@"orbsStop", nil); [self refresh];
}
- (void)editRecoverySettings {
    if (!self.editRecovery.enabled || self.presentedViewController) return;
    __weak PHOrbController *weakSelf = self;
    PHOrbRecoveryEditor *editor = [[PHOrbRecoveryEditor alloc] initWithSettings:self.state[@"recovery"] ?: PHOrbDefaultRecovery()
        save:^NSString *(NSDictionary *settings) {
            PHOrbController *controller = weakSelf; if (!controller) return @"頁面已關閉，請重新開啟後儲存。";
            controller.action(@"orbsRecovery", settings); [controller refresh];
            NSDictionary *state = controller.state;
            if ([state[@"canSetRecovery"] boolValue] && [state[@"recovery"] isEqual:settings]) return nil;
            NSString *message = state[@"recoveryMessage"];
            return message.length ? message : @"心珠設定尚未確認儲存，請稍後重試。";
        }];
    editor.modalPresentationStyle = UIModalPresentationPageSheet;
    editor.sheetPresentationController.detents = @[[UISheetPresentationControllerDetent largeDetent]];
    // Editors save explicitly; a stray swipe must not discard the draft (Cancel stays available).
    editor.sheetPresentationController.prefersGrabberVisible = YES; editor.modalInPresentation = YES;
    [self presentViewController:editor animated:YES completion:nil];
}
- (void)changeOnceSource {
    if (!self.onceSource.enabled) { [self refresh]; return; }
    NSInteger wanted = self.onceSource.selectedSegmentIndex;
    if (wanted < 0 || wanted > 2) return;
    self.action(@"orbsOnceMode", @[@"strict",@"smart",@"template"][wanted]); [self refresh];
    if (self.onceSource.selectedSegmentIndex != wanted) self.onceSourceNote.text = @"目標來源未確認儲存，仍使用原設定。";
}
- (void)changeEightAutoStart {
    if (!self.eightAutoStart.enabled) { [self refresh]; return; }
    BOOL wanted = self.eightAutoStart.on;
    self.action(@"orbsEightAutoStart", @(wanted)); [self refresh];
    if (self.eightAutoStart.on != wanted && !self.autoStartNotice.text.length) {
        self.autoStartNotice.text = @"自動開始尚未確認儲存，請稍後重試。";
        self.autoStartNotice.hidden = NO;
    }
}
- (void)changeFourComboFallback {
    if (self.fourComboFallback.enabled) self.action(@"orbsFourComboFallback",@(self.fourComboFallback.on));
    [self refresh];
}
- (void)changeFourSkillRecovery {
    if (self.fourSkillRecovery.enabled) self.action(@"orbsFourSkillRecovery",@(self.fourSkillRecovery.on));
    [self refresh];
}
- (void)changeFourHPRecovery {
    if (self.fourHPRecovery.enabled) self.action(@"orbsFourHPRecovery",@(self.fourHPRecovery.on));
    [self refresh];
}
- (void)editProfileSettings {
    if (!self.editProfiles.enabled || self.presentedViewController) return;
    NSDictionary *state = self.state;
    NSDictionary *settings = @{@"quality":state[@"quality"], @"mode":state[@"goalMode"],
        @"goals":state[@"goals"], @"rules":state[@"rules"], @"recovery":state[@"recovery"] ?: PHOrbDefaultRecovery(),
        @"thornComboPriority":state[@"thornComboPriority"] ?: @NO,
        @"allowThornsWithHeartMatch":state[@"allowThornsWithHeartMatch"] ?: @NO,
        @"allowThornFishing":state[@"allowThornFishing"] ?: @NO,
        @"allowPoisonWithHeartFour":state[@"allowPoisonWithHeartFour"] ?: @NO,
        @"diagonal":state[@"diagonal"] ?: @NO, @"allowCascadeShapes":state[@"allowCascadeShapes"] ?: @NO, @"assistRecoveryL":state[@"assistRecoveryL"] ?: @NO,
        @"ignoreComboAbsorb":state[@"ignoreComboAbsorb"] ?: @NO, @"waitRequiredSkill":state[@"waitRequiredSkill"] ?: @NO,
        @"minimumTotalCombo":state[@"minimumTotalCombo"] ?: @0};
    __weak PHOrbController *weakSelf = self;
    NSDictionary *baseProfiles = state[@"profiles"] ?: PHOrbDefaultProfiles();
    PHOrbProfileEditor *editor = [[PHOrbProfileEditor alloc] initWithLibrary:baseProfiles
        settings:settings formations:self.snapshot()[@"formationLibrary"] ?: @{} context:state[@"profileContext"] ?: @{}
        save:^NSString *(NSDictionary *library, NSDictionary *working) {
            PHOrbController *controller = weakSelf; if (!controller) return @"頁面已關閉，請重新開啟後儲存。";
            NSString *requestID = NSUUID.UUID.UUIDString.lowercaseString;
            controller.action(@"orbsProfiles", @{@"library":library, @"settings":working,
                @"baseProfiles":baseProfiles, @"requestID":requestID}); [controller refresh];
            NSDictionary *saved = controller.state;
            NSDictionary *snapshot = controller.snapshot(), *receipt = snapshot[@"orbProfileSaveResult"];
            NSDictionary *committed = receipt[@"library"];
            NSDictionary *selected = PHOrbProfileNamed(committed,committed[@"selected"]);
            NSDictionary *requested = PHOrbProfileNamed(library,library[@"selected"]);
            NSDictionary *wanted = PHOrbCanonicalSettings(requested ? requested[@"settings"] : working);
            NSDictionary *actual = PHOrbCanonicalSettings(@{@"quality":saved[@"quality"] ?: @"", @"mode":saved[@"goalMode"] ?: @"",
                @"goals":saved[@"goals"] ?: @[], @"rules":saved[@"rules"] ?: @[], @"recovery":saved[@"recovery"] ?: PHOrbDefaultRecovery(),
                @"thornComboPriority":saved[@"thornComboPriority"] ?: @NO,
                @"allowThornsWithHeartMatch":saved[@"allowThornsWithHeartMatch"] ?: @NO,
                @"allowThornFishing":saved[@"allowThornFishing"] ?: @NO,
                @"allowPoisonWithHeartFour":saved[@"allowPoisonWithHeartFour"] ?: @NO,
                @"diagonal":saved[@"diagonal"] ?: @NO, @"allowCascadeShapes":saved[@"allowCascadeShapes"] ?: @NO, @"assistRecoveryL":saved[@"assistRecoveryL"] ?: @NO,
                @"ignoreComboAbsorb":saved[@"ignoreComboAbsorb"] ?: @NO, @"waitRequiredSkill":saved[@"waitRequiredSkill"] ?: @NO,
                @"minimumTotalCombo":saved[@"minimumTotalCombo"] ?: @0});
            NSString *message = saved[@"profileMessage"];
            const BOOL formationSaved = !selected[@"formation"] ||
                ([snapshot[@"formationDraft"] isEqual:selected[@"formation"]] &&
                 [snapshot[@"formationLibrary"][@"selected"] isEqual:selected[@"formationID"]] &&
                 [PHFormationLibraryTeam(snapshot[@"formationLibrary"], selected[@"formationID"]) isEqual:selected[@"formation"]]);
            if ([receipt[@"requestID"] isEqual:requestID] && [receipt[@"ok"] isEqual:@YES] &&
                [saved[@"canSetProfiles"] boolValue] && !message.length && formationSaved &&
                [saved[@"profiles"] isEqual:committed] && [committed[@"selected"] isEqual:library[@"selected"]] &&
                [snapshot[@"formationLibrary"] isEqual:receipt[@"formations"]] &&
                [PHOrbCanonicalSettings(receipt[@"settings"]) isEqual:wanted] && [actual isEqual:wanted]) return nil;
            return message.length ? message : @"策略尚未確認儲存，請稍後重試。";
        }];
    editor.modalPresentationStyle = UIModalPresentationPageSheet;
    editor.sheetPresentationController.detents = @[[UISheetPresentationControllerDetent largeDetent]];
    // Editors save explicitly; a stray swipe must not discard the draft (Cancel stays available).
    editor.sheetPresentationController.prefersGrabberVisible = YES; editor.modalInPresentation = YES;
    [self presentViewController:editor animated:YES completion:nil];
}
- (void)closePage { self.close(); }
- (void)toggleHelp {
    self.helpNote.hidden = !self.helpNote.hidden;
    UIButtonConfiguration *configuration = self.helpButton.configuration;
    configuration.title = self.helpNote.hidden ? @"顯示使用說明" : @"隱藏使用說明";
    self.helpButton.configuration = configuration;
    [self.helpCard setSummary:self.helpNote.hidden ? @"說明 · 複製診斷" : @"說明展開中" color:UIColor.secondaryLabelColor];
}
- (void)copyDiagnostics {
    // The same text as the PC panel's diagnostics, including eightProgress.
    UIPasteboard.generalPasteboard.string = self.snapshot()[@"diagnostics"] ?: @"PADCheaper 已載入，尚無診斷資料。";
    UIButtonConfiguration *configuration = self.diagnosticsCopyButton.configuration;
    configuration.title = @"已複製診斷"; self.diagnosticsCopyButton.configuration = configuration;
    __weak typeof(self) weakSelf = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1.5 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        UIButtonConfiguration *restored = weakSelf.diagnosticsCopyButton.configuration;
        restored.title = @"複製診斷"; weakSelf.diagnosticsCopyButton.configuration = restored;
    });
}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskAll; }
@end
