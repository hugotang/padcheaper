#import <UIKit/UIKit.h>
#import <WebKit/WebKit.h>
#import "PHOverlay.h"
#import "PHOrbController.h"
#import "PHStageController.h"
#import "PHOrbModel.h"
#import "PHOrbPlanning.h"
#import "PHOrbProfiles.h"
#import "PHOrbProfileEditor.h"
#import "PHOrbSession.h"
#import "PHConfiguration.h"
#import "PHFormationModel.h"
#include "PHTargetGenerated.h"
#import <dispatch/dispatch.h>
#include <dlfcn.h>
#include <math.h>
#include <stdlib.h>

static NSString *PHProbeRoot;
static NSMutableArray<NSString *> *PHProbeFailures;
static UIWindow *PHProbeLegacyOverlay;
static NSHashTable<UIWindow *> *PHProbeLegacyWindows;
static NSDictionary *PHProbeRestartLibrary;
static NSMutableArray<NSDictionary *> *PHProbeGeometry;
static NSMutableArray<NSDictionary *> *PHProbeFloatingHits;
static NSMutableArray<NSDictionary *> *PHProbeStageHits;
static NSMutableDictionary *PHProbeEightResumeStates;
static NSDictionary *PHProbeFocusedEditor;
static void *PHProbeDylib;

@interface UIViewController (PHProbeOverlayState)
- (void)updateWithSnapshot:(NSDictionary *)snapshot;
- (void)openOrbs;
- (void)openFormation;
- (void)rebuild;
@end

static NSDictionary *PHProbeJSON(NSString *name) {
    NSData *data = [NSData dataWithContentsOfFile:[PHProbeRoot stringByAppendingPathComponent:name]];
    return data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
}

static BOOL PHProbeLegacy(void) {
    return [NSBundle.mainBundle.infoDictionary[@"PHProbeLegacy"] boolValue];
}
static NSString *PHProbeScope(void) {
    return NSBundle.mainBundle.infoDictionary[@"PHProbeScope"] ?: @"full";
}
// Screenshot/report prefix. The iPad run sets PHProbePrefix so its renders do
// not overwrite the iPhone ones collected from the same build directory.
static NSString *PHProbePrefix(void) {
    NSString *prefix = NSBundle.mainBundle.infoDictionary[@"PHProbePrefix"];
    return prefix.length ? prefix : PHProbeLegacy() ? @"legacy" : @"overlay";
}

static void PHProbeCheck(BOOL condition, NSString *message) {
    if (!condition) [PHProbeFailures addObject:message];
}

static NSDictionary *PHProbeProfileReceipt(NSDictionary *value, NSDictionary *formations) {
    NSDictionary *library = value[@"library"], *selected = nil;
    for (NSDictionary *record in library[@"profiles"])
        if ([record[@"id"] isEqual:library[@"selected"]]) { selected = record; break; }
    return @{@"requestID":value[@"requestID"] ?: @"", @"ok":@YES, @"library":library,
        @"formations":formations ?: @{}, @"settings":selected ? selected[@"settings"] : value[@"settings"]};
}

static BOOL PHProbeHasAwakeningArtwork(UIImage *image) {
    CGImageRef source = image.CGImage;
    if (!source) return NO;
    size_t width = CGImageGetWidth(source), height = CGImageGetHeight(source);
    if (!width || !height || width > 4096 || height > 4096) return NO;
    unsigned char *pixels = calloc(width * height, 4);
    if (!pixels) return NO;
    CGColorSpaceRef colors = CGColorSpaceCreateDeviceRGB();
    CGContextRef context = CGBitmapContextCreate(pixels, width, height, 8, width * 4, colors,
        kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    size_t artwork = 0;
    if (context) {
        CGContextDrawImage(context, CGRectMake(0, 0, width, height), source);
        // Bright yellow/green sprite pixels are absent from the dark UI,
        // pale text and mint buttons in this dedicated awakening viewport.
        for (size_t i = 0; i < width * height; i++)
            if (pixels[i * 4] > 100 && pixels[i * 4 + 1] > 130 && pixels[i * 4 + 2] < 90) artwork++;
        CGContextRelease(context);
    }
    CGColorSpaceRelease(colors);
    free(pixels);
    return artwork > 100;
}

#include "orb_plan_storage_probe.inc"
#include "orb_fixed_leader_probe.inc"

static void PHProbeReport(NSString *phase) {
    NSDictionary *report = @{@"phase": phase, @"success": @(PHProbeFailures.count == 0), @"failures": PHProbeFailures,
        @"scope":PHProbeScope(),
        @"geometry":PHProbeGeometry ?: @[], @"floatingHitTests":PHProbeFloatingHits ?: @[],
        @"stageHitTests":PHProbeStageHits ?: @[], @"eightResume":PHProbeEightResumeStates ?: @{},
        @"focusedEditor":PHProbeFocusedEditor ?: @{}};
    NSData *data = [NSJSONSerialization dataWithJSONObject:report options:NSJSONWritingPrettyPrinted error:NULL];
    [data writeToFile:[NSHomeDirectory() stringByAppendingPathComponent:@"Documents/overlay-probe.json"] atomically:YES];
}

static UIView *PHProbeFind(UIView *root, NSString *identifier) {
    if ([root.accessibilityIdentifier isEqualToString:identifier]) return root;
    for (UIView *child in root.subviews) {
        UIView *found = PHProbeFind(child, identifier);
        if (found) return found;
    }
    return nil;
}

static void PHProbeOpenPanel(UIWindow *overlay) {
    UIView *panel = PHProbeFind(overlay, @"padcheaper.panel");
    UIButton *bubble = (UIButton *)PHProbeFind(overlay, @"padcheaper.bubble");
    PHProbeCheck(panel && bubble, @"Settings entry and panel must exist");
    if (!panel || !bubble || !panel.hidden) return;
    // The shared slot opens settings while idle; the bubble only
    // expands/collapses (or stops a running job).
    if ([[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue])
        [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
    UIButton *settings = (UIButton *)PHProbeFind(overlay, @"padcheaper.settingsShortcut");
    PHProbeCheck(settings && !settings.hidden && settings.enabled &&
        [settings.accessibilityLabel containsString:@"設定"], @"Idle shortcuts expose settings in the shared slot");
    [settings sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck(!panel.hidden, @"Settings remain reachable from the folded entry in two taps");
}

static void PHProbeFloatingTargets(UIWindow *overlay) {
    PHProbeCheck(!PHProbeFind(overlay, @"padcheaper.collapseShortcuts"), @"The capsule has no fifth collapse button");
    UIView *bar = PHProbeFind(overlay, @"padcheaper.shortcutBar");
    PHProbeCheck(bar && !bar.hidden && fabs(CGRectGetWidth(bar.bounds) - 252) < 0.5,
        @"The four-button capsule is 252 points wide");
    NSMutableArray<UIView *> *controls = [NSMutableArray array];
    for (NSString *identifier in @[@"padcheaper.bubble", @"padcheaper.orbsOnceShortcut",
                                   @"padcheaper.orbsAutoShortcut", @"padcheaper.stageShortcut", @"padcheaper.settingsShortcut"]) {
        UIView *control = PHProbeFind(overlay, identifier);
        PHProbeCheck(control && !control.hidden && CGRectContainsRect(overlay.bounds, control.frame) &&
            CGRectGetWidth(control.bounds) >= 44 && CGRectGetHeight(control.bounds) >= 44,
            [NSString stringWithFormat:@"Floating control %@ must be a visible on-screen 44-point target", identifier]);
        if (!control) continue;
        CGPoint center = [control convertPoint:CGPointMake(CGRectGetMidX(control.bounds), CGRectGetMidY(control.bounds)) toView:overlay];
        UIView *hit = [overlay hitTest:center withEvent:nil];
        BOOL enabled = ![control isKindOfClass:UIControl.class] || [(UIControl *)control isEnabled];
        BOOL ownsHit = hit == control || [hit isDescendantOfView:control];
        // UIKit may omit a disabled button from hit testing. It must never
        // redirect that tap to a different control; enabled actions and Stop
        // must always retain their own on-screen target.
        PHProbeCheck(enabled ? ownsHit : (!hit || ownsHit),
            [NSString stringWithFormat:@"Floating control %@ hit mismatch: enabled=%d frame=%@ hit=%@",
                identifier, enabled, NSStringFromCGRect(control.frame), hit.accessibilityIdentifier ?: NSStringFromClass(hit.class)]);
        if (!PHProbeFloatingHits) PHProbeFloatingHits = [NSMutableArray array];
        [PHProbeFloatingHits addObject:@{@"control":identifier, @"enabled":@(enabled),
            @"frame":NSStringFromCGRect(control.frame), @"hit":hit.accessibilityIdentifier ?: NSStringFromClass(hit.class) ?: @"nil",
            @"ownsHit":@(ownsHit)}];
        for (UIView *previous in controls)
            PHProbeCheck(!CGRectIntersectsRect(previous.frame, control.frame), @"Floating controls must never overlap each other");
        [controls addObject:control];
    }
    UIView *status = PHProbeFind(overlay, @"padcheaper.orbsShortcutStatus");
    if (status && !status.hidden) {
        PHProbeCheck(CGRectContainsRect(overlay.bounds, status.frame), @"Shortcut status must remain on screen");
        for (UIView *control in controls)
            PHProbeCheck(!CGRectIntersectsRect(status.frame, control.frame), @"Shortcut status must not cover a floating control");
    }
}

static void PHProbeFloatingLayout(UIWindow *overlay) {
    NSValue *originalPosition = [overlay.rootViewController valueForKey:@"position"];
    for (NSArray<NSNumber *> *position in @[@[@0,@0], @[@1,@0], @[@0,@1], @[@1,@1],
                                           @[@0.5,@0], @[@0.5,@0.5], @[@0.5,@1]]) {
        [overlay.rootViewController setValue:[NSValue valueWithCGPoint:
            CGPointMake(position[0].doubleValue, position[1].doubleValue)] forKey:@"position"];
        [overlay.rootViewController.view setNeedsLayout];
        [overlay.rootViewController.view layoutIfNeeded];
        PHProbeFloatingTargets(overlay);
        CGRect usable = CGRectInset(UIEdgeInsetsInsetRect(overlay.rootViewController.view.bounds,
            overlay.rootViewController.view.safeAreaInsets), 8, 8);
        if (position[0].doubleValue != 0.5 && CGRectGetWidth(usable) >= 306) {
            UIView *bubble = PHProbeFind(overlay, @"padcheaper.bubble");
            UIView *bar = PHProbeFind(overlay, @"padcheaper.shortcutBar");
            // Top/bottom docking clamps the 52pt capsule 2pt farther inward
            // than the 48pt bubble, but must not move it to a separate row.
            PHProbeCheck(fabs(CGRectGetMidY(bubble.frame) - CGRectGetMidY(bar.frame)) <= 2.5,
                @"Docked controls stay beside the bubble when the safe width fits the four-button row");
        }
    }
    [overlay.rootViewController setValue:originalPosition forKey:@"position"];
    [overlay.rootViewController.view setNeedsLayout];
    [overlay.rootViewController.view layoutIfNeeded];
}

static UIWindow *PHProbeOverlay(UIWindowScene *scene) {
    if (PHProbeLegacy()) {
        if (!PHProbeLegacyOverlay.hidden && PHProbeFind(PHProbeLegacyOverlay, @"padcheaper.bubble")) return PHProbeLegacyOverlay;
        // Keyboard and other alert windows can arrive after the overlay. Keep
        // all observed candidates and select by the actual control hierarchy.
        for (UIWindow *window in PHProbeLegacyWindows) {
            if (!window.hidden && PHProbeFind(window, @"padcheaper.bubble")) {
                PHProbeLegacyOverlay = window;
                return window;
            }
        }
    }
    for (UIWindow *window in scene.windows) {
        if (PHProbeFind(window, @"padcheaper.bubble")) return window;
    }
    return nil;
}

static UIScrollView *PHProbeScrollParent(UIView *view) {
    UIView *parent = view.superview;
    while (parent && ![parent isKindOfClass:UIScrollView.class]) parent = parent.superview;
    return (UIScrollView *)parent;
}

static void PHProbeExpandOrbSection(UIWindow *orbWindow, NSString *key) {
    UIButton *header = (UIButton *)PHProbeFind(orbWindow, [@"padcheaper.orbsSection-" stringByAppendingString:key]);
    if (header && ![header.accessibilityValue isEqualToString:@"已展開"]) {
        // The next assertion scrolls and hit-tests in this same callback.
        // Complete this transition synchronously so UIKit accepts touches.
        [UIView performWithoutAnimation:^{
            [header sendActionsForControlEvents:UIControlEventTouchUpInside];
            [orbWindow layoutIfNeeded];
        }];
    }
}

static void PHProbeRevealBoard(UIWindow *overlay) {
    [overlay layoutIfNeeded];
    UIView *board = PHProbeFind(overlay, @"padcheaper.orbsBoard");
    UIScrollView *scroll = PHProbeScrollParent(board);
    PHProbeCheck(board && scroll, @"Board screenshot requires its scroll container");
    if (!board || !scroll) return;
    // The settings can push the entire board below the fixed action bar. A
    // screenshot is useful only after the board is visible, as after a swipe.
    CGRect boardRect = [board convertRect:board.bounds toView:scroll];
    CGFloat minimum = -scroll.adjustedContentInset.top;
    CGFloat maximum = MAX(minimum, scroll.contentSize.height - CGRectGetHeight(scroll.bounds) + scroll.adjustedContentInset.bottom);
    CGFloat desired = CGRectGetMinY(boardRect) - scroll.adjustedContentInset.top - 8;
    [scroll setContentOffset:CGPointMake(scroll.contentOffset.x, MIN(maximum, MAX(minimum, desired))) animated:NO];
    [overlay layoutIfNeeded];
    CGRect visible = UIEdgeInsetsInsetRect(scroll.bounds, scroll.adjustedContentInset);
    boardRect = [board convertRect:board.bounds toView:scroll];
    PHProbeCheck(!board.hidden && board.alpha > 0 && CGRectGetWidth(board.bounds) > 0 && CGRectGetHeight(board.bounds) > 0 &&
        CGRectContainsRect(CGRectInset(visible, -0.5, -0.5), boardRect),
        @"Board screenshot must show every row and column inside the scroll viewport");
    for (NSString *identifier in @[@"padcheaper.orbsClose", @"padcheaper.orbsRead", @"padcheaper.orbsExecute", @"padcheaper.orbsStart", @"padcheaper.orbsStop"]) {
        UIView *control = PHProbeFind(overlay, identifier);
        PHProbeCheck(control && CGRectContainsRect(overlay.bounds, [control convertRect:control.bounds toView:overlay]),
            @"Fixed orb actions remain visible after scrolling to the board");
    }
}

static void PHProbeRender(UIWindow *guest, UIWindow *overlay, NSString *name) {
    UIView *gameView = guest.rootViewController.view;
    // Presented sheets live beside the root view in UIKit's window hierarchy.
    // Rendering only the root silently omitted the editor being checked.
    UIView *overlayView = overlay;
    [gameView layoutIfNeeded];
    [overlayView layoutIfNeeded];
    UIGraphicsImageRenderer *renderer = [[UIGraphicsImageRenderer alloc] initWithBounds:gameView.bounds];
    UIImage *image = [renderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
        [gameView drawViewHierarchyInRect:gameView.bounds afterScreenUpdates:YES];
        [overlayView drawViewHierarchyInRect:gameView.bounds afterScreenUpdates:YES];
    }];
    NSString *prefix = PHProbePrefix();
    NSString *path = [NSHomeDirectory() stringByAppendingPathComponent:
                     [NSString stringWithFormat:@"Documents/%@-%@.png", prefix, name]];
    [UIImagePNGRepresentation(image) writeToFile:path atomically:YES];
}

typedef BOOL (^PHProbeCondition)(void);

#include "orb_fixed_plan_probe.inc"

static NSDictionary *PHProbeStep(NSString *name, PHProbeCondition ready, dispatch_block_t action) {
    return @{@"name":name, @"ready":[ready copy], @"action":[action copy]};
}

static BOOL PHProbePresented(UIViewController *parent, NSString *identifier, BOOL needsKeyboard) {
    UIViewController *editor = parent.presentedViewController;
    UIWindow *window = editor.viewIfLoaded.window;
    return editor && [editor.viewIfLoaded.accessibilityIdentifier isEqual:identifier] && window && !window.hidden &&
        !editor.isBeingPresented && !editor.isBeingDismissed && !editor.transitionCoordinator && !parent.transitionCoordinator &&
        (!needsKeyboard || window.isKeyWindow);
}

static BOOL PHProbeClosed(UIViewController *parent, UIWindow *guest) {
    return !parent.presentedViewController && !parent.transitionCoordinator && guest.isKeyWindow;
}

static void PHProbeRunSteps(NSArray<NSDictionary *> *steps, NSUInteger index, NSTimeInterval deadline,
                           UIWindow *guest, UIWindow *overlay) {
    NSDictionary *step = steps[index];
    PHProbeCondition ready = step[@"ready"];
    if (!ready()) {
        if (NSProcessInfo.processInfo.systemUptime >= deadline) {
            PHProbeCheck(NO, [NSString stringWithFormat:@"Timed out waiting for UI state: %@", step[@"name"]]);
            PHProbeRender(guest, overlay, @"orbs-transition-timeout");
            PHProbeReport(@"done");
            return;
        }
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 100 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            PHProbeRunSteps(steps, index, deadline, guest, overlay);
        });
        return;
    }
    PHProbeReport([@"orbs-" stringByAppendingString:step[@"name"]]);
    dispatch_block_t action = step[@"action"];
    action();
    if (index + 1 < steps.count) {
        // Return to UIKit between actions so presentation/dismissal completion
        // and viewDidAppear can run before the next control is exercised.
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 50 * NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
            PHProbeRunSteps(steps, index + 1, NSProcessInfo.processInfo.systemUptime + 10, guest, overlay);
        });
    }
}

#include "orb_readiness_probe.inc"
#include "stage_panel_probe.inc"

@interface PHProbeController : UIViewController
@end
@implementation PHProbeController
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor colorWithRed:0.09 green:0.24 blue:0.28 alpha:1];
    UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(24, 80, 260, 80)];
    label.text = @"PADCheaper\nSimulator load probe";
    label.numberOfLines = 2;
    label.textColor = UIColor.whiteColor;
    label.font = [UIFont systemFontOfSize:22 weight:UIFontWeightSemibold];
    [self.view addSubview:label];
}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskAll; }
@end

@interface PHProbeSceneDelegate : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@property(nonatomic) NSUInteger landscapeAttempts;
@property(nonatomic) BOOL stageChecked;
@property(nonatomic, copy) NSString *landscapeError;
@property(nonatomic) NSTimeInterval targetDeadline;
@property(nonatomic) NSTimeInterval overlayDeadline;
@property(nonatomic) NSUInteger formationAttempts;
@property(nonatomic) BOOL formationRecoveryChecked;
@property(nonatomic, strong) WKWebView *formationWeb;
- (void)startWithWindowScene:(UIWindowScene * _Nullable)scene;
- (void)exerciseOverlay;
- (void)exerciseStagePanel:(UIWindow *)overlay;
- (void)finishFloatingChecks:(UIWindow *)overlay;
- (void)finishPanelChecks;
- (void)verifyRejectedTarget;
- (void)verifyLandscape;
- (void)checkFormation;
- (void)verifyFormation;
- (void)exerciseLibrary;
- (void)verifyLibrary;
- (void)verifyFocusedEditor;
- (void)checkRestartedFormation;
- (void)finishPortrait;
@end

@implementation PHProbeSceneDelegate
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
    [self startWithWindowScene:(UIWindowScene *)scene];
}
- (void)startWithWindowScene:(UIWindowScene * _Nullable)scene {
    self.window = scene ? [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene] :
                          [[UIWindow alloc] initWithFrame:CGRectMake(0, 0, 393, 852)];
    self.window.rootViewController = [PHProbeController new];
    [self.window makeKeyAndVisible];
    if (PHProbeLegacy()) {
        PHProbeLegacyOverlay = nil;
        PHProbeLegacyWindows = [NSHashTable weakObjectsHashTable];
        [NSNotificationCenter.defaultCenter addObserverForName:UIWindowDidBecomeVisibleNotification object:nil
            queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *notification) {
                UIWindow *window = notification.object;
                if (window != self.window && window.windowLevel > UIWindowLevelNormal)
                    [PHProbeLegacyWindows addObject:window];
            }];
    }
    PHProbeRoot = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/PADHelper"];
    PHProbeFailures = [NSMutableArray array];
    PHProbeGeometry = [NSMutableArray array];
    [NSFileManager.defaultManager createDirectoryAtPath:PHProbeRoot withIntermediateDirectories:YES attributes:nil error:NULL];
    PHProbeRestartLibrary = PHProbeJSON(@"formation-restart.json");
    if (!PHProbeRestartLibrary) {
        NSDictionary *body = @{@"id":@14238, @"level":@0, @"skill":@0, @"awakenings":@-1,
            @"superAwakening":@-1, @"plus":@[@297,@297,@297], @"latents":@[]};
        NSDictionary *assist = @{@"id":@14132, @"level":@0, @"skill":@1, @"awakenings":@-1,
            @"superAwakening":@0, @"plus":@[@99,@99,@99], @"latents":@[]};
        NSMutableArray *slots = [NSMutableArray array];
        for (unsigned i = 0; i < 6; ++i) [slots addObject:@{@"body":body, @"assist":assist}];
        NSDictionary *legacy = @{@"schema":@1, @"title":@"舊版隊伍", @"slots":slots};
        [[NSJSONSerialization dataWithJSONObject:legacy options:0 error:NULL]
            writeToFile:[PHProbeRoot stringByAppendingPathComponent:@"formation.json"] atomically:YES];
    }
    NSDictionary *endpoint = @{@"schema": @1, @"host": @"example.invalid", @"path": @"/api.php", @"queryIncluded": @NO};
    [[NSJSONSerialization dataWithJSONObject:endpoint options:0 error:NULL]
     writeToFile:[PHProbeRoot stringByAppendingPathComponent:@"endpoint.json"] atomically:YES];
    NSString *library = [NSBundle.mainBundle.bundlePath stringByAppendingPathComponent:@"Frameworks/PADCheaperTest.dylib"];
    void *handle = dlopen(library.fileSystemRepresentation, RTLD_NOW | RTLD_LOCAL);
    PHProbeDylib = handle;
    const char *error = handle ? NULL : dlerror();
    PHProbeCheck(handle != NULL, error ? @(error) : @"Simulator dylib could not be loaded");
    self.targetDeadline = NSProcessInfo.processInfo.systemUptime + 90;
    self.overlayDeadline = NSProcessInfo.processInfo.systemUptime + 15;
    [self performSelector:@selector(exerciseOverlay) withObject:nil afterDelay:0.1];
}

