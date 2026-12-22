#import "PHFormationController.h"
#import "PHFormationModel.h"
#import "PHBattleSession.h"
#import "PHBCTexture.h"
#import "PHOrbEditorUI.h"
#import <CoreGraphics/CoreGraphics.h>
#import <WebKit/WebKit.h>
#include "PHFormationGenerated.h"

static NSCache<NSString *, NSDictionary *> *PHSharedCardAtlasCache(void) {
    static NSCache<NSString *, NSDictionary *> *cache = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        cache = [NSCache new];
        cache.countLimit = 24;
        cache.totalCostLimit = 24u * 1024u * 1024u;
    });
    return cache;
}

static dispatch_queue_t PHSharedCardDecodeQueue(void) {
    static dispatch_queue_t queue = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        dispatch_queue_attr_t attr = dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL, QOS_CLASS_USER_INITIATED, 0);
        queue = dispatch_queue_create("padcheaper.card-atlas-decoder", attr);
    });
    return queue;
}

static BOOL PHParseCardAtlasPage(NSURL *url, NSUInteger *outPage) {
    if (!url || !outPage) return NO;
    if (![url.scheme.lowercaseString isEqualToString:@"padcard"] ||
        ![url.host.lowercaseString isEqualToString:@"cards"]) return NO;
    NSString *path = url.path;
    if (![path hasPrefix:@"/"] || ![path hasSuffix:@".png"]) return NO;
    NSString *digits = [path substringWithRange:NSMakeRange(1, path.length - 5)];
    if (digits.length < 3 || digits.length > 4) return NO;
    NSUInteger page = 0;
    for (NSUInteger i = 0; i < digits.length; ++i) {
        unichar ch = [digits characterAtIndex:i];
        if (ch < '0' || ch > '9') return NO;
        page = page * 10u + (NSUInteger)(ch - '0');
    }
    if (page < 1 || page > 999) return NO;
    *outPage = page;
    return YES;
}

static NSString *PHResolveCardAtlasPath(NSUInteger page) {
    NSArray<NSString *> *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
    if (!docs.count) return nil;
    NSString *mon2 = [docs.firstObject stringByAppendingPathComponent:@"mon2"];
    NSFileManager *fm = NSFileManager.defaultManager;
    NSString *lower = [mon2 stringByAppendingPathComponent:[NSString stringWithFormat:@"cards_%03lu.bc", (unsigned long)page]];
    if ([fm fileExistsAtPath:lower]) return lower;
    NSString *upper = [mon2 stringByAppendingPathComponent:[NSString stringWithFormat:@"CARDS_%03lu.BC", (unsigned long)page]];
    return [fm fileExistsAtPath:upper] ? upper : nil;
}

static NSData *PHEncodeRGBAAsPNG(const PHBCImage *image) {
    if (!image || image->format != PHBCImageFormatRGBA8888 || !image->bytes || !image->width || !image->height) return nil;
    CGColorSpaceRef colorSpace = CGColorSpaceCreateDeviceRGB();
    if (!colorSpace) return nil;
    CGDataProviderRef provider = CGDataProviderCreateWithData(NULL, image->bytes, image->byteLength, NULL);
    CGImageRef cgImage = provider ? CGImageCreate(image->width, image->height, 8, 32, (size_t)image->width * 4u,
        colorSpace, (CGBitmapInfo)kCGBitmapByteOrderDefault | (CGBitmapInfo)kCGImageAlphaLast, provider, NULL, false, kCGRenderingIntentDefault) : NULL;
    NSData *png = cgImage ? UIImagePNGRepresentation([UIImage imageWithCGImage:cgImage]) : nil;
    if (cgImage) CGImageRelease(cgImage);
    if (provider) CGDataProviderRelease(provider);
    CGColorSpaceRelease(colorSpace);
    return png;
}

@interface PHCardSchemeHandler : NSObject <WKURLSchemeHandler>
@property(nonatomic, strong) NSMutableSet<id<WKURLSchemeTask>> *activeTasks;
@end

