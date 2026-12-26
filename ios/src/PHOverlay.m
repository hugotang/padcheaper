#import "PHOverlay.h"
#import "PHOrbEditorUI.h"
#import "PHFormationController.h"
#import "PHOrbController.h"
#import "PHStageController.h"
#import "PHConfiguration.h"
#import <UIKit/UIKit.h>
#include "PHBattleModel.h"
#include <math.h>

@interface PHInsetLabel : UILabel
@property(nonatomic) UIEdgeInsets textInsets;
@end

@implementation PHInsetLabel
- (void)drawTextInRect:(CGRect)rect {
    [super drawTextInRect:UIEdgeInsetsInsetRect(rect, self.textInsets)];
}
- (CGSize)intrinsicContentSize {
    CGSize size = [super intrinsicContentSize];
    if (size.width <= 0 && size.height <= 0) return size;
    return CGSizeMake(size.width + self.textInsets.left + self.textInsets.right,
                      size.height + self.textInsets.top + self.textInsets.bottom);
}
- (CGSize)sizeThatFits:(CGSize)size {
    UIEdgeInsets insets = self.textInsets;
    CGSize constrained = CGSizeMake(MAX(0, size.width - insets.left - insets.right),
                                    MAX(0, size.height - insets.top - insets.bottom));
    CGSize fitted = [super sizeThatFits:constrained];
    return CGSizeMake(fitted.width + insets.left + insets.right,
                      fitted.height + insets.top + insets.bottom);
}
@end

@interface PHPassthroughWindow : UIWindow
@end

@implementation PHPassthroughWindow
- (BOOL)canBecomeKeyWindow { return NO; }
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event {
    UIView *hit = [super hitTest:point withEvent:event];
    if (hit == self || hit == self.rootViewController.view) return nil;
    return hit;
}
@end

@interface PHOverlayController : UIViewController <UIScrollViewDelegate>
@property(nonatomic, copy) PHOverlaySnapshot snapshot;
@property(nonatomic, copy) PHOverlayAction action;
@property(nonatomic, strong) NSDictionary *state;
@property(nonatomic, strong) UIButton *bubble;
@property(nonatomic, strong) UIButton *orbOnceShortcut;
@property(nonatomic, strong) UIButton *orbAutoShortcut;
@property(nonatomic, strong) UIButton *settingsShortcut;
@property(nonatomic) BOOL shortcutShowsCollapse;
@property(nonatomic, strong) UIButton *stageShortcut;
@property(nonatomic, strong) UIView *shortcutBar;
@property(nonatomic, strong) PHInsetLabel *orbShortcutStatus;
@property(nonatomic, strong) UIView *panel;
@property(nonatomic, strong) UIView *statusCard;
@property(nonatomic, strong) UIView *statusDot;
@property(nonatomic, strong) UILabel *statusLabel;
@property(nonatomic, strong) UILabel *reasonLabel;
@property(nonatomic, strong) UILabel *contextLabel;
@property(nonatomic, strong) UILabel *formationTileSubtitle;
@property(nonatomic, strong) UILabel *orbsTileSubtitle;
@property(nonatomic, strong) UILabel *stageTileSubtitle;
@property(nonatomic, strong) NSArray<UIButton *> *sectionButtons;
@property(nonatomic, strong) NSArray<UIView *> *sectionAnchors;
@property(nonatomic, strong) UILabel *endpointLabel;
@property(nonatomic, strong) UILabel *checksLabel;
@property(nonatomic, strong) UILabel *saveLabel;
@property(nonatomic, strong) UILabel *pathLabel;
@property(nonatomic, strong) UILabel *feedbackLabel;
@property(nonatomic, strong) UIButton *endpointButton;
@property(nonatomic, strong) UIScrollView *scroll;
@property(nonatomic, strong) UIButton *battleRestore;
@property(nonatomic, strong) UILabel *battleLabel;
@property(nonatomic, strong) UIButton *timerDismiss;
@property(nonatomic, strong) UILabel *timerLabel;
@property(nonatomic, strong) UIStackView *bodyStack;
@property(nonatomic, strong) NSMutableDictionary<NSString *, UISwitch *> *switches;
@property(nonatomic, strong) NSMutableDictionary<NSString *, UILabel *> *captions;
@property(nonatomic) CGPoint position;
@property(nonatomic) BOOL expanded;
@property(nonatomic) BOOL shortcutsCollapsed;
@property(nonatomic, strong) UIWindow *formationWindow;
@property(nonatomic, weak) UIWindow *guestWindow;
@property(nonatomic, strong) PHFormationController *formationController;
@property(nonatomic, strong) UIWindow *orbWindow;
@property(nonatomic, strong) PHOrbController *orbController;
@property(nonatomic, strong) UIWindow *stageWindow;
@property(nonatomic, strong) PHStageController *stageController;
@property(nonatomic) BOOL returnToStage;
@property(nonatomic, strong) UIStackView *filterSettings;
@property(nonatomic, strong) UIButton *filterToggle;
@property(nonatomic, strong) NSMutableDictionary<NSString *, UIButton *> *filterButtons;
@property(nonatomic, strong) UIWindow *filterWindow;
@property(nonatomic, weak) UIWindow *filterPreviousWindow;
@property(nonatomic, strong) UIAlertController *filterAlert;
@property(nonatomic, copy) NSString *editingFilter;
- (void)updateWithSnapshot:(NSDictionary *)state;
@end

void PHOverlayHaptic(BOOL stop) {
    if (stop) [[UINotificationFeedbackGenerator new] notificationOccurred:UINotificationFeedbackTypeWarning];
    else [[[UIImpactFeedbackGenerator alloc] initWithStyle:UIImpactFeedbackStyleMedium] impactOccurred];
}

static UILabel *PHLabel(CGFloat size, UIFontWeight weight) {
    UILabel *label = [UILabel new];
    label.font = [UIFont systemFontOfSize:size weight:weight];
    label.textColor = [UIColor colorWithRed:0.95 green:0.97 blue:0.98 alpha:1.0];
    label.numberOfLines = 0;
    return label;
}

static UIView *PHHairline(void) {
    UIView *line = [UIView new];
    line.backgroundColor = [UIColor colorWithRed:0.68 green:0.78 blue:0.83 alpha:0.10];
    [line.heightAnchor constraintEqualToConstant:1.0 / MAX(1.0, UIScreen.mainScreen.scale)].active = YES;
    return line;
}

static UIStackView *PHInsetBox(NSArray<UIView *> *views, UIColor *background, UIColor *border) {
    UIStackView *box = [[UIStackView alloc] initWithArrangedSubviews:views];
    box.axis = UILayoutConstraintAxisVertical;
    box.spacing = 8;
    box.layoutMargins = UIEdgeInsetsMake(10, 12, 10, 12);
    box.layoutMarginsRelativeArrangement = YES;
    box.backgroundColor = background ?: [UIColor colorWithRed:0.045 green:0.078 blue:0.100 alpha:0.78];
    box.layer.cornerRadius = 12;
    box.layer.cornerCurve = kCACornerCurveContinuous;
    box.layer.borderWidth = 1;
    box.layer.borderColor = (border ?: [UIColor colorWithRed:0.68 green:0.78 blue:0.83 alpha:0.12]).CGColor;
    return box;
}

static CGFloat PHClamp(CGFloat value, CGFloat minimum, CGFloat maximum) {
    return MIN(MAX(value, minimum), MAX(minimum, maximum));
}

static NSString *PHResolvedOrbProfileName(NSDictionary *orbs) {
    if ([orbs[@"automatic"] boolValue] && [orbs[@"activeProfile"] isKindOfClass:NSDictionary.class]) {
        NSString *activeName = orbs[@"activeProfile"][@"name"];
        if ([activeName isKindOfClass:NSString.class] && activeName.length) return activeName;
    }
    NSDictionary *profiles = [orbs[@"profiles"] isKindOfClass:NSDictionary.class] ? orbs[@"profiles"] : nil;
    NSString *selectedID = [profiles[@"selected"] isKindOfClass:NSString.class] ? profiles[@"selected"] : nil;
    NSArray *entries = [profiles[@"profiles"] isKindOfClass:NSArray.class] ? profiles[@"profiles"] : nil;
    if (selectedID.length && entries.count) {
        for (id item in entries) {
            if (![item isKindOfClass:NSDictionary.class]) continue;
            if ([item[@"id"] isEqual:selectedID] && [item[@"name"] isKindOfClass:NSString.class] && [item[@"name"] length]) {
                return item[@"name"];
            }
        }
    }
    return @"通用設定";
}

@implementation PHOverlayController

