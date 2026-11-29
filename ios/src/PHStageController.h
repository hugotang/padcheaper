#import <UIKit/UIKit.h>
#import "PHOverlay.h"

@interface PHStageController : UIViewController
@property(nonatomic, copy) void (^openSettings)(NSString *destination);
- (instancetype)initWithSnapshot:(PHOverlaySnapshot)snapshot action:(PHOverlayAction)action
                           close:(void (^)(void))close;
- (void)refresh;
@end