@implementation PHCardSchemeHandler
- (instancetype)init {
    if ((self = [super init])) {
        _activeTasks = [NSMutableSet set];
    }
    return self;
}
- (void)webView:(WKWebView *)webView startURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    NSURL *url = urlSchemeTask.request.URL;
    NSUInteger page = 0;
    if (!PHParseCardAtlasPage(url, &page)) {
        [urlSchemeTask didFailWithError:[NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorBadURL userInfo:nil]];
        return;
    }
    [self.activeTasks addObject:urlSchemeTask];
    dispatch_async(PHSharedCardDecodeQueue(), ^{
        @autoreleasepool {
            NSData *encoded = nil;
            NSString *mime = @"image/png";
            NSInteger errorCode = NSURLErrorFileDoesNotExist;
            NSString *path = PHResolveCardAtlasPath(page);
            if (path.length) {
                NSDictionary *attrs = [NSFileManager.defaultManager attributesOfItemAtPath:path error:NULL];
                NSNumber *fileSize = attrs[NSFileSize];
                NSDate *modDate = attrs[NSFileModificationDate];
                NSNumber *mtime = @(modDate ? modDate.timeIntervalSinceReferenceDate : 0.0);
                if (fileSize.unsignedLongLongValue > 0 && fileSize.unsignedLongLongValue <= 16u * 1024u * 1024u) {
                    NSString *cacheKey = [NSString stringWithFormat:@"cards_%03lu.bc", (unsigned long)page];
                    NSCache *cache = PHSharedCardAtlasCache();
                    NSDictionary *cached = [cache objectForKey:cacheKey];
                    if (cached && [cached[@"size"] isEqual:fileSize] && [cached[@"mtime"] isEqual:mtime]) {
                        encoded = cached[@"data"];
                        mime = cached[@"mime"] ?: @"image/png";
                    } else {
                        errorCode = NSURLErrorCannotDecodeContentData;
                        NSData *raw = [NSData dataWithContentsOfFile:path options:NSDataReadingMappedIfSafe error:NULL];
                        PHBCImage image = {0};
                        if (raw.length && PHBCDecodeTexture((const uint8_t *)raw.bytes, raw.length, 0, &image)) {
                            if (image.format == PHBCImageFormatJPEG) {
                                encoded = [NSData dataWithBytes:image.bytes length:image.byteLength];
                                mime = @"image/jpeg";
                            } else {
                                encoded = PHEncodeRGBAAsPNG(&image);
                                mime = @"image/png";
                            }
                            PHBCImageFree(&image);
                            if (encoded.length) {
                                [cache setObject:@{@"size":fileSize, @"mtime":mtime, @"mime":mime, @"data":encoded}
                                          forKey:cacheKey cost:encoded.length];
                            }
                        }
                    }
                }
            }
            dispatch_async(dispatch_get_main_queue(), ^{
                if (![self.activeTasks containsObject:urlSchemeTask]) return;
                [self.activeTasks removeObject:urlSchemeTask];
                if (encoded.length) {
                    NSURLResponse *response = [[NSURLResponse alloc] initWithURL:url MIMEType:mime
                        expectedContentLength:(NSInteger)encoded.length textEncodingName:nil];
                    [urlSchemeTask didReceiveResponse:response];
                    [urlSchemeTask didReceiveData:encoded];
                    [urlSchemeTask didFinish];
                } else {
                    [urlSchemeTask didFailWithError:[NSError errorWithDomain:NSURLErrorDomain code:errorCode userInfo:nil]];
                }
            });
        }
    });
}
- (void)webView:(WKWebView *)webView stopURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    [self.activeTasks removeObject:urlSchemeTask];
}
@end

static NSArray<NSNumber *> *PHFormationCollectCardNumbers(NSDictionary *library, NSDictionary *team, NSArray *recent) {
    NSMutableOrderedSet<NSNumber *> *ids = [NSMutableOrderedSet orderedSet];
    void (^addTeam)(NSDictionary *) = ^(NSDictionary *t) {
        NSArray *slots = [t isKindOfClass:NSDictionary.class] ? t[@"slots"] : nil;
        if (![slots isKindOfClass:NSArray.class]) return;
        for (id slot in slots) {
            if (![slot isKindOfClass:NSDictionary.class]) continue;
            for (NSString *kind in @[@"body", @"assist"]) {
                NSDictionary *member = [slot[kind] isKindOfClass:NSDictionary.class] ? slot[kind] : nil;
                NSNumber *num = [member[@"id"] isKindOfClass:NSNumber.class] ? member[@"id"] : nil;
                if (num.integerValue > 0 && num.integerValue <= 65435 && ids.count < 256) [ids addObject:num];
            }
        }
    };
    addTeam(team);
    NSArray *teams = [library isKindOfClass:NSDictionary.class] ? library[@"teams"] : nil;
    if ([teams isKindOfClass:NSArray.class]) {
        for (id entry in teams) {
            if ([entry isKindOfClass:NSDictionary.class]) addTeam(entry[@"team"]);
        }
    }
    if ([recent isKindOfClass:NSArray.class]) {
        for (id num in recent) {
            if ([num isKindOfClass:NSNumber.class] && [num integerValue] > 0 && [num integerValue] <= 65435 && ids.count < 256)
                [ids addObject:num];
        }
    }
    return ids.array;
}