- (void)exerciseStagePanel:(UIWindow *)overlay {
    PHOverlaySnapshot originalSnapshot=[overlay.rootViewController valueForKey:@"snapshot"];
    PHOverlayAction originalAction=[overlay.rootViewController valueForKey:@"action"];
    NSNumber *expanded=[overlay.rootViewController valueForKey:@"expanded"];
    NSNumber *collapsed=[overlay.rootViewController valueForKey:@"shortcutsCollapsed"];
    NSMutableDictionary *fixture=[originalSnapshot() mutableCopy];
    NSMutableDictionary *orbs=[@{@"canStartStage":@YES,@"canSetQuality":@YES,@"busy":@NO,@"inputFault":@NO,
        @"stageSellDrops":@NO,@"stageAutoTeams":@NO,@"phase":@"idle",
        @"stagePreview":@{@"canStart":@YES,@"scope":@"Stage總清單 · ALL",@"message":@"可從目前清單開始",@"destination":@""},
        @"stageProgression":@{@"active":@NO,@"phase":@"stopped",@"completed":@2,@"completedDungeons":@1,
            @"teamMode":@"applied",@"teamName":@"測試套用隊伍",@"message":@"等待 Clear 更新"}} mutableCopy];
    fixture[@"orbState"]=orbs;
    __block BOOL allowSave=YES, acceptStart=NO;
    NSMutableArray *actions=[NSMutableArray array];
    [overlay.rootViewController setValue:[^{ return fixture; } copy] forKey:@"snapshot"];
    [overlay.rootViewController setValue:[^(NSString *action,id value) {
        if ([action isEqual:@"orbsStageInspect"]) return;
        [actions addObject:action];
        if (allowSave && [action isEqual:@"orbsStageSellDrops"]) orbs[@"stageSellDrops"]=value;
        if (allowSave && [action isEqual:@"orbsStageAutoTeams"]) orbs[@"stageAutoTeams"]=value;
        if (acceptStart && [action isEqual:@"orbsStageStart"]) {
            orbs[@"stageProgression"]=@{@"active":@YES,@"scope":@"Stage總清單 · ALL",@"stageGroup":@2,
                @"stageIndex":@3,@"stageOrdinal":@2,@"completed":@26,@"message":@"結算中"};
            orbs[@"stagePreview"]=@{@"canStart":@NO};
            orbs[@"busy"]=@YES; orbs[@"canStop"]=@YES;
        }
        if ([action isEqual:@"orbsStop"]) { orbs[@"busy"]=@NO; orbs[@"stageProgression"]=@{@"active":@NO}; }
    } copy] forKey:@"action"];
    [overlay.rootViewController setValue:@NO forKey:@"expanded"];
    [overlay.rootViewController setValue:@NO forKey:@"shortcutsCollapsed"];
    [overlay.rootViewController updateWithSnapshot:fixture];
    [overlay.rootViewController.view setNeedsLayout]; [overlay layoutIfNeeded];
    PHProbeFloatingLayout(overlay);
    UIButton *entry=(UIButton *)PHProbeFind(overlay,@"padcheaper.stageShortcut");
    PHProbeCheck(entry && !entry.hidden,@"Stage has a direct floating shortcut");
    [entry sendActionsForControlEvents:UIControlEventTouchUpInside];
    NSArray *steps=@[
        PHProbeStep(@"stage-shortcut-ready", ^BOOL {
            UIWindow *window=[overlay.rootViewController valueForKey:@"stageWindow"];
            return window && !window.hidden && CGRectGetWidth(PHProbeFind(window,@"padcheaper.orbsStageStart").bounds)>=44;
        }, ^{
            UIWindow *window=[overlay.rootViewController valueForKey:@"stageWindow"];
            PHStageController *controller=[overlay.rootViewController valueForKey:@"stageController"];
            PHProbeStageControls(self.window,overlay,window,controller,orbs,actions,&allowSave);
            UILabel *readiness=(UILabel *)PHProbeFind(window,@"padcheaper.stageReadiness");
            PHProbeCheck([readiness.text isEqual:orbs[@"stagePreview"][@"message"]],@"Stage shows the normal readiness message by default");
            orbs[@"ignoreSkillCooldown"]=@YES; [controller refresh];
            PHProbeCheck([orbs[@"stageAutoTeams"] boolValue] && [readiness.text hasPrefix:orbs[@"stagePreview"][@"message"]] &&
                [readiness.text containsString:@"單人技能忽略 CD"],@"Auto team selection shows solo cooldown debugging before Start");
            orbs[@"canStartStage"]=@NO; [controller refresh];
            PHProbeCheck([readiness.text isEqual:orbs[@"stagePreview"][@"message"]],@"The preview alone cannot enable the cooldown notice");
            orbs[@"canStartStage"]=@YES;
            orbs[@"stagePreview"]=@{@"canStart":@NO,@"scope":@"僅本地下城 #3112",@"message":@"請啟用戰鬥隊員替換",@"destination":@"settings"};
            [controller refresh];
            PHProbeCheck([readiness.text isEqual:orbs[@"stagePreview"][@"message"]],@"Blocked Stage keeps the prerequisite message alone");
            [(UIButton *)PHProbeFind(window,@"padcheaper.stageSettings") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"stage-settings-open", ^BOOL {
            return ![overlay.rootViewController valueForKey:@"stageWindow"] && !PHProbeFind(overlay,@"padcheaper.panel").hidden;
        }, ^{
            PHProbeCheck(self.window.isKeyWindow,@"Stage settings navigation leaves the game key");
            [(UIButton *)PHProbeFind(overlay,@"padcheaper.close") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"stage-settings-return", ^BOOL {
            UIWindow *window=[overlay.rootViewController valueForKey:@"stageWindow"];
            return window && CGRectGetWidth(PHProbeFind(window,@"padcheaper.orbsStageStart").bounds)>=44;
        }, ^{
            UIWindow *window=[overlay.rootViewController valueForKey:@"stageWindow"];
            PHStageController *controller=[overlay.rootViewController valueForKey:@"stageController"];
            PHProbeCheck([((UILabel *)PHProbeFind(window,@"padcheaper.stageScope")).text containsString:@"3112"] &&
                ![(UIButton *)PHProbeFind(window,@"padcheaper.orbsStageStart") isEnabled],@"Returning from settings refreshes scope and missing prerequisites");
            orbs[@"stagePreview"]=@{@"canStart":@YES,@"scope":@"Stage總清單 · ALL",@"message":@"可開始"};
            acceptStart=YES; [controller refresh];
            UILabel *readiness=(UILabel *)PHProbeFind(window,@"padcheaper.stageReadiness");
            [(UIButton *)PHProbeFind(window,@"padcheaper.orbsStageStart") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([readiness.text containsString:@"推進中"] && [readiness.text containsString:@"單人技能忽略 CD"],
                @"Active Stage retains the cooldown debug notice alongside the running status");
        }),
        PHProbeStep(@"stage-accepted-start-closed", ^BOOL { return ![overlay.rootViewController valueForKey:@"stageWindow"]; }, ^{
            [overlay.rootViewController updateWithSnapshot:fixture];
            UILabel *status=(UILabel *)PHProbeFind(overlay,@"padcheaper.orbsShortcutStatus");
            UIButton *bubble=(UIButton *)PHProbeFind(overlay,@"padcheaper.bubble");
            PHProbeCheck(!status.hidden && [status.text containsString:@"Stage 2-3"] && [status.text containsString:@"完成26關"] &&
                [bubble.accessibilityLabel containsString:@"停止未通關推進"],@"Active Stage exposes progress even while the orb engine is idle");
            [actions removeAllObjects]; [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([actions isEqual:@[@"orbsStop"]],@"Floating Stop cancels the entire progression once");
            [overlay.rootViewController setValue:originalSnapshot forKey:@"snapshot"];
            [overlay.rootViewController setValue:originalAction forKey:@"action"];
            [overlay.rootViewController setValue:expanded forKey:@"expanded"];
            [overlay.rootViewController setValue:collapsed forKey:@"shortcutsCollapsed"];
            [overlay.rootViewController updateWithSnapshot:originalSnapshot()];
            [overlay.rootViewController.view setNeedsLayout]; [overlay layoutIfNeeded];
            self.stageChecked=YES; [self exerciseOverlay];
        })];
    PHProbeRunSteps(steps,0,NSProcessInfo.processInfo.systemUptime+10,self.window,overlay);
}

- (void)exerciseOverlay {
    UIWindow *overlay = PHProbeOverlay(self.window.windowScene);
    [self.window layoutIfNeeded];
    [overlay layoutIfNeeded];
    UIButton *readyBubble = (UIButton *)PHProbeFind(overlay, @"padcheaper.bubble");
    if (!overlay || overlay.hidden || readyBubble.window != overlay ||
        CGRectGetWidth(readyBubble.bounds) < 44 || CGRectGetHeight(readyBubble.bounds) < 44) {
        if (NSProcessInfo.processInfo.systemUptime < self.overlayDeadline) {
            PHProbeReport(@"waiting_overlay");
            [self performSelector:@selector(exerciseOverlay) withObject:nil afterDelay:0.1];
        } else {
            PHProbeCheck(NO, @"Timed out waiting for the initialized floating overlay");
            PHProbeRender(self.window, overlay, @"startup-timeout");
            PHProbeReport(@"done");
        }
        return;
    }
    if (!self.stageChecked) { [self exerciseStagePanel:overlay]; return; }
    if ([PHProbeScope() isEqual:@"stage"]) { PHProbeReport(@"done"); return; }
    if (PHProbeRestartLibrary) {
        PHProbeCheck([PHProbeJSON(@"formations.json") isEqual:PHProbeRestartLibrary], @"Restart keeps the saved library file intact");
        PHProbeCheck([PHProbeJSON(@"config.json")[@"battle"][@"autoApplyTeam"] isEqual:@YES], @"Automatic entry option survives a process restart");
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"quality"] isEqual:@"thorough"], @"Orb quality survives a process restart");
        PHOverlaySnapshot snapshot = [overlay.rootViewController valueForKey:@"snapshot"];
        PHProbeCheck([snapshot()[@"orbState"][@"ignoreSkillCooldown"] isEqual:@NO],
            @"Solo cooldown debugging resets on process restart");
        PHProbeCheck([[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue],
            @"A restarted overlay begins as a single folded button");
        PHProbeOpenPanel(overlay);
        [(UIButton *)PHProbeFind(overlay, @"padcheaper.formationOpen") sendActionsForControlEvents:UIControlEventTouchUpInside];
        UIWindow *formationWindow = [overlay.rootViewController valueForKey:@"formationWindow"];
        self.formationWeb = (WKWebView *)PHProbeFind(formationWindow, @"padcheaper.formationWeb");
        [self checkRestartedFormation];
        return;
    }
    PHProbeCheck(overlay != nil && !overlay.hidden, @"Floating GUI must appear before the target gate finishes");
    PHProbeCheck(!overlay.isKeyWindow && self.window.isKeyWindow, @"Overlay must leave the guest window key");
    NSDictionary *config = PHProbeJSON(@"config.json");
    PHProbeCheck(config != nil && [config[@"experimentalWrites"] isEqual:@NO], @"Config must exist before UUID validation");
    NSDictionary *migrated = PHProbeJSON(@"formations.json");
    PHProbeCheck([migrated[@"selected"] isEqual:@"legacy"] && [migrated[@"teams"] count] == 1 &&
        [migrated[@"teams"][0][@"team"] isEqual:PHProbeJSON(@"formation.json")], @"Old single-team drafts migrate without losing member settings");
    PHProbeCheck([config[@"battle"][@"autoApplyTeam"] isEqual:@NO], @"Automatic entry replacement starts disabled");
    PHProbeCheck([config[@"orbs"][@"quality"] isEqual:@"balanced"], @"New installs default to balanced orb quality");
    NSDictionary *status = PHProbeJSON(@"status.json");
    PHProbeCheck([status[@"loaded"] isEqual:@YES] && [status[@"targetMatched"] isEqual:@NO], @"Loaded status must be independent of feature activation");
    PHProbeCheck([status[@"saveState"][@"localSaveCount"] isEqual:@0] &&
                 [status[@"saveState"][@"acceptedCount"] isEqual:@0], @"GUI must not invent successful saves before a real request");
    UIButton *bubble = (UIButton *)PHProbeFind(overlay, @"padcheaper.bubble");
    CGPoint point = [bubble convertPoint:CGPointMake(CGRectGetMidX(bubble.bounds), CGRectGetMidY(bubble.bounds)) toView:overlay];
    UIView *bubbleHit = [overlay hitTest:point withEvent:nil];
    PHProbeCheck(bubbleHit == bubble, [NSString stringWithFormat:
        @"Floating button must receive touches (frame=%@ bounds=%@ point=%@ hit=%@)",
        NSStringFromCGRect(bubble.frame), NSStringFromCGRect(bubble.bounds), NSStringFromCGPoint(point),
        NSStringFromClass(bubbleHit.class) ?: @"nil"]);
    PHProbeCheck([overlay hitTest:CGPointMake(20, CGRectGetHeight(overlay.bounds) - 50) withEvent:nil] == nil,
                 @"Touches outside the button must pass through");
    UIButton *onceShortcut = (UIButton *)PHProbeFind(overlay, @"padcheaper.orbsOnceShortcut");
    UIButton *autoShortcut = (UIButton *)PHProbeFind(overlay, @"padcheaper.orbsAutoShortcut");
    UIButton *settingsShortcut = (UIButton *)PHProbeFind(overlay, @"padcheaper.settingsShortcut");
    PHProbeCheck(onceShortcut && autoShortcut && settingsShortcut &&
        onceShortcut.hidden && autoShortcut.hidden && settingsShortcut.hidden &&
        PHProbeFind(overlay, @"padcheaper.shortcutBar").hidden &&
        PHProbeFind(overlay, @"padcheaper.orbsShortcutStatus").hidden,
        @"Initial overlay hides all shortcut controls and status behind one bubble");
    PHProbeRender(self.window, overlay, @"bubble");
    [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHOverlaySnapshot readinessSnapshot = [overlay.rootViewController valueForKey:@"snapshot"];
    NSDictionary *readinessState = readinessSnapshot()[@"orbState"];
    PHProbeCheck([readinessState[@"onceReadiness"][@"readinessMonitoring"] boolValue] &&
        ![readinessState[@"automatic"] boolValue] && ![readinessState[@"searchTrace"] count],
        @"First PC expansion reaches the real runtime observation action without solving or starting Auto");
    UIView *panel = PHProbeFind(overlay, @"padcheaper.panel");
    PHProbeCheck(panel.hidden && !onceShortcut.hidden && !autoShortcut.hidden &&
        !settingsShortcut.hidden && !PHProbeFind(overlay, @"padcheaper.shortcutBar").hidden,
        @"First bubble tap expands the shortcut capsule without opening settings");
    PHProbeCheck(!onceShortcut.enabled && !autoShortcut.enabled,
        @"An unvalidated guest keeps both input shortcuts disabled after unfolding");
    PHProbeColdEightAuto(self.window,overlay);
    PHProbeEightResume(self.window,overlay,^{ [self finishFloatingChecks:overlay]; });
}

- (void)finishFloatingChecks:(UIWindow *)overlay {
    UIButton *onceShortcut=(UIButton *)PHProbeFind(overlay,@"padcheaper.orbsOnceShortcut");
    UIButton *autoShortcut=(UIButton *)PHProbeFind(overlay,@"padcheaper.orbsAutoShortcut");
    UIButton *settingsShortcut=(UIButton *)PHProbeFind(overlay,@"padcheaper.settingsShortcut");
    UIButton *bubble=(UIButton *)PHProbeFind(overlay,@"padcheaper.bubble");
    UIView *panel=PHProbeFind(overlay,@"padcheaper.panel");
    PHProbeFloatingTargets(overlay);
    CGPoint oldShortcutCenter = [onceShortcut convertPoint:CGPointMake(CGRectGetMidX(onceShortcut.bounds), CGRectGetMidY(onceShortcut.bounds)) toView:overlay];
    [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck(!bubble.hidden && onceShortcut.hidden && autoShortcut.hidden && settingsShortcut.hidden &&
        [overlay hitTest:oldShortcutCenter withEvent:nil] == nil,
        @"Collapsed shortcut area passes touches through to the guest");
    PHOverlaySnapshot runtimeSnapshot = [overlay.rootViewController valueForKey:@"snapshot"];
    PHProbeCheck([runtimeSnapshot()[@"orbState"][@"onceReadiness"][@"readinessMonitoring"] isEqual:@NO],
        @"Folding the only visible readiness controls stops passive board reads");
    PHProbeOpenPanel(overlay);
    PHProbeCheck(panel != nil && !panel.hidden, @"Expanded PC entry must still open the settings panel");
    UILabel *persistence = (UILabel *)PHProbeFind(overlay, @"padcheaper.persistence");
    PHProbeCheck([persistence.text containsString:@"尚未儲存隊伍"] &&
                 [persistence.text containsString:@"伺服器接受：0"], @"Panel must separate load/feature status from actual save and response status");
    for (NSString *key in @[@"experimentalWrites", @"skin", @"bgm", @"bgmUncleared", @"badge", @"timerFix", @"battleSwap"]) {
        UISwitch *toggle = (UISwitch *)PHProbeFind(overlay, [@"padcheaper." stringByAppendingString:key]);
        PHProbeCheck(toggle != nil && toggle.enabled, [@"Switch unavailable: " stringByAppendingString:key]);
        toggle.on = YES;
        [toggle sendActionsForControlEvents:UIControlEventValueChanged];
    }
    UIButton *adopt = (UIButton *)PHProbeFind(overlay, @"padcheaper.adoptEndpoint");
    PHProbeCheck(adopt.enabled, @"Observed endpoint must be available in diagnostic mode");
    [adopt sendActionsForControlEvents:UIControlEventTouchUpInside];
    NSDictionary *config = PHProbeJSON(@"config.json");
    PHProbeCheck([config[@"experimentalWrites"] isEqual:@YES] && [config[@"features"][@"skin"] isEqual:@YES] &&
                 [config[@"features"][@"bgm"] isEqual:@YES] && [config[@"features"][@"timerFix"] isEqual:@YES] &&
                 [config[@"features"][@"bgmUncleared"] isEqual:@YES] &&
                 [config[@"features"][@"battleSwap"] isEqual:@YES] && [config[@"features"][@"badge"] isEqual:@YES],
                 @"GUI switches must persist to config.json");
    PHProbeCheck([config[@"apiHosts"] isEqual:@[@"example.invalid"]] && [config[@"apiPaths"] isEqual:@[@"/api.php"]],
                 @"GUI must persist only the endpoint host and path");
    UIButton *restore = (UIButton *)PHProbeFind(overlay, @"padcheaper.battleRestore");
    PHProbeCheck(PHProbeFind(overlay, @"padcheaper.formationOpen") != nil && restore != nil,
                 @"Panel provides formation editing and all-member restore");
    for (NSString *identifier in @[@"battleSlot", @"battleTarget", @"battleApply", @"keypad"])
        PHProbeCheck(PHProbeFind(overlay, [@"padcheaper." stringByAppendingString:identifier]) == nil,
                     @"Obsolete quick-replacement controls must not occupy the panel");
    [self performSelector:@selector(finishPanelChecks) withObject:nil afterDelay:0.6];
}

- (void)finishPanelChecks {
    UIWindow *overlay = PHProbeOverlay(self.window.windowScene);
    UIButton *restore = (UIButton *)PHProbeFind(overlay, @"padcheaper.battleRestore");
    PHProbeCheck(restore != nil && !restore.enabled, @"Unmatched UUID must keep battle restore unavailable");
    // Direct action dispatch also exercises the runtime guard behind disabled UI.
    [restore sendActionsForControlEvents:UIControlEventTouchUpInside];
    UIButton *timerDismiss = (UIButton *)PHProbeFind(overlay, @"padcheaper.timerDismiss");
    PHProbeCheck(timerDismiss != nil && !timerDismiss.enabled, @"Manual timer control requires a verified timed exit popup");
    [timerDismiss sendActionsForControlEvents:UIControlEventTouchUpInside];
    UIButton *copy = (UIButton *)PHProbeFind(overlay, @"padcheaper.copy");
    [copy sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck([UIPasteboard.generalPasteboard.string containsString:@"Loaded: YES"], @"Copy diagnostics must work");
    PHProbeCheck([UIPasteboard.generalPasteboard.string containsString:@"Orb fixedPlanProgress:"],
                 @"Copied diagnostics must include retained fixed-plan progress");
    PHProbeCheck([UIPasteboard.generalPasteboard.string containsString:@"Orb ignoreSkillCooldown (solo Auto debug, current launch):"] &&
                 [UIPasteboard.generalPasteboard.string containsString:@"Orb opening (row-major, zero-based path):"],
                 @"Copied diagnostics include the solo cooldown debug setting and opening progress");
    PHProbeCheck([UIPasteboard.generalPasteboard.string containsString:@"Battle input:"] &&
                 [UIPasteboard.generalPasteboard.string containsString:@"Timer input:"] &&
                 [UIPasteboard.generalPasteboard.string containsString:@"Battle drag active:"],
                 @"Copied diagnostics must include native input and drag state");
    UIScrollView *scroll = (UIScrollView *)PHProbeFind(overlay, @"padcheaper.scroll");
    UILabel *contextSummary = (UILabel *)PHProbeFind(overlay, @"padcheaper.contextSummary");
    UIView *sectionBar = PHProbeFind(overlay, @"padcheaper.sectionBar");
    UIButton *diagnosticsTab = (UIButton *)PHProbeFind(overlay, @"padcheaper.section-3");
    UIButton *overviewTab = (UIButton *)PHProbeFind(overlay, @"padcheaper.section-0");
    PHProbeCheck(contextSummary != nil && [contextSummary.text containsString:@"編隊："] &&
                 [contextSummary.text containsString:@"策略："] && sectionBar != nil && diagnosticsTab != nil && overviewTab != nil,
                 @"Panel exposes live team/strategy summary and section jump bar");
    [overlay layoutIfNeeded];
    [diagnosticsTab sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck(scroll.contentOffset.y > 0, @"Diagnostics section tab scrolls directly to lower panel cards");
    [overviewTab sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck(scroll.contentOffset.y == 0, @"Overview section tab returns scroll to top");
    UIView *badgeRow = PHProbeFind(overlay, @"padcheaper.badge").superview;
    UIView *timerStatus = PHProbeFind(overlay, @"padcheaper.timerStatus");
    [overlay layoutIfNeeded];
    CGRect features = CGRectUnion([badgeRow convertRect:badgeRow.bounds toView:scroll],
                                  [timerStatus convertRect:timerStatus.bounds toView:scroll]);
    [scroll scrollRectToVisible:features animated:NO];
    PHProbeRender(self.window, overlay, @"features");
    UIButton *filters = (UIButton *)PHProbeFind(overlay, @"padcheaper.filtersOpen");
    [filters sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck(!PHProbeFind(overlay, @"padcheaper.filters").hidden, @"single-player entry settings must open from the GUI");
    PHProbeCheck(PHProbeFind(overlay, @"padcheaper.allowAllMulti") == nil &&
        PHProbeFind(overlay, @"padcheaper.multiModes") == nil && PHProbeFind(overlay, @"padcheaper.singlePlayerOnly") != nil,
        @"the GUI explains single-player-only operation and offers no multiplayer override");
    for (NSString *key in @[@"allowAllModes", @"allowAllSources", @"autoApplyTeam"]) {
        UISwitch *toggle = (UISwitch *)PHProbeFind(overlay, [@"padcheaper." stringByAppendingString:key]);
        PHProbeCheck(toggle != nil && toggle.enabled, @"eligibility filters must have editable GUI switches");
        for (NSNumber *value in @[@NO,@YES]) {
            toggle.on = value.boolValue; [toggle sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([PHProbeJSON(@"config.json")[@"battle"][key] isEqual:value], @"filter toggles must save to the same config immediately");
        }
    }
    NSDictionary *config = PHProbeJSON(@"config.json");
    PHProbeCheck([config[@"battle"][@"entryModes"] isEqual:@[@0,@1,@12]] &&
                 [config[@"battle"][@"sourceModes"] isEqual:@[@0]] && [config[@"battle"][@"multiModes"] isEqual:@[@0]],
                 @"allow-all switches preserve each user's optional list");
    UIView *filterView = PHProbeFind(overlay, @"padcheaper.filters");
    [overlay layoutIfNeeded]; [scroll scrollRectToVisible:[filterView convertRect:filterView.bounds toView:scroll] animated:NO];
    PHProbeRender(self.window, overlay, @"filters");
    [filters sendActionsForControlEvents:UIControlEventTouchUpInside];
    UIButton *close = (UIButton *)PHProbeFind(overlay, @"padcheaper.close");
    [close sendActionsForControlEvents:UIControlEventTouchUpInside];
    UIView *panel = PHProbeFind(overlay, @"padcheaper.panel");
    UIButton *bubble = (UIButton *)PHProbeFind(overlay, @"padcheaper.bubble");
    PHProbeCheck(panel.hidden && !bubble.hidden, @"Close must restore the floating button");
    PHProbeReport(@"running");
    [self performSelector:@selector(verifyRejectedTarget) withObject:nil afterDelay:1];
}

- (void)verifyRejectedTarget {
    NSDictionary *status = PHProbeJSON(@"status.json");
    // Bootstrap performs twenty scheduled discovery attempts. On a busy hosted
    // simulator those callbacks take longer than twenty wall-clock seconds.
    // Observe completion, while retaining a deadline and every gate assertion.
    if ((!status || [status[@"tone"] isEqual:@"pending"]) &&
        NSProcessInfo.processInfo.systemUptime < self.targetDeadline) {
        PHProbeReport(@"waiting_target");
        [self performSelector:@selector(verifyRejectedTarget) withObject:nil afterDelay:1];
        return;
    }
    UIWindow *overlay = PHProbeOverlay(self.window.windowScene);
    UIButton *bubble = (UIButton *)PHProbeFind(overlay, @"padcheaper.bubble");
    PHProbeOpenPanel(overlay);
    status = PHProbeJSON(@"status.json");
    PHProbeCheck([status[@"tone"] isEqual:@"error"] && [status[@"targetMatched"] isEqual:@NO], @"Wrong UUID must show a visible error");
    PHProbeCheck([status[@"validation"] containsString:@"UUID"], @"Target rejection must identify the UUID mismatch");
    PHProbeCheck([status[@"frameHook"] isEqual:@NO] && [status[@"networkHook"] isEqual:@NO] &&
                 [status[@"lifecycleHook"] isEqual:@NO] && [status[@"activeMask"] isEqual:@0],
                 @"GUI toggles must not bypass target validation");
    PHProbeCheck([status[@"battleState"][@"implemented"] isEqual:@YES] &&
                 [status[@"battleState"][@"canApply"] isEqual:@NO] && [status[@"battleState"][@"applied"] isEqual:@NO] &&
                 [status[@"battleState"][@"applyCount"] isEqual:@0] && [status[@"battleState"][@"restoreCount"] isEqual:@0],
                 @"Battle GUI actions cannot bypass UUID validation or invent writes");
    PHProbeCheck([status[@"badgeImplemented"] isEqual:@YES] && [status[@"badgeState"][@"ready"] isEqual:@NO] &&
                 [status[@"timerState"][@"canDismiss"] isEqual:@NO] && [status[@"timerState"][@"flagWriteCount"] isEqual:@0] &&
                 [status[@"timerState"][@"dismissCount"] isEqual:@0], @"Badge/timer controls cannot bypass validation or mutate an unmatched guest");
    UILabel *label = (UILabel *)PHProbeFind(overlay, @"padcheaper.status");
    PHProbeCheck([label.text containsString:@"校驗未通過"], @"Panel must display the target failure reason");
    PHProbeCheck(self.window.isKeyWindow, @"Opening the panel must not steal key-window status");
    PHProbeRender(self.window, overlay, @"portrait");
    PHProbeReport(@"portrait");
    UIButton *orbs = (UIButton *)PHProbeFind(overlay, @"padcheaper.orbsOpen");
    PHProbeCheck(orbs != nil, @"Native auto-orb entry is visible");
    PHOverlayAction beforeOrbOpenAction = [overlay.rootViewController valueForKey:@"action"];
    __block NSUInteger orbOpenObservations = 0;
    [overlay.rootViewController setValue:[^(NSString *action, id value) {
        if ([action isEqual:@"orbsObserve"]) ++orbOpenObservations;
        beforeOrbOpenAction(action,value);
    } copy] forKey:@"action"];
    [orbs sendActionsForControlEvents:UIControlEventTouchUpInside];
    PHProbeCheck(orbOpenObservations == 1,@"Opening the orb panel independently requests passive readiness");
    [overlay.rootViewController setValue:beforeOrbOpenAction forKey:@"action"];
    UIWindow *orbWindow = [overlay.rootViewController valueForKey:@"orbWindow"];
    PHOrbController *orbController = [overlay.rootViewController valueForKey:@"orbController"];
    PHProbeCheck(orbWindow != nil && PHProbeFind(orbWindow, @"padcheaper.orbsBoard") != nil && self.window.isKeyWindow,
        @"Orb preview uses native controls and preserves guest key window");
    UISlider *emptySlider = (UISlider *)PHProbeFind(orbWindow, @"padcheaper.orbsStep");
    PHProbeCheck(emptySlider && !emptySlider.enabled && emptySlider.maximumValue == 0 &&
        PHProbeFind(orbWindow, @"padcheaper.orbsBoard").accessibilityLabel.length,
        @"An empty preview initializes the board description and disables the path slider");
    PHProbeCheck(![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") isEnabled],
        @"Unvalidated guest cannot execute automatic input");
    UISegmentedControl *qualityControl = (UISegmentedControl *)PHProbeFind(orbWindow, @"padcheaper.orbsQuality");
    PHProbeCheck(qualityControl.enabled && qualityControl.numberOfSegments == 3, @"Orb quality can be configured without enabling game input");
    UISwitch *thornPriority = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsThornPriority");
    PHProbeCheck(thornPriority.enabled, @"Thorn Combo preference is configurable without enabling game input");
    for (NSNumber *enabled in @[@YES, @NO]) {
        thornPriority.on = enabled.boolValue; [thornPriority sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"thornComboPriority"] isEqual:enabled] && thornPriority.on == enabled.boolValue,
            @"Thorn Combo switch follows the acknowledged real configuration write");
    }
    PHProbeRender(self.window, orbWindow, @"orbs-thorn-priority");
    UISwitch *thornRecovery = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsThornsWithHeartMatch");
    PHProbeCheck(thornRecovery.enabled && !thornRecovery.on, @"Thorn heart-match option is configurable and defaults off");
    for (NSNumber *enabled in @[@YES,@NO]) {
        thornRecovery.on = enabled.boolValue; [thornRecovery sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"allowThornsWithHeartMatch"] isEqual:enabled] &&
            thornRecovery.on == enabled.boolValue && ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") isEnabled],
            @"Thorn recovery switch follows the saved configuration without bypassing game validation");
    }
    UISwitch *thornFishing = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsThornFishing");
    PHProbeCheck(thornFishing.enabled && !thornFishing.on, @"Thorn fishing option is configurable and defaults off");
    for (NSNumber *enabled in @[@YES,@NO]) {
        thornFishing.on = enabled.boolValue; [thornFishing sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"allowThornFishing"] isEqual:enabled] &&
            thornFishing.on == enabled.boolValue && ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") isEnabled],
            @"Thorn fishing switch follows the saved configuration without bypassing game validation");
    }
    UISwitch *poisonWithHeart = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsPoisonWithHeartFour");
    PHProbeCheck(poisonWithHeart.enabled, @"Poison and mortal poison with heart four are configurable without enabling game input");
    for (NSNumber *enabled in @[@YES, @NO]) {
        poisonWithHeart.on = enabled.boolValue; [poisonWithHeart sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"allowPoisonWithHeartFour"] isEqual:enabled] &&
            poisonWithHeart.on == enabled.boolValue && ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") isEnabled],
            @"Poison switch follows the acknowledged disk write without bypassing game validation");
        if (enabled.boolValue) PHProbeCheck([[[orbController valueForKey:@"poisonDescription"] text] containsString:@"允許消毒／猛毒"],
            @"Enabled poison-policy text explicitly includes mortal poison");
    }
    PHProbeRender(self.window, orbWindow, @"orbs-poison-heart-four");
    UIButton *boardSection = (UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsSection-board");
    UILabel *boardSummary = (UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsSectionSummary-board");
    PHProbeCheck(boardSection && [boardSection.accessibilityValue isEqualToString:@"已收合"] &&
        boardSummary && [boardSummary.text containsString:@"高 C"],
        @"Orb settings accordion starts collapsed with a live summary badge");
    PHProbeExpandOrbSection(orbWindow, @"board");
    PHProbeCheck([boardSection.accessibilityValue isEqualToString:@"已展開"],
        @"Tapping an accordion header expands its settings card");
    PHOverlaySnapshot goalStorageSnapshot = [orbController valueForKey:@"snapshot"];
    UISegmentedControl *workerControl = (UISegmentedControl *)PHProbeFind(orbWindow, @"padcheaper.orbsWorkers");
    NSDictionary *savedOrbSettings = PHProbeJSON(@"config.json")[@"orbs"];
    PHProbeCheck(workerControl.enabled && workerControl.numberOfSegments == 5 && workerControl.selectedSegmentIndex == 0 &&
        [[workerControl titleForSegmentAtIndex:0] isEqual:@"自動"] && [[workerControl titleForSegmentAtIndex:4] isEqual:@"6"],
        @"The worker selector defaults to automatic and offers six workers");
    UIScrollView *workerScroll = PHProbeScrollParent(workerControl);
    [workerScroll scrollRectToVisible:[workerControl convertRect:workerControl.bounds toView:workerScroll] animated:NO];
    [orbWindow layoutIfNeeded];
    CGRect workerBounds = [workerControl convertRect:workerControl.bounds toView:orbWindow];
    UIView *workerHit = [orbWindow hitTest:CGPointMake(CGRectGetMidX(workerBounds), CGRectGetMidY(workerBounds)) withEvent:nil];
    PHProbeCheck(workerScroll && (workerHit == workerControl || [workerHit isDescendantOfView:workerControl]),
        @"The worker selector is tappable in the expanded board card");
    for (NSNumber *index in @[@1, @2, @3, @4, @0]) {
        workerControl.selectedSegmentIndex = index.integerValue;
        [workerControl sendActionsForControlEvents:UIControlEventValueChanged];
        NSNumber *expected = @[@0, @1, @2, @4, @6][index.unsignedIntegerValue];
        PHProbeCheck(workerControl.selectedSegmentIndex == index.integerValue &&
            [goalStorageSnapshot()[@"orbState"][@"solverThreads"] isEqual:expected] &&
            [PHProbeJSON(@"config.json")[@"orbs"] isEqual:savedOrbSettings],
            @"The runtime acknowledges each worker limit without changing saved orb settings");
    }
    UISwitch *diagonal = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsDiagonal");
    UISwitch *cascadeShapes = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsCascadeShapes");
    PHProbeCheck(cascadeShapes.enabled && !cascadeShapes.on,@"Cascade shapes default off without enabling input");
    UILabel *cascadeHelp = (UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsCascadeShapesDescription");
    UIScrollView *cascadeScroll = PHProbeScrollParent(cascadeShapes);
    [orbWindow layoutIfNeeded];
    CGRect cascadeRows = CGRectUnion([cascadeShapes.superview convertRect:cascadeShapes.superview.bounds toView:cascadeScroll],
        [cascadeHelp convertRect:cascadeHelp.bounds toView:cascadeScroll]);
    [cascadeScroll scrollRectToVisible:CGRectInset(cascadeRows,0,-8) animated:NO];
    [orbWindow layoutIfNeeded];
    CGPoint cascadePoint = [cascadeShapes convertPoint:CGPointMake(CGRectGetMidX(cascadeShapes.bounds),CGRectGetMidY(cascadeShapes.bounds)) toView:orbWindow];
    UIView *cascadeHit = [orbWindow hitTest:cascadePoint withEvent:nil];
    PHProbeCheck(cascadeHit == cascadeShapes || [cascadeHit isDescendantOfView:cascadeShapes],@"Cascade switch is reachable after scrolling into view");
    PHProbeRender(self.window,orbWindow,@"orbs-cascade-shapes");
    for (NSNumber *enabled in @[@YES,@NO]) {
        cascadeShapes.on = enabled.boolValue; [cascadeShapes sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"allowCascadeShapes"] isEqual:enabled] &&
            cascadeShapes.on == enabled.boolValue && ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsExecute") isEnabled],
            @"Cascade preference follows acknowledged storage without starting a gesture");
    }
    PHProbeCheck(diagonal.enabled && !diagonal.on, @"Diagonal movement defaults off and can be configured without enabling input");
    for (NSNumber *enabled in @[@YES,@NO]) {
        diagonal.on = enabled.boolValue; [diagonal sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"diagonal"] isEqual:enabled] && diagonal.on == enabled.boolValue &&
            ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsExecute") isEnabled],
            @"Diagonal switch follows the acknowledged file save while unvalidated game input remains disabled");
    }
    UISwitch *assistRecovery = (UISwitch *)PHProbeFind(orbWindow,@"padcheaper.orbsAssistRecoveryL");
    PHProbeCheck(assistRecovery.enabled && !assistRecovery.on,@"Assist recovery defaults off without enabling input");
    NSString *assistDescription = ((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsAssistRecoveryDescription")).text;
    PHProbeCheck([assistDescription containsString:@"雙隊長"] && [assistDescription containsString:@"心四"] &&
        [assistDescription containsString:@"固定攻略"],@"Assist help describes shared leader/HP recovery and retained fixed-stage requirements");
    for (NSNumber *enabled in @[@YES,@NO]) {
        assistRecovery.on = enabled.boolValue; [assistRecovery sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"assistRecoveryL"] isEqual:enabled] &&
            assistRecovery.on == enabled.boolValue && ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsExecute") isEnabled],
            @"Assist policy switch follows the actual saved setting without starting gameplay");
    }
    UISwitch *ignoreCombo = (UISwitch *)PHProbeFind(orbWindow,@"padcheaper.orbsIgnoreComboAbsorb");
    PHProbeCheck(ignoreCombo.enabled && !ignoreCombo.on,@"Combo opt-out defaults off without starting gameplay");
    for (NSNumber *enabled in @[@YES,@NO]) {
        ignoreCombo.on = enabled.boolValue; [ignoreCombo sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"ignoreComboAbsorb"] isEqual:enabled] &&
            ignoreCombo.on == enabled.boolValue && ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsExecute") isEnabled],
            @"Combo opt-out switch reflects the acknowledged config write while input stays disabled");
    }
    PHProbeCheck([[(UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsComboAbsorbDescription") text] containsString:@"吸收傷害"],
        @"Combo option explains that actual enemy absorption remains");
    UISwitch *waitSkill = (UISwitch *)PHProbeFind(orbWindow,@"padcheaper.orbsWaitRequiredSkill");
    PHProbeCheck(waitSkill.enabled && !waitSkill.on,@"Required-skill cooldown wait defaults off");
    for (NSNumber *enabled in @[@YES,@NO]) {
        waitSkill.on = enabled.boolValue; [waitSkill sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"waitRequiredSkill"] isEqual:enabled] &&
            waitSkill.on == enabled.boolValue && ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsExecute") isEnabled],
            @"Cooldown wait switch follows the acknowledged save without starting gameplay");
    }
    PHProbeCheck([[(UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsWaitRequiredSkillDescription") text] containsString:@"每回合重查"],
        @"Cooldown wait help explains per-turn native readiness");
    CGPoint boardOffset = workerScroll.contentOffset;
    PHProbeExpandOrbSection(orbWindow, @"skill");
    UISwitch *ignoreCooldown = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsIgnoreSkillCooldown");
    UILabel *cooldownHelp = (UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsIgnoreSkillCooldownDescription");
    UILabel *skillSummary = (UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsSectionSummary-skill");
    PHProbeCheck(ignoreCooldown.enabled && !ignoreCooldown.on && [cooldownHelp.text containsString:@"本次啟動"] &&
        [cooldownHelp.text containsString:@"單人 Auto"] && [cooldownHelp.text containsString:@"固定攻略"] &&
        [cooldownHelp.text containsString:@"手動接續"] && [cooldownHelp.text containsString:@"指定武裝"],
        @"Solo skill cooldown debugging starts off and explains its scope");
    UIScrollView *skillScroll = PHProbeScrollParent(ignoreCooldown);
    CGRect cooldownRow = CGRectUnion([ignoreCooldown.superview convertRect:ignoreCooldown.superview.bounds toView:skillScroll],
        [cooldownHelp convertRect:cooldownHelp.bounds toView:skillScroll]);
    [skillScroll scrollRectToVisible:CGRectInset(cooldownRow, 0, -8) animated:NO];
    [orbWindow layoutIfNeeded];
    CGRect cooldownBounds = [ignoreCooldown convertRect:ignoreCooldown.bounds toView:orbWindow];
    UIView *cooldownHit = [orbWindow hitTest:CGPointMake(CGRectGetMidX(cooldownBounds), CGRectGetMidY(cooldownBounds)) withEvent:nil];
    PHProbeCheck(skillScroll && [boardSection.accessibilityValue isEqualToString:@"已收合"] &&
        (cooldownHit == ignoreCooldown || [cooldownHit isDescendantOfView:ignoreCooldown]),
        @"The solo debugging switch is reachable in the expanded skill card");
    NSDictionary *beforeCooldown = PHProbeJSON(@"config.json");
    for (NSNumber *enabled in @[@YES, @NO]) {
        ignoreCooldown.on = enabled.boolValue;
        [ignoreCooldown sendActionsForControlEvents:UIControlEventValueChanged];
        NSDictionary *current = goalStorageSnapshot(), *state = current[@"orbState"];
        PHProbeCheck(ignoreCooldown.on == enabled.boolValue && [state[@"ignoreSkillCooldown"] isEqual:enabled] &&
            [skillSummary.text containsString:@"忽略 CD"] == enabled.boolValue &&
            [current[@"diagnostics"] containsString:[NSString stringWithFormat:@"Orb ignoreSkillCooldown (solo Auto debug, current launch): %@", enabled]] &&
            ![state[@"automatic"] boolValue] && ![state[@"busy"] boolValue] && [PHProbeJSON(@"config.json") isEqual:beforeCooldown],
            @"Solo CD debugging updates the summary and diagnostics independently of Auto and saved strategies");
        if (enabled.boolValue) PHProbeRender(self.window, orbWindow, @"orbs-solo-cooldown");
    }
    PHProbeExpandOrbSection(orbWindow, @"board");
    [workerScroll setContentOffset:boardOffset animated:NO];
    PHProbeCheck([boardSection.accessibilityValue isEqualToString:@"已展開"], @"The board settings are restored after checking the skill card");
    NSArray *qualityIDs = @[@"fast", @"balanced", @"thorough"];
    for (NSUInteger index = 0; index < qualityIDs.count; ++index) {
        qualityControl.selectedSegmentIndex = (NSInteger)index;
        [qualityControl sendActionsForControlEvents:UIControlEventValueChanged];
        PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"quality"] isEqual:qualityIDs[index]],
            @"Quality selection is acknowledged by an actual config file write");
    }
    UISegmentedControl *goalMode = (UISegmentedControl *)PHProbeFind(orbWindow, @"padcheaper.orbsGoalMode");
    PHProbeCheck(goalMode.enabled && goalMode.numberOfSegments == 3, @"Native goal modes are available without enabling game input");
    goalMode.selectedSegmentIndex = 2; [goalMode sendActionsForControlEvents:UIControlEventValueChanged];
    PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"mode"] isEqual:@"leaders"], @"Leader board mode is saved explicitly");
    PHOverlayAction goalStorageAction = [orbController valueForKey:@"action"];
    __block NSArray *savedGoals = nil, *rescuePayload = nil, *fixedSavedGoals = nil;
    __block NSDictionary *fixedLeaderPlan = nil, *beforeFixedGoals = nil;
    __block NSDictionary *orbFixture = nil, *baseOrbFixture = nil, *wantedHearts = nil, *profilePayload = nil;
    __block NSMutableDictionary *goalFailure = nil, *ruleFailure = nil, *recoveryFailure = nil, *profileFailure = nil;
    __block NSString *orbAction = nil;
    __block id orbValue = nil;
    __block NSDictionary *shareDraft = nil, *shareConfig = nil;
    __block NSDictionary *eightGuideLibrary = nil, *eightGuideDraft = nil;
    __block NSMutableDictionary *eightGuideState = nil;
    __block NSURL *shareDirectory = nil;
    __block NSURL *dungeonShareDirectory = nil;
    __block UIDocumentPickerViewController *profilePicker = nil;
    __block PHOverlaySnapshot restoreOriginalSnapshot = nil;
    __block PHOverlayAction restoreOriginalAction = nil;
    __block NSMutableDictionary *restoreFixture = nil;
    __block NSString *restoreAction = nil;
    __block NSTimeInterval restoreReadyAt = 0;
    NSArray<NSDictionary *> *steps = @[
        PHProbeStep(@"open-goal-editor", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            goalMode.selectedSegmentIndex = 1; [goalMode sendActionsForControlEvents:UIControlEventValueChanged];
            if (!orbController.presentedViewController)
                [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsGoalEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"goal-editor-visible", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsGoalEditor", NO); }, ^{
            UIViewController *goalEditor = orbController.presentedViewController;
            [goalEditor loadViewIfNeeded];
            PHProbeCheck([goalEditor.view.accessibilityIdentifier isEqual:@"padcheaper.orbsGoalEditor"], @"First manual selection opens an editable native goal sheet");
            NSMutableArray *goalDraft = [goalEditor valueForKey:@"draft"];
            [goalDraft removeAllObjects];
            [goalDraft addObject:[@{@"kind":@"column", @"colors":@4, @"count":@1, @"length":@0} mutableCopy]];
            [(UIButton *)PHProbeFind(goalEditor.view, @"padcheaper.orbsGoalSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"goal-save-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            savedGoals = PHProbeJSON(@"config.json")[@"orbs"][@"goals"] ?: @[];
            PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"mode"] isEqual:@"manual"] && savedGoals.count == 1 &&
                [savedGoals[0][@"kind"] isEqual:@"column"] && [savedGoals[0][@"colors"] isEqual:@4] && orbController.presentedViewController == nil,
                @"Goal sheet closes only after shape and color are acknowledged in the config file");
            qualityControl.selectedSegmentIndex = 0; [qualityControl sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"goals"] isEqual:savedGoals], @"Changing quality preserves saved goal conjunctions");
            qualityControl.selectedSegmentIndex = 2; [qualityControl sendActionsForControlEvents:UIControlEventValueChanged];
            goalMode.selectedSegmentIndex = 0; [goalMode sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"goals"] isEqual:savedGoals], @"Combo mode retains the manual profile for later use");
            UIButton *heartEdit = (UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsRecoveryEdit");
            PHProbeCheck(heartEdit.enabled, @"Recovery policy can be configured without enabling unvalidated game input");
            [heartEdit sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"heart-editor-keyboard-ready", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsRecoveryEditor", YES); }, ^{
            UIViewController *heartEditor = orbController.presentedViewController; [heartEditor loadViewIfNeeded];
            UITextField *heartHP = (UITextField *)PHProbeFind(heartEditor.view, @"padcheaper.orbsRecoveryHP");
            UISegmentedControl *heartGroups = (UISegmentedControl *)PHProbeFind(heartEditor.view, @"padcheaper.orbsRecoveryGroups");
            UISegmentedControl *heartShape = (UISegmentedControl *)PHProbeFind(heartEditor.view, @"padcheaper.orbsRecoveryShape");
            PHProbeCheck(orbWindow.isKeyWindow && [heartHP becomeFirstResponder] && heartGroups.numberOfSegments == 3 &&
                heartShape.numberOfSegments == 2, @"Heart policy provides a working numeric keyboard and group/shape controls");
            heartHP.text = @"40"; [heartHP sendActionsForControlEvents:UIControlEventEditingChanged]; [heartHP resignFirstResponder];
            heartGroups.selectedSegmentIndex = 1; [heartGroups sendActionsForControlEvents:UIControlEventValueChanged];
            heartShape.selectedSegmentIndex = 1; [heartShape sendActionsForControlEvents:UIControlEventValueChanged];
            [(UIButton *)PHProbeFind(heartEditor.view, @"padcheaper.orbsRecoverySave") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"heart-save-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            NSDictionary *savedHeartPolicy = PHProbeJSON(@"config.json")[@"orbs"][@"recovery"];
            PHProbeCheck(!orbController.presentedViewController && self.window.isKeyWindow &&
                [savedHeartPolicy isEqual:@{@"hpAtMost":@40,@"groups":@2,@"shape":@"four"}] &&
                [PHProbeJSON(@"config.json")[@"orbs"][@"goals"] isEqual:savedGoals],
                @"Heart policy closes only after all fields reach config.json while preserving ordinary goals");
            PHProbeRender(self.window, orbWindow, @"orbs-recovery-saved");
            NSMutableArray *orbTypes = [NSMutableArray array], *orbEnhanced = [NSMutableArray array];
            for (unsigned i = 0; i < 30; ++i) { [orbTypes addObject:@(i % 6)]; [orbEnhanced addObject:@(i % 7 == 0)]; }
            orbFixture = @{@"orbState":@{@"phase":@"preview", @"message":@"預計 5 Combo（不含天降）· 6 步",
                @"generation":@19, @"canRead":@YES, @"canExecute":@YES, @"canStop":@NO, @"enabled":@YES,
                @"quality":@"balanced", @"canSetQuality":@YES, @"goalMode":@"combo", @"canSetGoals":@YES, @"goals":savedGoals,
                @"solverThreads":@0, @"canSetSolverThreads":@YES,
                @"ignoreSkillCooldown":@NO, @"canSetIgnoreSkillCooldown":@YES,
                @"thornComboPriority":@NO, @"canSetThornPolicy":@YES,
                @"allowPoisonWithHeartFour":@NO, @"canSetPoisonPolicy":@YES,
                @"diagonal":@NO, @"canSetDiagonal":@YES,
                @"allowCascadeShapes":@NO, @"canSetCascadeShapes":@YES,
                @"assistRecoveryL":@NO, @"canSetAssistRecovery":@YES,
                @"ignoreComboAbsorb":@NO, @"canSetComboAbsorbPolicy":@YES,
                @"rules":@[], @"canSetRules":@YES, @"canStart":@YES, @"automatic":@NO,
                @"recovery":savedHeartPolicy ?: @{}, @"canSetRecovery":@YES,
                @"profiles":@{@"schema":@1,@"selected":@"",@"autoSelect":@NO,@"profiles":@[]}, @"canSetProfiles":@YES,
                @"board":@{@"width":@6, @"height":@5, @"types":orbTypes, @"enhanced":orbEnhanced},
                @"path":@[@0,@1,@7,@8,@14,@15,@21]}};
            baseOrbFixture = orbFixture;
            __block NSUInteger previewSnapshots = 0;
            [orbController setValue:[^{ ++previewSnapshots; return orbFixture; } copy] forKey:@"snapshot"];
            [orbController setValue:[^(NSString *action, id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            [orbController refresh];
            UISlider *orbSlider = (UISlider *)PHProbeFind(orbWindow, @"padcheaper.orbsStep");
            PHProbeCheck(orbSlider.maximumValue == 6 && orbSlider.enabled, @"Native path slider covers every route step");
            orbSlider.value = 3; [orbSlider sendActionsForControlEvents:UIControlEventValueChanged];
            UIScrollView *previewScroll = PHProbeScrollParent(orbSlider);
            previewSnapshots = 0;
            [previewScroll.delegate scrollViewDidEndDragging:previewScroll willDecelerate:YES];
            PHProbeCheck(!previewSnapshots, @"A drag continuing into deceleration defers the Orb snapshot");
            [previewScroll.delegate scrollViewDidEndDecelerating:previewScroll];
            PHProbeCheck(previewSnapshots == 1 && orbSlider.value == 3,
                @"Settling the scroll refreshes once and preserves the selected step for the same route");
            PHProbeCheck([PHProbeFind(orbWindow, @"padcheaper.orbsBoard").accessibilityLabel containsString:@"第 3／6 步"],
                @"Native preview describes the selected step and starting cell");
            PHProbeRevealBoard(orbWindow);
            PHProbeRender(self.window, orbWindow, @"orbs-preview");
            __typeof__(&PHOrbDefaultProfiles) defaultProfiles =
                (__typeof__(&PHOrbDefaultProfiles))dlsym(PHProbeDylib,"PHOrbDefaultProfiles");
            __typeof__(&PHOrbProfilesImportingData) importProfiles =
                (__typeof__(&PHOrbProfilesImportingData))dlsym(PHProbeDylib,"PHOrbProfilesImportingData");
            PHProbeCheck(defaultProfiles && importProfiles, @"8P profile helpers resolve from the loaded test dylib");
            NSDictionary *eightBase = defaultProfiles ? defaultProfiles() : @{};
            NSData *eightData = [NSData dataWithContentsOfURL:[NSBundle.mainBundle URLForResource:@"eight-activity" withExtension:@"json"]];
            NSDictionary *eightLibrary = eightData && importProfiles ? importProfiles(eightBase,eightData,NULL) : nil;
            PHProbeCheck(eightLibrary && [eightLibrary[@"selected"] isEqual:@"eight-thanks-2026"],
                @"Bundled 8P activity imports through the actual portable profile validator");
            NSMutableDictionary *eightState = [baseOrbFixture[@"orbState"] mutableCopy];
            eightState[@"profiles"] = eightLibrary ?: eightBase;
            UILabel *profileSummary = (UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsProfileDescription");
            UIView *skillCard = [orbController valueForKey:@"skillCard"];
            eightState[@"ignoreSkillCooldown"] = @YES;
            orbFixture = @{@"orbState":eightState}; [orbController refresh];
            PHProbeCheck(skillCard.hidden && ![profileSummary.text containsString:@"忽略技能 CD"],
                @"An explicitly selected 8P strategy hides solo skill controls");
            NSMutableDictionary *matchingProfiles = [eightState[@"profiles"] mutableCopy];
            matchingProfiles[@"autoSelect"] = @YES; eightState[@"profiles"] = matchingProfiles;
            [orbController refresh];
            PHProbeCheck(skillCard.hidden && !ignoreCooldown.enabled && [profileSummary.text containsString:@"單人 Auto 會忽略技能 CD"],
                @"Solo auto-selection shows the enabled debug setting even when the selected activity hides the skill card");
            eightState[@"ignoreSkillCooldown"] = @NO; [orbController refresh];
            PHProbeCheck(![profileSummary.text containsString:@"忽略技能 CD"], @"The solo debug notice clears when disabled");
            eightState[@"ignoreSkillCooldown"] = @YES;
            eightState[@"multiplayerActive"] = @YES; eightState[@"canExecute"] = @NO;
            eightState[@"multiplayer"] = @{@"kind":@(PHOrbMultiplayerEight)}; eightState[@"eightAutoAvailable"] = @YES;
            eightState[@"phase"] = @"idle"; eightState[@"message"] = @"8 人大感謝祭 2026 杯";
            eightState[@"multiplayerMessage"] = @"可轉一次，或按 Auto 連續處理本場\n8 人對戰 · 本機 8／8 · 剩餘 180 秒";
            orbFixture = @{@"orbState":eightState}; [orbController refresh];
            UIButton *eightStart = (UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsStart");
            PHProbeCheck(eightStart.enabled && ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsExecute") isEnabled],
                @"8P exposes match Auto while keeping preview execution separately gated");
            PHProbeCheck(PHProbeFind(orbWindow,@"padcheaper.orbsRuleEdit") &&
                ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsRuleEdit") isEnabled] && !ignoreCooldown.enabled &&
                !ignoreCooldown.on && ![profileSummary.text containsString:@"忽略技能 CD"] &&
                [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsRuleDescription")).text containsString:@"活動設定"],
                @"8P activity describes its own skills and excludes the solo rule editor");
            eightState[@"profiles"] = eightLibrary ?: eightBase;
            eightState[@"ignoreSkillCooldown"] = @NO; [orbController refresh];
            [eightStart sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([orbAction isEqual:@"orbsStart"],@"8P Auto dispatches the explicit existing start action");
            eightState[@"automatic"] = @YES; eightState[@"eightAutomatic"] = @YES;
            eightState[@"busy"] = @YES; eightState[@"canStart"] = @NO; eightState[@"canStop"] = @YES;
            eightState[@"autoTurn"] = @7; eightState[@"autoMoves"] = @6; eightState[@"autoSkills"] = @4;
            eightState[@"activeProfile"] = eightLibrary[@"profiles"][0] ?: @{};
            eightState[@"multiplayerMessage"] = @"B6：首消 4 Combo＋已核對隊長加算 2\n8 人本場 Auto · 可按停止";
            eightState[@"eightProgress"] = @{@"sameMatch":@YES,@"floor":@6,@"sequence":@[@2,@3],@"sequenceStep":@1,
                @"guideSequence":@NO,@"preparation":@{@"status":@"next-turn-confirmed"},
                @"lastBlocked":@{@"wave":@5,@"decision":@{@"message":@"B6：攻略指定技能無可用分支"}}};
            orbFixture = @{@"orbState":eightState}; [orbController refresh];
            PHProbeCheck(!eightStart.enabled && [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsStop") isEnabled],
                @"8P running state keeps Stop available and prevents a second start");
            UILabel *eightProgressLabel = (UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsEightProgress");
            PHProbeCheck(eightProgressLabel && !eightProgressLabel.hidden && [eightProgressLabel.text containsString:@"B6 · 第 7 回合"] &&
                [eightProgressLabel.text containsString:@"救援技能 2→3（已完成 1／2）"] &&
                [eightProgressLabel.text containsString:@"留珠準備：已確認"] && [eightProgressLabel.text containsString:@"最近卡住（B6）"],
                @"8P Auto shows floor, sequence, preparation and latest blocked reason at a glance");
            UILabel *helpNote = (UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsHelpNote");
            UIButton *helpButton = (UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsHelp");
            PHProbeCheck(helpNote.hidden && helpButton && PHProbeFind(orbWindow,@"padcheaper.orbsCopyDiagnostics"),
                @"long orb help starts collapsed beside a diagnostics copy action");
            [helpButton sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!helpNote.hidden,@"help button expands the orb usage notes");
            [helpButton sendActionsForControlEvents:UIControlEventTouchUpInside];
            UIScrollView *eightScroll = PHProbeScrollParent(PHProbeFind(orbWindow,@"padcheaper.orbsBoard"));
            [eightScroll setContentOffset:CGPointMake(eightScroll.contentOffset.x,-eightScroll.adjustedContentInset.top) animated:NO];
            PHProbeRender(self.window,orbWindow,@"orbs-eight-auto");
            PHProbeRevealBoard(orbWindow);
            PHProbeRender(self.window,orbWindow,@"orbs-eight-auto-board");
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsStop") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([orbAction isEqual:@"orbsStop"],@"8P Stop uses the existing immediate stop action");
            orbAction = nil; orbValue = nil; orbFixture = baseOrbFixture; [orbController refresh];
            {
                NSMutableDictionary *fourState=[baseOrbFixture[@"orbState"] mutableCopy];
                fourState[@"canStartFour"]=@YES;
                fourState[@"fourPlayerAuto"]=@{@"active":@NO,@"message":@"到 4 人對戰大廳，按配對打一場"};
                orbFixture=@{@"orbState":fourState}; [orbController refresh];
                PHProbeExpandOrbSection(orbWindow, @"four");
                UIButton *fourSection = (UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsSection-four");
                UIButton *boardSectionAfterFour = (UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsSection-board");
                PHProbeCheck([fourSection.accessibilityValue isEqualToString:@"已展開"] &&
                    [boardSectionAfterFour.accessibilityValue isEqualToString:@"已收合"],
                    @"Expanding another accordion card automatically collapses the previous one");
                UIButton *fourStart=(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsFourStart");
                UILabel *fourStatus=(UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsFourStatus");
                UIScrollView *fourScroll=PHProbeScrollParent(fourStart);
                [orbWindow layoutIfNeeded];
                CGRect fourRows=[fourStart convertRect:fourStart.bounds toView:fourScroll];
                [fourScroll scrollRectToVisible:CGRectInset(fourRows,0,-8) animated:NO];
                [orbWindow layoutIfNeeded];
                CGRect fourButtonBounds=[fourStart convertRect:fourStart.bounds toView:orbWindow];
                CGRect fourViewport=CGRectIntersection(orbWindow.bounds,[fourScroll convertRect:fourScroll.bounds toView:orbWindow]);
                CGPoint fourCenter=CGPointMake(CGRectGetMidX(fourButtonBounds),CGRectGetMidY(fourButtonBounds));
                UIView *fourHit=[orbWindow hitTest:fourCenter withEvent:nil];
                PHProbeCheck(fourStart && fourScroll && CGRectGetWidth(fourButtonBounds)>=44 &&
                    CGRectGetHeight(fourButtonBounds)>=44-1e-6 && CGRectContainsRect(fourViewport,fourButtonBounds) &&
                    (fourHit==fourStart || [fourHit isDescendantOfView:fourStart]),
                    @"4P entry row scrolls fully into view with a native tappable target");
                PHProbeRender(self.window,orbWindow,@"orbs-four-entry");
                for (NSString *suffix in @[@"SkillRecovery",@"HPRecovery",@"ComboFallback"]) {
                    UISwitch *toggle=(UISwitch *)PHProbeFind(orbWindow,[@"padcheaper.orbsFour" stringByAppendingString:suffix]);
                    [fourScroll scrollRectToVisible:CGRectInset([toggle convertRect:toggle.bounds toView:fourScroll],0,-8) animated:NO];
                    [orbWindow layoutIfNeeded];
                    CGRect bounds=[toggle convertRect:toggle.bounds toView:orbWindow];
                    UIView *hit=[orbWindow hitTest:CGPointMake(CGRectGetMidX(bounds),CGRectGetMidY(bounds)) withEvent:nil];
                    PHProbeCheck(toggle.on && toggle.enabled && CGRectContainsRect(fourViewport,bounds) &&
                        (hit==toggle || [hit isDescendantOfView:toggle]),@"4P defaults are enabled and all three switches scroll into tappable view");
                    toggle.on=NO; [toggle sendActionsForControlEvents:UIControlEventValueChanged];
                    PHProbeCheck([orbAction isEqual:[@"orbsFour" stringByAppendingString:suffix]] && [orbValue isEqual:@NO],
                        @"4P switch emits its independent preference action");
                    [orbController refresh]; PHProbeCheck(toggle.on,@"failed save restores the authoritative 4P option");
                }
                [fourScroll scrollRectToVisible:[fourStatus convertRect:fourStatus.bounds toView:fourScroll] animated:NO];
                [orbWindow layoutIfNeeded];
                PHProbeCheck(fourStatus && CGRectContainsRect(fourViewport,[fourStatus convertRect:fourStatus.bounds toView:orbWindow]),
                    @"4P instructions and status remain independently reachable by scrolling");
                id savedClose=[orbController valueForKey:@"close"];
                __block NSUInteger closes=0;
                [orbController setValue:[^{ ++closes; } copy] forKey:@"close"];
                PHProbeCheck(fourStart.enabled && [fourStatus.text containsString:@"大廳"],@"4P one-match button explains its entry page");
                [fourStart sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck([orbAction isEqual:@"orbsFourStart"] && closes==0,@"rejected 4P start keeps its diagnostic panel open");
                fourState[@"fourPlayerAuto"]=@{@"active":@YES,@"message":@"4P：等待本機 HOLD 名單確認",
                    @"selectionReason":@"固定隊長的屬性／覺醒來源優先"};
                fourState[@"ignoreSkillCooldown"] = @YES;
                [fourStart sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck(closes==1,@"accepted 4P start closes the panel once");
                fourState[@"canStartFour"]=@NO; fourState[@"canStop"]=@YES; fourState[@"busy"]=@YES;
                [orbController refresh];
                UILabel *fourSummary = (UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsSectionSummary-four");
                PHProbeCheck(fourSummary && [fourSummary.text isEqualToString:@"執行中"],
                    @"4P accordion summary updates live while a 4P match is active");
                PHProbeCheck(!ignoreCooldown.enabled && !ignoreCooldown.on && [cooldownHelp.text containsString:@"多人"],
                    @"A 4P lobby already suppresses solo cooldown debugging");
                PHProbeCheck(!fourStart.enabled && [fourStatus.text containsString:@"HOLD"] &&
                    [fourStatus.text containsString:@"覺醒"],@"4P running state prevents duplicate entry and shows selection evidence");
                PHProbeCheck(![(UISwitch *)PHProbeFind(orbWindow,@"padcheaper.orbsFourSkillRecovery") isEnabled] &&
                    ![(UISwitch *)PHProbeFind(orbWindow,@"padcheaper.orbsFourHPRecovery") isEnabled] &&
                    ![(UISwitch *)PHProbeFind(orbWindow,@"padcheaper.orbsFourComboFallback") isEnabled],@"4P running match freezes all three preferences");
                [orbWindow layoutIfNeeded];
                [fourScroll scrollRectToVisible:[fourStatus convertRect:fourStatus.bounds toView:fourScroll] animated:NO];
                PHProbeRender(self.window,orbWindow,@"orbs-four-running");
                [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsStop") sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck([orbAction isEqual:@"orbsStop"],@"4P uses the existing immediate Stop action");
                fourState[@"fourPlayerAuto"] = @{@"active":@NO, @"inputStaged":@YES};
                fourState[@"inputFault"] = @YES; [orbController refresh];
                [ignoreCooldown sendActionsForControlEvents:UIControlEventValueChanged];
                PHProbeCheck(!ignoreCooldown.enabled && !ignoreCooldown.on && ![skillSummary.text containsString:@"忽略 CD"] &&
                    [orbAction isEqual:@"orbsStop"], @"Stopped 4P input awaiting restoration still suppresses the solo override");
                [orbController setValue:savedClose forKey:@"close"];
                orbAction=nil; orbValue=nil; orbFixture=baseOrbFixture; [orbController refresh];
            }
            {
                NSMutableDictionary *solo = [baseOrbFixture[@"orbState"] mutableCopy];
                solo[@"profiles"] = @{@"selected":@"fixed", @"profiles":@[@{@"id":@"fixed", @"fixedPlan":@{}}]};
                orbFixture = @{@"orbState":solo}; [orbController refresh];
                ignoreCooldown.on = YES; [ignoreCooldown sendActionsForControlEvents:UIControlEventValueChanged];
                PHProbeCheck([orbAction isEqual:@"orbsIgnoreSkillCooldown"] && [orbValue isEqual:@YES] && !ignoreCooldown.on && !waitSkill.enabled,
                    @"Fixed plans expose the independent debug toggle and restore the acknowledged value on rejection");
                orbAction = nil; orbValue = nil;
                solo[@"canSetIgnoreSkillCooldown"] = @NO; [orbController refresh];
                PHProbeCheck(!ignoreCooldown.enabled && [cooldownHelp.text containsString:@"鎖定"],
                    @"The cooldown switch explains the session lock");
                solo[@"ignoreSkillCooldown"] = @YES; solo[@"ruleMessage"] = @"規則未能儲存"; [orbController refresh];
                PHProbeCheck(ignoreCooldown.on && [skillSummary.text containsString:@"忽略 CD"] && [skillSummary.text containsString:@"未能儲存"],
                    @"A failed strategy save keeps the active cooldown debug setting visible");
                for (NSNumber *kind in @[@(PHOrbMultiplayerThree), @(PHOrbMultiplayerThreeSolo), @(PHOrbMultiplayerFour)]) {
                    NSMutableDictionary *multi = [baseOrbFixture[@"orbState"] mutableCopy];
                    multi[@"multiplayerActive"] = @YES; multi[@"multiplayer"] = @{@"kind":kind};
                    multi[@"ignoreSkillCooldown"] = @YES;
                    orbFixture = @{@"orbState":multi}; [orbController refresh];
                    [ignoreCooldown sendActionsForControlEvents:UIControlEventValueChanged];
                    PHProbeCheck(!ignoreCooldown.enabled && !ignoreCooldown.on && ![skillSummary.text containsString:@"忽略 CD"] && !orbAction,
                        @"Multiplayer and three-player continuation suppress the solo cooldown override");
                }
                orbFixture = baseOrbFixture; [orbController refresh];
            }
            for (NSArray<NSNumber *> *dimensions in @[@[@7,@6], @[@5,@4]]) {
                const NSUInteger width = dimensions[0].unsignedIntegerValue, height = dimensions[1].unsignedIntegerValue;
                NSMutableArray *types = [NSMutableArray array], *enhanced = [NSMutableArray array];
                for (NSUInteger i = 0; i < width * height; ++i) { [types addObject:@(i % 6)]; [enhanced addObject:@(i % 7 == 0)]; }
                NSMutableDictionary *state = [baseOrbFixture[@"orbState"] mutableCopy];
                state[@"board"] = @{@"width":@(width), @"height":@(height), @"types":types, @"enhanced":enhanced};
                state[@"path"] = @[@0, @1, @(width + 1), @(width + 2), @(width * 2 + 2), @(width * 2 + 3), @(width * 3 + 3)];
                orbFixture = @{@"orbState":state}; [orbController refresh];
                orbSlider.value = 3; [orbSlider sendActionsForControlEvents:UIControlEventValueChanged];
                [orbController.view layoutIfNeeded];
                UIView *boardView = PHProbeFind(orbWindow, @"padcheaper.orbsBoard");
                PHProbeCheck([boardView.accessibilityLabel containsString:@"目前：上起 2 列、左起 3 格"] &&
                    fabs(CGRectGetHeight(boardView.bounds) - CGRectGetWidth(boardView.bounds) * height / width) < 1,
                    @"Expanded board preview uses its actual columns and aspect ratio");
                PHProbeRevealBoard(orbWindow);
                PHProbeRender(self.window, orbWindow, [NSString stringWithFormat:@"orbs-%lux%lu-preview", (unsigned long)width, (unsigned long)height]);
                for (NSString *identifier in @[@"padcheaper.orbsClose", @"padcheaper.orbsRead", @"padcheaper.orbsExecute", @"padcheaper.orbsStart", @"padcheaper.orbsStop"]) {
                    UIView *control = PHProbeFind(orbWindow, identifier);
                    CGRect bounds = [control convertRect:control.bounds toView:orbWindow];
                    PHProbeCheck(control && CGRectContainsRect(orbWindow.bounds, bounds), @"Fixed return and action buttons remain on screen for every board size");
                }
            }
            for (NSArray<NSNumber *> *dimensions in @[@[@6,@5], @[@7,@6], @[@5,@4]]) {
                const NSUInteger width = dimensions[0].unsignedIntegerValue, height = dimensions[1].unsignedIntegerValue, cells = width * height;
                NSMutableArray *types = [NSMutableArray array], *enhanced = [NSMutableArray array], *locks = [NSMutableArray array];
                NSMutableArray *weak = [NSMutableArray array], *effects = [NSMutableArray array], *blind = [NSMutableArray array];
                NSMutableArray *spinners = [NSMutableArray array], *tape = [NSMutableArray array], *cloud = [NSMutableArray array];
                for (NSUInteger i = 0; i < cells; ++i) {
                    [types addObject:@(i % PHOrbTypes)]; [enhanced addObject:@(i == 0)]; [locks addObject:@(i == 1)];
                    [weak addObject:@(i == 1)]; [blind addObject:@(i == 3 ? 5 : 0)];
                    unsigned flags = i == 2 ? PHOrbFlagBlindTouch : i == 3 ? PHOrbFlagBlind :
                        i == 4 ? PHOrbFlagThorn : i == 5 ? PHOrbFlagNail | PHOrbFlagCombo : 0;
                    if (i == 1) flags |= PHOrbFlagLocked;
                    if (i < width) flags |= PHOrbFlagTape;
                    [effects addObject:@(flags)]; [spinners addObject:@(i == width || i == width * 2)];
                    [tape addObject:@(i < width)]; [cloud addObject:@(i >= cells - width)];
                }
                NSMutableDictionary *state = [baseOrbFixture[@"orbState"] mutableCopy];
                state[@"board"] = @{@"width":@(width), @"height":@(height), @"types":types, @"enhanced":enhanced,
                    @"locked":locks, @"weakened":weak, @"effects":effects, @"blindTurns":blind,
                    @"spinners":spinners, @"tape":tape, @"cloud":cloud, @"fixedStart":@(cells - 1), @"unmatchableColors":@32};
                state[@"path"] = @[@(cells - 2), @(cells - 1)]; state[@"generation"] = @(100 + cells);
                state[@"obstacles"] = @"有雲、封條、普通暗闇、超暗闇、弱化珠、轉轉、毒珠、爆彈";
                state[@"hazardsSafe"] = @NO; state[@"canExecute"] = @NO;
                state[@"poisonErased"] = @3; state[@"unmatchedBombs"] = @1;
                state[@"message"] = @"未找到符合妨礙處理條件的路徑：毒／猛毒 3 顆、首批未消爆彈 1 顆。可先用技能改盤。";
                orbFixture = @{@"orbState":state}; [orbController refresh];
                UIView *boardView = PHProbeFind(orbWindow, @"padcheaper.orbsBoard");
                PHProbeCheck([boardView.accessibilityValue containsString:@"超暗闇"] &&
                    [((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsAvailability")).text containsString:@"毒"],
                    @"Effect previews expose their annotations and the reason hazardous routes cannot execute");
                orbAction = nil;
                [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck(orbAction == nil && ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") isEnabled],
                    @"Hazard previews remain visible without dispatching an execute action");
                PHProbeRevealBoard(orbWindow);
                PHProbeRender(self.window, orbWindow, [NSString stringWithFormat:@"orbs-effects-%lux%lu", (unsigned long)width, (unsigned long)height]);
                orbSlider.value = 1; [orbSlider sendActionsForControlEvents:UIControlEventValueChanged];
                PHProbeCheck([boardView.accessibilityLabel containsString:@"第 1／1 步"], @"Effect previews support ordinary step navigation");
            }
            NSMutableDictionary *qualityFailure = [baseOrbFixture[@"orbState"] mutableCopy];
            qualityFailure[@"qualityMessage"] = @"品質未能儲存，仍保留原設定";
            orbFixture = @{@"orbState":qualityFailure}; [orbController refresh];
            qualityControl.selectedSegmentIndex = 0; [qualityControl sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsQuality"] && [orbValue isEqual:@"fast"] && qualityControl.selectedSegmentIndex == 1 &&
                [((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsQualityDescription")).text containsString:@"未能儲存"],
                @"Unacknowledged quality selection restores the last saved segment and shows the failure");
            qualityFailure[@"thornPolicyMessage"] = @"荊棘設定未能儲存，仍保留原設定"; [orbController refresh];
            thornPriority.on = YES; [thornPriority sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsThornPriority"] && [orbValue isEqual:@YES] && !thornPriority.on &&
                [((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsThornDescription")).text containsString:@"未能儲存"],
                @"Unacknowledged thorn switch restores the saved value and displays its own error");
            qualityFailure[@"diagonalMessage"] = @"斜向轉珠設定未能儲存，仍保留原設定"; [orbController refresh];
            qualityFailure[@"cascadeShapesMessage"] = @"盤內掉落形狀設定未能儲存，仍保留原設定"; [orbController refresh];
            cascadeShapes.on = YES; [cascadeShapes sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsCascadeShapes"] && [orbValue isEqual:@YES] && !cascadeShapes.on &&
                [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsCascadeShapesDescription")).text containsString:@"未能儲存"],
                @"Rejected cascade preference save restores the actual saved switch");
            diagonal.on = YES; [diagonal sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsDiagonal"] && [orbValue isEqual:@YES] && !diagonal.on &&
                [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsDiagonalDescription")).text containsString:@"未能儲存"],
                @"Unacknowledged diagonal save restores the previous switch and displays the error");
            qualityFailure[@"assistRecoveryMessage"] = @"武裝回復 L 未能儲存，仍保留原設定"; [orbController refresh];
            assistRecovery.on = YES; [assistRecovery sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsAssistRecoveryL"] && [orbValue isEqual:@YES] && !assistRecovery.on &&
                [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsAssistRecoveryDescription")).text containsString:@"未能儲存"],
                @"Unacknowledged assist policy save restores the switch and displays its own error");
            qualityFailure[@"busy"] = @YES; orbAction = nil; [orbController refresh];
            qualityControl.selectedSegmentIndex = 0; [qualityControl sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck(!qualityControl.enabled && orbAction == nil, @"Busy session cannot change quality through the control");
            workerControl.selectedSegmentIndex = 4; [workerControl sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck(!workerControl.enabled && orbAction == nil, @"Busy session cannot switch the worker limit");
            [ignoreCooldown sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck(!ignoreCooldown.enabled && !orbAction && [cooldownHelp.text containsString:@"鎖定"],
                @"Busy sessions lock the solo cooldown switch");
            thornPriority.on = YES; [thornPriority sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck(!thornPriority.enabled && orbAction == nil, @"Busy session cannot change thorn ranking for a running route");
            diagonal.on = YES; [diagonal sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck(!diagonal.enabled && orbAction == nil, @"Busy session cannot change the captured movement policy");
            cascadeShapes.on = YES; [cascadeShapes sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck(!cascadeShapes.enabled && orbAction == nil,@"Busy session cannot change the captured cascade scope");
            assistRecovery.on = YES; [assistRecovery sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck(!assistRecovery.enabled && orbAction == nil,@"Busy session cannot change its captured assist policy");
            qualityFailure[@"busy"] = @NO; qualityFailure[@"inputFault"] = @YES; qualityFailure[@"canRead"] = @NO;
            [orbController refresh];
            PHProbeCheck(!ignoreCooldown.enabled && [cooldownHelp.text containsString:@"重啟"],
                @"An input fault explains how to restore the solo cooldown switch");
            PHProbeCheck([((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsAvailability")).text containsString:@"重啟"],
                @"A terminal input fault explains how to recover");
            goalFailure = [baseOrbFixture[@"orbState"] mutableCopy];
            goalFailure[@"goalMode"] = @"manual"; goalFailure[@"goalMessage"] = @"目標未能儲存，仍保留原設定";
            orbFixture = @{@"orbState":goalFailure}; [orbController refresh];
            UIButton *captureDungeon = (UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsDungeonCapture");
            UIButton *exportDungeon = (UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsDungeonExport");
            UIButton *compareDungeon = (UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsDungeonCompare");
            PHProbeCheck(captureDungeon.enabled && !exportDungeon.enabled && !compareDungeon.enabled,@"Empty dungeon history offers capture and disables empty export/comparison");
            orbAction = nil; [captureDungeon sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([orbAction isEqual:@"orbsDungeonCapture"],@"Read-only dungeon capture has a distinct action from starting a solver");
            NSDictionary *dungeonFixture = @{@"schema":@1,@"kind":@"PADCheaper-dungeon-report",@"available":@YES,
                @"dungeon":@1,@"floor":@2,@"capturedFloors":@2,@"totalFloors":@2,@"samples":@1,
                @"allFloorsCaptured":@YES,@"allDefinitionsCaptured":@YES,@"historicalOnly":@YES,@"survivalKnown":@NO,
                @"floors":@[@{@"wave":@0},@{@"wave":@1}],@"floorDefinitions":@[@{@"wave":@0},@{@"wave":@1}],
                @"observations":@[@{@"wave":@0,@"hp":@1000}]};
            goalFailure[@"dungeonReport"] = dungeonFixture; [orbController refresh];
            __block NSDictionary *comparedReport = nil;
            void (^originalComparison)(NSDictionary *) = orbController.compareDungeon;
            orbController.compareDungeon = ^(NSDictionary *report) { comparedReport = report; };
            [compareDungeon sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!comparedReport && [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsDungeonNotice")).text containsString:@"尚未取得"],
                @"Missing comparison acknowledgment keeps the current panel and shows a retry");
            [orbController setValue:[^(NSString *action,id value) {
                if ([action isEqual:@"orbsDungeonCompare"]) goalFailure[@"dungeonComparisonResult"] = @{@"requestID":value,@"ok":@YES,@"report":dungeonFixture};
                if ([action isEqual:@"orbsDungeonComparisonTaken"]) [goalFailure removeObjectForKey:@"dungeonComparisonResult"];
            } copy] forKey:@"action"];
            [compareDungeon sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([comparedReport isEqual:dungeonFixture] && !goalFailure[@"dungeonComparisonResult"] && !orbController.presentedViewController,
                @"Comparison passes the acknowledged capture in memory and consumes it without opening a share sheet");
            orbController.compareDungeon = originalComparison;
            [orbController setValue:[^(NSString *action,id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            [exportDungeon sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!orbController.presentedViewController &&
                [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsDungeonNotice")).text containsString:@"尚未完成"],
                @"Missing export acknowledgment leaves a visible retry and does not open an unrelated file");
            [orbController setValue:[^(NSString *action, id value) {
                orbAction = action; orbValue = value;
                if ([action isEqual:@"orbsDungeonExport"]) {
                    typedef NSDictionary *(*ExportDungeon)(NSDictionary *,NSString *,NSString *,NSURL *);
                    ExportDungeon exportReport = (ExportDungeon)dlsym(PHProbeDylib,"PHOrbExportDungeonReport");
                    PHProbeCheck(exportReport != NULL,@"Dylib provides its real dungeon JSON exporter");
                    goalFailure[@"dungeonExportResult"] = exportReport ? exportReport(dungeonFixture,@"fixture",value,
                        [NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES]) : @{};
                }
            } copy] forKey:@"action"];
            PHProbeExpandOrbSection(orbWindow, @"dungeon");
            [orbController.view layoutIfNeeded];
            UIScrollView *dumpScroll = PHProbeScrollParent(exportDungeon);
            [dumpScroll scrollRectToVisible:[exportDungeon convertRect:exportDungeon.bounds toView:dumpScroll] animated:NO];
            PHProbeRender(self.window,orbWindow,@"orbs-dungeon-report");
            [exportDungeon sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"dungeon-share-visible", ^BOOL {
            return PHProbePresented(orbController,@"padcheaper.orbsDungeonShareSheet",NO);
        }, ^{
            UIActivityViewController *sheet = (UIActivityViewController *)orbController.presentedViewController;
            dungeonShareDirectory = [orbController valueForKey:@"dungeonShareDirectory"];
            NSArray<NSURL *> *files = [NSFileManager.defaultManager contentsOfDirectoryAtURL:dungeonShareDirectory
                includingPropertiesForKeys:nil options:0 error:NULL];
            NSData *data = files.count == 1 ? [NSData dataWithContentsOfURL:files.firstObject] : nil;
            NSDictionary *report = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
            PHProbeCheck([sheet isKindOfClass:UIActivityViewController.class] && [report[@"floorDefinitions"] count] == 2 &&
                [report[@"historicalOnly"] boolValue] && !report[@"pid"] && !report[@"entryHash"],
                @"System share sheet receives an actual all-floor JSON file without account identifiers");
            PHProbeRender(self.window,orbWindow,@"orbs-dungeon-share");
            [sheet dismissViewControllerAnimated:YES completion:^{
                if (sheet.completionWithItemsHandler) sheet.completionWithItemsHandler(nil,NO,nil,nil);
            }];
        }),
        PHProbeStep(@"dungeon-share-cancelled", ^BOOL { return PHProbeClosed(orbController,self.window); }, ^{
            PHProbeCheck(![NSFileManager.defaultManager fileExistsAtPath:dungeonShareDirectory.path] &&
                [goalFailure[@"dungeonReport"][@"available"] boolValue] &&
                [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsDungeonNotice")).text containsString:@"仍保留"],
                @"Cancelling file sharing removes its temporary file and keeps the dungeon history");
            [orbController setValue:[^(NSString *action,id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsGoalEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"failed-goal-editor-visible", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsGoalEditor", NO); }, ^{
            UIViewController *goalEditor = orbController.presentedViewController; [goalEditor loadViewIfNeeded];
            NSMutableArray *goalDraft = [goalEditor valueForKey:@"draft"];
            if (goalDraft.count) goalDraft[0][@"colors"] = @2;
            [(UIButton *)PHProbeFind(goalEditor.view, @"padcheaper.orbsGoalSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == goalEditor && [orbAction isEqual:@"orbsGoals"] && goalDraft.count &&
                [goalDraft[0][@"colors"] isEqual:@2] &&
                [((UILabel *)PHProbeFind(goalEditor.view, @"padcheaper.orbsGoalNotice")).text containsString:@"未能儲存"],
                @"Failed goal saves retain the editable draft and do not close the sheet or publish new settings");
            PHProbeRender(self.window, orbWindow, @"orbs-goals-failed-draft");
            [goalEditor dismissViewControllerAnimated:NO completion:nil];
        }),
        PHProbeStep(@"failed-goal-editor-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            [goalFailure removeObjectForKey:@"goalMessage"];
            goalFailure[@"goalCount"] = @1; goalFailure[@"goalHits"] = @[@0]; goalFailure[@"goalsMet"] = @NO;
            goalFailure[@"canExecute"] = @NO;
            goalFailure[@"goalPlan"] = @{@"available":@YES, @"goals":savedGoals, @"message":@"木 整直行 × 1 組", @"warning":@""};
            orbAction = nil; [orbController refresh];
            UIScrollView *orbScroll = PHProbeScrollParent(PHProbeFind(orbWindow, @"padcheaper.orbsBoard"));
            [orbScroll setContentOffset:CGPointZero animated:NO]; [orbController.view layoutIfNeeded];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbAction == nil && ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") isEnabled] &&
                [((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsGoalDescription")).text containsString:@"未達成"],
                @"Unmet goals show per-condition progress and cannot dispatch execution or close the preview");
            PHProbeRender(self.window, orbWindow, @"orbs-goals");
            goalFailure[@"allowCascadeShapes"]=@YES; goalFailure[@"cascadeShapesEffective"]=@YES;
            goalFailure[@"cascadeRefillPossible"]=@YES; [orbController refresh];
            PHProbeCheck([((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalDescription")).text containsString:@"新天降"] &&
                ![(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsExecute") isEnabled],
                @"Refill-enabled cascade predictions disclose new-drop uncertainty without enabling an unmet route");
            PHProbeRender(self.window,orbWindow,@"orbs-cascade-refill-prediction");
            ruleFailure = [baseOrbFixture[@"orbState"] mutableCopy];
            ruleFailure[@"ruleMessage"] = @"規則未能儲存，仍保留原設定";
            ruleFailure[@"playerStatus"] = @"HP 100／1000（10.0%） · 有暫時覺醒無效";
            ruleFailure[@"ruleDecisions"] = @[@"HP 10.0% ≤ 40% · 施放者被綁定"]; ruleFailure[@"decisionTurn"] = @1;
            orbFixture = @{@"orbState":ruleFailure}; [orbController refresh];
            PHProbeCheck([((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsPlayerStatus")).text containsString:@"HP"] &&
                [((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsDecisions")).text containsString:@"施放者被綁定"],
                @"Rescue status and latest per-rule explanation have dedicated visible labels");
            PHProbeRender(self.window, orbWindow, @"orbs-survival-decisions");
            ruleFailure[@"ruleDecisionDetails"] = @[@{@"rule":@6, @"slot":@2,
                @"decision":@"HP 10.0% ≤ 40% · 施放者被綁定"}];
            [orbController refresh];
            PHProbeCheck([((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsDecisions")).text containsString:@"規則 6（位置 2）"],
                @"Captured decisions identify the real position independently of rule order");
            PHProbeRender(self.window, orbWindow, @"orbs-skill-position-decisions");
            ruleFailure[@"battleObservationDescription"] = @"戰況診斷：下一擊／減傷／回血尚未解析。\n暫時武裝無效：3 回合\n解武裝資格：位置 3：光 L（有效 L 2 個）\n位置 3：充能 20／本體 5／武裝合計 21\n尚未啟用自動 L＋心四連耐久。";
            [orbController refresh];
            UILabel *observationLabel = (UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsBattleObservation");
            PHProbeCheck(!observationLabel.hidden && [observationLabel.text containsString:@"位置 3：光 L"] &&
                [observationLabel.text containsString:@"尚未解析"] && [observationLabel.text containsString:@"尚未啟用"],
                @"Read-only battle details show L/charge facts with unresolved survival and automation limitations");
            PHProbeExpandOrbSection(orbWindow, @"dungeon");
            [orbController.view layoutIfNeeded];
            [orbScroll scrollRectToVisible:[observationLabel convertRect:observationLabel.bounds toView:orbScroll] animated:NO];
            PHProbeRender(self.window, orbWindow, @"orbs-battle-observation");
            ruleFailure[@"battleObservationDescription"] = @""; [orbController refresh];
            PHProbeCheck(observationLabel.hidden && !observationLabel.text.length,
                @"Absent or multiplayer diagnostics remove prior L/charge text");
            UISwitch *globalStart = (UISwitch *)PHProbeFind(orbWindow, @"padcheaper.orbsEightAutoStart");
            UISegmentedControl *onceSource = (UISegmentedControl *)PHProbeFind(orbWindow, @"padcheaper.orbsOnceSource");
            PHProbeCheck(onceSource.enabled && onceSource.selectedSegmentIndex == 0 && onceSource.numberOfSegments == 3,
                @"The manual source selector defaults to panel goals");
            onceSource.selectedSegmentIndex = 1; [onceSource sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsOnceMode"] && [orbValue isEqual:@"smart"] && onceSource.selectedSegmentIndex == 0,
                @"A smart selection not acknowledged by storage returns to strict panel goals");
            onceSource.selectedSegmentIndex = 2; [onceSource sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsOnceMode"] && [orbValue isEqual:@"template"] && onceSource.selectedSegmentIndex == 0,
                @"The template segment keeps its own action value and storage acknowledgement");
            NSDictionary *savedOnceProfiles=ruleFailure[@"profiles"];
            NSMutableDictionary *onceProfiles=[(savedOnceProfiles ?: @{@"schema":@1,@"selected":@"",@"autoSelect":@NO,@"profiles":@[]}) mutableCopy];
            for (NSInteger mode=0;mode<3;++mode) {
                onceProfiles[@"onceSmartPlanning"]=@(mode==1); onceProfiles[@"onceFollowsTemplate"]=@(mode==2);
                ruleFailure[@"profiles"]=[onceProfiles copy]; [orbController refresh];
                PHProbeCheck(onceSource.selectedSegmentIndex==mode,
                    @"Persisted strict, smart and template sources restore their own segment");
            }
            if (savedOnceProfiles) ruleFailure[@"profiles"]=savedOnceProfiles;
            else [ruleFailure removeObjectForKey:@"profiles"];
            [orbController refresh];
            BOOL originalStart = globalStart.on;
            globalStart.on = !originalStart; [globalStart sendActionsForControlEvents:UIControlEventValueChanged];
            PHProbeCheck([orbAction isEqual:@"orbsEightAutoStart"] && globalStart.on == originalStart &&
                !((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsAutoStartNotice")).hidden,
                @"Unacknowledged global setting returns the switch to the saved value and explains the failure");
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsRuleEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"rule-editor-keyboard-ready", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsRuleEditor", YES); }, ^{
            UIViewController *ruleEditor = orbController.presentedViewController; [ruleEditor loadViewIfNeeded];
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleAdd") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [ruleEditor.view layoutIfNeeded];
            NSMutableArray *ruleDraft = [ruleEditor valueForKey:@"draft"];
            UITextField *ruleFloor = (UITextField *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulefloor0");
            PHProbeCheck(orbWindow.isKeyWindow && [ruleFloor becomeFirstResponder], @"Skill rule editor accepts numeric keyboard input");
            ruleFloor.text = @"3"; [ruleFloor sendActionsForControlEvents:UIControlEventEditingChanged]; [ruleFloor resignFirstResponder];
            UITextField *ruleHP = (UITextField *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulehpAtMost0");
            PHProbeCheck([ruleHP becomeFirstResponder] && PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulestatus0") &&
                PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulerequired0"), @"Rescue threshold uses the numeric keyboard beside status and required controls");
            ruleHP.text = @"101"; [ruleHP sendActionsForControlEvents:UIControlEventEditingChanged];
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == ruleEditor &&
                [((UILabel *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleNotice")).text containsString:@"HP"],
                @"Out-of-range rescue percentage keeps the draft and a fixed validation notice");
            ruleHP.text = @"40"; [ruleHP sendActionsForControlEvents:UIControlEventEditingChanged]; [ruleHP resignFirstResponder];
            if (ruleDraft.count) {
                ruleDraft[0][@"status"] = @"awoken_bind"; ruleDraft[0][@"required"] = @YES;
                ruleDraft[0][@"group"] = @1; ruleDraft[0][@"reserveUntil"] = @2;
                ruleDraft[0][@"obstacle"] = @"unmatchable";
            }
            UITextField *ruleEvery = (UITextField *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleevery0");
            ruleEvery.text = @"2"; [ruleEvery sendActionsForControlEvents:UIControlEventEditingChanged];
            UIButton *advancedRule = (UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleAdvanced0");
            PHProbeCheck([advancedRule.accessibilityValue isEqual:@"已收起"], @"New rule keeps advanced identifiers and rotation folded");
            [advancedRule sendActionsForControlEvents:UIControlEventTouchUpInside];
            UIButton *timingMode = (UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleintervalMode0");
            PHProbeCheck(timingMode.menu.children.count == 2, @"Timing mode offers run and retained accepted-use intervals");
            if (ruleDraft.count) ruleDraft[0][@"intervalMode"] = @"accepted";
            UITextField *warmup = (UITextField *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulestartAfter0");
            PHProbeCheck(warmup && [warmup becomeFirstResponder], @"Warmup accepts input through the numeric keyboard");
            warmup.text = @"1000"; [warmup sendActionsForControlEvents:UIControlEventEditingChanged]; [warmup resignFirstResponder];
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == ruleEditor &&
                [((UILabel *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleNotice")).text containsString:@"先轉"],
                @"Out-of-range warmup keeps the draft visible instead of saving");
            warmup.text = @"2"; [warmup sendActionsForControlEvents:UIControlEventEditingChanged];
            NSMutableDictionary *readyExpected = ruleDraft.count ? [ruleDraft[0] mutableCopy] : nil;
            readyExpected[@"every"] = @1;
            UIButton *readyButton = (UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleReady0");
            [readyButton sendActionsForControlEvents:UIControlEventTouchUpInside];
            ruleEvery = (UITextField *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleevery0");
            PHProbeCheck(readyButton && ruleDraft.count && [ruleDraft[0] isEqual:readyExpected] && [ruleEvery.text isEqual:@"1"],
                @"Ready-cast shortcut sets every turn while retaining all rescue, group and reservation conditions");
            timingMode = (UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleintervalMode0");
            PHProbeCheck(timingMode.menu.children.count == 2 &&
                ((UIAction *)timingMode.menu.children[1]).state == UIMenuElementStateOn,
                @"Rebuilding the editor retains accepted timing in the selected menu state");
            [ruleEditor.view layoutIfNeeded];
            for (NSUInteger color = 0; color < 6; ++color) {
                UIButton *choice = (UIButton *)PHProbeFind(ruleEditor.view,
                    [NSString stringWithFormat:@"padcheaper.orbsRuleUnmatchable%lu-0", (unsigned long)color]);
                PHProbeCheck(choice && CGRectGetHeight(choice.bounds) >= 44, @"Every unmatchable color has a tappable selector");
            }
            [(UIButton *)PHProbeFind(ruleEditor.view,@"padcheaper.orbsRuleUnmatchable3-0") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [(UIButton *)PHProbeFind(ruleEditor.view,@"padcheaper.orbsRuleUnmatchable5-0") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [ruleEditor.view layoutIfNeeded];
            UILabel *colorTitle = (UILabel *)PHProbeFind(ruleEditor.view,@"padcheaper.orbsRuleUnmatchableTitle0");
            PHProbeCheck([ruleDraft[0][@"unmatchableColors"] isEqual:@40] &&
                [colorTitle.text containsString:@"光／心"] && [colorTitle.text containsString:@"任一"],
                @"Real color button actions select light or heart with ANY semantics");
            UIScrollView *colorScroll = PHProbeScrollParent(colorTitle);
            [colorScroll scrollRectToVisible:CGRectInset([colorTitle convertRect:colorTitle.bounds toView:colorScroll],0,-90) animated:NO];
            PHProbeRender(self.window,orbWindow,@"orbs-unmatchable-colors");
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == ruleEditor && [orbAction isEqual:@"orbsRules"] &&
                [orbValue count] == 1 && ruleDraft.count && [ruleDraft[0][@"floor"] isEqual:@3] &&
                [orbValue[0][@"hpAtMost"] isEqual:@40] && [orbValue[0][@"status"] isEqual:@"awoken_bind"] && [orbValue[0][@"required"] boolValue] &&
                [orbValue[0][@"every"] isEqual:@1] && [orbValue[0][@"group"] isEqual:@1] && [orbValue[0][@"reserveUntil"] isEqual:@2] &&
                [orbValue[0][@"intervalMode"] isEqual:@"accepted"] && [orbValue[0][@"startAfter"] isEqual:@2] &&
                [orbValue[0][@"unmatchableColors"] isEqual:@40] && [orbValue[0][@"obstacle"] isEqual:@"unmatchable"] &&
                [((UILabel *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleNotice")).text containsString:@"未能儲存"],
                @"Failed skill-rule saves preserve the draft and editor with a fixed error notice");
            UIScrollView *ruleScroll = (UIScrollView *)((UIStackView *)[ruleEditor valueForKey:@"rows"]).superview;
            [ruleScroll setContentOffset:CGPointZero animated:NO]; [ruleEditor.view layoutIfNeeded];
            PHProbeRender(self.window, orbWindow, @"orbs-skill-rules");
            NSArray *beforeFold = [NSJSONSerialization JSONObjectWithData:[NSJSONSerialization dataWithJSONObject:ruleDraft options:0 error:NULL] options:0 error:NULL];
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleExpand0") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulefloor0") && [ruleDraft isEqual:beforeFold] &&
                [((UILabel *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleSummary0")).text containsString:@"覺醒"] &&
                [((UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleExpand0")).configuration.title containsString:@"必要"],
                @"Folding a rule keeps its full draft and required summary without the long edit form");
            PHProbeRender(self.window, orbWindow, @"orbs-skill-rules-collapsed");
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleExpand0") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([((UITextField *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulefloor0")).text isEqual:@"3"] &&
                [ruleDraft isEqual:beforeFold], @"Reopening a rule restores numeric conditions without a save");
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleAdd") sendActionsForControlEvents:UIControlEventTouchUpInside];
            NSMutableDictionary *newRule = ruleDraft.lastObject;
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleOrder0-1") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(ruleDraft.firstObject == newRule && [ruleEditor valueForKey:@"expandedRule"] == newRule &&
                PHProbeFind(ruleEditor.view, @"padcheaper.orbsRulefloor0"), @"Reordering keeps the same draft rule expanded at its new index");
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleOrder2-0") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([ruleDraft isEqual:beforeFold], @"Deleting the added rule leaves the original conditions intact");
            rescuePayload = orbValue;
            [orbController setValue:[^(NSString *action, id value) {
                orbAction = action; orbValue = value;
                if ([action isEqual:@"orbsRules"]) {
                    NSMutableDictionary *state = [ruleFailure mutableCopy]; state[@"rules"] = value; state[@"ruleMessage"] = @"";
                    orbFixture = @{@"orbState":state};
                }
            } copy] forKey:@"action"];
            [(UIButton *)PHProbeFind(ruleEditor.view, @"padcheaper.orbsRuleSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"rule-save-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            PHProbeCheck(!orbController.presentedViewController && self.window.isKeyWindow && [orbValue isEqual:rescuePayload],
                @"Acknowledged rescue-rule save retains all conditions and returns keyboard focus to the game");
            [orbController setValue:[^(NSString *action, id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            recoveryFailure = [baseOrbFixture[@"orbState"] mutableCopy];
            recoveryFailure[@"recoveryStatus"] = @"本回合 HP 30.0% ≤ 40%：要求心珠四顆直線 × 2 組";
            orbFixture = @{@"orbState":recoveryFailure}; [orbController refresh];
            PHProbeCheck([((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsRecoveryDescription")).text containsString:@"本回合 HP 30.0%"],
                @"Recovery settings and the latest conditional-goal decision remain visible in the main page");
            recoveryFailure[@"recoveryMessage"] = @"心珠設定未能儲存，仍保留原設定";
            orbFixture = @{@"orbState":recoveryFailure}; [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsRecoveryEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"recovery-editor-keyboard-ready", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsRecoveryEditor", YES); }, ^{
            UIViewController *recoveryEditor = orbController.presentedViewController; [recoveryEditor loadViewIfNeeded];
            UITextField *recoveryHP = (UITextField *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoveryHP");
            recoveryHP.text = @"101"; [recoveryHP sendActionsForControlEvents:UIControlEventEditingChanged]; orbAction = nil;
            [(UIButton *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoverySave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!orbAction && orbController.presentedViewController == recoveryEditor &&
                [((UILabel *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoveryNotice")).text containsString:@"0–100"],
                @"Invalid recovery percentages remain in the draft without publishing an action");
            recoveryHP.text = @"35"; [recoveryHP sendActionsForControlEvents:UIControlEventEditingChanged];
            UISegmentedControl *recoveryGroups = (UISegmentedControl *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoveryGroups");
            UISegmentedControl *recoveryShape = (UISegmentedControl *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoveryShape");
            recoveryGroups.selectedSegmentIndex = 2; [recoveryGroups sendActionsForControlEvents:UIControlEventValueChanged];
            recoveryShape.selectedSegmentIndex = 0; [recoveryShape sendActionsForControlEvents:UIControlEventValueChanged];
            wantedHearts = @{@"hpAtMost":@35,@"groups":@3,@"shape":@"match"};
            [(UIButton *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoverySave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == recoveryEditor && [orbAction isEqual:@"orbsRecovery"] &&
                [orbValue isEqual:wantedHearts] && [recoveryHP.text isEqual:@"35"] &&
                [((UILabel *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoveryNotice")).text containsString:@"未能儲存"],
                @"A failed recovery save preserves numeric, group and shape edits with a fixed error notice");
            PHProbeRender(self.window, orbWindow, @"orbs-recovery-failed-draft");
            [orbController setValue:[^(NSString *action, id value) {
                orbAction = action; orbValue = value;
                if ([action isEqual:@"orbsRecovery"]) {
                    NSMutableDictionary *state = [recoveryFailure mutableCopy]; state[@"recovery"] = value; state[@"recoveryMessage"] = @"";
                    orbFixture = @{@"orbState":state};
                }
            } copy] forKey:@"action"];
            [(UIButton *)PHProbeFind(recoveryEditor.view, @"padcheaper.orbsRecoverySave") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"recovery-retry-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            PHProbeCheck(!orbController.presentedViewController && self.window.isKeyWindow && [orbValue isEqual:wantedHearts],
                @"Acknowledged recovery retry saves the retained policy and returns keyboard focus to the game");
            __typeof__(&PHOrbDefaultProfiles) defaults = (__typeof__(&PHOrbDefaultProfiles))dlsym(PHProbeDylib,"PHOrbDefaultProfiles");
            __typeof__(&PHOrbProfilesImportingData) importing = (__typeof__(&PHOrbProfilesImportingData))dlsym(PHProbeDylib,"PHOrbProfilesImportingData");
            NSData *data = [NSData dataWithContentsOfURL:[NSBundle.mainBundle URLForResource:@"eight-activity" withExtension:@"json"]];
            eightGuideLibrary = defaults && importing ? importing(defaults(),data,NULL) : nil;
            PHProbeCheck(eightGuideLibrary != nil,@"Guide UI starts with the bundled validated activity");
            eightGuideState = [baseOrbFixture[@"orbState"] mutableCopy];
            eightGuideState[@"profiles"] = eightGuideLibrary ?: @{}; eightGuideState[@"profileMessage"] = @"";
            eightGuideState[@"quality"] = @"thorough"; eightGuideState[@"goalMode"] = @"combo";
            eightGuideState[@"goals"] = @[]; eightGuideState[@"rules"] = @[]; eightGuideState[@"recovery"] = @{@"hpAtMost":@0,@"groups":@1,@"shape":@"match"};
            orbFixture = @{@"orbState":eightGuideState}; orbAction = nil; orbValue = nil;
            [orbController setValue:[^(NSString *action, id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsProfileEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-off-visible", ^BOOL { return PHProbePresented(orbController,@"padcheaper.orbsProfileEditor",YES); }, ^{
            UIViewController *editor = orbController.presentedViewController;
            UISwitch *toggle = (UISwitch *)PHProbeFind(editor.view,@"padcheaper.orbsEightGuideSkills");
            [editor.view layoutIfNeeded];
            CGRect rect = [toggle convertRect:toggle.bounds toView:orbWindow];
            PHProbeCheck(toggle.enabled && !toggle.on && CGRectContainsRect(orbWindow.bounds,rect) &&
                [((UILabel *)PHProbeFind(editor.view,@"padcheaper.orbsEightGuideHelp")).text containsString:@"儲存並選用"],
                @"Saved guide switch defaults off and its activation instructions are visible at the top of the editor");
            PHProbeRender(self.window,orbWindow,@"orbs-eight-guide-off");
            toggle.on = YES; [toggle sendActionsForControlEvents:UIControlEventValueChanged];
            NSDictionary *draft = [editor valueForKey:@"draft"];
            PHProbeCheck([draft[@"profiles"][0][@"activity"][@"guide"][@"enabled"] boolValue] &&
                ![eightGuideLibrary[@"profiles"][0][@"activity"][@"guide"][@"enabled"] boolValue] && !orbAction,
                @"Toggling guide changes the reviewable draft only");
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsProfileCancel") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-cancelled", ^BOOL { return PHProbeClosed(orbController,self.window); }, ^{
            PHProbeCheck(!orbAction && [eightGuideState[@"profiles"] isEqual:eightGuideLibrary],@"Cancelling guide edits preserves the saved selection");
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsProfileEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-save-retry", ^BOOL { return PHProbePresented(orbController,@"padcheaper.orbsProfileEditor",YES); }, ^{
            UIViewController *editor = orbController.presentedViewController;
            UISwitch *toggle = (UISwitch *)PHProbeFind(editor.view,@"padcheaper.orbsEightGuideSkills");
            PHProbeCheck(!toggle.on,@"Reopening after Cancel restores the off preference");
            toggle.on = YES; [toggle sendActionsForControlEvents:UIControlEventValueChanged];
            eightGuideState[@"profileMessage"] = @"策略未能儲存，仍保留原設定";
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsProfileSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == editor && toggle.on &&
                [((UILabel *)PHProbeFind(editor.view,@"padcheaper.orbsProfileNotice")).text containsString:@"未能儲存"] &&
                ![eightGuideState[@"profiles"][@"profiles"][0][@"activity"][@"guide"][@"enabled"] boolValue],
                @"Failed guide save keeps the edited switch and leaves effective preference off");
            eightGuideDraft = orbValue[@"library"];
            PHProbeRender(self.window,orbWindow,@"orbs-eight-guide-save-failed");
            [orbController setValue:[^(NSString *action, id value) {
                orbAction = action; orbValue = value;
                if ([action isEqual:@"orbsProfiles"]) {
                    eightGuideState[@"profiles"] = value[@"library"]; eightGuideState[@"profileMessage"] = @"";
                    orbFixture = @{@"orbState":eightGuideState, @"formationLibrary":@{},
                        @"orbProfileSaveResult":PHProbeProfileReceipt(value, nil)};
                }
            } copy] forKey:@"action"];
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsProfileSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-saved", ^BOOL { return PHProbeClosed(orbController,self.window); }, ^{
            PHProbeCheck([eightGuideState[@"profiles"] isEqual:eightGuideDraft] &&
                [eightGuideDraft[@"profiles"][0][@"activity"][@"guide"][@"enabled"] boolValue],@"Acknowledged guide save publishes the complete floor plan");
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsProfileEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-on-reopened", ^BOOL { return PHProbePresented(orbController,@"padcheaper.orbsProfileEditor",YES); }, ^{
            UIViewController *editor = orbController.presentedViewController;
            PHProbeCheck([(UISwitch *)PHProbeFind(editor.view,@"padcheaper.orbsEightGuideSkills") isOn],@"Reopening the saved activity keeps guide enabled");
            PHProbeRender(self.window,orbWindow,@"orbs-eight-guide-on");
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsProfileCancel") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-legacy-open", ^BOOL { return PHProbeClosed(orbController,self.window); }, ^{
            NSMutableDictionary *library = [NSJSONSerialization JSONObjectWithData:[NSJSONSerialization dataWithJSONObject:eightGuideLibrary options:0 error:NULL]
                options:NSJSONReadingMutableContainers error:NULL];
            [library[@"profiles"][0][@"activity"] removeObjectForKey:@"guide"];
            eightGuideState[@"profiles"] = library; orbFixture = @{@"orbState":eightGuideState}; [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsProfileEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-legacy-visible", ^BOOL { return PHProbePresented(orbController,@"padcheaper.orbsProfileEditor",YES); }, ^{
            UIViewController *editor = orbController.presentedViewController;
            UISwitch *toggle = (UISwitch *)PHProbeFind(editor.view,@"padcheaper.orbsEightGuideSkills");
            PHProbeCheck(!toggle.enabled && !toggle.on &&
                [((UILabel *)PHProbeFind(editor.view,@"padcheaper.orbsEightGuideHelp")).text containsString:@"匯入新版"],
                @"Legacy profile explains the new JSON requirement without inventing guide branches");
            PHProbeRender(self.window,orbWindow,@"orbs-eight-guide-legacy");
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsProfileCancel") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"eight-guide-finished", ^BOOL { return PHProbeClosed(orbController,self.window); }, ^{
            [orbController setValue:[^(NSString *action, id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            profileFailure = [baseOrbFixture[@"orbState"] mutableCopy];
            profileFailure[@"recovery"] = wantedHearts;
            profileFailure[@"profileMessage"] = @"策略未能儲存，仍保留原設定";
            orbFixture = @{@"orbState":profileFailure}; [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsProfileEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"profile-editor-keyboard-ready", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsProfileEditor", YES); }, ^{
            UIViewController *profileEditor = orbController.presentedViewController; [profileEditor loadViewIfNeeded];
            PHProbeCheck(!PHProbeFind(profileEditor.view, @"padcheaper.orbsEightAutoStart"), @"Global countdown setting is no longer mixed into the selected strategy");
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileSection-paste") sendActionsForControlEvents:UIControlEventTouchUpInside];
            UITextView *planInput = (UITextView *)PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanJSON");
            PHProbeCheck(planInput && PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanImport"), @"Complete-plan JSON input and validation action are available");
            planInput.text = @"{\"schema\":99}";
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanImport") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([[[profileEditor valueForKey:@"draft"] objectForKey:@"profiles"] count] == 0,
                @"Unsupported plan import changes no strategy draft");
            NSString *path = [NSBundle.mainBundle pathForResource:@"team-plan" ofType:@"json"];
            planInput.text = [NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:NULL];
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanImport") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileSection-management") sendActionsForControlEvents:UIControlEventTouchUpInside];
            NSDictionary *planDraft = [profileEditor valueForKey:@"draft"];
            PHProbeCheck([planDraft[@"profiles"] count] == 1 && [planDraft[@"profiles"][0][@"opening"] count] == 6 &&
                PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanExport"), @"Valid Uryu import previews all six opening steps and enables export");
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanExport") sendActionsForControlEvents:UIControlEventTouchUpInside];
            NSData *exported = [UIPasteboard.generalPasteboard.string dataUsingEncoding:NSUTF8StringEncoding];
            NSDictionary *exportedPlan = exported ? [NSJSONSerialization JSONObjectWithData:exported options:0 error:NULL] : nil;
            PHProbeCheck([exportedPlan[@"format"] isEqual:@"padcheaper-team-plan"] && [exportedPlan[@"opening"] count] == 6 &&
                [exportedPlan[@"rotation"] count] == 11 &&
                [exportedPlan[@"rotation"][1][@"intervalMode"] isEqual:@"accepted"] &&
                [exportedPlan[@"rotation"][1][@"startAfter"] isEqual:@1] &&
                [exportedPlan[@"rotation"][5][@"color"] isEqual:@5] &&
                [exportedPlan[@"rotation"][5][@"below"] isEqual:@4],
                @"UI export preserves opening, first-puzzle Byakuya timing and independent shortage/rescue alternatives");
            NSDictionary *originalFormations = [profileEditor valueForKey:@"formations"];
            NSData *formationData = [NSJSONSerialization dataWithJSONObject:exportedPlan[@"formation"] options:0 error:NULL];
            NSMutableDictionary *editedFormation = [NSJSONSerialization JSONObjectWithData:formationData options:NSJSONReadingMutableContainers error:NULL];
            editedFormation[@"slots"][2][@"body"][@"latents"] = [@[@48,@11] mutableCopy];
            NSMutableDictionary *incompatibleFormation = [NSJSONSerialization JSONObjectWithData:formationData options:NSJSONReadingMutableContainers error:NULL];
            incompatibleFormation[@"title"] = @"不相容武裝";
            incompatibleFormation[@"slots"][0][@"assist"][@"id"] = @0;
            [profileEditor setValue:@{@"schema":@1, @"selected":@"original", @"teams":@[
                @{@"id":@"original", @"team":exportedPlan[@"formation"]},
                @{@"id":@"edited", @"team":editedFormation},
                @{@"id":@"incompatible", @"team":incompatibleFormation}]} forKey:@"formations"];
            [profileEditor rebuild];
            UIButton *formationChoice = (UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileFormation");
            NSArray<UIAction *> *formationChoices = (NSArray<UIAction *> *)formationChoice.menu.children;
            PHProbeCheck(formationChoice.enabled && formationChoices.count == 3 &&
                [formationChoices[0].title containsString:@"同名 1/2"] &&
                [formationChoices[1].title containsString:@"同名 2/2"] &&
                (formationChoices[2].attributes & UIMenuElementAttributesDisabled),
                @"Full-plan formation menu distinguishes same-title loadouts and disables incompatible assists");
            if (formationChoices.count == 3) {
                UIButton *chooseEdited = [UIButton buttonWithType:UIButtonTypeSystem];
                [chooseEdited addAction:formationChoices[1] forControlEvents:UIControlEventTouchUpInside];
                [chooseEdited sendActionsForControlEvents:UIControlEventTouchUpInside];
                NSDictionary *reboundDraft = [profileEditor valueForKey:@"draft"];
                PHProbeCheck([reboundDraft[@"profiles"][0][@"formationID"] isEqual:@"edited"] &&
                    [reboundDraft[@"profiles"][0][@"formation"] isEqual:editedFormation] &&
                    [reboundDraft[@"profiles"][0][@"opening"] isEqual:exportedPlan[@"opening"]],
                    @"Choosing the edited duplicate changes only the reviewed loadout and local link");
                [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanExport") sendActionsForControlEvents:UIControlEventTouchUpInside];
                NSData *editedData = [UIPasteboard.generalPasteboard.string dataUsingEncoding:NSUTF8StringEncoding];
                NSDictionary *editedExport = [NSJSONSerialization JSONObjectWithData:editedData options:0 error:NULL];
                PHProbeCheck([editedExport[@"formation"] isEqual:editedFormation] && !editedExport[@"formationID"],
                    @"The UI exports recovered latents without a device-local team link");
            }
            NSMutableDictionary *originalDraft = [profileEditor valueForKey:@"draft"];
            originalDraft[@"profiles"][0][@"formation"] = exportedPlan[@"formation"];
            [originalDraft[@"profiles"][0] removeObjectForKey:@"formationID"];
            [profileEditor setValue:originalFormations forKey:@"formations"]; [profileEditor rebuild];
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == profileEditor && [orbValue[@"library"][@"profiles"][0][@"formation"] isEqual:exportedPlan[@"formation"]],
                @"Failed full-plan save keeps the reviewable formation and opening draft open");
            PHProbeRender(self.window, orbWindow, @"orbs-team-plan-import");
            NSDictionary *previousFixture = orbFixture;
            NSMutableDictionary *matchingPlan = [profileFailure mutableCopy];
            matchingPlan[@"profiles"] = orbValue[@"library"]; matchingPlan[@"profileMessage"] = @"";
            matchingPlan[@"quality"] = exportedPlan[@"board"][@"quality"];
            matchingPlan[@"goalMode"] = exportedPlan[@"board"][@"mode"];
            matchingPlan[@"goals"] = exportedPlan[@"board"][@"goals"];
            matchingPlan[@"recovery"] = exportedPlan[@"board"][@"recovery"];
            matchingPlan[@"rules"] = exportedPlan[@"rotation"];
            orbFixture = @{@"orbState":matchingPlan, @"formationDraft":@{}};
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == profileEditor &&
                [((UILabel *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileNotice")).text containsString:@"尚未確認"],
                @"Existing matching strategy settings cannot acknowledge a missing formation selection");
            matchingPlan[@"profileMessage"] = @"隊伍庫已滿；整包未儲存";
            orbFixture = @{@"orbState":matchingPlan, @"formationDraft":exportedPlan[@"formation"]};
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == profileEditor &&
                [((UILabel *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileNotice")).text containsString:@"隊伍庫已滿"],
                @"Explicit save failure cannot be masked by old matching formation and strategy settings");
            orbFixture = previousFixture; [orbController refresh];
            UILabel *planSummary = (UILabel *)PHProbeFind(profileEditor.view, @"padcheaper.orbsPlanSummary");
            UIScrollView *planScroll = PHProbeScrollParent(planSummary);
            [profileEditor.view layoutIfNeeded];
            CGRect summaryFrame = [planSummary convertRect:planSummary.bounds toView:planScroll];
            [planScroll setContentOffset:CGPointMake(0, MAX(0, CGRectGetMinY(summaryFrame))) animated:NO];
            PHProbeCheck(CGRectContainsPoint(planScroll.bounds, CGPointMake(CGRectGetMidX(summaryFrame), CGRectGetMinY(summaryFrame) + 12)) &&
                [planSummary.text containsString:@"開場（依序完成）"] && [planSummary.text containsString:@"→ #14038"],
                @"The imported six-member/opening summary can scroll into view and shows the expected transformation");
            PHProbeRender(self.window, orbWindow, @"orbs-team-plan-summary");
            shareDraft = [NSJSONSerialization JSONObjectWithData:[NSJSONSerialization dataWithJSONObject:
                [profileEditor valueForKey:@"draft"] options:0 error:NULL] options:0 error:NULL];
            shareConfig = PHProbeJSON(@"config.json");
            UIButton *share = (UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileShare");
            PHProbeCheck(share.enabled, @"Selected complete plan exposes a native file share action");
            UIScrollView *shareScroll = PHProbeScrollParent(share);
            [shareScroll scrollRectToVisible:[share convertRect:share.bounds toView:shareScroll] animated:NO];
            [share sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"profile-share-sheet-visible", ^BOOL {
            return PHProbePresented(orbController.presentedViewController, @"padcheaper.orbsProfileShareSheet", NO);
        }, ^{
            UIViewController *profileEditor = orbController.presentedViewController;
            UIActivityViewController *sheet = (UIActivityViewController *)profileEditor.presentedViewController;
            PHProbeCheck([sheet isKindOfClass:UIActivityViewController.class], @"File sharing presents UIKit's native activity controller");
            shareDirectory = [profileEditor valueForKey:@"shareDirectory"];
            NSArray<NSURL *> *files = [NSFileManager.defaultManager contentsOfDirectoryAtURL:shareDirectory
                includingPropertiesForKeys:nil options:0 error:NULL];
            NSData *data = files.count == 1 ? [NSData dataWithContentsOfURL:files.firstObject] : nil;
            NSDictionary *package = data ? [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL] : nil;
            PHProbeCheck(files.count == 1 && [files.firstObject.pathExtension isEqual:@"json"] &&
                [package[@"format"] isEqual:@"padcheaper-team-plan"] && [package[@"opening"] count] == 6 &&
                !package[@"pid"] && !package[@"apiHosts"], @"Native share uses a real JSON file with the selected plan only");
            PHProbeCheck([[profileEditor valueForKey:@"draft"] isEqual:shareDraft] &&
                [PHProbeJSON(@"config.json") isEqual:shareConfig], @"Opening a share sheet cannot save or alter the strategy");
            PHProbeRender(self.window, orbWindow, @"orbs-strategy-share");
            [sheet dismissViewControllerAnimated:YES completion:^{
                // UIKit's completion contract is exercised without sending a file to another app.
                if (sheet.completionWithItemsHandler) sheet.completionWithItemsHandler(nil, NO, nil, nil);
            }];
        }),
        PHProbeStep(@"profile-share-cancelled", ^BOOL {
            return PHProbePresented(orbController, @"padcheaper.orbsProfileEditor", YES) &&
                !orbController.presentedViewController.presentedViewController &&
                !orbController.presentedViewController.transitionCoordinator;
        }, ^{
            UIViewController *profileEditor = orbController.presentedViewController;
            PHProbeCheck(![NSFileManager.defaultManager fileExistsAtPath:shareDirectory.path] &&
                ![profileEditor valueForKey:@"shareDirectory"] && [[profileEditor valueForKey:@"draft"] isEqual:shareDraft],
                @"Cancelling sharing removes the temporary file and preserves the complete draft");
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileFileImport") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"profile-file-picker-visible", ^BOOL {
            UIViewController *editor = orbController.presentedViewController, *picker = editor.presentedViewController;
            return [picker isKindOfClass:UIDocumentPickerViewController.class] && picker.viewIfLoaded.window &&
                !picker.isBeingPresented && !picker.transitionCoordinator && !editor.transitionCoordinator;
        }, ^{
            UIViewController *profileEditor = orbController.presentedViewController;
            UIDocumentPickerViewController *picker = (UIDocumentPickerViewController *)profileEditor.presentedViewController;
            profilePicker = picker;
            PHProbeCheck(!picker.allowsMultipleSelection && picker.delegate == (id)profileEditor,
                @"JSON import presents the single-document native file picker");
            PHProbeRender(self.window, orbWindow, @"orbs-strategy-file-picker");
            [picker dismissViewControllerAnimated:YES completion:^{
                [picker.delegate documentPickerWasCancelled:picker];
            }];
        }),
        PHProbeStep(@"profile-file-picker-cancelled", ^BOOL {
            return PHProbePresented(orbController, @"padcheaper.orbsProfileEditor", YES) &&
                !orbController.presentedViewController.presentedViewController &&
                !orbController.presentedViewController.transitionCoordinator;
        }, ^{
            UIViewController *profileEditor = orbController.presentedViewController;
            PHProbeCheck([[profileEditor valueForKey:@"draft"] isEqual:shareDraft] &&
                [PHProbeJSON(@"config.json") isEqual:shareConfig], @"File-picker cancellation preserves saved settings and unsaved changes");
            NSURL *fixture = [NSBundle.mainBundle URLForResource:@"team-plan" withExtension:@"json"];
            [(id<UIDocumentPickerDelegate>)profileEditor documentPicker:profilePicker didPickDocumentsAtURLs:@[fixture]];
            PHProbeCheck([[profileEditor valueForKey:@"draft"] isEqual:shareDraft] &&
                [((UILabel *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileNotice")).text containsString:@"ID"],
                @"A duplicate file import does not replace the reviewed plan");
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileDelete") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [(id<UIDocumentPickerDelegate>)profileEditor documentPicker:profilePicker didPickDocumentsAtURLs:@[fixture]];
            PHProbeCheck([[[profileEditor valueForKey:@"draft"] objectForKey:@"profiles"] count] == 1 &&
                [PHProbeJSON(@"config.json") isEqual:shareConfig] &&
                [((UILabel *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileNotice")).text containsString:@"已驗證並加入草稿"] &&
                [((UILabel *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileNotice")).text containsString:@"儲存並選用"],
                @"A file delegate reads real JSON into preview without publishing the draft");
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileDelete") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileAdd") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [profileEditor.view layoutIfNeeded];
            UITextField *profileName = (UITextField *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileName");
            PHProbeCheck(orbWindow.isKeyWindow && [profileName becomeFirstResponder], @"Strategy sheet accepts its name with the keyboard");
            profileName.text = @"循環策略"; [profileName sendActionsForControlEvents:UIControlEventEditingChanged]; [profileName resignFirstResponder];
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == profileEditor && [orbAction isEqual:@"orbsProfiles"] &&
                [orbValue[@"library"][@"profiles"] count] == 1 &&
                [orbValue[@"library"][@"profiles"][0][@"settings"][@"recovery"] isEqual:wantedHearts] &&
                [((UILabel *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileNotice")).text containsString:@"未能儲存"],
                @"Failed strategy save retains its draft, selection and fixed notice");
            PHProbeRender(self.window, orbWindow, @"orbs-strategy-profiles");
            profilePayload = orbValue;
            [orbController setValue:[^(NSString *action, id value) {
                orbAction = action; orbValue = value;
                if ([action isEqual:@"orbsProfiles"]) {
                    NSMutableDictionary *state = [profileFailure mutableCopy];
                    state[@"profiles"] = value[@"library"]; state[@"profileMessage"] = @"";
                    orbFixture = @{@"orbState":state, @"formationLibrary":@{},
                        @"orbProfileSaveResult":PHProbeProfileReceipt(value, nil)};
                }
            } copy] forKey:@"action"];
            [(UIButton *)PHProbeFind(profileEditor.view, @"padcheaper.orbsProfileSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"restore-retry-prepared", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            restoreOriginalSnapshot = [overlay.rootViewController valueForKey:@"snapshot"];
            restoreOriginalAction = [overlay.rootViewController valueForKey:@"action"];
            restoreFixture = [restoreOriginalSnapshot() mutableCopy];
            NSMutableDictionary *battle = [restoreFixture[@"battleState"] mutableCopy];
            battle[@"canRestore"] = @YES; battle[@"canRetryRestore"] = @YES;
            battle[@"message"] = @"還原未完成：位置 1、2、3、4、5；請按「重試未完成還原」";
            restoreFixture[@"battleState"] = battle;
            [overlay.rootViewController setValue:[^{ return restoreFixture; } copy] forKey:@"snapshot"];
            [overlay.rootViewController setValue:[^(NSString *action, id value) { restoreAction = action; } copy] forKey:@"action"];
            [overlay.rootViewController updateWithSnapshot:restoreFixture];
            UIButton *retry = (UIButton *)PHProbeFind(overlay, @"padcheaper.battleRestore");
            UIScrollView *scroll = PHProbeScrollParent(retry);
            [overlay layoutIfNeeded];
            [scroll scrollRectToVisible:[retry convertRect:retry.bounds toView:scroll] animated:NO];
            // UIButton fades its title when enabled changes. Let UIKit finish
            // that real transition before inspecting or rendering the label.
            restoreReadyAt = NSProcessInfo.processInfo.systemUptime + 0.35;
        }),
        PHProbeStep(@"restore-retry-visible", ^BOOL {
            UIButton *retry = (UIButton *)PHProbeFind(overlay, @"padcheaper.battleRestore");
            // The real host refreshes diagnostic state once per second. A
            // tick may overwrite this isolated GUI fixture while we yield.
            if (!retry.enabled || ![retry.currentTitle isEqual:@"重試未完成還原"]) {
                [overlay.rootViewController updateWithSnapshot:restoreFixture];
                restoreReadyAt = NSProcessInfo.processInfo.systemUptime + 0.35;
                return NO;
            }
            return NSProcessInfo.processInfo.systemUptime >= restoreReadyAt &&
                [retry.titleLabel.text isEqual:@"重試未完成還原"] && !retry.titleLabel.layer.animationKeys.count;
        }, ^{
            UIButton *retry = (UIButton *)PHProbeFind(overlay, @"padcheaper.battleRestore");
            CGRect title = [retry.titleLabel convertRect:retry.titleLabel.bounds toView:overlay];
            PHProbeCheck(retry.enabled && !retry.titleLabel.hidden && retry.titleLabel.alpha > 0.9 &&
                CGRectGetWidth(title) > 0 && CGRectContainsRect(overlay.bounds, title),
                @"Restore retry title is visibly laid out after the button state transition");
            PHProbeRender(self.window, overlay, @"battle-restore-retry");
            [retry sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([restoreAction isEqual:@"battleRestore"], @"Visible restore retry invokes the existing restoration action");
            [overlay.rootViewController setValue:restoreOriginalSnapshot forKey:@"snapshot"];
            [overlay.rootViewController setValue:restoreOriginalAction forKey:@"action"];
            [overlay.rootViewController updateWithSnapshot:restoreOriginalSnapshot()];
            PHProbeCheck(!retry.enabled && [retry.currentTitle isEqual:@"全部還原／取消"],
                @"A later idle snapshot clears the restore retry title and availability");
        }),
        PHProbeStep(@"profile-save-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            PHProbeCheck(!orbController.presentedViewController && self.window.isKeyWindow &&
                [orbValue[@"library"] isEqual:profilePayload[@"library"]] &&
                [orbValue[@"settings"] isEqual:profilePayload[@"settings"]] &&
                ![orbValue[@"requestID"] isEqual:profilePayload[@"requestID"]],
                @"Acknowledged strategy save publishes the retained draft and restores game focus");
            [orbController setValue:[^(NSString *action, id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            orbFixture = baseOrbFixture; orbAction = nil; [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsStart") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([orbAction isEqual:@"orbsStart"] && [overlay.rootViewController valueForKey:@"orbWindow"] == orbWindow,
                @"Unacknowledged continuous start leaves the page open to show its status");
            __block BOOL openedStage=NO;
            void (^savedStageEntry)(void)=orbController.openStage;
            orbController.openStage=^{ openedStage=YES; };
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsStageOpen") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(openedStage,@"The original orb settings route opens the shared Stage panel");
            orbController.openStage=savedStageEntry;
            PHOverlaySnapshot originalSnapshot = [overlay.rootViewController valueForKey:@"snapshot"];
            PHOverlayAction originalAction = [overlay.rootViewController valueForKey:@"action"];
            NSNumber *originalExpanded = [overlay.rootViewController valueForKey:@"expanded"];
            NSNumber *originalCollapsed = [overlay.rootViewController valueForKey:@"shortcutsCollapsed"];
            UIButton *onceShortcut = (UIButton *)PHProbeFind(overlay, @"padcheaper.orbsOnceShortcut");
            UIButton *autoShortcut = (UIButton *)PHProbeFind(overlay, @"padcheaper.orbsAutoShortcut");
            UIButton *settingsShortcut = (UIButton *)PHProbeFind(overlay, @"padcheaper.settingsShortcut");
            UILabel *shortcutStatus = (UILabel *)PHProbeFind(overlay, @"padcheaper.orbsShortcutStatus");
            NSMutableDictionary *shortcutState = [originalSnapshot() mutableCopy];
            shortcutState[@"orbState"] = @{@"phase":@"complete", @"message":@"轉珠完成，可再次操作",
                @"canOnce":@YES, @"canStart":@YES, @"busy":@NO};
            [overlay.rootViewController setValue:[^{ return shortcutState; } copy] forKey:@"snapshot"];
            __block NSString *shortcutAction = nil;
            __block NSUInteger shortcutActionCount = 0;
            __block NSUInteger shortcutObservationCount = 0;
            [overlay.rootViewController setValue:[^(NSString *action, id value) {
                if ([action isEqual:@"orbsObserve"]) { shortcutObservationCount++; return; }
                shortcutAction = action; shortcutActionCount++;
            } copy] forKey:@"action"];
            [overlay.rootViewController setValue:@NO forKey:@"expanded"];
            [overlay.rootViewController setValue:@YES forKey:@"shortcutsCollapsed"];
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 0 && shortcutObservationCount == 1 &&
                !shortcutStatus.hidden && PHProbeFind(overlay, @"padcheaper.panel").hidden,
                @"Unfolding idle shortcuts requests passive readiness without dispatching a game or configuration action");
            PHProbeFloatingLayout(overlay);
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsOnce"] && PHProbeFind(overlay, @"padcheaper.panel").hidden,
                @"One-shot shortcut queues read/solve/execute without opening settings");
            shortcutAction = nil; [autoShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([shortcutAction isEqual:@"orbsStart"], @"Continuous shortcut uses the existing explicit-start action");
            shortcutState[@"orbState"] = @{@"phase":@"idle", @"message":@"3 人協力：自己的回合", @"multiplayerActive":@YES,
                @"canOnce":@YES, @"canStart":@NO, @"canExecute":@NO, @"busy":@NO};
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            shortcutAction = nil; [autoShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(onceShortcut.enabled && !autoShortcut.enabled && shortcutAction == nil,
                @"Multiplayer leaves explicit once available while rejecting continuous shortcut actions");
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([shortcutAction isEqual:@"orbsOnce"], @"Multiplayer shortcut invokes only explicit once");
            for (NSString *mode in @[@"3 人協力", @"4 人對戰", @"8 人對戰"]) {
                NSMutableDictionary *multiplayerStatus = [shortcutState[@"orbState"] mutableCopy];
                NSString *reason = [mode hasPrefix:@"3"] ? @"等待自己的回合，再按轉一次" : @"等待對戰開始倒數完成";
                multiplayerStatus[@"phase"] = @"stopped";
                multiplayerStatus[@"message"] = @"上次盤面未達目標";
                multiplayerStatus[@"canOnce"] = @NO;
                multiplayerStatus[@"multiplayerMessage"] = [reason stringByAppendingFormat:@"\n%@ · 本機 1 · 回合 2", mode];
                shortcutState[@"orbState"] = multiplayerStatus;
                [overlay.rootViewController updateWithSnapshot:shortcutState];
                shortcutAction = nil; shortcutActionCount = 0;
                [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
                [autoShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck(!onceShortcut.enabled && !autoShortcut.enabled && shortcutActionCount == 0 &&
                    [shortcutStatus.text isEqual:reason] && [shortcutStatus.accessibilityLabel containsString:mode] &&
                    [shortcutStatus.accessibilityLabel containsString:@"上次盤面未達目標"] &&
                    [onceShortcut.accessibilityHint containsString:reason],
                    @"Multiplayer idle shortcuts show the current gate first and retain the last result for accessibility");
                [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
                multiplayerStatus[@"canOnce"] = @YES;
                multiplayerStatus[@"multiplayerMessage"] = [NSString stringWithFormat:@"可轉一次；完成後停止\n%@ · 本機 1 · 回合 3", mode];
                [overlay.rootViewController updateWithSnapshot:shortcutState];
                PHProbeCheck(onceShortcut.hidden && shortcutStatus.hidden && shortcutActionCount == 0,
                    @"A newly eligible multiplayer turn cannot unfold the overlay or start input");
                [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck(onceShortcut.enabled && !autoShortcut.enabled && !shortcutStatus.hidden && shortcutActionCount == 0 &&
                    [shortcutStatus.text isEqual:@"可轉一次；完成後停止"] &&
                    [shortcutStatus.accessibilityLabel containsString:@"上次盤面未達目標"],
                    @"Unfolding after the turn changes shows current readiness without losing the previous result");
                multiplayerStatus[@"canOnce"] = @NO;
                multiplayerStatus[@"multiplayerMessage"] = @"隊伍正在套用或還原，完成後再按轉一次";
                [overlay.rootViewController updateWithSnapshot:shortcutState];
                PHProbeCheck(!onceShortcut.enabled && [shortcutStatus.text containsString:@"隊伍正在套用或還原"],
                    @"The runtime team-operation gate has a matching disabled-button explanation");
            }
            NSMutableDictionary *nextBoardStatus = [shortcutState[@"orbState"] mutableCopy];
            nextBoardStatus[@"phase"] = @"complete"; nextBoardStatus[@"completed"] = @1;
            nextBoardStatus[@"message"] = @"本次路徑已執行並放開；下一盤可操作時可再按轉一次";
            nextBoardStatus[@"multiplayerMessage"] = @"等待本盤結算或下一盤\n4 人對戰 · 本機 3／4";
            nextBoardStatus[@"canOnce"] = @NO;
            shortcutState[@"orbState"] = nextBoardStatus;
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            shortcutAction = nil; shortcutActionCount = 0;
            PHProbeCheck(!onceShortcut.enabled && [shortcutStatus.text containsString:@"等待本盤結算"],
                @"Successful first release still waits for the next playable board");
            nextBoardStatus[@"canOnce"] = @YES;
            nextBoardStatus[@"multiplayerMessage"] = @"可轉一次；完成後停止\n4 人對戰 · 本機 3／4";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck(onceShortcut.enabled && !autoShortcut.enabled && shortcutActionCount == 0 &&
                [shortcutStatus.text isEqual:@"可轉一次；完成後停止"],
                @"A completed session's next-board refresh reenables once without submitting a gesture");
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsOnce"],
                @"Only a second explicit shortcut tap submits the next-board action");
            nextBoardStatus[@"canOnce"] = @NO;
            nextBoardStatus[@"multiplayerMessage"] = @"等待多人同步或連線恢復\n4 人對戰 · 本機 3／4";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            shortcutAction = nil; shortcutActionCount = 0;
            // The session tests provide these gates; this fixture checks only
            // that a peer-exit readiness refresh cannot bypass collapse/taps.
            nextBoardStatus[@"canOnce"] = @YES;
            nextBoardStatus[@"multiplayerMessage"] = @"可轉一次；完成後停止\n4 人對戰 · 本機 3／4";
            nextBoardStatus[@"onceReadiness"] = @{@"multiplayer":@{@"syncState":@0, @"networkFlags":@65539,
                @"disconnectKnown":@YES, @"disconnectSeat":@0, @"disconnectStatus":@5, @"localReady":@YES}};
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck(onceShortcut.hidden && shortcutStatus.hidden && shortcutActionCount == 0,
                @"Peer departure readiness leaves collapsed controls hidden and sends no game action");
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(onceShortcut.enabled && !autoShortcut.enabled && shortcutActionCount == 0 &&
                [shortcutStatus.text isEqual:@"可轉一次；完成後停止"],
                @"Unfolding after a peer exits shows the current local readiness without auto-start");
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsOnce"],
                @"Peer departure still requires one explicit shortcut tap per local gesture");
            nextBoardStatus[@"canOnce"] = @NO;
            nextBoardStatus[@"multiplayerMessage"] = @"等待多人同步或連線恢復\n4 人對戰 · 本機 3／4";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            shortcutAction = nil; shortcutActionCount = 0;
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!onceShortcut.enabled && !shortcutActionCount &&
                [shortcutStatus.text hasPrefix:@"等待多人同步"],
                @"A later local connection loss disables the shortcut despite an older peer-exit trace");
            NSDictionary *readFailure = PHProbeFourLeaderPlan(7625,36024,NO);
            nextBoardStatus[@"canOnce"] = @NO;
            nextBoardStatus[@"liveLeaderPlan"] = readFailure;
            nextBoardStatus[@"multiplayerMessage"] = readFailure[@"message"] ?: @"";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            shortcutAction = nil; shortcutActionCount = 0;
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!onceShortcut.enabled && !autoShortcut.enabled && !shortcutActionCount &&
                [shortcutStatus.text hasPrefix:@"本機隊長資料讀取未通過校驗"] &&
                [onceShortcut.accessibilityHint containsString:@"可複製診斷"],
                @"A fixed-leader read failure explains the disabled shortcut even after a previous completed route");
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            NSDictionary *fixedReady = PHProbeFourLeaderPlan(7625,36024,YES);
            nextBoardStatus[@"liveLeaderPlan"] = fixedReady;
            nextBoardStatus[@"canOnce"] = fixedReady[@"available"] ?: @NO;
            nextBoardStatus[@"multiplayerMessage"] = @"可轉一次；完成後停止\n4 人對戰 · 本機 4／4";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck([fixedReady[@"goals"] isEqual:PHProbeFixedFaganGoals()] && onceShortcut.enabled &&
                onceShortcut.hidden && shortcutStatus.hidden && !shortcutActionCount,
                @"A recognized fixed Fagan restores readiness while preserving the collapsed preference and no input intent");
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!onceShortcut.hidden && onceShortcut.enabled && !autoShortcut.enabled &&
                [shortcutStatus.text isEqual:@"可轉一次；完成後停止"] && !shortcutActionCount,
                @"Unfolding after fixed-leader recovery only reveals the available one-shot action");
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsOnce"],
                @"Fixed-leader recovery still requires one explicit tap to dispatch one action");
            shortcutAction = nil; shortcutActionCount = 0;
            nextBoardStatus[@"canOnce"] = @NO;
            nextBoardStatus[@"multiplayerMessage"] = @"多人資料未確認，暫不能轉一次";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck(!onceShortcut.enabled && !autoShortcut.enabled,
                @"An unavailable read between competitive and co-op matches disables stale shortcuts");
            nextBoardStatus[@"canOnce"] = @YES;
            nextBoardStatus[@"multiplayerMessage"] = @"可轉一次；完成後停止\n3 人協力 · 本機 2／3";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck(onceShortcut.enabled && !autoShortcut.enabled && !shortcutActionCount &&
                [shortcutStatus.text isEqual:@"可轉一次；完成後停止"],
                @"The same overlay recovers a new 3P entry after 4P without reloading or auto-dispatch");
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsOnce"],
                @"A recovered 3P entry still requires an explicit tap");
            nextBoardStatus[@"canOnce"] = @NO;
            nextBoardStatus[@"multiplayerMessage"] = @"等待原生單人續玩切換完成\n3 人協力・單人續玩";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            shortcutAction = nil; shortcutActionCount = 0;
            nextBoardStatus[@"canOnce"] = @YES;
            nextBoardStatus[@"multiplayerMessage"] = @"可轉一次；完成後停止\n3 人協力・單人續玩 · 本機 2／3 · 轉珠 5.0 秒";
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck(onceShortcut.hidden && !autoShortcut.enabled && !shortcutActionCount,
                @"Native co-op continuation readiness preserves collapse and never starts continuous input");
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(onceShortcut.enabled && !autoShortcut.enabled && !shortcutActionCount &&
                [shortcutStatus.accessibilityLabel containsString:@"單人續玩"],
                @"Unfolding continuation exposes a local one-shot with an explicit continuation label");
            [onceShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsOnce"],
                @"A new explicit tap is required after both co-op peers have left");
            shortcutState[@"orbState"] = @{@"phase":@"stopped",@"message":@"目標未達成，未開始轉珠",@"canOnce":@NO,@"canStart":@NO,@"busy":@NO};
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck(!onceShortcut.enabled && !autoShortcut.enabled &&
                !shortcutStatus.hidden && settingsShortcut.enabled,
                @"Disabled shortcuts retain a visible result without requiring the settings page");
            NSString *stoppedMessage = shortcutStatus.text;
            NSMutableArray<NSValue *> *oldShortcutCenters = [NSMutableArray array];
            for (UIView *control in @[onceShortcut, autoShortcut, PHProbeFind(overlay,@"padcheaper.stageShortcut"), settingsShortcut, shortcutStatus])
                [oldShortcutCenters addObject:[NSValue valueWithCGPoint:[control convertPoint:
                    CGPointMake(CGRectGetMidX(control.bounds), CGRectGetMidY(control.bounds)) toView:overlay]]];
            shortcutAction = nil; shortcutActionCount = 0;
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            PHProbeCheck(shortcutActionCount == 0 && !bubble.hidden && onceShortcut.hidden && autoShortcut.hidden &&
                settingsShortcut.hidden && shortcutStatus.hidden &&
                [[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue],
                @"Folded controls and status stay hidden after refresh without changing execution or configuration");
            for (NSValue *point in oldShortcutCenters)
                PHProbeCheck([overlay hitTest:point.CGPointValue withEvent:nil] == nil,
                    @"All formerly visible shortcut and status areas pass touches through when folded");
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 0 && !shortcutStatus.hidden && [shortcutStatus.text isEqual:stoppedMessage] &&
                !onceShortcut.enabled && !autoShortcut.enabled,
                @"Unfolding restores the last result and preserves disabled input gates");
            [settingsShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!PHProbeFind(overlay, @"padcheaper.panel").hidden && onceShortcut.hidden &&
                autoShortcut.hidden && settingsShortcut.hidden && shortcutStatus.hidden,
                @"Opening settings hides the complete floating row");
            [(UIButton *)PHProbeFind(overlay, @"padcheaper.close") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 0 && !settingsShortcut.hidden && !shortcutStatus.hidden &&
                ![[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue],
                @"Closing settings retains the expanded shortcut preference without a game action");
            [overlay.rootViewController.view layoutIfNeeded];
            // Render these two windows directly. Hiding and immediately
            // reattaching the live editor window solely for a screenshot
            // starts a UIKit scene transition unrelated to the user action.
            PHProbeRender(self.window, overlay, @"orb-shortcuts");
            shortcutAction = nil; shortcutActionCount = 0;
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 0 && onceShortcut.hidden && settingsShortcut.hidden &&
                PHProbeFind(overlay, @"padcheaper.panel").hidden &&
                [[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue],
                @"An expanded idle bubble folds the capsule and never opens settings or dispatches input");
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!onceShortcut.hidden && ![[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue],
                @"The bubble toggles the capsule back open");
            UIImage *idleSettingsImage = settingsShortcut.currentImage;
            PHProbeCheck([settingsShortcut.accessibilityLabel containsString:@"設定"] && idleSettingsImage,
                @"An idle shared slot displays the settings gear");
            // Change the live job without rendering it, as between two timer
            // updates. A stale gear tap must never reach openPanel's Stop path.
            shortcutState[@"orbState"] = @{@"phase":@"running", @"busy":@YES, @"automatic":@NO,
                @"canOnce":@NO, @"canStart":@NO};
            shortcutAction = nil; shortcutActionCount = 0;
            [settingsShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 0 && PHProbeFind(overlay, @"padcheaper.panel").hidden &&
                !onceShortcut.hidden && [settingsShortcut.accessibilityLabel isEqual:@"收合浮動快捷列"] &&
                settingsShortcut.currentImage && ![settingsShortcut.currentImage isEqual:idleSettingsImage],
                @"A stale gear tap only refreshes the busy collapse control without opening settings or stopping work");
            // A visible collapse icon must still fold if completion arrives
            // before its tap; the same tap must not suddenly open settings.
            shortcutState[@"orbState"] = @{@"phase":@"complete", @"message":@"完成", @"busy":@NO,
                @"canOnce":@YES, @"canStart":@YES};
            [settingsShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 0 && onceShortcut.hidden && settingsShortcut.hidden &&
                PHProbeFind(overlay, @"padcheaper.panel").hidden &&
                [[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue],
                @"A stale collapse tap after completion folds the capsule without opening settings or dispatching input");
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!settingsShortcut.hidden && settingsShortcut.enabled &&
                [settingsShortcut.accessibilityLabel containsString:@"設定"] &&
                [settingsShortcut.currentImage isEqual:idleSettingsImage],
                @"Unfolding after completion restores the gear in the same slot");
            for (NSNumber *automatic in @[@NO, @YES]) {
              NSArray<NSString *> *phases = automatic.boolValue ? @[@"autoWaiting", @"solving", @"skillWaiting", @"turnWaiting"] :
                  @[@"reading", @"solving", @"arming", @"running", @"releasing"];
              for (NSString *phase in phases) {
                NSMutableDictionary *busyOrbs = [baseOrbFixture[@"orbState"] mutableCopy];
                busyOrbs[@"phase"] = phase; busyOrbs[@"automatic"] = automatic; busyOrbs[@"busy"] = @YES;
                busyOrbs[@"once"] = @(!automatic.boolValue); busyOrbs[@"canOnce"] = @NO;
                busyOrbs[@"canStart"] = @NO; busyOrbs[@"canStop"] = @YES; busyOrbs[@"canRead"] = @NO; busyOrbs[@"canExecute"] = @NO;
                orbFixture = @{@"orbState":busyOrbs}; orbAction = nil; [orbController refresh];
                [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsStop") sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck([orbAction isEqual:@"orbsStop"] && ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsRuleEdit") isEnabled] &&
                    ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsProfileEdit") isEnabled] &&
                    ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsStart") isEnabled],
                    @"Busy one-shot and automatic phases expose stop and lock editing and duplicate start");
                shortcutState[@"orbState"] = busyOrbs;
                [overlay.rootViewController setValue:@NO forKey:@"shortcutsCollapsed"];
                [overlay.rootViewController updateWithSnapshot:shortcutState];
                [overlay.rootViewController.view setNeedsLayout]; [overlay.rootViewController.view layoutIfNeeded];
                shortcutAction = nil; shortcutActionCount = 0;
                [autoShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck(!autoShortcut.hidden && [autoShortcut.currentTitle isEqual:@"停止"] &&
                    shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsStop"] && !onceShortcut.enabled,
                    @"The continuous shortcut becomes stop and prevents a competing one-shot route while busy");
                shortcutAction = nil; shortcutActionCount = 0;
                PHProbeCheck(settingsShortcut.enabled && !settingsShortcut.hidden && settingsShortcut.currentImage &&
                    [settingsShortcut.accessibilityLabel isEqual:@"收合浮動快捷列"] &&
                    [settingsShortcut.accessibilityHint containsString:@"工作繼續"],
                    @"Every busy phase reuses the gear slot as an enabled, labelled collapse control");
                [settingsShortcut sendActionsForControlEvents:UIControlEventTouchUpInside];
                [overlay.rootViewController updateWithSnapshot:shortcutState];
                PHProbeCheck(shortcutActionCount == 0 && !bubble.hidden && [bubble.currentTitle containsString:@"停止"] &&
                    [bubble.accessibilityHint containsString:@"不必展開"] && onceShortcut.hidden && autoShortcut.hidden &&
                    settingsShortcut.hidden && shortcutStatus.hidden && PHProbeFind(overlay, @"padcheaper.panel").hidden,
                    @"Folding an active job retains a visible stop button without starting or stopping anything");
                [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsStop"] &&
                    [[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue] && PHProbeFind(overlay, @"padcheaper.panel").hidden,
                    @"A folded busy bubble dispatches only one immediate stop and remains folded");
              }
            }
            shortcutState[@"orbState"] = @{@"phase":@"complete", @"message":@"完成", @"busy":@NO, @"canOnce":@YES, @"canStart":@YES};
            shortcutAction = nil; shortcutActionCount = 0;
            [overlay.rootViewController updateWithSnapshot:shortcutState];
            // A late editor-close callback must not undo folding or dispatch input.
            [(UIButton *)PHProbeFind(overlay, @"padcheaper.close") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 0 && !bubble.hidden && onceShortcut.hidden && autoShortcut.hidden &&
                settingsShortcut.hidden && shortcutStatus.hidden &&
                [[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue],
                @"Job completion and panel close retain the folded preference");
            // The next tap must consult the current job even before the periodic UI refresh.
            shortcutState[@"orbState"] = @{@"phase":@"running", @"busy":@YES, @"automatic":@NO,
                @"canOnce":@NO, @"canStart":@NO};
            [bubble sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(shortcutActionCount == 1 && [shortcutAction isEqual:@"orbsStop"] &&
                [[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue] && onceShortcut.hidden,
                @"A stale idle bubble rechecks the live job and stops it without unfolding");
            [overlay.rootViewController setValue:originalSnapshot forKey:@"snapshot"];
            [overlay.rootViewController setValue:originalAction forKey:@"action"];
            [overlay.rootViewController setValue:originalExpanded forKey:@"expanded"];
            [overlay.rootViewController setValue:originalCollapsed forKey:@"shortcutsCollapsed"];
            [overlay.rootViewController updateWithSnapshot:originalSnapshot()];
            [overlay.rootViewController.view setNeedsLayout]; [overlay.rootViewController.view layoutIfNeeded];
            NSMutableDictionary *conditionalLeader = [baseOrbFixture[@"orbState"] mutableCopy];
            conditionalLeader[@"goalMode"] = @"leaders";
            conditionalLeader[@"goalPlan"] = @{@"available":@YES, @"baseGoals":@[],
                @"goals":@[@{@"kind":@"match",@"colors":@32,@"count":@1,@"length":@3}], @"leaders":@[], @"message":@"心珠要求", @"warning":@""};
            orbFixture = @{@"orbState":conditionalLeader}; [orbController refresh];
            PHProbeCheck(PHProbeFind(orbWindow, @"padcheaper.orbsGoalEdit").hidden,
                @"A purely conditional heart goal does not offer to copy nonexistent leader requirements");
            conditionalLeader[@"goalPlan"] = @{@"available":@YES, @"baseGoals":savedGoals,
                @"goals":[savedGoals arrayByAddingObject:@{@"kind":@"match",@"colors":@32,@"count":@1,@"length":@3}],
                @"leaders":@[], @"message":@"本回合含心珠要求", @"warning":@""};
            orbFixture = @{@"orbState":conditionalLeader}; [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsGoalEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"leader-goal-editor-visible", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsGoalEditor", NO); }, ^{
            UIViewController *baseGoalEditor = orbController.presentedViewController; [baseGoalEditor loadViewIfNeeded];
            PHProbeCheck([[baseGoalEditor valueForKey:@"draft"] isEqual:savedGoals],
                @"Customizing leader goals copies the base plan without making a transient heart condition permanent");
            [baseGoalEditor dismissViewControllerAnimated:NO completion:nil];
        }),
        PHProbeStep(@"leader-goal-editor-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            NSMutableDictionary *multiLeader = [baseOrbFixture[@"orbState"] mutableCopy];
            multiLeader[@"multiplayerActive"] = @YES; multiLeader[@"busy"] = @NO;
            multiLeader[@"goalMode"] = @"leaders"; multiLeader[@"canExecute"] = @NO;
            multiLeader[@"goalPlan"] = @{@"available":@YES,
                @"goals":@[@{@"kind":@"cross",@"colors":@32,@"count":@1,@"length":@0}],
                @"leaders":@[@"舊隊長"],@"message":@"舊條件"};
            multiLeader[@"path"] = @[@0,@1]; multiLeader[@"goalHits"] = @[@9];
            multiLeader[@"liveLeaderPlan"] = @{@"available":@YES,@"goals":savedGoals,
                @"leaders":@[@"隊長 #14242",@"助人 · 4 人額外技能（不提供助人隊長技）"],
                @"message":@"目前本機盤面條件",@"warning":@"多人只規劃最低盤面條件"};
            orbFixture = @{@"orbState":[multiLeader copy]}; orbAction = nil; [orbController refresh];
            NSString *multiText = ((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalDescription")).text;
            PHProbeCheck([multiText containsString:@"#14242"] && [multiText containsString:@"額外技能"] &&
                [multiText containsString:@"目前本機"] && ![multiText containsString:@"舊"] && ![multiText containsString:@"✓"] &&
                !PHProbeFind(orbWindow,@"padcheaper.orbsGoalEdit").hidden && !orbAction,
                @"Idle multiplayer displays the live local leaders without attaching old route hits or submitting input");
            multiLeader[@"liveLeaderPlan"] = PHProbeFourLeaderPlan(7625,36024,NO);
            // Replace the immutable snapshot without a UI refresh to model
            // a native-read failure between the timer and the actual tap.
            orbFixture = @{@"orbState":[multiLeader copy]};
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(!orbController.presentedViewController && !orbAction &&
                PHProbeFind(orbWindow,@"padcheaper.orbsGoalEdit").hidden &&
                [((UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalDescription")).text containsString:@"讀取未通過校驗"],
                @"A stale customization tap rechecks the failed leader read instead of copying an earlier pair");
            multiLeader[@"goals"] = @[];
            orbFixture = @{@"orbState":[multiLeader copy]};
            beforeFixedGoals = PHProbeJSON(@"config.json");
            goalMode.selectedSegmentIndex = 1;
            [goalMode sendActionsForControlEvents:UIControlEventValueChanged];
        }),
        PHProbeStep(@"multiplayer-manual-fallback-visible", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsGoalEditor", NO); }, ^{
            UIViewController *editor = orbController.presentedViewController; [editor loadViewIfNeeded];
            NSArray *defaultDraft = @[@{@"kind":@"l",@"colors":@63,@"count":@1,@"length":@0}];
            PHProbeCheck([[editor valueForKey:@"draft"] isEqual:defaultDraft] && !orbAction &&
                [PHProbeJSON(@"config.json") isEqual:beforeFixedGoals],
                @"First manual selection opens an independent draft when leaders are unavailable, without copying stale goals or saving");
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsGoalCancel") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"multiplayer-manual-fallback-cancelled", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            PHProbeCheck(!orbAction && goalMode.selectedSegmentIndex == 2 &&
                [PHProbeJSON(@"config.json") isEqual:beforeFixedGoals],
                @"Cancelling a new manual draft preserves the selected mode and stored goals");
            NSMutableDictionary *multiLeader = [baseOrbFixture[@"orbState"] mutableCopy];
            multiLeader[@"phase"] = @"idle"; multiLeader[@"multiplayerActive"] = @YES;
            multiLeader[@"goalMode"] = @"leaders"; multiLeader[@"canExecute"] = multiLeader[@"canStart"] = @NO;
            multiLeader[@"goalPlan"] = @{@"available":@YES,@"goals":savedGoals,@"message":@"舊條件"};
            multiLeader[@"liveLeaderPlan"] = PHProbeFourLeaderPlan(7170,36017,YES);
            multiLeader[@"path"] = @[@0,@1]; multiLeader[@"goalHits"] = @[@9];
            for (NSString *gate in @[@"busy",@"inputFault",@"canSetGoals"]) {
                multiLeader[@"busy"] = multiLeader[@"inputFault"] = @NO; multiLeader[@"canSetGoals"] = @YES;
                orbFixture = @{@"orbState":[multiLeader copy]}; [orbController refresh];
                multiLeader[gate] = @(![gate isEqual:@"canSetGoals"]);
                orbFixture = @{@"orbState":[multiLeader copy]};
                [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
                PHProbeCheck(!orbController.presentedViewController && !orbAction && !goalMode.enabled,
                    @"Customization rechecks busy, input fault and settings permission before opening a stale sheet");
                multiLeader[gate] = @([gate isEqual:@"canSetGoals"]);
                orbFixture = @{@"orbState":[multiLeader copy]}; [orbController refresh];
                multiLeader[gate] = @(![gate isEqual:@"canSetGoals"]);
                orbFixture = @{@"orbState":[multiLeader copy]};
                goalMode.selectedSegmentIndex = 0; [goalMode sendActionsForControlEvents:UIControlEventValueChanged];
                PHProbeCheck(!orbAction && !goalMode.enabled && goalMode.selectedSegmentIndex == 2,
                    @"A stale mode selection rechecks the same gates and restores the saved segment without dispatch");
            }
            multiLeader[@"busy"] = multiLeader[@"inputFault"] = @NO; multiLeader[@"canSetGoals"] = @YES;
            orbFixture = @{@"orbState":[multiLeader copy]}; [orbController refresh];
            fixedLeaderPlan = PHProbeFourLeaderPlan(7625,36024,YES);
            multiLeader[@"liveLeaderPlan"] = fixedLeaderPlan;
            orbFixture = @{@"orbState":[multiLeader copy]};
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"fixed-leader-exact-editor-visible", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsGoalEditor", NO); }, ^{
            UIViewController *editor = orbController.presentedViewController; [editor loadViewIfNeeded];
            NSArray *draft = [editor valueForKey:@"draft"];
            UILabel *description = (UILabel *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalDescription");
            PHProbeCheck([fixedLeaderPlan[@"goals"] isEqual:PHProbeFixedFaganGoals()] &&
                [draft isEqual:PHProbeFixedFaganGoals()] && [description.text containsString:@"#7625"] &&
                [description.text containsString:@"固定隊伍版本"] && [description.text containsString:@"不提供助人隊長技"] &&
                [description.text containsString:@"首批剛好 5 顆"] && [description.text containsString:@"任意珠種條件只以"] &&
                ![description.text containsString:@"舊"] && ![description.text containsString:@"✓"] && !orbAction,
                @"Clicking after the leader changes copies the real embedded Fagan plan with exact-five and helper scope, without old route hits");
            UIStepper *length = (UIStepper *)PHProbeFind(editor.view,@"padcheaper.orbsGoallength1");
            UIButton *kind = (UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsGoalkind1");
            BOOL selectedExact = NO;
            for (UIMenuElement *element in kind.menu.children) if ([element isKindOfClass:UIAction.class]) {
                UIAction *choice = (UIAction *)element;
                selectedExact |= [choice.title isEqual:@"精確顆數"] && choice.state == UIMenuElementStateOn;
            }
            PHProbeCheck(length && length.value == 5 && length.minimumValue == 3 && length.maximumValue == 42 &&
                [length.accessibilityLabel isEqual:@"每組剛好珠數"] && selectedExact,
                @"Copied exact goals select the exact-kind menu and expose the bounded exact-length control");
            length.value = 6; [length sendActionsForControlEvents:UIControlEventValueChanged];
            UIStepper *count = (UIStepper *)PHProbeFind(editor.view,@"padcheaper.orbsGoalcount1");
            count.value = 2; [count sendActionsForControlEvents:UIControlEventValueChanged];
            draft = [editor valueForKey:@"draft"];
            PHProbeCheck(draft.count == 2 && [draft[1][@"length"] isEqual:@6] && [draft[1][@"count"] isEqual:@2] &&
                [fixedLeaderPlan[@"goals"] isEqual:PHProbeFixedFaganGoals()],
                @"Editing exact length and group count changes only the manual draft, leaving the source leader plan immutable");
            orbAction = nil; orbValue = nil;
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsGoalSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbController.presentedViewController == editor && [orbAction isEqual:@"orbsGoals"] &&
                [orbValue[@"mode"] isEqual:@"manual"] && [orbValue[@"goals"] isEqual:draft] &&
                [((UILabel *)PHProbeFind(editor.view,@"padcheaper.orbsGoalNotice")).text containsString:@"尚未確認儲存"] &&
                [PHProbeJSON(@"config.json") isEqual:beforeFixedGoals],
                @"An unacknowledged exact-goal save retains the draft and sheet without changing the real config file");
            length = (UIStepper *)PHProbeFind(editor.view,@"padcheaper.orbsGoallength1");
            UIScrollView *scroll = PHProbeScrollParent(length);
            [editor.view layoutIfNeeded];
            if (scroll) [scroll scrollRectToVisible:[length convertRect:length.bounds toView:scroll] animated:NO];
            PHProbeRender(self.window,orbWindow,@"orbs-fixed-exact-draft");
            fixedSavedGoals = [orbValue[@"goals"] copy];
            [orbController setValue:goalStorageSnapshot forKey:@"snapshot"];
            [orbController setValue:goalStorageAction forKey:@"action"];
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsGoalSave") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"fixed-leader-exact-save-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            NSDictionary *disk = PHProbeJSON(@"config.json"), *live = goalStorageSnapshot()[@"orbState"];
            PHProbeCheck([disk[@"orbs"][@"mode"] isEqual:@"manual"] && [disk[@"orbs"][@"goals"] isEqual:fixedSavedGoals] &&
                [live[@"goalMode"] isEqual:@"manual"] && [live[@"goals"] isEqual:fixedSavedGoals] &&
                [disk[@"orbs"][@"recovery"] isEqual:beforeFixedGoals[@"orbs"][@"recovery"]],
                @"Exact length and group count reach the actual config file before the editor closes, preserving the recovery policy");
            [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow,@"padcheaper.orbsGoalEdit") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"fixed-leader-exact-reopened", ^BOOL { return PHProbePresented(orbController, @"padcheaper.orbsGoalEditor", NO); }, ^{
            UIViewController *editor = orbController.presentedViewController; [editor loadViewIfNeeded];
            PHProbeCheck([[editor valueForKey:@"draft"] isEqual:fixedSavedGoals],
                @"Reopening the stored manual profile preserves exact semantics and the edited group count");
            UIStepper *length = (UIStepper *)PHProbeFind(editor.view,@"padcheaper.orbsGoallength1");
            length.value = 5; [length sendActionsForControlEvents:UIControlEventValueChanged];
            [(UIButton *)PHProbeFind(editor.view,@"padcheaper.orbsGoalCancel") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }),
        PHProbeStep(@"multiplayer-leader-goal-editor-dismissed", ^BOOL { return PHProbeClosed(orbController, self.window); }, ^{
            PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"goals"] isEqual:fixedSavedGoals],
                @"Cancelling an exact-length edit leaves the previously committed manual goals intact");
            goalStorageAction(@"orbsGoals",@{@"mode":beforeFixedGoals[@"orbs"][@"mode"],@"goals":beforeFixedGoals[@"orbs"][@"goals"]});
            PHProbeCheck([PHProbeJSON(@"config.json")[@"orbs"][@"goals"] isEqual:beforeFixedGoals[@"orbs"][@"goals"]] &&
                [PHProbeJSON(@"config.json")[@"orbs"][@"mode"] isEqual:beforeFixedGoals[@"orbs"][@"mode"]],
                @"The exact-goal storage probe restores the prior mode and goals before the remaining GUI cases");
            [orbController setValue:[^{ return orbFixture; } copy] forKey:@"snapshot"];
            [orbController setValue:[^(NSString *action, id value) { orbAction = action; orbValue = value; } copy] forKey:@"action"];
            NSMutableDictionary *temporaryLeader = [baseOrbFixture[@"orbState"] mutableCopy];
            temporaryLeader[@"goalMode"] = @"manual"; temporaryLeader[@"path"] = @[];
            temporaryLeader[@"goalPlan"] = @{@"available":@YES, @"goals":savedGoals,
                @"warning":@"隊長／助人正在暫時變身；保留指定盤面目標，這些目標不代表目前隊長的倍率或減傷已發動。"};
            orbFixture = @{@"orbState":temporaryLeader}; [orbController refresh];
            UILabel *temporaryWarning = (UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsGoalDescription");
            PHProbeCheck([temporaryWarning.text containsString:@"暫時變身"] && [temporaryWarning.text containsString:@"減傷"],
                @"Manual goals display the temporary leader warning instead of hiding all non-leader-mode warnings");
            PHProbeExpandOrbSection(orbWindow, @"board");
            [orbController.view layoutIfNeeded];
            UIScrollView *warningScroll = PHProbeScrollParent(temporaryWarning);
            [warningScroll scrollRectToVisible:[temporaryWarning convertRect:temporaryWarning.bounds toView:warningScroll] animated:NO];
            [orbController.view layoutIfNeeded];
            PHProbeRender(self.window, orbWindow, @"orbs-temporary-leader");
            NSMutableDictionary *unsupportedLeader = [baseOrbFixture[@"orbState"] mutableCopy];
            unsupportedLeader[@"phase"] = @"blocked"; unsupportedLeader[@"goalMode"] = @"leaders";
            unsupportedLeader[@"canExecute"] = @NO; unsupportedLeader[@"path"] = @[];
            unsupportedLeader[@"goalPlan"] = @{@"available":@NO, @"goals":@[], @"leaders":@[@"隊長 #3230"],
                @"message":@"請改用指定形狀。", @"warning":@"僅規劃盤面條件。",
                @"unsupported":@[@"尚未支援的盤面規則（技能類型 119）"]};
            orbFixture = @{@"orbState":unsupportedLeader}; orbAction = nil; [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(orbAction == nil && ![(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") isEnabled] &&
                [((UILabel *)PHProbeFind(orbWindow, @"padcheaper.orbsGoalDescription")).text containsString:@"技能類型 119"],
                @"Unsupported leader rules show their specific reason and cannot dispatch input");
            orbFixture = baseOrbFixture; [orbController refresh];
            [(UIButton *)PHProbeFind(orbWindow, @"padcheaper.orbsExecute") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck([orbAction isEqual:@"orbsExecute"] && [orbValue isEqual:@19] &&
                [overlay.rootViewController valueForKey:@"orbWindow"] == nil && self.window.isKeyWindow,
                @"Execute passes the displayed preview generation and returns to game");
            PHProbeCheck(![[overlay.rootViewController valueForKey:@"shortcutsCollapsed"] boolValue] &&
                [goalStorageSnapshot()[@"orbState"][@"onceReadiness"][@"readinessMonitoring"] boolValue],
                @"Returning to expanded shortcuts keeps their readiness observer active");
            if (PHProbeLegacy()) PHProbeLegacyOverlay = overlay;
            PHProbePlanStorage(overlay);
            PHProbeFixedPlanStorage(overlay);
            // Closing during background document preparation must restore the
            // guest without waiting for WebKit or saving a placeholder library.
            NSDictionary *beforeLoadingClose = PHProbeJSON(@"formations.json");
            [overlay.rootViewController openFormation];
            UIWindow *loadingWindow = [overlay.rootViewController valueForKey:@"formationWindow"];
            WKWebView *closingWeb = (WKWebView *)PHProbeFind(loadingWindow, @"padcheaper.formationWeb");
            [loadingWindow layoutIfNeeded];
            UIView *loadingCover = PHProbeFind(loadingWindow, @"padcheaper.formationLoading");
            UIButton *loadingClose = (UIButton *)PHProbeFind(loadingWindow, @"padcheaper.formationLoadingClose");
            UILabel *loadingTitle = (UILabel *)PHProbeFind(loadingWindow, @"padcheaper.formationLoadingTitle");
            PHProbeCheck(loadingTitle && [loadingTitle.text isEqual:@"隊伍編輯器"] &&
                [loadingTitle sizeThatFits:CGSizeMake(CGFLOAT_MAX, CGFLOAT_MAX)].width <= CGRectGetWidth(loadingTitle.bounds) + 1e-6,
                @"The native loading column displays its full title without truncation");
            CGPoint closePoint = [loadingClose convertPoint:CGPointMake(CGRectGetMidX(loadingClose.bounds), CGRectGetMidY(loadingClose.bounds)) toView:loadingWindow];
            UIView *closeHit = [loadingWindow hitTest:closePoint withEvent:nil];
            PHProbeCheck(loadingCover && !loadingCover.hidden && !closingWeb.userInteractionEnabled &&
                CGRectGetHeight(loadingClose.bounds) >= 44 && CGRectGetWidth(loadingClose.bounds) >= 44 &&
                (closeHit == loadingClose || [closeHit isDescendantOfView:loadingClose]),
                @"The formation window immediately presents native loading feedback and a reachable Close button");
            // Capture synchronously without flushing WebKit's pending load.
            UIGraphicsImageRenderer *loadingRenderer = [[UIGraphicsImageRenderer alloc] initWithBounds:loadingWindow.bounds];
            UIImage *loadingImage = [loadingRenderer imageWithActions:^(UIGraphicsImageRendererContext *context) {
                [loadingCover.layer renderInContext:context.CGContext];
            }];
            [UIImagePNGRepresentation(loadingImage) writeToFile:[NSHomeDirectory() stringByAppendingPathComponent:
                [NSString stringWithFormat:@"Documents/%@-formation-loading.png", PHProbePrefix()]] atomically:YES];
            [loadingClose sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(![overlay.rootViewController valueForKey:@"formationWindow"] && self.window.isKeyWindow &&
                closingWeb.navigationDelegate == nil && [PHProbeJSON(@"formations.json") isEqual:beforeLoadingClose],
                @"Closing before ready detaches WebKit, restores guest focus and leaves the saved library intact");
            // Exercise the real orb -> formation window transition with a
            // partial capture before the editor's asynchronous ready handshake.
            [overlay.rootViewController openOrbs];
            PHOrbController *comparisonController = [overlay.rootViewController valueForKey:@"orbController"];
            UIWindow *comparisonWindow = [overlay.rootViewController valueForKey:@"orbWindow"];
            [comparisonController loadViewIfNeeded];
            NSMutableDictionary *comparisonState = [@{@"dungeonReport":@{@"available":@YES}} mutableCopy];
            NSDictionary *partialCapture = @{@"schema":@1,@"kind":@"PADCheaper-dungeon-report",@"target":@(PHTargetID),
                @"dungeon":@12,@"floor":@3,@"totalFloors":@2,@"allDefinitionsCaptured":@NO,@"observations":@[],
                @"floorDefinitions":@[@{@"wave":@0,@"rawCaptureComplete":@NO},@{@"wave":@1,@"rawCaptureComplete":@NO}]};
            [comparisonController setValue:[^NSDictionary *{ return @{@"orbState":comparisonState}; } copy] forKey:@"snapshot"];
            [comparisonController setValue:[^(NSString *action,id value) {
                if ([action isEqual:@"orbsDungeonCompare"]) comparisonState[@"dungeonComparisonResult"] = @{@"requestID":value,@"ok":@YES,@"report":partialCapture};
                if ([action isEqual:@"orbsDungeonComparisonTaken"]) [comparisonState removeObjectForKey:@"dungeonComparisonResult"];
            } copy] forKey:@"action"];
            [comparisonController refresh];
            [(UIButton *)PHProbeFind(comparisonWindow,@"padcheaper.orbsDungeonCompare") sendActionsForControlEvents:UIControlEventTouchUpInside];
            UIWindow *formationWindow = [overlay.rootViewController valueForKey:@"formationWindow"];
            self.formationWeb = (WKWebView *)PHProbeFind(formationWindow, @"padcheaper.formationWeb");
            PHProbeCheck(formationWindow.isKeyWindow && self.formationWeb != nil && [overlay.rootViewController valueForKey:@"orbWindow"] == nil,
                @"Dungeon comparison opens the keyboard-capable formation window and closes its originating orb panel");
            // Inject a document failure before the async decoder can complete,
            // then retry. The old decode/navigation callbacks are now stale.
            id<WKNavigationDelegate> loadingDelegate = self.formationWeb.navigationDelegate;
            WKWebView *failedWeb = self.formationWeb;
            [loadingDelegate webView:failedWeb didFailProvisionalNavigation:nil withError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCannotLoadFromNetwork userInfo:nil]];
            UIButton *retry = (UIButton *)PHProbeFind(formationWindow, @"padcheaper.formationLoadingRetry");
            PHProbeCheck(retry && !retry.hidden && !failedWeb.userInteractionEnabled,
                @"A failed initial document offers an explicit retry while retaining the native Close button");
            PHProbeRender(self.window, formationWindow, @"formation-loading-failure");
            [retry sendActionsForControlEvents:UIControlEventTouchUpInside];
            self.formationWeb = (WKWebView *)PHProbeFind(formationWindow, @"padcheaper.formationWeb");
            [loadingDelegate webViewWebContentProcessDidTerminate:failedWeb];
            [loadingDelegate webView:self.formationWeb didFailProvisionalNavigation:nil withError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorCancelled userInfo:nil]];
            PHProbeCheck(self.formationWeb != failedWeb && failedWeb.navigationDelegate == nil && retry.hidden,
                @"Retry replaces the document and ignores stale process failures and cancelled navigation");
            [self checkFormation];
        }),
    ];
    dispatch_async(dispatch_get_main_queue(), ^{
        PHProbeRunSteps(steps, 0, NSProcessInfo.processInfo.systemUptime + 10, self.window, orbWindow);
    });
}

- (void)checkFormation {
    self.formationAttempts++;
    if (!self.formationWeb) { [self finishPortrait]; return; }
    [self.formationWeb evaluateJavaScript:@"Boolean(window.PHFormationUI && window.PHFormationUI.initialized && window.PHFormationUI.presented)" completionHandler:^(id result, NSError *error) {
        UIView *cover = PHProbeFind(self.formationWeb.superview, @"padcheaper.formationLoading");
        if (error || ![result boolValue] || !cover.hidden) {
            if (self.formationAttempts < 60) [self performSelector:@selector(checkFormation) withObject:nil afterDelay:0.5];
            else { PHProbeCheck(NO, @"Offline formation editor did not finish its native bridge handshake"); [self finishPortrait]; }
            return;
        }
        PHProbeCheck(self.formationWeb.userInteractionEnabled && !self.formationWeb.accessibilityElementsHidden,
            @"A rendered acknowledgement removes the native cover and enables editor interaction");
        if (!self.formationRecoveryChecked) {
            self.formationRecoveryChecked = YES;
            UIView *container = self.formationWeb.superview;
            [self.formationWeb.navigationDelegate webViewWebContentProcessDidTerminate:self.formationWeb];
            UILabel *status = (UILabel *)PHProbeFind(container, @"padcheaper.formationLoadingStatus");
            PHProbeCheck(!cover.hidden && [status.text containsString:@"未儲存"] && !self.formationWeb.userInteractionEnabled,
                @"Content-process termination explains draft recovery and never silently reloads");
            [(UIButton *)PHProbeFind(container, @"padcheaper.formationLoadingRetry") sendActionsForControlEvents:UIControlEventTouchUpInside];
            self.formationWeb = (WKWebView *)PHProbeFind(container, @"padcheaper.formationWeb");
            self.formationAttempts = 0;
            [self performSelector:@selector(checkFormation) withObject:nil afterDelay:0.1];
            return;
        }
        NSString *script = @"(()=>{const m=PHFormation.createModel(PH_CATALOG);let t=m.empty();"
            "const d=PHFormationUI.getDungeonComparison(),direct=!!d&&d.floors.length===2&&!document.getElementById('panel-dungeon').hidden;"
            "document.getElementById('calc-dungeon-clear').click();document.getElementById('tab-formation').click();"
            "PHFormationUI.importDungeonGuides({schema:1,kind:'PADCheaper-dungeon-guides',guides:[{dungeon:12,subDungeon:3,totalFloors:2,"
            "title:'GUI 自訂攻略',checkedAt:'2026-11-01',floors:[{number:2,text:'第二層留技'}]}]});document.getElementById('calc-guide-save').click();"
            "t.title='隊伍 A';"
            "const ids=[[14238,14132,153],[14246,13334,142],[14240,8484,111],[14244,13711,142],[14234,13535,142],[14234,12460,142]];"
            "ids.forEach(([b,a,s],i)=>{t=m.selectCard(t,i,'body',b);t=m.selectCard(t,i,'assist',a);t.slots[i].body.superAwakening=s;});"
            "PHFormationUI.receive({team:t});document.getElementById('save').click();"
            "return {direct,bodies:document.querySelectorAll('#body-grid .card').length,assists:document.querySelectorAll('#assist-grid .card').length,"
            "name:document.getElementById('selected-name').textContent,applyDisabled:document.getElementById('apply-all').disabled,"
            "calculation:PHFormationUI.getTeamCalculation().mode,offlineIcons:document.querySelectorAll('#calc-awakenings .awakening-icon').length,"
            "embeddedIcons:getComputedStyle(document.querySelector('#calc-awakenings .awakening-icon')).backgroundImage.includes('data:image/png;base64,'),"
            "survival:PHFormationUI.getTeamCalculation().survivalAuthorized,"
            "fits:document.documentElement.scrollWidth<=innerWidth};})()";
        [self.formationWeb evaluateJavaScript:script completionHandler:^(id value, NSError *failure) {
            PHProbeCheck([value[@"direct"] boolValue],@"Native comparison handoff survives editor initialization and opens the imported partial capture");
            PHProbeCheck(!failure && [value[@"bodies"] isEqual:@6] && [value[@"assists"] isEqual:@6], @"editor renders all six bodies and all six weapons");
            PHProbeCheck([value[@"name"] containsString:@"14238 猫猫"] && [value[@"fits"] boolValue], @"portrait editor uses the correct encyclopedia identity and fits the viewport");
            PHProbeCheck([value[@"applyDisabled"] boolValue], @"formation apply remains disabled for an unmatched target");
            PHProbeCheck([value[@"calculation"] isEqual:@"solo-offline"] && [value[@"offlineIcons"] integerValue] > 0 &&
                [value[@"embeddedIcons"] boolValue] && [value[@"survival"] isEqual:@NO],
                @"Offline team calculation and embedded awakening icons work in WKWebView without survival authorization");
            [self performSelector:@selector(verifyFormation) withObject:nil afterDelay:0.5];
        }];
    }];
}

- (void)verifyFormation {
    NSData *guideData = [NSData dataWithContentsOfFile:[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/PADHelper/dungeon-guides.json"]];
    NSDictionary *guideLibrary = guideData ? [NSJSONSerialization JSONObjectWithData:guideData options:0 error:NULL] : nil;
    PHProbeCheck([guideLibrary[@"kind"] isEqual:@"PADCheaper-dungeon-guides"] && [guideLibrary[@"guides"] count] == 2,
        @"Imported guides reach their separate atomic JSON file without modifying the formation configuration");
    NSDictionary *team = PHProbeJSON(@"formation.json");
    PHProbeCheck([team[@"slots"] count] == 6 && [team[@"slots"][0][@"body"][@"id"] isEqual:@14238] &&
        [team[@"slots"][5][@"assist"][@"skill"] isEqual:@1], @"formation save reaches the native validator and persists all six drafts");
    NSString *script = @"document.getElementById('tab-calculator').click();"
        "const icons=[...document.querySelectorAll('#calc-awakenings .awakening-icon')];"
        "const urls=[...new Set(icons.map(e=>getComputedStyle(e).backgroundImage))];"
        "const images=await Promise.all(urls.map(async css=>{const image=new Image();"
        "image.src=css.slice(4,-1).replaceAll(String.fromCharCode(34),'');await image.decode();"
        "return {width:image.naturalWidth,height:image.naturalHeight};}));"
        "document.getElementById('calc-awakening-title').scrollIntoView({block:'start'});"
        "await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));"
        "return {visible:!document.getElementById('panel-calculator').hidden,icons:icons.length,images,"
        "sized:icons.every(e=>e.getBoundingClientRect().width>=20&&e.getBoundingClientRect().height>=20)};";
    [self.formationWeb callAsyncJavaScript:script arguments:@{} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id result, NSError *failure) {
        PHProbeCheck(!failure && [result[@"visible"] boolValue] && [result[@"icons"] integerValue] > 0 && [result[@"sized"] boolValue],
            [NSString stringWithFormat:@"Calculator tab must be visible with sized awakening icons before capture: %@ %@", result, failure]);
        PHProbeCheck(!failure && [result[@"images"] count] == 1 && [result[@"images"][0][@"width"] isEqual:@96] &&
            [result[@"images"][0][@"height"] isEqual:@4928],
            @"Embedded awakening sprite must decode at its original dimensions before visual capture");
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            [self.formationWeb takeSnapshotWithConfiguration:nil completionHandler:^(UIImage *snapshot, NSError *error) {
                PHProbeCheck(snapshot != nil && !error, @"formation portrait snapshot must render");
                PHProbeCheck(PHProbeHasAwakeningArtwork(snapshot), @"Awakening overview must paint colored sprite artwork, not only counts or CSS URLs");
                NSString *prefix = PHProbePrefix();
                NSString *path = [NSHomeDirectory() stringByAppendingPathComponent:[NSString stringWithFormat:@"Documents/%@-formation-portrait.png", prefix]];
                [UIImagePNGRepresentation(snapshot) writeToFile:path atomically:YES];
                [self exerciseFailedFormationSave];
            }];
        });
    }];
}

- (void)exerciseFailedFormationSave {
    NSFileManager *files = NSFileManager.defaultManager;
    NSString *folder = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/PADHelper"];
    NSString *path = [folder stringByAppendingPathComponent:@"config.json"];
    NSString *backup = [folder stringByAppendingPathComponent:@"config.probe-backup.json"];
    BOOL moved = [files moveItemAtPath:path toPath:backup error:NULL];
    BOOL blocked = moved && [files createDirectoryAtPath:path withIntermediateDirectories:NO attributes:nil error:NULL];
    PHProbeCheck(blocked, @"Save-failure fixture must block the canonical team/config commit file");
    if (!blocked) {
        if (moved) [files moveItemAtPath:backup toPath:path error:NULL];
        [self exerciseLibrary]; return;
    }
    NSString *script = @"document.getElementById('tab-formation').click();"
        "document.getElementById('team-title').value='尚未落盤的隊伍';"
        "document.getElementById('close').click();const receipt=await PHFormationUI.whenSaved();"
        "return {ok:receipt.ok,save:PHFormationUI.getSaveState(),title:PHFormationUI.getTeam().title,"
        "label:document.getElementById('save-status').textContent};";
    [self.formationWeb callAsyncJavaScript:script arguments:@{} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id value, NSError *failure) {
        PHProbeCheck(!failure && [value[@"ok"] isEqual:@NO] && [value[@"save"][@"dirty"] boolValue] &&
            [value[@"title"] isEqual:@"尚未落盤的隊伍"] && [value[@"label"] containsString:@"未完成"],
            @"A real failed disk write must retain the draft and never acknowledge it as saved");
        PHProbeCheck(!self.window.isKeyWindow && self.formationWeb.window.isKeyWindow,
            @"Save-and-close must keep the editor open after a failed write");
        NSDictionary *status = PHProbeJSON(@"status.json");
        PHProbeCheck([status[@"formationDraft"][@"title"] isEqual:@"隊伍 A"] &&
            [status[@"battleState"][@"automaticTeamTitle"] isEqual:@"隊伍 A"],
            @"Failed saves must not publish a new automatic entry team");
        BOOL repaired = [files removeItemAtPath:path error:NULL] && [files moveItemAtPath:backup toPath:path error:NULL];
        PHProbeCheck(repaired, @"Save-failure fixture must restore the original library");
        NSString *retry = @"document.getElementById('team-title').value='隊伍 A';document.getElementById('save').click();"
            "return await PHFormationUI.whenSaved();";
        [self.formationWeb callAsyncJavaScript:retry arguments:@{} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id receipt, NSError *retryError) {
            PHProbeCheck(!retryError && [receipt[@"ok"] isEqual:@YES], @"Retry must acknowledge the successful canonical write");
            [self exerciseLibrary];
        }];
    }];
}

- (void)exerciseLibrary {
    NSString *script = @"const $=id=>document.getElementById(id),ui=PHFormationUI;"
        "const original=ui.getLibrary().selected;"
        "$('team-title').value='未儲存的副本';$('team-copy').click();await ui.whenSaved();const copy=ui.getLibrary().selected;"
        "const independent=copy!==original&&ui.getLibrary().teams[0].team.title==='隊伍 A';"
        "$('team-title').value='隊伍 B';$('skill').value='1';$('skill').dispatchEvent(new Event('change'));$('save').click();await ui.whenSaved();"
        "$('team-new').click();await ui.whenSaved();const empty=ui.getLibrary().teams.length===3&&ui.getTeam().slots.every(s=>!s.body.id);"
        "$('team-delete').click();const confirm=!$('delete-confirm').hidden;$('delete-cancel').click();"
        "const cancelled=ui.getLibrary().teams.length===3&&$('delete-confirm').hidden;"
        "$('team-delete').click();$('delete-yes').click();await ui.whenSaved();const deleted=ui.getLibrary().teams.length===2;"
        "$('team-choice').value=original;$('team-choice').dispatchEvent(new Event('change'));await ui.whenSaved();"
        "const originalSaved=ui.getTeam().title==='隊伍 A'&&ui.getTeam().slots[0].body.skill===0;"
        "$('team-choice').value=copy;$('team-choice').dispatchEvent(new Event('change'));await ui.whenSaved();"
        "const copySaved=ui.getTeam().title==='隊伍 B'&&ui.getTeam().slots[0].body.skill===1;"
        "return {independent,empty,confirm,cancelled,deleted,originalSaved,copySaved,error:$('error').textContent};";
    [self.formationWeb callAsyncJavaScript:script arguments:@{} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id value, NSError *error) {
        PHProbeCheck(!error && [value[@"error"] length] == 0, @"Library management completes through the native bridge");
        for (NSString *key in @[@"independent", @"empty", @"confirm", @"cancelled", @"deleted", @"originalSaved", @"copySaved"])
            PHProbeCheck([value[key] boolValue], [@"Formation library operation failed: " stringByAppendingString:key]);
        [self performSelector:@selector(verifyLibrary) withObject:nil afterDelay:0.5];
    }];
}

- (void)verifyLibrary {
    NSDictionary *library = PHProbeJSON(@"formations.json"), *team = PHProbeJSON(@"formation.json");
    PHProbeCheck([library[@"teams"] count] == 2 && [team[@"title"] isEqual:@"隊伍 B"] &&
        [team[@"slots"][0][@"body"][@"skill"] isEqual:@1] &&
        [library[@"teams"][0][@"team"][@"title"] isEqual:@"隊伍 A"], @"Native library saves retain both independent teams and the selected backup");
    NSString *script = @"(()=>{document.querySelector('#body-grid .card').click();window.PHProbeInitialScale=visualViewport.scale;document.getElementById('search').focus();"
        "return [...document.querySelectorAll('input,select')].every(e=>parseFloat(getComputedStyle(e).fontSize)>=16);})()";
    [self.formationWeb evaluateJavaScript:script completionHandler:^(id value, NSError *error) {
        PHProbeCheck(!error && [value boolValue], @"All editor input and select fonts prevent iOS focus zoom");
        [self performSelector:@selector(verifyFocusedEditor) withObject:nil afterDelay:0.8];
    }];
}

- (void)verifyFocusedEditor {
    // WKWebView's client rects already include its native keyboard pan and
    // correspond to the snapshot's visible origin. Adding offsetTop again
    // falsely rejects the visible header and accepts content below the keyboard.
    // A fixed delay can land between the native keyboard pan and the editor's
    // next animation frame. Observe stable, visible geometry without changing
    // focus, scroll or styles; a persistent clipped control still times out.
    // CI257 delivered only three RAF callbacks in 3 s, with the final valid
    // geometry arriving at 3015 ms. Allow slow simulator scheduling while
    // retaining three identical frames spanning 200 ms and every hit test.
    NSString *script = @"return await new Promise(resolve=>{const started=performance.now();let previous='',stableSince=0,stableFrames=0,frames=0,last={},done=false,raf;const samples=[];"
        "const finish=settled=>{if(done)return;done=true;clearTimeout(timer);cancelAnimationFrame(raf);resolve({...last,settled,frames,elapsedMS:performance.now()-started,samples});};"
        "const timer=setTimeout(()=>finish(false),10000);const measure=()=>{if(done)return;const vv=visualViewport;const ids=['editor-done','kind-body','kind-assist','previous-slot','next-slot','search'];"
        "const controls=ids.map(id=>{const el=document.getElementById(id),r=el.getBoundingClientRect();"
        "const hit=document.elementFromPoint(r.left+r.width/2,r.top+r.height/2);return {id,top:r.top,bottom:r.bottom,hit:el.contains(hit)};});"
        "last={focused:document.activeElement.id==='search',scale:vv.scale,initial:PHProbeInitialScale,"
        "fits:document.documentElement.scrollWidth<=innerWidth,top:vv.offsetTop,height:vv.height,scroll:scrollY,controls,"
        "controlsVisible:controls.every(r=>r.top>=-1&&r.bottom<=vv.height+1&&r.hit)};frames++;"
        "const now=performance.now(),signature=JSON.stringify(last);"
        "if(signature!==previous){previous=signature;stableSince=now;stableFrames=0;if(samples.length<16)samples.push({...last,elapsedMS:now-started});}"
        "stableFrames++;if(last.focused&&last.fits&&last.controlsVisible&&Math.abs(last.scale-last.initial)<.01&&stableFrames>=3&&now-stableSince>=200){finish(true);return;}"
        "raf=requestAnimationFrame(measure);};raf=requestAnimationFrame(measure);});";
    [self.formationWeb callAsyncJavaScript:script arguments:@{} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id value, NSError *error) {
        PHProbeFocusedEditor = [value isKindOfClass:NSDictionary.class] ? value : @{};
        PHProbeCheck(!error && [value[@"focused"] boolValue] && [value[@"fits"] boolValue] &&
            fabs([value[@"scale"] doubleValue] - [value[@"initial"] doubleValue]) < 0.01 &&
            fabs(self.formationWeb.scrollView.zoomScale - 1.0) < 0.01, @"Focused editor input keeps its viewport and native scroll zoom stable");
        PHProbeCheck([value[@"settled"] boolValue] && [value[@"controlsVisible"] boolValue],
            [NSString stringWithFormat:@"Focused input must leave editor navigation and search visible: %@", value]);
        [self.formationWeb takeSnapshotWithConfiguration:nil completionHandler:^(UIImage *snapshot, NSError *failure) {
            PHProbeCheck(snapshot != nil && !failure, @"Focused editor snapshot must render");
            NSString *prefix = PHProbePrefix();
            [UIImagePNGRepresentation(snapshot) writeToFile:[NSHomeDirectory() stringByAppendingPathComponent:
                [NSString stringWithFormat:@"Documents/%@-formation-focused.png", prefix]] atomically:YES];
            NSString *close = @"document.activeElement.blur();document.getElementById('editor-done').click();"
                "document.getElementById('close').click();return await PHFormationUI.whenSaved();";
            [self.formationWeb callAsyncJavaScript:close arguments:@{} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id result, NSError *closeError) {
                PHProbeCheck(!closeError && [result[@"ok"] isEqual:@YES], @"Closing the editor waits for its saved receipt");
                [self performSelector:@selector(finishFormationClose) withObject:nil afterDelay:0.3];
            }];
        }];
    }];
}

- (void)checkRestartedFormation {
    self.formationAttempts++;
    if (!self.formationWeb) { PHProbeCheck(NO, @"Restarted editor must open"); PHProbeReport(@"done"); return; }
    NSString *script = @"window.PHFormationUI&&PHFormationUI.initialized&&PHFormationUI.presented?{library:PHFormationUI.getLibrary(),guides:PHFormationUI.getDungeonGuides()}:null";
    [self.formationWeb evaluateJavaScript:script completionHandler:^(id value, NSError *error) {
        if (error || ![value isKindOfClass:NSDictionary.class] || !PHProbeFind(self.formationWeb.superview, @"padcheaper.formationLoading").hidden) {
            if (self.formationAttempts < 60) [self performSelector:@selector(checkRestartedFormation) withObject:nil afterDelay:0.5];
            else { PHProbeCheck(NO, @"Restarted editor bridge did not initialize"); PHProbeReport(@"done"); }
            return;
        }
        PHProbeCheck([value[@"library"] isEqual:PHProbeRestartLibrary], @"Process restart reloads every saved team and the selected draft through the bridge");
        NSArray *guides = value[@"guides"][@"guides"];
        PHProbeCheck(guides.count == 2 && [guides.lastObject[@"title"] isEqual:@"GUI 自訂攻略"],
            @"Process restart reloads externally imported guide data without rebuilding the dylib");
        [self.formationWeb takeSnapshotWithConfiguration:nil completionHandler:^(UIImage *snapshot, NSError *failure) {
            PHProbeCheck(snapshot != nil && !failure, @"Restarted library snapshot must render");
            NSString *prefix = PHProbePrefix();
            [UIImagePNGRepresentation(snapshot) writeToFile:[NSHomeDirectory() stringByAppendingPathComponent:
                [NSString stringWithFormat:@"Documents/%@-formation-restart.png", prefix]] atomically:YES];
            NSString *close = @"document.getElementById('close').click();return await PHFormationUI.whenSaved();";
            [self.formationWeb callAsyncJavaScript:close arguments:@{} inFrame:nil inContentWorld:WKContentWorld.pageWorld completionHandler:^(id result, NSError *closeError) {
                PHProbeCheck(!closeError && [result[@"ok"] isEqual:@YES], @"Restarted editor waits for save confirmation");
                [self performSelector:@selector(finishRestartedFormationClose) withObject:nil afterDelay:0.3];
            }];
        }];
    }];
}

- (void)finishFormationClose {
    self.formationWeb = nil;
    PHProbeCheck(self.window.isKeyWindow, @"Closing formation restores the scene or legacy guest key window");
    UIWindow *overlay = PHProbeOverlay(self.window.windowScene);
    PHOverlayAction action = [overlay.rootViewController valueForKey:@"action"];
    PHOverlaySnapshot snapshot = [overlay.rootViewController valueForKey:@"snapshot"];
    action(@"orbsIgnoreSkillCooldown", @YES);
    PHProbeCheck([snapshot()[@"orbState"][@"ignoreSkillCooldown"] isEqual:@YES],
        @"Leave solo cooldown debugging enabled before terminating the first launch");
    [self finishPortrait];
}

- (void)finishRestartedFormationClose {
    self.formationWeb = nil;
    PHProbeCheck(self.window.isKeyWindow, @"Restarted editor restores guest focus when closed");
    PHProbeReport(@"done");
}

- (void)finishPortrait {
    if (PHProbeLegacy()) {
        UIWindow *overlay = PHProbeOverlay(self.window.windowScene);
        UIButton *retry = (UIButton *)PHProbeFind(overlay, @"padcheaper.retry");
        [retry sendActionsForControlEvents:UIControlEventTouchUpInside];
        PHProbeCheck(self.window.isKeyWindow, @"Retry must leave the legacy guest window key");
        PHProbeCheck([PHProbeJSON(@"status.json")[@"activeMask"] isEqual:@0], @"Retry cannot bypass the target gate");
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 4 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ PHProbeReport(@"done"); });
    } else [self performSelector:@selector(verifyLandscape) withObject:nil afterDelay:8];
}

- (void)verifyLandscape {
    self.landscapeAttempts++;
    UIWindowScene *scene = self.window.windowScene;
    NSMutableArray *windows = [NSMutableArray array];
    BOOL transitioning = NO;
    for (UIWindow *window in scene.windows) {
        UIViewController *root = window.rootViewController;
        BOOL transition = root.transitionCoordinator != nil || root.presentedViewController != nil;
        transitioning |= !window.hidden && transition;
        [windows addObject:@{@"class":NSStringFromClass(window.class), @"hidden":@(window.hidden),
            @"key":@(window.isKeyWindow), @"bounds":NSStringFromCGRect(window.bounds),
            @"controller":root ? NSStringFromClass(root.class) : @"nil",
            @"orientations":@(root.supportedInterfaceOrientations), @"transition":@(transition)}];
        if (!window.hidden) [root setNeedsUpdateOfSupportedInterfaceOrientations];
    }
    [PHProbeGeometry addObject:@{@"attempt":@(self.landscapeAttempts), @"appState":@(UIApplication.sharedApplication.applicationState),
        @"sceneState":@(scene.activationState), @"windows":windows}];
    if (CGRectGetWidth(self.window.bounds) <= CGRectGetHeight(self.window.bounds) &&
        UIApplication.sharedApplication.applicationState == UIApplicationStateActive &&
        scene.activationState == UISceneActivationStateForegroundActive && !transitioning) {
        [scene requestGeometryUpdateWithPreferences:
         [[UIWindowSceneGeometryPreferencesIOS alloc] initWithInterfaceOrientations:UIInterfaceOrientationMaskLandscapeLeft]
                                        errorHandler:^(NSError *error) {
            self.landscapeError = error.localizedDescription;
            [PHProbeGeometry addObject:@{@"error":error.description}];
        }];
    }
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        UIWindow *overlay = PHProbeOverlay(self.window.windowScene);
        // The dungeon comparison transition closes its originating orb panel.
        // Reopen through the actual PC controls before checking expanded layout.
        PHProbeOpenPanel(overlay);
        UIView *panel = PHProbeFind(overlay, @"padcheaper.panel");
        [overlay layoutIfNeeded];
        if (CGRectGetWidth(overlay.bounds) <= CGRectGetHeight(overlay.bounds) && self.landscapeAttempts < 8) {
            // Geometry requests can be transiently rejected during scene/SDK
            // transitions. Retry finitely; keep the actual layout assertions.
            [self verifyLandscape];
            return;
        }
        PHProbeCheck(CGRectGetWidth(self.window.bounds) > CGRectGetHeight(self.window.bounds),
                     [@"Guest landscape geometry did not settle: " stringByAppendingString:self.landscapeError ?: @"no reported error"]);
        PHProbeCheck(CGRectGetWidth(overlay.bounds) > CGRectGetHeight(overlay.bounds), @"Overlay must rotate with the guest scene");
        PHProbeCheck(panel != nil && !panel.hidden && CGRectContainsRect(overlay.bounds, panel.frame), @"Landscape panel must remain on-screen");
        PHProbeCheck([overlay hitTest:CGPointMake(CGRectGetWidth(overlay.bounds) - 3, 3) withEvent:nil] == nil,
                     @"Touches outside the expanded panel must pass through");
        PHProbeRender(self.window, overlay, @"landscape");
        PHOverlaySnapshot originalSnapshot = [overlay.rootViewController valueForKey:@"snapshot"];
        PHOverlayAction originalAction = [overlay.rootViewController valueForKey:@"action"];
        NSNumber *originalExpanded = [overlay.rootViewController valueForKey:@"expanded"];
        NSNumber *originalCollapsed = [overlay.rootViewController valueForKey:@"shortcutsCollapsed"];
        NSMutableDictionary *floatingState = [originalSnapshot() mutableCopy];
        floatingState[@"orbState"] = @{@"phase":@"complete", @"message":@"轉珠完成", @"busy":@NO, @"canOnce":@YES, @"canStart":@YES};
        [overlay.rootViewController setValue:[^{ return floatingState; } copy] forKey:@"snapshot"];
        __block NSUInteger floatingActions = 0, observationStops = 0;
        [overlay.rootViewController setValue:[^(NSString *action, id value) {
            if ([action isEqual:@"orbsObserveStop"]) ++observationStops;
            else ++floatingActions;
        } copy] forKey:@"action"];
        [overlay.rootViewController setValue:@NO forKey:@"expanded"];
        [overlay.rootViewController setValue:@NO forKey:@"shortcutsCollapsed"];
        [overlay.rootViewController updateWithSnapshot:floatingState];
        // Window bounds can become landscape before UIKit finishes rotating
        // its view hierarchy and restores hit testing. CI201 reached that
        // intermediate state after a geometry timeout. Wait finitely for a
        // real enabled target, then retain every position/hit assertion below.
        // Never force interaction on or turn a persistent nil hit into a pass.
        __block NSUInteger interactionPolls = 0;
        NSArray *steps = @[PHProbeStep(@"landscape-interaction-settled", ^BOOL{
            [overlay layoutIfNeeded];
            UIViewController *root = overlay.rootViewController;
            UIView *bubble = PHProbeFind(overlay, @"padcheaper.bubble");
            CGPoint center = [bubble convertPoint:CGPointMake(CGRectGetMidX(bubble.bounds), CGRectGetMidY(bubble.bounds)) toView:overlay];
            UIView *hit = [overlay hitTest:center withEvent:nil];
            BOOL ready = bubble && !bubble.hidden && overlay.userInteractionEnabled && root.view.userInteractionEnabled &&
                !root.transitionCoordinator && !self.window.rootViewController.transitionCoordinator &&
                CGRectGetWidth(root.view.bounds) > CGRectGetHeight(root.view.bounds) &&
                (hit == bubble || [hit isDescendantOfView:bubble]);
            if (!interactionPolls || ready || interactionPolls % 10 == 0)
                [PHProbeGeometry addObject:@{@"interactionPoll":@(interactionPolls),@"ready":@(ready),
                    @"windowBounds":NSStringFromCGRect(overlay.bounds),@"rootBounds":NSStringFromCGRect(root.view.bounds),
                    @"windowInteraction":@(overlay.userInteractionEnabled),@"rootInteraction":@(root.view.userInteractionEnabled),
                    @"transition":@(root.transitionCoordinator != nil),
                    @"hit":hit.accessibilityIdentifier ?: NSStringFromClass(hit.class) ?: @"nil"}];
            ++interactionPolls;
            return ready;
        }, ^{
            PHProbeFloatingLayout(overlay);
            PHProbeRender(self.window, overlay, @"orb-shortcuts-landscape");
            UIButton *once = (UIButton *)PHProbeFind(overlay, @"padcheaper.orbsOnceShortcut");
            CGPoint oldCenter = [once convertPoint:CGPointMake(CGRectGetMidX(once.bounds), CGRectGetMidY(once.bounds)) toView:overlay];
            [(UIButton *)PHProbeFind(overlay, @"padcheaper.bubble") sendActionsForControlEvents:UIControlEventTouchUpInside];
            PHProbeCheck(observationStops == 1 && floatingActions == 0 && once.hidden && [overlay hitTest:oldCenter withEvent:nil] == nil &&
                !PHProbeFind(overlay, @"padcheaper.bubble").hidden && self.window.isKeyWindow,
                @"Landscape collapse passes through unused space and retains guest focus");
            PHProbeRender(self.window, overlay, @"orb-folded-landscape");
            [overlay.rootViewController setValue:originalSnapshot forKey:@"snapshot"];
            [overlay.rootViewController setValue:originalAction forKey:@"action"];
            [overlay.rootViewController setValue:originalExpanded forKey:@"expanded"];
            [overlay.rootViewController setValue:originalCollapsed forKey:@"shortcutsCollapsed"];
            [overlay.rootViewController updateWithSnapshot:originalSnapshot()];
            [overlay.rootViewController.view setNeedsLayout]; [overlay.rootViewController.view layoutIfNeeded];
            [overlay.rootViewController setValue:@NO forKey:@"expanded"];
            [overlay.rootViewController setValue:@NO forKey:@"shortcutsCollapsed"];
            [overlay.rootViewController updateWithSnapshot:floatingState];
            [(UIButton *)PHProbeFind(overlay,@"padcheaper.stageShortcut") sendActionsForControlEvents:UIControlEventTouchUpInside];
        }), PHProbeStep(@"stage-landscape-ready", ^BOOL {
            UIWindow *window=[overlay.rootViewController valueForKey:@"stageWindow"];
            return window && CGRectGetWidth(window.rootViewController.view.bounds)>CGRectGetHeight(window.rootViewController.view.bounds) &&
                CGRectGetWidth(PHProbeFind(window,@"padcheaper.orbsStageStart").bounds)>=44;
        }, ^{
            UIWindow *window=[overlay.rootViewController valueForKey:@"stageWindow"];
            PHStageController *controller=[overlay.rootViewController valueForKey:@"stageController"];
            [controller setValue:[^{ return @{@"orbState":@{@"canStartStage":@YES,@"canSetQuality":@YES,
                @"stagePreview":@{@"canStart":@YES,@"scope":@"Stage總清單 · ALL",@"message":@"可開始"}}}; } copy] forKey:@"snapshot"];
            [controller setValue:[^(NSString *action,id value) {} copy] forKey:@"action"];
            [controller refresh]; [window layoutIfNeeded];
            PHProbeStageTarget(window,PHProbeFind(window,@"padcheaper.orbsStageStart"));
            PHProbeStageTarget(window,PHProbeFind(window,@"padcheaper.stageClose"));
            PHProbeCheck(self.window.isKeyWindow,@"Landscape Stage panel leaves game focus intact");
            PHProbeRender(self.window,window,@"stage-panel-landscape");
            [(UIButton *)PHProbeFind(window,@"padcheaper.stageClose") sendActionsForControlEvents:UIControlEventTouchUpInside];
            [overlay.rootViewController setValue:originalExpanded forKey:@"expanded"];
            [overlay.rootViewController setValue:originalCollapsed forKey:@"shortcutsCollapsed"];
            [overlay.rootViewController updateWithSnapshot:originalSnapshot()];
            PHProbeReport(@"landscape");
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 6 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{ PHProbeReport(@"done"); });
        })];
        PHProbeRunSteps(steps, 0, NSProcessInfo.processInfo.systemUptime + 10, self.window, overlay);
    });
}
@end

@interface PHProbeAppDelegate : UIResponder <UIApplicationDelegate>
@end
@implementation PHProbeAppDelegate
- (UISceneConfiguration *)application:(UIApplication *)application configurationForConnectingSceneSession:(UISceneSession *)session
                             options:(UISceneConnectionOptions *)options {
    UISceneConfiguration *configuration = [[UISceneConfiguration alloc] initWithName:@"Default" sessionRole:session.role];
    configuration.delegateClass = PHProbeSceneDelegate.class;
    return configuration;
}
@end

@interface PHProbeLegacyAppDelegate : UIResponder <UIApplicationDelegate>
@property(nonatomic, strong) UIWindow *window;
@property(nonatomic, strong) PHProbeSceneDelegate *legacyDelegate;
@end
@implementation PHProbeLegacyAppDelegate
- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options {
    self.legacyDelegate = [PHProbeSceneDelegate new];
    [self.legacyDelegate startWithWindowScene:nil];
    self.window = self.legacyDelegate.window;
    return YES;
}
@end

int main(int argc, char **argv) {
    @autoreleasepool {
        Class delegate = PHProbeLegacy() ? PHProbeLegacyAppDelegate.class : PHProbeAppDelegate.class;
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(delegate));
    }
}