- (UIButton *)button:(NSString *)title type:(UIButtonType)type action:(SEL)selector identifier:(NSString *)identifier {
    UIButton *button = [UIButton buttonWithType:type];
    [button setTitle:title forState:UIControlStateNormal];
    [button setTitleColor:PHUIColorMint() forState:UIControlStateNormal];
    [button setTitleColor:[UIColor colorWithWhite:1 alpha:0.32] forState:UIControlStateDisabled];
    button.titleLabel.font = [UIFont systemFontOfSize:13 weight:UIFontWeightSemibold];
    button.titleLabel.numberOfLines = 2; button.titleLabel.textAlignment = NSTextAlignmentCenter;
    button.backgroundColor = [PHUIColorMint() colorWithAlphaComponent:0.13];
    button.layer.cornerRadius = 13; button.layer.cornerCurve = kCACornerCurveContinuous;
    button.layer.borderWidth = 1;
    button.layer.borderColor = [PHUIColorMint() colorWithAlphaComponent:0.24].CGColor;
    button.accessibilityIdentifier = identifier;
    [button.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
    [button addTarget:self action:selector forControlEvents:UIControlEventTouchUpInside];
    return button;
}

- (UIButton *)button:(NSString *)title action:(SEL)selector identifier:(NSString *)identifier {
    return [self button:title type:UIButtonTypeSystem action:selector identifier:identifier];
}

- (UIButton *)launcherTile:(NSString *)title symbol:(NSString *)symbol accent:(UIColor *)accent
                  subtitle:(UILabel * __strong *)subtitleOut compact:(BOOL)compact
                    action:(SEL)selector identifier:(NSString *)identifier {
    UIButton *tile = [UIButton buttonWithType:UIButtonTypeSystem];
    tile.backgroundColor = [UIColor colorWithRed:0.075 green:0.125 blue:0.158 alpha:0.92];
    tile.layer.cornerRadius = 15;
    tile.layer.cornerCurve = kCACornerCurveContinuous;
    tile.layer.borderWidth = 1;
    tile.layer.borderColor = [accent colorWithAlphaComponent:0.28].CGColor;
    tile.accessibilityIdentifier = identifier;
    tile.accessibilityLabel = title;
    [tile.heightAnchor constraintGreaterThanOrEqualToConstant:compact ? 74 : 62].active = YES;
    [tile addTarget:self action:selector forControlEvents:UIControlEventTouchUpInside];

    UIView *badge = [UIView new];
    badge.userInteractionEnabled = NO;
    badge.backgroundColor = [accent colorWithAlphaComponent:0.16];
    badge.layer.cornerRadius = 10;
    badge.layer.cornerCurve = kCACornerCurveContinuous;
    badge.translatesAutoresizingMaskIntoConstraints = NO;
    [badge.widthAnchor constraintEqualToConstant:32].active = YES;
    [badge.heightAnchor constraintEqualToConstant:32].active = YES;

    UIImageView *icon = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:symbol]];
    icon.userInteractionEnabled = NO;
    icon.tintColor = accent;
    icon.contentMode = UIViewContentModeScaleAspectFit;
    icon.preferredSymbolConfiguration = [UIImageSymbolConfiguration configurationWithPointSize:14 weight:UIFontWeightSemibold];
    icon.translatesAutoresizingMaskIntoConstraints = NO;
    [badge addSubview:icon];
    [NSLayoutConstraint activateConstraints:@[
        [icon.centerXAnchor constraintEqualToAnchor:badge.centerXAnchor],
        [icon.centerYAnchor constraintEqualToAnchor:badge.centerYAnchor]
    ]];

    UILabel *heading = PHLabel(14, UIFontWeightSemibold);
    heading.userInteractionEnabled = NO;
    heading.text = title;
    heading.numberOfLines = 1;

    UILabel *subtitle = PHLabel(11, UIFontWeightRegular);
    subtitle.userInteractionEnabled = NO;
    subtitle.textColor = [UIColor colorWithRed:0.65 green:0.76 blue:0.81 alpha:1.0];
    subtitle.numberOfLines = compact ? 2 : 1;
    subtitle.lineBreakMode = NSLineBreakByTruncatingTail;
    if (subtitleOut) *subtitleOut = subtitle;

    UIImageView *chevron = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:@"chevron.right"]];
    chevron.userInteractionEnabled = NO;
    chevron.tintColor = [UIColor colorWithWhite:1 alpha:0.38];
    chevron.preferredSymbolConfiguration = [UIImageSymbolConfiguration configurationWithPointSize:11 weight:UIFontWeightBold];
    [chevron setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [chevron setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];

    UIStackView *layout = nil;
    if (compact) {
        UIStackView *topRow = [[UIStackView alloc] initWithArrangedSubviews:@[badge, [UIView new], chevron]];
        topRow.axis = UILayoutConstraintAxisHorizontal;
        topRow.alignment = UIStackViewAlignmentCenter;
        topRow.userInteractionEnabled = NO;
        UIStackView *textStack = [[UIStackView alloc] initWithArrangedSubviews:@[heading, subtitle]];
        textStack.axis = UILayoutConstraintAxisVertical;
        textStack.spacing = 2;
        textStack.userInteractionEnabled = NO;
        layout = [[UIStackView alloc] initWithArrangedSubviews:@[topRow, textStack]];
        layout.axis = UILayoutConstraintAxisVertical;
        layout.spacing = 8;
    } else {
        UIStackView *textStack = [[UIStackView alloc] initWithArrangedSubviews:@[heading, subtitle]];
        textStack.axis = UILayoutConstraintAxisVertical;
        textStack.spacing = 2;
        textStack.userInteractionEnabled = NO;
        [textStack setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
        layout = [[UIStackView alloc] initWithArrangedSubviews:@[badge, textStack, chevron]];
        layout.axis = UILayoutConstraintAxisHorizontal;
        layout.alignment = UIStackViewAlignmentCenter;
        layout.spacing = 10;
    }
    layout.userInteractionEnabled = NO;
    layout.translatesAutoresizingMaskIntoConstraints = NO;
    [tile addSubview:layout];
    [NSLayoutConstraint activateConstraints:@[
        [layout.topAnchor constraintEqualToAnchor:tile.topAnchor constant:10],
        [layout.bottomAnchor constraintEqualToAnchor:tile.bottomAnchor constant:-10],
        [layout.leadingAnchor constraintEqualToAnchor:tile.leadingAnchor constant:11],
        [layout.trailingAnchor constraintEqualToAnchor:tile.trailingAnchor constant:-11]
    ]];
    return tile;
}

// A translucent rounded section with a small heading. Rows keep their own
// views, so identifiers and superviews used by the GUI probe are unchanged.
- (UIStackView *)card:(NSString *)title symbol:(NSString *)symbol rows:(NSArray<UIView *> *)rows {
    UIImageView *icon = [[UIImageView alloc] initWithImage:[UIImage systemImageNamed:symbol]];
    icon.tintColor = PHUIColorMint();
    icon.preferredSymbolConfiguration = [UIImageSymbolConfiguration configurationWithPointSize:12 weight:UIFontWeightSemibold];
    [icon setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    UILabel *heading = PHLabel(12, UIFontWeightSemibold);
    heading.text = title;
    heading.textColor = [UIColor colorWithRed:0.67 green:0.78 blue:0.83 alpha:1.0];
    heading.accessibilityTraits = UIAccessibilityTraitHeader;
    UIStackView *titleRow = [[UIStackView alloc] initWithArrangedSubviews:@[icon, heading]];
    titleRow.axis = UILayoutConstraintAxisHorizontal;
    titleRow.alignment = UIStackViewAlignmentCenter;
    titleRow.spacing = 6;
    UIStackView *card = [[UIStackView alloc] initWithArrangedSubviews:[@[titleRow] arrayByAddingObjectsFromArray:rows]];
    card.axis = UILayoutConstraintAxisVertical; card.spacing = 10;
    card.layoutMargins = UIEdgeInsetsMake(13, 13, 14, 13); card.layoutMarginsRelativeArrangement = YES;
    card.backgroundColor = [UIColor colorWithRed:0.082 green:0.132 blue:0.168 alpha:0.78];
    card.layer.cornerRadius = 18; card.layer.cornerCurve = kCACornerCurveContinuous;
    card.layer.borderWidth = 1;
    card.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    return card;
}

- (UIView *)switchRow:(NSString *)title key:(NSString *)key {
    UILabel *label = PHLabel(14.5, UIFontWeightMedium);
    label.text = title;
    UILabel *caption = PHLabel(11.5, UIFontWeightRegular);
    caption.textColor = [UIColor colorWithRed:0.64 green:0.75 blue:0.80 alpha:1.0];
    self.captions[key] = caption;
    UIStackView *text = [[UIStackView alloc] initWithArrangedSubviews:@[label, caption]];
    text.axis = UILayoutConstraintAxisVertical;
    text.spacing = 3;
    UISwitch *toggle = [UISwitch new];
    toggle.onTintColor = PHUIColorMint();
    toggle.accessibilityLabel = title;
    toggle.accessibilityIdentifier = [@"padcheaper." stringByAppendingString:key];
    [text setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [toggle setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [toggle setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [toggle addTarget:self action:@selector(toggleFeature:) forControlEvents:UIControlEventValueChanged];
    self.switches[key] = toggle;
    UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:@[text, toggle]];
    row.axis = UILayoutConstraintAxisHorizontal;
    row.alignment = UIStackViewAlignmentCenter;
    row.spacing = 12;
    [row.heightAnchor constraintGreaterThanOrEqualToConstant:48].active = YES;
    return row;
}

- (UIButton *)filterButton:(NSString *)title key:(NSString *)key {
    UIButton *button = [self button:title action:@selector(editFilter:) identifier:[@"padcheaper." stringByAppendingString:key]];
    button.backgroundColor = [UIColor colorWithWhite:1 alpha:0.06];
    button.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    self.filterButtons[key] = button;
    return button;
}

- (void)selectSectionTab:(NSUInteger)selectedIndex {
    for (NSUInteger i = 0; i < self.sectionButtons.count; ++i) {
        UIButton *tab = self.sectionButtons[i];
        BOOL selected = (i == selectedIndex);
        tab.backgroundColor = selected ? [PHUIColorMint() colorWithAlphaComponent:0.18] : UIColor.clearColor;
        tab.layer.borderWidth = selected ? 1 : 0;
        tab.layer.borderColor = [PHUIColorMint() colorWithAlphaComponent:0.45].CGColor;
        [tab setTitleColor:selected ? PHUIColorMint() : [UIColor colorWithRed:0.67 green:0.78 blue:0.83 alpha:1.0]
                  forState:UIControlStateNormal];
    }
}

- (void)jumpToSection:(UIButton *)sender {
    NSUInteger index = [self.sectionButtons indexOfObject:sender];
    if (index == NSNotFound || index >= self.sectionAnchors.count) return;
    [self selectSectionTab:index];
    UIView *anchor = self.sectionAnchors[index];
    [self.view layoutIfNeeded];
    [self.panel layoutIfNeeded];
    CGRect target = [anchor convertRect:anchor.bounds toView:self.scroll];
    CGFloat maxOffset = MAX(0, self.scroll.contentSize.height - CGRectGetHeight(self.scroll.bounds));
    CGFloat y = index == 0 ? 0 : PHClamp(CGRectGetMinY(target) - 8, 0, maxOffset);
    [UIView animateWithDuration:0.22 delay:0 options:UIViewAnimationOptionCurveEaseOut | UIViewAnimationOptionBeginFromCurrentState
        animations:^{ [self.scroll setContentOffset:CGPointMake(0, y) animated:NO]; } completion:nil];
}

- (void)scrollViewDidScroll:(UIScrollView *)scrollView {
    if (scrollView != self.scroll || !self.sectionAnchors.count) return;
    CGFloat probeY = scrollView.contentOffset.y + 48;
    NSUInteger activeIndex = 0;
    for (NSUInteger i = 0; i < self.sectionAnchors.count; ++i) {
        UIView *anchor = self.sectionAnchors[i];
        CGRect rect = [anchor convertRect:anchor.bounds toView:scrollView];
        if (CGRectGetMinY(rect) <= probeY) activeIndex = i;
    }
    if (scrollView.contentOffset.y + CGRectGetHeight(scrollView.bounds) >= scrollView.contentSize.height - 12) {
        activeIndex = self.sectionAnchors.count - 1;
    }
    [self selectSectionTab:activeIndex];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = UIColor.clearColor;
    // The panel is always a dark material; resolve system colours to match.
    self.overrideUserInterfaceStyle = UIUserInterfaceStyleDark;
    self.view.accessibilityIdentifier = @"padcheaper.overlay";
    self.position = CGPointMake(1, 0.20);
    self.shortcutsCollapsed = YES;
    self.switches = [NSMutableDictionary dictionary];
    self.captions = [NSMutableDictionary dictionary];
    self.filterButtons = [NSMutableDictionary dictionary];

    self.bubble = [UIButton buttonWithType:UIButtonTypeCustom];
    self.bubble.backgroundColor = [UIColor colorWithRed:0.055 green:0.094 blue:0.122 alpha:0.96];
    self.bubble.layer.cornerRadius = 20;
    self.bubble.layer.cornerCurve = kCACornerCurveContinuous;
    self.bubble.layer.borderWidth = 1.75;
    self.bubble.layer.shadowColor = UIColor.blackColor.CGColor;
    self.bubble.layer.shadowOpacity = 0.42;
    self.bubble.layer.shadowRadius = 10;
    self.bubble.layer.shadowOffset = CGSizeMake(0, 4);
    self.bubble.titleLabel.font = [UIFont systemFontOfSize:13 weight:UIFontWeightBold];
    self.bubble.titleLabel.numberOfLines = 1;
    self.bubble.titleLabel.textAlignment = NSTextAlignmentCenter;
    self.bubble.accessibilityIdentifier = @"padcheaper.bubble";
    [self.bubble addTarget:self action:@selector(tapBubble) forControlEvents:UIControlEventTouchUpInside];
    UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(drag:)];
    [self.bubble addGestureRecognizer:pan];
    [self.view addSubview:self.bubble];

    self.orbOnceShortcut = [self button:@"轉一次" action:@selector(runOrbsOnce) identifier:@"padcheaper.orbsOnceShortcut"];
    // Auto/Stop is an immediate cancellation control. Avoid the system button's
    // title crossfade leaving its label blank during a readiness/state update.
    self.orbAutoShortcut = [self button:@"自動" type:UIButtonTypeCustom action:@selector(runOrbsAutomatically) identifier:@"padcheaper.orbsAutoShortcut"];
    self.stageShortcut = [self button:@"推進" action:@selector(openStage) identifier:@"padcheaper.stageShortcut"];
    self.settingsShortcut = [self button:@"" type:UIButtonTypeCustom action:@selector(openSettingsShortcut) identifier:@"padcheaper.settingsShortcut"];
    // The capsule is decoration only: it never takes touches, so the gaps
    // between buttons still pass through to the game like the rest of the screen.
    self.shortcutBar = [UIView new];
    self.shortcutBar.userInteractionEnabled = NO; self.shortcutBar.hidden = YES;
    self.shortcutBar.backgroundColor = [UIColor colorWithRed:0.055 green:0.094 blue:0.122 alpha:0.95];
    self.shortcutBar.layer.cornerRadius = 26; self.shortcutBar.layer.cornerCurve = kCACornerCurveContinuous;
    self.shortcutBar.layer.borderWidth = 1; self.shortcutBar.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    self.shortcutBar.layer.shadowColor = UIColor.blackColor.CGColor; self.shortcutBar.layer.shadowOpacity = 0.38;
    self.shortcutBar.layer.shadowRadius = 10; self.shortcutBar.layer.shadowOffset = CGSizeMake(0, 4);
    self.shortcutBar.accessibilityIdentifier = @"padcheaper.shortcutBar";
    [self.view insertSubview:self.shortcutBar belowSubview:self.bubble];
    [self.settingsShortcut setImage:[UIImage systemImageNamed:@"gearshape.fill"] forState:UIControlStateNormal];
    self.shortcutShowsCollapse = NO;
    for (UIButton *shortcut in @[self.orbOnceShortcut, self.orbAutoShortcut, self.stageShortcut, self.settingsShortcut]) {
        shortcut.hidden = YES;
        shortcut.backgroundColor = [UIColor colorWithWhite:1 alpha:0.08];
        shortcut.layer.cornerRadius = 22;
        shortcut.layer.cornerCurve = kCACornerCurveContinuous;
        shortcut.layer.borderWidth = 1;
        shortcut.layer.borderColor = [UIColor colorWithWhite:1 alpha:0.10].CGColor;
        shortcut.tintColor = UIColor.whiteColor;
        shortcut.titleLabel.font = [UIFont systemFontOfSize:13.5 weight:UIFontWeightSemibold];
        [shortcut setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
        [shortcut setTitleColor:[UIColor colorWithWhite:1 alpha:0.42] forState:UIControlStateDisabled];
        for (NSLayoutConstraint *constraint in shortcut.constraints) if (constraint.firstAttribute == NSLayoutAttributeHeight)
            constraint.constant = 44;
        [self.view addSubview:shortcut];
    }
    self.orbOnceShortcut.accessibilityLabel = @"手動轉一次，使用設定的目標來源";
    self.orbAutoShortcut.accessibilityLabel = @"開始自動轉珠，沿用目前技能規則";
    self.stageShortcut.accessibilityLabel = @"開啟單人未通關推進";
    self.stageShortcut.backgroundColor = [PHUIColorGold() colorWithAlphaComponent:0.15];
    self.stageShortcut.layer.borderColor = [PHUIColorGold() colorWithAlphaComponent:0.32].CGColor;
    [self.stageShortcut setTitleColor:PHUIColorGold() forState:UIControlStateNormal];
    self.settingsShortcut.backgroundColor = [UIColor colorWithWhite:1 alpha:0.05];
    self.settingsShortcut.layer.borderWidth = 0;
    self.settingsShortcut.accessibilityLabel = @"開啟 PADCheaper 設定";
    self.orbShortcutStatus = [PHInsetLabel new];
    self.orbShortcutStatus.font = [UIFont systemFontOfSize:11 weight:UIFontWeightMedium];
    self.orbShortcutStatus.textColor = [UIColor colorWithRed:0.93 green:0.97 blue:0.98 alpha:1.0];
    self.orbShortcutStatus.textInsets = UIEdgeInsetsMake(0, 10, 0, 10);
    self.orbShortcutStatus.hidden = YES;
    self.orbShortcutStatus.numberOfLines = 1;
    self.orbShortcutStatus.lineBreakMode = NSLineBreakByTruncatingTail;
    self.orbShortcutStatus.backgroundColor = [UIColor colorWithRed:0.047 green:0.082 blue:0.106 alpha:0.94];
    self.orbShortcutStatus.textAlignment = NSTextAlignmentCenter;
    self.orbShortcutStatus.layer.cornerRadius = 11;
    self.orbShortcutStatus.layer.cornerCurve = kCACornerCurveContinuous;
    self.orbShortcutStatus.layer.borderWidth = 1;
    self.orbShortcutStatus.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    self.orbShortcutStatus.clipsToBounds = YES;
    self.orbShortcutStatus.accessibilityIdentifier = @"padcheaper.orbsShortcutStatus";
    [self.view addSubview:self.orbShortcutStatus];

    self.panel = [UIView new];
    self.panel.hidden = YES;
    self.panel.accessibilityIdentifier = @"padcheaper.panel";
    self.panel.layer.cornerRadius = 24;
    self.panel.layer.cornerCurve = kCACornerCurveContinuous;
    self.panel.layer.shadowColor = UIColor.blackColor.CGColor;
    self.panel.layer.shadowOpacity = 0.48;
    self.panel.layer.shadowRadius = 22;
    self.panel.layer.shadowOffset = CGSizeMake(0, 10);
    [self.view addSubview:self.panel];
    UIVisualEffectView *material = [[UIVisualEffectView alloc] initWithEffect:
                                   [UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemChromeMaterialDark]];
    material.frame = self.panel.bounds;
    material.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    material.layer.cornerRadius = 24;
    material.layer.cornerCurve = kCACornerCurveContinuous;
    material.layer.borderWidth = 1;
    material.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    material.clipsToBounds = YES;
    [self.panel addSubview:material];
    UIView *content = material.contentView;
    content.backgroundColor = [UIColor colorWithRed:0.047 green:0.082 blue:0.106 alpha:0.80];

    UILabel *monogram = PHLabel(13, UIFontWeightHeavy);
    monogram.text = @"PC";
    monogram.textColor = PHUIColorMint();
    monogram.textAlignment = NSTextAlignmentCenter;
    monogram.backgroundColor = [UIColor colorWithRed:0.11 green:0.24 blue:0.20 alpha:1.0];
    monogram.layer.cornerRadius = 10;
    monogram.layer.cornerCurve = kCACornerCurveContinuous;
    monogram.layer.borderWidth = 1;
    monogram.layer.borderColor = [PHUIColorMint() colorWithAlphaComponent:0.30].CGColor;
    monogram.clipsToBounds = YES;
    [monogram.widthAnchor constraintEqualToConstant:34].active = YES;
    [monogram.heightAnchor constraintEqualToConstant:34].active = YES;

    UILabel *title = PHLabel(18, UIFontWeightBold);
    title.text = @"PADCheaper";
    UILabel *version = PHLabel(11, UIFontWeightMedium);
    version.text = PH_RUNTIME_VERSION;
    version.font = [UIFont monospacedSystemFontOfSize:11 weight:UIFontWeightMedium];
    version.textColor = [UIColor colorWithRed:0.63 green:0.75 blue:0.80 alpha:1.0];
    UIStackView *titleStack = [[UIStackView alloc] initWithArrangedSubviews:@[title, version]];
    titleStack.axis = UILayoutConstraintAxisVertical;
    titleStack.spacing = 1;
    UIStackView *heading = [[UIStackView alloc] initWithArrangedSubviews:@[monogram, titleStack]];
    heading.axis = UILayoutConstraintAxisHorizontal;
    heading.alignment = UIStackViewAlignmentCenter;
    heading.spacing = 10;
    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    [close setImage:[UIImage systemImageNamed:@"xmark"] forState:UIControlStateNormal];
    close.tintColor = [UIColor colorWithRed:0.82 green:0.90 blue:0.94 alpha:1.0];
    close.backgroundColor = [UIColor colorWithWhite:1 alpha:0.08];
    close.layer.cornerRadius = 14;
    close.layer.cornerCurve = kCACornerCurveContinuous;
    close.accessibilityLabel = @"收起 PADCheaper";
    close.accessibilityIdentifier = @"padcheaper.close";
    [close.widthAnchor constraintEqualToConstant:44].active = YES;
    [close.heightAnchor constraintEqualToConstant:44].active = YES;
    [close addTarget:self action:@selector(closePanel) forControlEvents:UIControlEventTouchUpInside];
    UIStackView *header = [[UIStackView alloc] initWithArrangedSubviews:@[heading, close]];
    header.axis = UILayoutConstraintAxisHorizontal;
    header.alignment = UIStackViewAlignmentCenter;
    header.spacing = 12;
    header.translatesAutoresizingMaskIntoConstraints = NO;
    [content addSubview:header];

    NSMutableArray<UIButton *> *tabs = [NSMutableArray array];
    NSArray<NSString *> *sectionTitles = @[@"總覽", @"戰鬥", @"外觀", @"診斷"];
    for (NSUInteger i = 0; i < sectionTitles.count; ++i) {
        UIButton *tab = [UIButton buttonWithType:UIButtonTypeSystem];
        [tab setTitle:sectionTitles[i] forState:UIControlStateNormal];
        tab.titleLabel.font = [UIFont systemFontOfSize:12 weight:UIFontWeightSemibold];
        tab.layer.cornerRadius = 9;
        tab.layer.cornerCurve = kCACornerCurveContinuous;
        tab.accessibilityIdentifier = [NSString stringWithFormat:@"padcheaper.section-%lu", (unsigned long)i];
        [tab.heightAnchor constraintEqualToConstant:30].active = YES;
        [tab addTarget:self action:@selector(jumpToSection:) forControlEvents:UIControlEventTouchUpInside];
        [tabs addObject:tab];
    }
    self.sectionButtons = tabs;
    UIStackView *sectionBar = [[UIStackView alloc] initWithArrangedSubviews:tabs];
    sectionBar.axis = UILayoutConstraintAxisHorizontal;
    sectionBar.distribution = UIStackViewDistributionFillEqually;
    sectionBar.spacing = 4;
    sectionBar.layoutMargins = UIEdgeInsetsMake(3, 3, 3, 3);
    sectionBar.layoutMarginsRelativeArrangement = YES;
    sectionBar.backgroundColor = [UIColor colorWithRed:0.038 green:0.068 blue:0.090 alpha:0.85];
    sectionBar.layer.cornerRadius = 12;
    sectionBar.layer.cornerCurve = kCACornerCurveContinuous;
    sectionBar.layer.borderWidth = 1;
    sectionBar.layer.borderColor = [UIColor colorWithWhite:1 alpha:0.08].CGColor;
    sectionBar.accessibilityIdentifier = @"padcheaper.sectionBar";
    sectionBar.translatesAutoresizingMaskIntoConstraints = NO;
    [content addSubview:sectionBar];

    UIScrollView *scroll = [UIScrollView new];
    self.scroll = scroll;
    scroll.delegate = self;
    scroll.accessibilityIdentifier = @"padcheaper.scroll";
    scroll.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    scroll.alwaysBounceVertical = YES;
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    [content addSubview:scroll];

    self.statusDot = [UIView new];
    self.statusDot.layer.cornerRadius = 4.5;
    [self.statusDot.widthAnchor constraintEqualToConstant:9].active = YES;
    [self.statusDot.heightAnchor constraintEqualToConstant:9].active = YES;
    self.statusLabel = PHLabel(14.5, UIFontWeightSemibold);
    self.statusLabel.accessibilityIdentifier = @"padcheaper.status";
    UIStackView *statusTitleRow = [[UIStackView alloc] initWithArrangedSubviews:@[self.statusDot, self.statusLabel]];
    statusTitleRow.axis = UILayoutConstraintAxisHorizontal;
    statusTitleRow.alignment = UIStackViewAlignmentCenter;
    statusTitleRow.spacing = 8;
    self.reasonLabel = PHLabel(12, UIFontWeightRegular);
    self.reasonLabel.textColor = [UIColor colorWithRed:0.76 green:0.85 blue:0.89 alpha:1.0];
    self.contextLabel = PHLabel(11.5, UIFontWeightMedium);
    self.contextLabel.textColor = PHUIColorMint();
    self.contextLabel.accessibilityIdentifier = @"padcheaper.contextSummary";
    self.feedbackLabel = PHLabel(12, UIFontWeightSemibold);
    self.feedbackLabel.textColor = PHUIColorMint();
    self.feedbackLabel.hidden = YES;
    UIStackView *statusBanner = PHInsetBox(@[statusTitleRow, self.reasonLabel, PHHairline(), self.contextLabel, self.feedbackLabel],
        [UIColor colorWithRed:0.068 green:0.118 blue:0.148 alpha:0.90], PHUIColorBorderSubtle());
    self.statusCard = statusBanner;

    self.endpointLabel = PHLabel(12, UIFontWeightRegular);
    self.endpointLabel.lineBreakMode = NSLineBreakByCharWrapping;
    self.endpointLabel.textColor = [UIColor colorWithRed:0.78 green:0.86 blue:0.90 alpha:1.0];
    self.endpointButton = [self button:@"套用偵測到的 API" action:@selector(adoptEndpoint)
                            identifier:@"padcheaper.adoptEndpoint"];
    self.checksLabel = PHLabel(11, UIFontWeightRegular);
    self.checksLabel.font = [UIFont monospacedSystemFontOfSize:11 weight:UIFontWeightRegular];
    self.checksLabel.textColor = [UIColor colorWithRed:0.69 green:0.80 blue:0.85 alpha:1.0];
    self.saveLabel = PHLabel(12, UIFontWeightRegular);
    self.saveLabel.accessibilityIdentifier = @"padcheaper.persistence";
    self.battleRestore = [self button:@"全部還原／取消" action:@selector(restoreBattle) identifier:@"padcheaper.battleRestore"];
    self.battleRestore.backgroundColor = [PHUIColorGold() colorWithAlphaComponent:0.14];
    self.battleRestore.layer.borderColor = [PHUIColorGold() colorWithAlphaComponent:0.32].CGColor;
    [self.battleRestore setTitleColor:PHUIColorGold() forState:UIControlStateNormal];
    self.battleLabel = PHLabel(11.5, UIFontWeightRegular);
    self.battleLabel.textColor = [UIColor colorWithRed:0.76 green:0.85 blue:0.89 alpha:1.0];
    self.battleLabel.accessibilityIdentifier = @"padcheaper.battleStatus";
    self.timerDismiss = [self button:@"手動關閉計時退出彈窗" action:@selector(dismissTimer)
        identifier:@"padcheaper.timerDismiss"];
    self.timerLabel = PHLabel(11.5, UIFontWeightRegular);
    self.timerLabel.textColor = [UIColor colorWithRed:0.76 green:0.85 blue:0.89 alpha:1.0];
    self.timerLabel.accessibilityIdentifier = @"padcheaper.timerStatus";
    self.filterToggle = [self button:@"單人入場條件 ▾" action:@selector(toggleFilters)
        identifier:@"padcheaper.filtersOpen"];
    self.filterToggle.backgroundColor = [UIColor colorWithWhite:1 alpha:0.06];
    self.filterToggle.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    [self.filterToggle setTitleColor:[UIColor colorWithRed:0.86 green:0.93 blue:0.96 alpha:1.0] forState:UIControlStateNormal];
    UILabel *soloOnly = PHLabel(12, UIFontWeightRegular);
    soloOnly.text = @"套隊、補回、還原及數值寫入僅限單人。3／4／8 人可用浮動「轉一次」；8 人另支援本場 Auto。";
    soloOnly.textColor = [UIColor colorWithRed:0.67 green:0.78 blue:0.83 alpha:1.0];
    soloOnly.accessibilityIdentifier = @"padcheaper.singlePlayerOnly";
    self.filterSettings = [[UIStackView alloc] initWithArrangedSubviews:@[
        [self switchRow:@"允許所有 mode" key:@"allowAllModes"], [self filterButton:@"編輯 mode 清單" key:@"entryModes"],
        PHHairline(),
        [self switchRow:@"允許所有 source" key:@"allowAllSources"], [self filterButton:@"編輯 source 清單" key:@"sourceModes"],
        PHHairline(),
        soloOnly
    ]];
    self.filterSettings.axis = UILayoutConstraintAxisVertical;
    self.filterSettings.spacing = 8;
    self.filterSettings.layoutMargins = UIEdgeInsetsMake(10, 12, 12, 12);
    self.filterSettings.layoutMarginsRelativeArrangement = YES;
    self.filterSettings.backgroundColor = [UIColor colorWithRed:0.042 green:0.075 blue:0.098 alpha:0.82];
    self.filterSettings.layer.cornerRadius = 12;
    self.filterSettings.layer.cornerCurve = kCACornerCurveContinuous;
    self.filterSettings.layer.borderWidth = 1;
    self.filterSettings.layer.borderColor = [UIColor colorWithWhite:1 alpha:0.08].CGColor;
    self.filterSettings.hidden = YES;
    self.filterSettings.accessibilityIdentifier = @"padcheaper.filters";
    self.pathLabel = PHLabel(10.5, UIFontWeightRegular);
    self.pathLabel.font = [UIFont monospacedSystemFontOfSize:10.5 weight:UIFontWeightRegular];
    self.pathLabel.lineBreakMode = NSLineBreakByCharWrapping;
    self.pathLabel.textColor = [UIColor colorWithRed:0.56 green:0.68 blue:0.74 alpha:1.0];
    UIButton *retry = [self button:@"重新檢查" action:@selector(retry) identifier:@"padcheaper.retry"];
    retry.backgroundColor = [UIColor colorWithWhite:1 alpha:0.07];
    retry.layer.borderColor = PHUIColorBorderSubtle().CGColor;
    [retry setTitleColor:[UIColor colorWithRed:0.88 green:0.94 blue:0.96 alpha:1.0] forState:UIControlStateNormal];
    UIButton *copy = [self button:@"複製診斷" action:@selector(copyDiagnostics) identifier:@"padcheaper.copy"];
    UIStackView *actions = [[UIStackView alloc] initWithArrangedSubviews:@[retry, copy]];
    actions.axis = UILayoutConstraintAxisHorizontal;
    actions.distribution = UIStackViewDistributionFillEqually;
    actions.spacing = 8;
    UILabel *note = PHLabel(11, UIFontWeightRegular);
    note.text = @"浮動「轉珠」按鈕代表 dylib 已載入，外圈顏色是狀態（綠色：功能已通過啟用條件）。點它展開轉一次／自動／推進／設定；執行中點它停止。Skin／BGM 仍需遊戲已有資源。";
    note.textColor = [UIColor colorWithRed:0.58 green:0.70 blue:0.76 alpha:1.0];

    UILabel *formationSubtitle = nil, *orbsSubtitle = nil, *stageSubtitle = nil;
    UIButton *formationTile = [self launcherTile:@"隊伍編成" symbol:@"person.3.fill" accent:PHUIColorMint()
        subtitle:&formationSubtitle compact:YES action:@selector(openFormation) identifier:@"padcheaper.formationOpen"];
    UIButton *orbsTile = [self launcherTile:@"轉珠與技能" symbol:@"sparkles" accent:[UIColor colorWithRed:0.46 green:0.80 blue:0.98 alpha:1.0]
        subtitle:&orbsSubtitle compact:YES action:@selector(openOrbs) identifier:@"padcheaper.orbsOpen"];
    UIButton *stageTile = [self launcherTile:@"單人未通關推進／周回" symbol:@"play.circle.fill" accent:PHUIColorGold()
        subtitle:&stageSubtitle compact:NO action:@selector(openStage) identifier:@"padcheaper.stageOpen"];
    self.formationTileSubtitle = formationSubtitle;
    self.orbsTileSubtitle = orbsSubtitle;
    self.stageTileSubtitle = stageSubtitle;

    UIStackView *primaryTiles = [[UIStackView alloc] initWithArrangedSubviews:@[formationTile, orbsTile]];
    primaryTiles.axis = UILayoutConstraintAxisHorizontal;
    primaryTiles.distribution = UIStackViewDistributionFillEqually;
    primaryTiles.spacing = 8;

    UIStackView *masterBox = PHInsetBox(@[[self switchRow:@"功能總開關" key:@"experimentalWrites"]],
        [UIColor colorWithRed:0.065 green:0.135 blue:0.125 alpha:0.65],
        [PHUIColorMint() colorWithAlphaComponent:0.22]);

    UIStackView *overviewCard = [self card:@"工作區與總開關" symbol:@"square.grid.2x2.fill" rows:@[
        masterBox, primaryTiles, stageTile
    ]];
    UIStackView *battleCard = [self card:@"隊伍與入場（單人）" symbol:@"checkmark.shield.fill" rows:@[
        [self switchRow:@"戰鬥隊員替換" key:@"battleSwap"],
        PHHairline(),
        [self switchRow:@"入場自動套用隊伍" key:@"autoApplyTeam"],
        PHInsetBox(@[self.battleLabel], nil, nil),
        self.battleRestore,
        self.filterToggle,
        self.filterSettings
    ]];
    UIStackView *appearanceCard = [self card:@"外觀與音樂" symbol:@"paintbrush.fill" rows:@[
        [self switchRow:@"Skin" key:@"skin"],
        PHHairline(),
        [self switchRow:@"BGM" key:@"bgm"],
        PHHairline(),
        [self switchRow:@"未通關也使用隊伍 BGM" key:@"bgmUncleared"],
        PHHairline(),
        [self switchRow:@"解鎖徽章" key:@"badge"]
    ]];
    UIStackView *timerCard = [self card:@"計時與保護" symbol:@"clock.fill" rows:@[
        [self switchRow:@"背景計時修正" key:@"timerFix"],
        PHInsetBox(@[self.timerLabel], nil, nil),
        self.timerDismiss
    ]];
    UIStackView *diagnosticsCard = [self card:@"診斷與 API" symbol:@"waveform.path.ecg" rows:@[
        actions,
        PHInsetBox(@[self.endpointLabel, self.endpointButton], nil, nil),
        PHInsetBox(@[self.saveLabel], nil, nil),
        PHInsetBox(@[self.checksLabel, PHHairline(), self.pathLabel],
            [UIColor colorWithRed:0.032 green:0.056 blue:0.075 alpha:0.92], nil),
        note
    ]];
    self.sectionAnchors = @[overviewCard, battleCard, appearanceCard, diagnosticsCard];
    [self selectSectionTab:0];

    UIStackView *body = [[UIStackView alloc] initWithArrangedSubviews:@[
        statusBanner, overviewCard, battleCard, appearanceCard, timerCard, diagnosticsCard
    ]];
    body.axis = UILayoutConstraintAxisVertical;
    self.bodyStack = body;
    body.spacing = 12;
    body.translatesAutoresizingMaskIntoConstraints = NO;
    [scroll addSubview:body];
    [NSLayoutConstraint activateConstraints:@[
        [header.topAnchor constraintEqualToAnchor:content.topAnchor constant:14],
        [header.leadingAnchor constraintEqualToAnchor:content.leadingAnchor constant:15],
        [header.trailingAnchor constraintEqualToAnchor:content.trailingAnchor constant:-12],
        [sectionBar.topAnchor constraintEqualToAnchor:header.bottomAnchor constant:10],
        [sectionBar.leadingAnchor constraintEqualToAnchor:content.leadingAnchor constant:14],
        [sectionBar.trailingAnchor constraintEqualToAnchor:content.trailingAnchor constant:-14],
        [scroll.topAnchor constraintEqualToAnchor:sectionBar.bottomAnchor constant:10],
        [scroll.leadingAnchor constraintEqualToAnchor:content.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:content.trailingAnchor],
        [scroll.bottomAnchor constraintEqualToAnchor:content.bottomAnchor],
        [body.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor],
        [body.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor constant:14],
        [body.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor constant:-14],
        [body.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor constant:-18],
        [body.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor constant:-28]
    ]];
    if (self.state) [self updateWithSnapshot:self.state];
}

- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskAll; }
- (BOOL)shouldAutorotate { return YES; }

- (CGRect)usableBounds {
    CGRect rect = UIEdgeInsetsInsetRect(self.view.bounds, self.view.safeAreaInsets);
    if (CGRectGetWidth(rect) < 72 || CGRectGetHeight(rect) < 72) rect = self.view.bounds;
    return CGRectInset(rect, 8, 8);
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    CGRect safe = [self usableBounds];
    CGFloat width = CGRectGetWidth(safe), height = CGRectGetHeight(safe);
    // Four 44pt-or-larger targets share one capsule. On narrow views the
    // capsule goes above/below the bubble, preserving its immediate Stop.
    const CGFloat half = 24, gap = 6, barWidth = 252, barHeight = 52;
    CGFloat x = CGRectGetMinX(safe) + half + MAX(0, width - 2 * half) * self.position.x;
    CGFloat y = CGRectGetMinY(safe) + half + MAX(0, height - 2 * half) * self.position.y;
    const BOOL onRight = x >= CGRectGetMidX(safe);
    const CGFloat sideRoom = onRight ? x - half - CGRectGetMinX(safe) : CGRectGetMaxX(safe) - x - half;
    CGFloat barX = onRight ? x - half - gap - barWidth : x + half + gap;
    barX = PHClamp(barX, CGRectGetMinX(safe), CGRectGetMaxX(safe) - barWidth);
    CGFloat barY = PHClamp(y - barHeight / 2, CGRectGetMinY(safe), CGRectGetMaxY(safe) - barHeight);
    if (!self.shortcutsCollapsed && !self.expanded && sideRoom < barWidth + gap) {
        // Near the middle, place the capsule above/below the bubble instead of
        // clamping it across the bubble's stop/drag target.
        const BOOL below = y < CGRectGetMidY(safe);
        const CGFloat reach = half + gap + barHeight;
        y = below ? PHClamp(y, CGRectGetMinY(safe) + half, CGRectGetMaxY(safe) - reach) :
                    PHClamp(y, CGRectGetMinY(safe) + reach, CGRectGetMaxY(safe) - half);
        barX = PHClamp(x - barWidth / 2, CGRectGetMinX(safe), CGRectGetMaxX(safe) - barWidth);
        barY = below ? y + half + gap : y - half - gap - barHeight;
    }
    self.bubble.frame = CGRectMake(x - half, y - half, 2 * half, 2 * half);
    self.shortcutBar.frame = CGRectMake(barX, barY, barWidth, barHeight);
    self.shortcutBar.layer.shadowPath = [UIBezierPath bezierPathWithRoundedRect:self.shortcutBar.bounds cornerRadius:26].CGPath;
    const CGFloat rowX = barX + 4, rowY = barY + 4;
    self.orbOnceShortcut.frame = CGRectMake(rowX, rowY, 72, 44);
    self.orbAutoShortcut.frame = CGRectMake(rowX + 76, rowY, 58, 44);
    self.stageShortcut.frame = CGRectMake(rowX + 138, rowY, 58, 44);
    self.settingsShortcut.frame = CGRectMake(rowX + 200, rowY, 44, 44);
    CGRect controls = CGRectUnion(self.bubble.frame, self.shortcutBar.frame);
    CGFloat statusY = CGRectGetMaxY(controls) + 25 <= CGRectGetMaxY(safe) ?
        CGRectGetMaxY(controls) + 3 : CGRectGetMinY(controls) - 25;
    CGFloat statusWidth = MIN(barWidth, width);
    CGFloat statusX = PHClamp(CGRectGetMinX(controls), CGRectGetMinX(safe), CGRectGetMaxX(safe) - statusWidth);
    self.orbShortcutStatus.frame = CGRectMake(statusX, statusY, statusWidth, 22);
    const BOOL landscape = width > height;
    CGFloat panelWidth = MIN(landscape ? 428 : 366, width), panelHeight = MIN(landscape ? 540 : 636, height);
    CGFloat panelX = PHClamp(x - panelWidth / 2, CGRectGetMinX(safe), CGRectGetMaxX(safe) - panelWidth);
    CGFloat panelY = PHClamp(y - 90, CGRectGetMinY(safe), CGRectGetMaxY(safe) - panelHeight);
    self.panel.frame = CGRectMake(panelX, panelY, panelWidth, panelHeight);
    self.panel.layer.shadowPath = [UIBezierPath bezierPathWithRoundedRect:self.panel.bounds cornerRadius:24].CGPath;
    self.bubble.layer.shadowPath = [UIBezierPath bezierPathWithRoundedRect:self.bubble.bounds cornerRadius:20].CGPath;
}

- (void)drag:(UIPanGestureRecognizer *)pan {
    CGPoint translation = [pan translationInView:self.view];
    CGRect safe = [self usableBounds];
    CGPoint center = self.bubble.center;
    center.x = PHClamp(center.x + translation.x, CGRectGetMinX(safe) + 24, CGRectGetMaxX(safe) - 24);
    center.y = PHClamp(center.y + translation.y, CGRectGetMinY(safe) + 24, CGRectGetMaxY(safe) - 24);
    self.position = CGPointMake((center.x - CGRectGetMinX(safe) - 24) / MAX(1, CGRectGetWidth(safe) - 48),
                               (center.y - CGRectGetMinY(safe) - 24) / MAX(1, CGRectGetHeight(safe) - 48));
    [pan setTranslation:CGPointZero inView:self.view];
    if (pan.state == UIGestureRecognizerStateEnded || pan.state == UIGestureRecognizerStateCancelled) {
        self.position = CGPointMake(center.x < CGRectGetMidX(safe) ? 0 : 1, self.position.y);
        [UIView animateWithDuration:0.26 delay:0 usingSpringWithDamping:0.82 initialSpringVelocity:0.4 options:UIViewAnimationOptionBeginFromCurrentState animations:^{
            [self.view setNeedsLayout];
            [self.view layoutIfNeeded];
        } completion:nil];
    } else {
        [self.view setNeedsLayout];
        [self.view layoutIfNeeded];
    }
}

- (void)tapBubble {
    NSDictionary *state = self.snapshot();
    // Stop stays the first action, even when every other control is folded.
    if ([state[@"orbState"][@"busy"] boolValue]) {
        PHOverlayHaptic(YES);
        self.action(@"orbsStop", nil);
        [self updateWithSnapshot:self.snapshot()];
    } else if (self.shortcutsCollapsed) {
        self.shortcutsCollapsed = NO;
        self.action(@"orbsObserve", nil);
        [self updateWithSnapshot:state];
        [self.view setNeedsLayout];
        [self.view layoutIfNeeded];
        UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, self.bubble);
    } else [self collapseShortcuts];
}

- (void)collapseShortcuts {
    self.shortcutsCollapsed = YES;
    // The shortcuts and Orb panel share the same readiness observer.
    if (!self.orbWindow) self.action(@"orbsObserveStop", nil);
    [self updateWithSnapshot:self.snapshot()];
    [self.view setNeedsLayout];
    [self.view layoutIfNeeded];
    UIAccessibilityPostNotification(UIAccessibilityLayoutChangedNotification, self.bubble);
}

// Honour the displayed intent even if the job finishes before the tap. A
// stale gear tap cannot open settings or stop a newly started job.
- (void)openSettingsShortcut {
    if (self.shortcutShowsCollapse) { [self collapseShortcuts]; return; }
    NSDictionary *state = self.snapshot();
    if ([state[@"orbState"][@"busy"] boolValue]) {
        [self updateWithSnapshot:state];
        return;
    }
    [self showPanelWithSnapshot:state];
}

- (void)openPanel {
    NSDictionary *state = self.snapshot();
    if ([state[@"orbState"][@"busy"] boolValue]) {
        PHOverlayHaptic(YES);
        self.action(@"orbsStop", nil);
        [self updateWithSnapshot:self.snapshot()];
        return;
    }
    [self showPanelWithSnapshot:state];
}

- (void)showPanelWithSnapshot:(NSDictionary *)state {
    self.expanded = YES;
    self.bubble.hidden = YES;
    self.panel.hidden = NO;
    [self updateWithSnapshot:state];
    [self.view setNeedsLayout];
    [self.view layoutIfNeeded];
    [self.scroll setContentOffset:CGPointZero animated:NO];
    [self selectSectionTab:0];
}

- (void)closePanel {
    self.expanded = NO;
    self.panel.hidden = YES;
    self.bubble.hidden = NO;
    [self updateWithSnapshot:self.snapshot()];
    [self.view setNeedsLayout];
    if (self.returnToStage && !self.formationWindow && !self.orbWindow) {
        self.returnToStage = NO; [self openStage];
    }
}

- (void)runOrbsOnce {
    NSDictionary *state = self.snapshot();
    if (![state[@"orbState"][@"canOnce"] boolValue]) return;
    PHOverlayHaptic(NO);
    self.action(@"orbsOnce", nil);
    [self updateWithSnapshot:self.snapshot()];
}

- (void)runOrbsAutomatically {
    NSDictionary *state = self.snapshot();
    if ([state[@"orbState"][@"busy"] boolValue]) { PHOverlayHaptic(YES); self.action(@"orbsStop", nil); }
    else if ([state[@"orbState"][@"canStart"] boolValue]) { PHOverlayHaptic(NO); self.action(@"orbsStart", nil); }
    [self updateWithSnapshot:self.snapshot()];
}

- (void)toggleFeature:(UISwitch *)toggle {
    for (NSString *key in self.switches) {
        if (self.switches[key] == toggle) {
            self.action(key, @(toggle.on));
            break;
        }
    }
    [self updateWithSnapshot:self.snapshot()];
}

- (void)toggleFilters {
    self.filterSettings.hidden = !self.filterSettings.hidden;
    [self.filterToggle setTitle:self.filterSettings.hidden ? @"單人入場條件 ▾" : @"單人入場條件 ▴"
                       forState:UIControlStateNormal];
    [self.bodyStack layoutIfNeeded];
}

- (void)closeFilterEditor {
    [self.filterWindow endEditing:YES];
    [self.filterAlert dismissViewControllerAnimated:NO completion:nil];
    self.filterWindow.hidden = YES;
    self.filterWindow.rootViewController = nil;
    self.filterWindow = nil;
    self.filterAlert = nil;
    self.editingFilter = nil;
    [self.filterPreviousWindow makeKeyAndVisible];
    self.filterPreviousWindow = nil;
    [self updateWithSnapshot:self.snapshot()];
}

- (void)filterTextChanged:(UITextField *)field {
    uint32_t maximum = [self.editingFilter isEqualToString:@"multiModes"] ? UINT32_MAX : UINT16_MAX;
    self.filterAlert.actions.lastObject.enabled = PHConfigurationReadFilterText(field.text, maximum) != nil;
}

- (void)editFilter:(UIButton *)button {
    if (self.filterWindow || self.formationWindow) return;
    NSString *key = nil;
    for (NSString *candidate in self.filterButtons) if (self.filterButtons[candidate] == button) { key = candidate; break; }
    if (!key) return;
    NSDictionary *filters = PHConfigurationBattleFilters(self.state[@"config"]);
    self.editingFilter = key;
    NSString *name = [key isEqualToString:@"entryModes"] ? @"mode" : [key isEqualToString:@"sourceModes"] ? @"source" : @"multi";
    NSString *message = @"以逗號分隔整數，例如 0,1,12。最多 32 個；留空會停止新操作，已套用位置會還原。";
    message = [message stringByAppendingString:@" 這些設定不能啟用多人套隊、數值寫入或連續轉珠。"];
    self.filterAlert = [UIAlertController alertControllerWithTitle:[NSString stringWithFormat:@"允許的 %@", name]
        message:message preferredStyle:UIAlertControllerStyleAlert];
    __weak PHOverlayController *weakSelf = self;
    [self.filterAlert addTextFieldWithConfigurationHandler:^(UITextField *field) {
        field.text = [filters[key] componentsJoinedByString:@","];
        field.keyboardType = UIKeyboardTypeNumbersAndPunctuation;
        field.autocorrectionType = UITextAutocorrectionTypeNo;
        field.accessibilityIdentifier = @"padcheaper.filterText";
        [field addTarget:weakSelf action:@selector(filterTextChanged:) forControlEvents:UIControlEventEditingChanged];
    }];
    [self.filterAlert addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:^(UIAlertAction *action) {
        [weakSelf closeFilterEditor];
    }]];
    [self.filterAlert addAction:[UIAlertAction actionWithTitle:@"儲存" style:UIAlertActionStyleDefault handler:^(UIAlertAction *action) {
        PHOverlayController *controller = weakSelf;
        if (!controller) return;
        controller.action(key, controller.filterAlert.textFields.firstObject.text ?: @"");
        [controller closeFilterEditor];
    }]];
    UIWindowScene *scene = self.view.window.windowScene;
    for (UIWindow *window in scene.windows) if (window.isKeyWindow) self.filterPreviousWindow = window;
    if (!self.filterPreviousWindow && [UIApplication.sharedApplication.delegate respondsToSelector:@selector(window)])
        self.filterPreviousWindow = UIApplication.sharedApplication.delegate.window;
    self.filterWindow = scene ? [[UIWindow alloc] initWithWindowScene:scene] : [[UIWindow alloc] initWithFrame:self.view.window.bounds];
    self.filterWindow.windowLevel = UIWindowLevelAlert + 2;
    self.filterWindow.rootViewController = [UIViewController new];
    [self.filterWindow makeKeyAndVisible];
    [self.filterWindow.rootViewController presentViewController:self.filterAlert animated:YES completion:nil];
}

- (void)adoptEndpoint {
    self.action(@"adoptEndpoint", nil);
    [self updateWithSnapshot:self.snapshot()];
}

- (void)retry {
    self.action(@"retry", nil);
    [self updateWithSnapshot:self.snapshot()];
}

- (void)copyDiagnostics {
    NSDictionary *state = self.snapshot();
    UIPasteboard.generalPasteboard.string = state[@"diagnostics"] ?: @"PADCheaper 已載入，尚無診斷資料。";
    self.action(@"copied", nil);
    [self updateWithSnapshot:self.snapshot()];
}

- (void)restoreBattle {
    self.action(@"battleRestore", nil);
    [self updateWithSnapshot:self.snapshot()];
}

- (void)openFormation {
    if (self.formationWindow) return;
    self.action(@"orbsStop", nil);
    self.state = self.snapshot();
    UIWindowScene *scene = self.view.window.windowScene;
    UIWindow *guest = nil;
    for (UIWindow *candidate in scene.windows) if (candidate.isKeyWindow) { guest = candidate; break; }
    if (!guest && [UIApplication.sharedApplication.delegate respondsToSelector:@selector(window)])
        guest = UIApplication.sharedApplication.delegate.window;
    self.guestWindow = guest;
    __weak PHOverlayController *weakSelf = self;
    self.formationController = [[PHFormationController alloc] initWithTeam:self.state[@"formationDraft"]
        library:self.state[@"formationLibrary"] battle:self.state[@"battleState"] snapshot:self.snapshot
        action:self.action close:^{ [weakSelf closeFormation]; }];
    self.formationWindow = scene ? [[UIWindow alloc] initWithWindowScene:scene] :
        [[UIWindow alloc] initWithFrame:self.view.window.bounds];
    self.formationWindow.windowLevel = UIWindowLevelAlert + 2;
    self.formationWindow.rootViewController = self.formationController;
    // A dedicated editor window accepts search keyboard input. The floating
    // passthrough window itself always leaves the game's key-window status alone.
    [self.formationWindow makeKeyAndVisible];
}

- (void)closeFormation {
    self.formationWindow.hidden = YES;
    self.formationWindow.rootViewController = nil;
    self.formationWindow = nil;
    self.formationController = nil;
    if (self.guestWindow && !self.guestWindow.hidden) [self.guestWindow makeKeyWindow];
    self.guestWindow = nil;
    [self updateWithSnapshot:self.snapshot()];
    if (self.returnToStage) [self closePanel];
}

- (void)openOrbs {
    if (self.orbWindow || self.formationWindow || self.filterWindow || self.stageWindow) return;
    self.action(@"orbsObserve", nil);
    UIWindowScene *scene = self.view.window.windowScene;
    __weak PHOverlayController *weakSelf = self;
    self.orbController = [[PHOrbController alloc] initWithSnapshot:self.snapshot action:self.action close:^{
        [weakSelf closeOrbs];
    }];
    self.orbController.compareDungeon = ^(NSDictionary *report) {
        weakSelf.returnToStage = NO;
        [weakSelf closeOrbs];
        [weakSelf openFormation];
        [weakSelf.formationController showDungeonComparison:report];
    };
    self.orbController.openStage = ^{
        weakSelf.returnToStage = NO;
        [weakSelf closeOrbs]; [weakSelf openStage];
    };
    self.orbWindow = scene ? [[UIWindow alloc] initWithWindowScene:scene] : [[UIWindow alloc] initWithFrame:self.view.window.bounds];
    self.orbWindow.windowLevel = UIWindowLevelAlert + 2;
    self.orbWindow.rootViewController = self.orbController;
    self.orbWindow.hidden = NO;
}

- (void)openStage {
    if (self.stageWindow || self.orbWindow || self.formationWindow || self.filterWindow) return;
    self.returnToStage = NO;
    // Opening the panel is read-only, including during an active run.
    UIWindowScene *scene = self.view.window.windowScene;
    __weak PHOverlayController *weakSelf = self;
    self.stageController = [[PHStageController alloc] initWithSnapshot:self.snapshot action:self.action close:^{
        [weakSelf closeStage];
    }];
    self.stageController.openSettings = ^(NSString *destination) {
        [weakSelf closeStage];
        weakSelf.returnToStage = YES;
        if ([destination isEqual:@"formation"]) [weakSelf openFormation];
        else if ([destination isEqual:@"orbs"]) {
            [weakSelf openOrbs]; [weakSelf.orbController showStrategySelection];
        }
        else {
            [weakSelf openPanel];
            if ([weakSelf.state[@"config"][@"experimentalWrites"] boolValue]) {
                UISwitch *toggle=weakSelf.switches[@"battleSwap"];
                [weakSelf.scroll scrollRectToVisible:[toggle.superview convertRect:toggle.superview.bounds toView:weakSelf.scroll] animated:NO];
            }
        }
    };
    self.stageWindow = scene ? [[UIWindow alloc] initWithWindowScene:scene] : [[UIWindow alloc] initWithFrame:self.view.window.bounds];
    self.stageWindow.windowLevel = UIWindowLevelAlert + 2;
    self.stageWindow.rootViewController = self.stageController;
    self.stageWindow.hidden = NO;
}

- (void)closeStage {
    self.stageWindow.hidden = YES; self.stageWindow.rootViewController = nil;
    self.stageWindow = nil; self.stageController = nil;
    [self closePanel];
}

- (void)closeOrbs {
    if (self.shortcutsCollapsed) self.action(@"orbsObserveStop", nil);
    self.orbWindow.hidden = YES;
    self.orbWindow.rootViewController = nil;
    self.orbWindow = nil; self.orbController = nil;
    [self closePanel];
}

- (void)dismissTimer {
    self.action(@"timerDismiss", nil);
    [self updateWithSnapshot:self.snapshot()];
}

- (void)updateWithSnapshot:(NSDictionary *)state {
    self.state = state;
    if (!self.isViewLoaded) return;
    NSString *tone = state[@"tone"];
    BOOL active = [tone isEqualToString:@"active"], error = [tone isEqualToString:@"error"];
    BOOL ready = [tone isEqualToString:@"ready"];
    UIColor *color = active ? PHUIColorMint() : error ? UIColor.systemRedColor :
                     ready ? [UIColor colorWithRed:0.38 green:0.78 blue:0.98 alpha:1.0] : PHUIColorGold();
    NSString *shortStatus = active ? @"啟用" : error ? @"錯誤" : ready ? @"就緒" : @"載入";
    self.bubble.backgroundColor = active ? [UIColor colorWithRed:0.065 green:0.145 blue:0.135 alpha:0.96] :
                                  error ? [UIColor colorWithRed:0.180 green:0.070 blue:0.085 alpha:0.96] :
                                  [UIColor colorWithRed:0.055 green:0.094 blue:0.122 alpha:0.96];
    [self.bubble setTitle:error ? shortStatus : @"轉珠" forState:UIControlStateNormal];
    [self.bubble setTitleColor:color forState:UIControlStateNormal];
    self.bubble.layer.borderColor = color.CGColor;
    self.bubble.accessibilityLabel = [NSString stringWithFormat:@"PADCheaper 已載入，%@，%@", shortStatus,
        self.shortcutsCollapsed ? @"展開轉珠快捷列" : @"收合轉珠快捷列"];
    self.bubble.accessibilityValue = self.shortcutsCollapsed ? @"快捷列已收合" : @"快捷列已展開";
    self.bubble.accessibilityHint = @"可拖動到螢幕另一側";
    NSDictionary *orbs = state[@"orbState"];
    BOOL orbBusy = [orbs[@"busy"] boolValue];
    self.bubble.hidden = self.expanded;
    self.panel.hidden = !self.expanded;
    const BOOL shortcutsHidden = self.expanded || self.shortcutsCollapsed;
    self.orbOnceShortcut.hidden = self.orbAutoShortcut.hidden = shortcutsHidden;
    self.settingsShortcut.hidden = self.shortcutBar.hidden = shortcutsHidden;
    self.stageShortcut.hidden = shortcutsHidden;
    if (self.shortcutShowsCollapse != orbBusy) {
        self.shortcutShowsCollapse = orbBusy;
        [self.settingsShortcut setImage:[UIImage systemImageNamed:orbBusy ?
            @"arrow.down.right.and.arrow.up.left" : @"gearshape.fill"] forState:UIControlStateNormal];
    }
    self.settingsShortcut.enabled = YES;
    self.settingsShortcut.accessibilityLabel = orbBusy ? @"收合浮動快捷列" : @"開啟 PADCheaper 設定";
    self.settingsShortcut.accessibilityHint = orbBusy ? @"工作繼續執行；收合後仍可按主球立即停止" : @"";
    self.orbOnceShortcut.enabled = [orbs[@"canOnce"] boolValue];
    self.orbAutoShortcut.enabled = orbBusy || [orbs[@"canStart"] boolValue];
    NSDictionary *stage = orbs[@"stageProgression"];
    const BOOL stageActive = [stage[@"active"] boolValue];
    NSString *stopLabel = stageActive ? @"停止未通關推進" : [orbs[@"automatic"] boolValue] ? @"停止自動轉珠" : @"停止本次轉珠";
    self.orbAutoShortcut.accessibilityLabel = orbBusy ? stopLabel : @"開始自動轉珠，沿用目前策略";
    self.orbAutoShortcut.backgroundColor = orbBusy ? [UIColor colorWithRed:0.86 green:0.18 blue:0.22 alpha:0.95] :
        self.orbAutoShortcut.enabled ? [PHUIColorMint() colorWithAlphaComponent:0.16] : [UIColor colorWithWhite:1 alpha:0.07];
    self.orbAutoShortcut.layer.borderColor = (orbBusy ? [UIColor colorWithWhite:1 alpha:0.28] :
        self.orbAutoShortcut.enabled ? [PHUIColorMint() colorWithAlphaComponent:0.36] : [UIColor colorWithWhite:1 alpha:0.10]).CGColor;
    [self.orbAutoShortcut setTitleColor:orbBusy ? UIColor.whiteColor :
        (self.orbAutoShortcut.enabled ? PHUIColorMint() : [UIColor colorWithWhite:1 alpha:0.42]) forState:UIControlStateNormal];
    NSString *autoTitle = orbBusy ? @"停止" : @"自動";
    if (![self.orbAutoShortcut.currentTitle isEqual:autoTitle])
        [self.orbAutoShortcut setTitle:autoTitle forState:UIControlStateNormal];
    self.orbOnceShortcut.backgroundColor = self.orbOnceShortcut.enabled ?
        PHUIColorMint() : [UIColor colorWithWhite:1 alpha:0.07];
    self.orbOnceShortcut.layer.borderColor = (self.orbOnceShortcut.enabled ?
        PHUIColorMint() : [UIColor colorWithWhite:1 alpha:0.10]).CGColor;
    [self.orbOnceShortcut setTitleColor:self.orbOnceShortcut.enabled ? PHUIColorDeepInk() : UIColor.whiteColor
                               forState:UIControlStateNormal];
    NSString *orbMessage = [orbs[@"message"] isKindOfClass:NSString.class] ? orbs[@"message"] : @"";
    if (stageActive) {
        NSString *place = [stage[@"stageGroup"] unsignedIntegerValue] ? [NSString stringWithFormat:@"Stage %@-%@ · 關%@",
            stage[@"stageGroup"],stage[@"stageIndex"] ?: @0,stage[@"stageOrdinal"] ?: @0] :
            [NSString stringWithFormat:@"地城%@ · 關%@",stage[@"dungeon"] ?: @0,stage[@"floor"] ?: @0];
        orbMessage = [NSString stringWithFormat:@"%@ · 完成%@關 · %@",place,stage[@"completed"] ?: @0,stage[@"message"] ?: @""];
    }
    NSString *lastMessage = orbMessage;
    if (!orbBusy && [orbs[@"multiplayerMessage"] length])
        orbMessage = orbs[@"multiplayerMessage"];
    self.orbShortcutStatus.text = [[orbMessage componentsSeparatedByString:@"\n"] firstObject];
    self.orbShortcutStatus.accessibilityLabel = !orbBusy && [orbs[@"multiplayerMessage"] length] &&
        lastMessage.length && [@[@"stopped", @"blocked", @"fault"] containsObject:orbs[@"phase"] ?: @""] ?
        [orbMessage stringByAppendingFormat:@"\n上次工作：%@", lastMessage] : orbMessage;
    self.orbOnceShortcut.accessibilityHint = [orbs[@"multiplayerMessage"] length] ? orbs[@"multiplayerMessage"] :
        @"讀取目前盤面並執行一條路徑";
    self.orbAutoShortcut.accessibilityHint = !orbBusy && [orbs[@"multiplayerActive"] boolValue] ?
        ([orbs[@"eightAutoAvailable"] boolValue] ? @"8 人 Auto 連續處理本場，結算時停止" : @"請查看目前多人操作狀態") : @"";
    self.orbShortcutStatus.hidden = shortcutsHidden || !orbMessage.length ||
        (!stageActive && [orbs[@"phase"] isEqual:@"idle"] && ![orbs[@"multiplayerActive"] boolValue]);
    if (orbBusy) {
        self.bubble.backgroundColor = [UIColor colorWithRed:0.84 green:0.16 blue:0.20 alpha:0.97];
        [self.bubble setTitle:@"停止" forState:UIControlStateNormal];
        [self.bubble setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
        self.bubble.layer.borderColor = [UIColor colorWithWhite:1 alpha:0.42].CGColor;
        self.bubble.accessibilityLabel = stopLabel;
        self.bubble.accessibilityHint = @"立即停止本次工作；不必展開快捷列";
    }
    self.statusDot.backgroundColor = color;
    self.statusCard.layer.borderColor = [color colorWithAlphaComponent:0.30].CGColor;
    self.statusLabel.text = state[@"title"];
    self.statusLabel.textColor = color;
    self.reasonLabel.text = state[@"reason"];

    NSDictionary *draft = [state[@"formationDraft"] isKindOfClass:NSDictionary.class] ? state[@"formationDraft"] : nil;
    NSString *teamTitle = [draft[@"title"] isKindOfClass:NSString.class] && [draft[@"title"] length] ? draft[@"title"] : @"預設隊伍";
    NSUInteger filledSlots = 0;
    if ([draft[@"slots"] isKindOfClass:NSArray.class]) {
        for (id slot in draft[@"slots"]) {
            if ([slot isKindOfClass:NSDictionary.class] && [slot[@"body"] isKindOfClass:NSDictionary.class] &&
                [slot[@"body"][@"id"] unsignedIntegerValue] > 0) {
                ++filledSlots;
            }
        }
    }
    NSUInteger teamCount = [state[@"formationLibrary"][@"teams"] isKindOfClass:NSArray.class] ?
        [state[@"formationLibrary"][@"teams"] count] : 0;
    NSString *strategyName = PHResolvedOrbProfileName(orbs);
    self.contextLabel.text = [NSString stringWithFormat:@"編隊：%@（%lu/6） · 策略：%@",
        teamTitle, (unsigned long)filledSlots, strategyName];
    self.formationTileSubtitle.text = teamCount ?
        [NSString stringWithFormat:@"%@ · %lu/6 人（共 %lu 隊）", teamTitle, (unsigned long)filledSlots, (unsigned long)teamCount] :
        [NSString stringWithFormat:@"%@ · %lu/6 人", teamTitle, (unsigned long)filledSlots];
    self.orbsTileSubtitle.text = orbBusy ? ([orbs[@"automatic"] boolValue] ? @"執行中 · 自動轉珠與技能" : @"執行中 · 單次轉珠") :
        [NSString stringWithFormat:@"%@ · 盤面與技能設定", strategyName];
    NSString *stagePreviewScope = [orbs[@"stagePreview"] isKindOfClass:NSDictionary.class] ? orbs[@"stagePreview"][@"scope"] : nil;
    self.stageTileSubtitle.text = stageActive ?
        [NSString stringWithFormat:@"推進中 · 已完成 %@ 關", stage[@"completed"] ?: @0] :
        ([stagePreviewScope isKindOfClass:NSString.class] && stagePreviewScope.length ? stagePreviewScope : @"未通關推進 · Special 指定起點與單關周回");

    NSDictionary *config = state[@"config"];
    NSDictionary *filters = PHConfigurationBattleFilters(config);
    BOOL canSave = [state[@"canSaveConfig"] boolValue];
    for (NSString *key in self.switches) {
        UISwitch *toggle = self.switches[key];
        toggle.on = [key isEqualToString:@"experimentalWrites"] ? [config[key] boolValue] :
                    [key hasPrefix:@"allowAll"] || [key isEqual:@"autoApplyTeam"] ? [filters[key] boolValue] :
                    [config[@"features"][key] boolValue];
        toggle.enabled = canSave;
        self.captions[key].text = [key isEqualToString:@"experimentalWrites"] ?
            (canSave ? @"切換後自動儲存" : @"設定無法寫入，請重新檢查") :
            [key isEqual:@"autoApplyTeam"] ? (toggle.on ? state[@"featureStates"][key] ?: @"下次入場使用選中的儲存隊伍，重算 SB" : @"關閉；可在編輯器手動套用") :
            [key hasPrefix:@"allowAll"] ? (toggle.on ? @"接受所有分類；仍僅限單人" : @"使用下方允許清單；仍僅限單人") : state[@"featureStates"][key];
    }
    NSArray *listKeys = @[@"entryModes", @"sourceModes"];
    NSArray *allKeys = @[@"allowAllModes", @"allowAllSources"];
    NSArray *names = @[@"mode", @"source"];
    for (NSUInteger i = 0; i < listKeys.count; ++i) {
        UIButton *button = self.filterButtons[listKeys[i]];
        button.hidden = [filters[allKeys[i]] boolValue];
        button.enabled = canSave;
        NSString *values = [filters[listKeys[i]] count] ? [filters[listKeys[i]] componentsJoinedByString:@","] : @"無（停止新操作）";
        [button setTitle:[NSString stringWithFormat:@"%@：%@ · 編輯", names[i], values] forState:UIControlStateNormal];
        button.titleLabel.lineBreakMode = NSLineBreakByTruncatingMiddle;
    }
    NSDictionary *endpoint = state[@"endpoint"];
    NSString *host = endpoint[@"host"], *path = endpoint[@"path"];
    BOOL observed = host.length > 0 && [path hasPrefix:@"/"];
    self.endpointLabel.text = observed ? [NSString stringWithFormat:@"偵測到 API：%@%@\n目前設定：%@", host, path,
                                          [state[@"endpointConfigured"] boolValue] ? @"已套用" : @"未套用"] :
                                         @"API 尚未偵測。請在遊戲內儲存一次隊伍，再按下方按鈕。";
    self.endpointButton.enabled = observed && canSave;
    self.checksLabel.text = state[@"checks"];
    self.saveLabel.text = state[@"saveSummary"];
    NSString *savePhase = state[@"saveState"][@"phase"];
    self.saveLabel.textColor = [savePhase hasSuffix:@"failed"] ?
        UIColor.systemRedColor : [UIColor colorWithRed:0.78 green:0.86 blue:0.90 alpha:1.0];
    NSDictionary *battle = state[@"battleState"];
    [self.filterToggle setTitle:self.filterSettings.hidden ? @"單人入場條件 ▾" : @"單人入場條件 ▴"
                       forState:UIControlStateNormal];
    [self.formationController updateBattle:battle];
    self.battleLabel.text = [NSString stringWithFormat:@"%@\n%@", battle[@"message"] ?: @"等待戰鬥檢查",
        battle[@"gate"] ?: @""];
    self.battleRestore.enabled = [battle[@"canRestore"] boolValue];
    [self.battleRestore setTitle:[battle[@"canRetryRestore"] boolValue] ? @"重試未完成還原" : @"全部還原／取消"
        forState:UIControlStateNormal];
    self.timerDismiss.enabled = [state[@"targetMatched"] boolValue] && [state[@"timerState"][@"canDismiss"] boolValue];
    self.timerLabel.text = state[@"timerSummary"];
    self.pathLabel.text = [@"設定檔：\n" stringByAppendingString:(state[@"configPath"] ?: @"初始化中")];
    self.feedbackLabel.text = state[@"feedback"];
    self.feedbackLabel.hidden = self.feedbackLabel.text.length == 0;
}
@end

@interface PHOverlayHost : NSObject
@property(nonatomic, copy) PHOverlaySnapshot snapshot;
@property(nonatomic, copy) PHOverlayAction action;
@property(nonatomic, strong) PHPassthroughWindow *window;
@property(nonatomic, strong) PHOverlayController *controller;
@property(nonatomic, strong) NSTimer *timer;
@property(nonatomic) BOOL visible;
- (void)start;
- (void)refresh;
@end

@implementation PHOverlayHost
- (void)start {
    NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
    for (NSString *name in @[UIApplicationDidBecomeActiveNotification, UIApplicationDidEnterBackgroundNotification,
                            UIWindowDidBecomeVisibleNotification, UISceneDidActivateNotification,
                            UISceneDidDisconnectNotification]) {
        [center addObserver:self selector:@selector(scheduleRefresh:) name:name object:nil];
    }
    self.timer = [NSTimer timerWithTimeInterval:1 target:self selector:@selector(refresh) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:self.timer forMode:NSRunLoopCommonModes];
    [self refresh];
}

- (void)scheduleRefresh:(NSNotification *)notification {
    // UIKit may notify synchronously while a window is being attached.
    dispatch_async(dispatch_get_main_queue(), ^{ [self refresh]; });
}

- (void)refresh {
    UIApplication *app = UIApplication.sharedApplication;
    UIWindow *host = nil;
    UIWindowScene *scene = nil;
    if (app.applicationState == UIApplicationStateActive) {
        for (UIScene *candidate in app.connectedScenes) {
            if (![candidate isKindOfClass:UIWindowScene.class] ||
                candidate.activationState != UISceneActivationStateForegroundActive) continue;
            UIWindowScene *windowScene = (UIWindowScene *)candidate;
            for (UIWindow *window in windowScene.windows) {
                if ([window isKindOfClass:PHPassthroughWindow.class] || window.hidden ||
                    !window.rootViewController || window.windowLevel != UIWindowLevelNormal) continue;
                host = window;
                scene = windowScene;
                if (window.isKeyWindow) break;
            }
            if (host) break;
        }
        if (!host && [app.delegate respondsToSelector:@selector(window)]) {
            host = app.delegate.window;
            if (host.hidden || !host.rootViewController || [host isKindOfClass:PHPassthroughWindow.class]) host = nil;
            scene = host.windowScene;
        }
    }
    if (host) {
        if (!self.window || self.window.windowScene != scene) {
            self.window.hidden = YES;
            self.window = scene ? [[PHPassthroughWindow alloc] initWithWindowScene:scene] :
                                  [[PHPassthroughWindow alloc] initWithFrame:host.bounds];
            self.controller = [PHOverlayController new];
            self.controller.snapshot = self.snapshot;
            self.controller.action = self.action;
            self.window.rootViewController = self.controller;
            self.window.windowLevel = UIWindowLevelAlert + 1;
            self.window.backgroundColor = UIColor.clearColor;
        }
        self.window.frame = scene ? scene.coordinateSpace.bounds : host.bounds;
        // Deliberately show without makeKeyAndVisible; the game stays key.
        self.window.hidden = NO;
        [self.controller loadViewIfNeeded];
    } else {
        self.window.hidden = YES;
    }
    BOOL visible = host != nil;
    if (visible != self.visible) {
        self.visible = visible;
        self.action(@"overlayVisible", @(visible));
    }
    // The Orb window refreshes itself. Its close path refreshes the controls
    // underneath, so the host need not build a second snapshot during scroll.
    UIScrollView *scroll = self.controller.scroll;
    if (visible && (self.controller.orbWindow || scroll.tracking || scroll.dragging || scroll.decelerating)) return;
    [self.controller updateWithSnapshot:self.snapshot()];
}
@end

void PHShowOverlay(PHOverlaySnapshot snapshot, PHOverlayAction action) {
    NSCAssert(NSThread.isMainThread, @"PADCheaper overlay must initialize on main");
    static PHOverlayHost *host;
    if (host) return;
    host = [PHOverlayHost new];
    host.snapshot = snapshot;
    host.action = action;
    [host start];
}