static NSURL *PHFormationGuidesURL(void) {
    return [NSURL fileURLWithPath:[NSHomeDirectory() stringByAppendingPathComponent:@"Library/Application Support/PADHelper/dungeon-guides.json"]];
}
static BOOL PHFormationGuidesValid(id value) {
    return [value isKindOfClass:NSDictionary.class] && [value[@"schema"] isEqual:@1] &&
        [value[@"kind"] isEqual:@"PADCheaper-dungeon-guides"] && [value[@"guides"] isKindOfClass:NSArray.class] &&
        [value[@"guides"] count] <= 64 && [NSJSONSerialization isValidJSONObject:value];
}

@interface PHFormationController () <WKScriptMessageHandler, WKNavigationDelegate>
@property(nonatomic, strong) WKWebView *web;
@property(nonatomic, copy) NSDictionary *team;
@property(nonatomic, copy) NSDictionary *library;
@property(nonatomic, copy) NSDictionary *battle;
@property(nonatomic, copy) PHOverlaySnapshot snapshot;
@property(nonatomic, copy) PHOverlayAction action;
@property(nonatomic, copy) dispatch_block_t close;
@property(nonatomic, copy) NSDictionary *comparisonReport;
@property(nonatomic) BOOL editorReady;
@property(nonatomic) BOOL editorPresented;
@property(nonatomic) BOOL loadingFailed;
@property(nonatomic) BOOL closed;
@property(nonatomic, copy) NSString *loadID;
@property(nonatomic, strong) UIView *loadingView;
@property(nonatomic, strong) UIActivityIndicatorView *loadingSpinner;
@property(nonatomic, strong) UILabel *loadingStatus;
@property(nonatomic, strong) UIButton *loadingRetry;
@end

@implementation PHFormationController
- (instancetype)initWithTeam:(NSDictionary *)team library:(NSDictionary *)library battle:(NSDictionary *)battle
    snapshot:(PHOverlaySnapshot)snapshot action:(PHOverlayAction)action close:(dispatch_block_t)close {
    if ((self = [super init])) {
        _library = PHFormationReadLibrary(library, NULL, NULL) ? library : PHFormationLibraryFromTeam(team);
        NSDictionary *selected = nil;
        PHFormationReadLibrary(_library, &selected, NULL);
        _team = selected;
        _battle = battle; _snapshot = snapshot; _action = action; _close = close;
    }
    return self;
}
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor colorWithRed:0.043 green:0.071 blue:0.086 alpha:1];
    self.view.accessibilityIdentifier = @"padcheaper.formation";
    [self createLoadingView];
    [self loadEditor];
}
- (void)createLoadingView {
    self.loadingView = [UIView new];
    self.loadingView.backgroundColor = self.view.backgroundColor;
    self.loadingView.accessibilityIdentifier = @"padcheaper.formationLoading";
    self.loadingView.accessibilityViewIsModal = YES;
    self.loadingView.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:self.loadingView];
    self.loadingSpinner = [[UIActivityIndicatorView alloc] initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleMedium];
    self.loadingSpinner.color = PHUIColorMint();
    UILabel *title = [UILabel new]; title.text = @"隊伍編輯器";
    title.accessibilityIdentifier = @"padcheaper.formationLoadingTitle";
    title.textColor = [UIColor colorWithWhite:0.96 alpha:1];
    title.font = [UIFont systemFontOfSize:22 weight:UIFontWeightSemibold];
    title.textAlignment = NSTextAlignmentCenter;
    self.loadingStatus = [UILabel new]; self.loadingStatus.numberOfLines = 0;
    self.loadingStatus.font = [UIFont systemFontOfSize:15];
    self.loadingStatus.textColor = [UIColor colorWithRed:0.62 green:0.70 blue:0.74 alpha:1];
    self.loadingStatus.textAlignment = NSTextAlignmentCenter;
    self.loadingStatus.accessibilityIdentifier = @"padcheaper.formationLoadingStatus";
    self.loadingRetry = [UIButton buttonWithType:UIButtonTypeSystem];
    PHOrbStyleButton(self.loadingRetry, @"重新載入", YES);
    self.loadingRetry.accessibilityIdentifier = @"padcheaper.formationLoadingRetry";
    [self.loadingRetry addTarget:self action:@selector(loadEditor) forControlEvents:UIControlEventTouchUpInside];
    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    PHOrbStyleButton(close, @"關閉", NO); close.contentHorizontalAlignment = UIControlContentHorizontalAlignmentCenter;
    close.accessibilityIdentifier = @"padcheaper.formationLoadingClose";
    [close addTarget:self action:@selector(finish) forControlEvents:UIControlEventTouchUpInside];
    UIStackView *content = [[UIStackView alloc] initWithArrangedSubviews:@[self.loadingSpinner, title, self.loadingStatus, self.loadingRetry, close]];
    content.axis = UILayoutConstraintAxisVertical; content.spacing = 16;
    content.translatesAutoresizingMaskIntoConstraints = NO;
    [self.loadingView addSubview:content];
    NSLayoutConstraint *retryHeight = [self.loadingRetry.heightAnchor constraintGreaterThanOrEqualToConstant:44];
    retryHeight.priority = 999; // UIStackView gives a hidden retry button zero height.
    // A multiline status has no useful intrinsic width. Prefer a readable
    // column while allowing the safe-area margins to shrink it on phones.
    NSLayoutConstraint *preferredWidth = [content.widthAnchor constraintEqualToConstant:360];
    preferredWidth.priority = UILayoutPriorityDefaultHigh;
    [NSLayoutConstraint activateConstraints:@[
        [self.loadingView.topAnchor constraintEqualToAnchor:self.view.topAnchor],
        [self.loadingView.bottomAnchor constraintEqualToAnchor:self.view.bottomAnchor],
        [self.loadingView.leadingAnchor constraintEqualToAnchor:self.view.leadingAnchor],
        [self.loadingView.trailingAnchor constraintEqualToAnchor:self.view.trailingAnchor],
        [content.centerXAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.centerXAnchor],
        [content.centerYAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.centerYAnchor],
        [content.leadingAnchor constraintGreaterThanOrEqualToAnchor:self.view.safeAreaLayoutGuide.leadingAnchor constant:24],
        [content.trailingAnchor constraintLessThanOrEqualToAnchor:self.view.safeAreaLayoutGuide.trailingAnchor constant:-24],
        [content.widthAnchor constraintLessThanOrEqualToConstant:360],
        preferredWidth, retryHeight, [close.heightAnchor constraintGreaterThanOrEqualToConstant:44]
    ]];
}
- (void)loadEditor {
    if (self.closed) return;
    [self.web endEditing:YES];
    [self.web stopLoading];
    self.web.navigationDelegate = nil;
    [self.web.configuration.userContentController removeScriptMessageHandlerForName:@"formation"];
    [self.web removeFromSuperview];
    self.loadID = NSUUID.UUID.UUIDString;
    self.editorReady = NO; self.editorPresented = NO; self.loadingFailed = NO;
    self.loadingView.hidden = NO; self.loadingRetry.hidden = YES;
    self.loadingStatus.text = @"正在載入隊伍與圖鑑…";
    [self.loadingSpinner startAnimating];
    WKWebViewConfiguration *configuration = [WKWebViewConfiguration new];
    [configuration.userContentController addScriptMessageHandler:self name:@"formation"];
    [configuration setURLSchemeHandler:[PHCardSchemeHandler new] forURLScheme:@"padcard"];
    self.web = [[WKWebView alloc] initWithFrame:CGRectZero configuration:configuration];
    self.web.navigationDelegate = self;
    self.web.accessibilityIdentifier = @"padcheaper.formationWeb";
    self.web.opaque = NO;
    self.web.backgroundColor = self.view.backgroundColor;
    self.web.scrollView.backgroundColor = self.view.backgroundColor;
    self.web.userInteractionEnabled = NO;
    self.web.accessibilityElementsHidden = YES;
    self.web.translatesAutoresizingMaskIntoConstraints = NO;
    // Keep WebKit visible under the native cover so animation frames can run.
    [self.view insertSubview:self.web belowSubview:self.loadingView];
    [NSLayoutConstraint activateConstraints:@[
        [self.web.topAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.topAnchor],
        [self.web.bottomAnchor constraintEqualToAnchor:self.view.bottomAnchor],
        [self.web.leadingAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.leadingAnchor],
        [self.web.trailingAnchor constraintEqualToAnchor:self.view.safeAreaLayoutGuide.trailingAnchor]
    ]];
    NSString *loadID = self.loadID;
    __weak PHFormationController *weakSelf = self;
    // Decode the large embedded document away from the UI thread. A closed or
    // retried editor must never receive the old load's completion.
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        NSString *html = [[NSString alloc] initWithBytes:PHFormationHTML length:sizeof(PHFormationHTML) - 1 encoding:NSUTF8StringEncoding];
        dispatch_async(dispatch_get_main_queue(), ^{
            PHFormationController *owner = weakSelf;
            if (!owner || owner.closed || owner.loadingFailed || ![owner.loadID isEqual:loadID]) return;
            if (html) [owner.web loadHTMLString:html baseURL:nil];
            else [owner showLoadingFailure:@"編輯器資料無法載入，請重新載入或關閉。"];
        });
    });
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 12 * NSEC_PER_SEC), dispatch_get_main_queue(), ^{
        PHFormationController *owner = weakSelf;
        if (!owner || owner.closed || owner.editorPresented || owner.loadingFailed || ![owner.loadID isEqual:loadID]) return;
        owner.loadingStatus.text = @"載入較久，可繼續等待或重新載入。";
        owner.loadingRetry.hidden = NO;
    });
}
- (void)showLoadingFailure:(NSString *)message {
    if (self.closed) return;
    self.loadingFailed = YES; self.editorReady = NO;
    [self.web endEditing:YES];
    self.web.userInteractionEnabled = NO; self.web.accessibilityElementsHidden = YES;
    self.loadingView.hidden = NO; self.loadingRetry.hidden = NO;
    self.loadingStatus.text = message;
    [self.loadingSpinner stopAnimating];
}
- (void)send:(NSString *)method value:(id)value {
    if (self.closed || self.loadingFailed) return;
    NSData *data = [NSJSONSerialization dataWithJSONObject:@[value ?: NSNull.null] options:0 error:NULL];
    if (!data) return;
    NSString *argument = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
    NSString *script = [NSString stringWithFormat:@"window.PHFormationUI && window.PHFormationUI.%@(%@[0])", method, argument];
    NSString *loadID = self.loadID;
    __weak PHFormationController *weakSelf = self;
    [self.web evaluateJavaScript:script completionHandler:^(id result, NSError *error) {
        (void)result;
        PHFormationController *owner = weakSelf;
        if (error && [method isEqual:@"receive"] && [owner.loadID isEqual:loadID] && !owner.editorPresented)
            [owner showLoadingFailure:@"隊伍畫面未能完成載入，請重新載入或關閉。"];
    }];
}
- (void)updateBattle:(NSDictionary *)battle {
    if ([self.battle isEqual:battle]) return;
    self.battle = battle;
    if (self.editorReady) [self send:@"setState" value:battle ?: @{}];
}
- (void)showDungeonComparison:(NSDictionary *)report {
    self.comparisonReport = report;
    if (self.editorReady) [self send:@"showDungeonComparison" value:report];
}
- (void)finish {
    if (self.closed) return;
    self.closed = YES;
    [self.web endEditing:YES];
    [self.web stopLoading];
    self.web.navigationDelegate = nil;
    // Break WKUserContentController's strong reference to its message handler.
    [self.web.configuration.userContentController removeScriptMessageHandlerForName:@"formation"];
    if (self.close) self.close();
}
- (void)userContentController:(WKUserContentController *)controller didReceiveScriptMessage:(WKScriptMessage *)message {
    if (self.closed || self.loadingFailed || message.webView != self.web || !message.frameInfo.isMainFrame || ![message.body isKindOfClass:NSDictionary.class]) return;
    NSString *action = message.body[@"action"];
    id value = message.body[@"value"];
    if (![action isKindOfClass:NSString.class]) return;
    if ([action isEqual:@"ready"]) {
        if (self.editorReady) return;
        NSMutableDictionary *initial = [@{@"battle": self.battle ?: @{}, @"loadID":self.loadID} mutableCopy];
        if (self.team && PHFormationReadTeam(self.team, NULL, NULL)) initial[@"team"] = self.team;
        initial[@"library"] = self.library;
        NSDictionary *current = self.snapshot ? self.snapshot() : nil;
        initial[@"stored"] = current[@"formationLibraryStored"] ?: @NO;
        initial[@"recent"] = [NSUserDefaults.standardUserDefaults arrayForKey:@"PADCheaper.formationRecent"] ?: @[];
        initial[@"localCards"] = @YES;
        id nativeCatalog = [current[@"nativeCatalog"] isKindOfClass:NSDictionary.class] ? current[@"nativeCatalog"] :
            PHReadNativeCatalogDelta(PHFormationBundledCardMask, sizeof(PHFormationBundledCardMask),
                PHFormationCollectCardNumbers(self.library, self.team, initial[@"recent"]));
        if ([nativeCatalog isKindOfClass:NSDictionary.class]) initial[@"nativeCatalog"] = nativeCatalog;
        NSFileHandle *guideFile = [NSFileHandle fileHandleForReadingFromURL:PHFormationGuidesURL() error:NULL];
        NSData *guideData = [guideFile readDataUpToLength:1000001 error:NULL]; [guideFile closeAndReturnError:NULL];
        id guides = guideData.length && guideData.length <= 1000000 ? [NSJSONSerialization JSONObjectWithData:guideData options:0 error:NULL] : nil;
        if (PHFormationGuidesValid(guides)) initial[@"dungeonGuides"] = guides;
        if (self.comparisonReport) initial[@"dungeonComparison"] = self.comparisonReport;
        [self send:@"receive" value:initial];
        self.editorReady = YES;
    } else if ([action isEqual:@"rendered"]) {
        if (!self.editorReady || self.editorPresented || ![value isKindOfClass:NSString.class] || ![value isEqual:self.loadID]) return;
        self.editorPresented = YES;
        [self.loadingSpinner stopAnimating]; self.loadingView.hidden = YES;
        self.web.userInteractionEnabled = YES; self.web.accessibilityElementsHidden = NO;
    } else if ([action isEqual:@"saveDungeonGuides"] && [value isKindOfClass:NSDictionary.class]) {
        NSString *requestID = value[@"requestID"];
        if (![requestID isKindOfClass:NSString.class] || !requestID.length || requestID.length > 80) return;
        id library = value[@"library"];
        NSData *data = PHFormationGuidesValid(library) ? [NSJSONSerialization dataWithJSONObject:library options:0 error:NULL] : nil;
        BOOL saved = data.length > 0 && data.length <= 1000000 && [data writeToURL:PHFormationGuidesURL() options:NSDataWritingAtomic error:NULL];
        if (saved) [NSFileManager.defaultManager setAttributes:@{NSFilePosixPermissions:@0600} ofItemAtPath:PHFormationGuidesURL().path error:NULL];
        [self send:@"guideSaveResult" value:@{@"requestID":requestID,@"ok":@(saved),@"message":saved ? @"攻略庫已儲存" : @"攻略格式、大小或寫入失敗"}];
    } else if ([action isEqual:@"persist"] && [value isKindOfClass:NSDictionary.class]) {
        NSString *requestID = value[@"requestID"];
        if (![requestID isKindOfClass:NSString.class] || !requestID.length || requestID.length > 80) return;
        NSDictionary *library = value[@"library"];
        NSDictionary *selected = nil;
        NSString *reason = nil;
        if (!PHFormationReadLibrary(library, &selected, &reason)) {
            [self send:@"saveResult" value:@{@"requestID":requestID, @"ok":@NO, @"message":reason}]; return;
        }
        self.action(@"formationLibrarySave", value);
        NSDictionary *state = self.snapshot ? self.snapshot() : nil;
        NSDictionary *receipt = state[@"formationSaveResult"];
        if (![receipt[@"requestID"] isEqual:requestID]) {
            [self send:@"saveResult" value:@{@"requestID":requestID, @"ok":@NO,
                @"message":@"未收到儲存確認；草稿仍保留在編輯器"}]; return;
        }
        if ([receipt[@"ok"] isEqual:@YES]) { self.library = library; self.team = selected; }
        NSMutableDictionary *result = [receipt mutableCopy];
        result[@"battle"] = state[@"battleState"] ?: @{};
        [self send:@"saveResult" value:result];
    } else if ([action isEqual:@"recent"] && [value isKindOfClass:NSArray.class] && [value count] <= 24) {
        NSMutableArray *recent = [NSMutableArray array];
        for (id number in value) {
            if (![number isKindOfClass:NSNumber.class] || [number doubleValue] != [number unsignedIntValue] ||
                [number unsignedIntValue] < 1 || [number unsignedIntValue] > 65435) return;
            if (![recent containsObject:number]) [recent addObject:number];
        }
        [NSUserDefaults.standardUserDefaults setObject:recent forKey:@"PADCheaper.formationRecent"];
    } else if ([action isEqual:@"paste"]) {
        [self send:@"importText" value:UIPasteboard.generalPasteboard.string ?: @""];
    } else if ([action isEqual:@"copy"] && [value isKindOfClass:NSString.class] && [value length] <= 65536 &&
               [value hasPrefix:@"https://mapaler.github.io/PADDashFormation/solo.html?"]) {
        UIPasteboard.generalPasteboard.string = value;
        [self send:@"notify" value:@"已複製，可在 PADDashFormation 開啟此隊伍"];
    } else if ([action isEqual:@"reference"]) {
        [UIApplication.sharedApplication openURL:[NSURL URLWithString:@"https://mapaler.github.io/PADDashFormation/solo.html?l=zh-hant&s=ja"] options:@{} completionHandler:nil];
    } else if ([action isEqual:@"dungeonReference"] && [value isKindOfClass:NSString.class] && [value length] <= 2048) {
        NSURL *url = [NSURL URLWithString:value];
        if ([url.scheme.lowercaseString isEqual:@"https"] && url.host.length && !url.user.length && !url.password.length)
            [UIApplication.sharedApplication openURL:url options:@{} completionHandler:nil];
    } else if ([action isEqual:@"restore"] && PHFormationReadRestoreSlot(value, NULL)) {
        self.action(@"battleRestoreSlot", value);
        [self finish];
    } else if ([action isEqual:@"dismiss"]) {
        [self finish];
    } else if ([action isEqual:@"applySaved"]) {
        NSString *reason = nil;
        if (!PHFormationReadApply(value, NULL, NULL, &reason)) {
            [self send:@"notify" value:reason]; return;
        }
        if (![value[@"team"] isEqual:self.team]) { [self send:@"notify" value:@"隊伍有新變更，請先儲存再套用"]; return; }
        self.action(@"battleTeamApply", value);
        [self finish];
    }
}
- (void)webView:(WKWebView *)webView didFailProvisionalNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    (void)navigation;
    if (webView == self.web && !self.editorPresented && error.code != NSURLErrorCancelled)
        [self showLoadingFailure:@"編輯器未能載入，請重新載入或關閉。"];
}
- (void)webView:(WKWebView *)webView didFailNavigation:(WKNavigation *)navigation withError:(NSError *)error {
    [self webView:webView didFailProvisionalNavigation:navigation withError:error];
}
- (void)webViewWebContentProcessDidTerminate:(WKWebView *)webView {
    if (webView != self.web) return;
    [self showLoadingFailure:self.editorPresented ? @"編輯器已中斷；重新載入會回到已儲存的隊伍，未儲存的變更可能已遺失。" :
        @"編輯器載入中斷，請重新載入或關閉。"];
}
- (void)webView:(WKWebView *)webView decidePolicyForNavigationAction:(WKNavigationAction *)navigationAction
    decisionHandler:(void (^)(WKNavigationActionPolicy))decisionHandler {
    // No external page gets the native command bridge. The reference button
    // opens Safari through its explicit native action.
    BOOL allowed = !self.closed && webView == self.web && [navigationAction.request.URL.absoluteString isEqualToString:@"about:blank"];
    decisionHandler(allowed ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
}
@end
