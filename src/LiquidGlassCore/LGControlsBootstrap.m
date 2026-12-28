#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import <objc/message.h>
#import <objc/runtime.h>

static BOOL I27LGProcessEligible(void) {
    NSBundle *bundle = NSBundle.mainBundle;
    NSString *bid = bundle.bundleIdentifier;
    NSString *path = bundle.bundlePath.lowercaseString;
    if (!bid.length || ![path.pathExtension isEqualToString:@"app"] || [path containsString:@".appex/"]) return NO;
    if ([bid isEqualToString:@"com.apple.springboard"] ||
        [NSProcessInfo.processInfo.processName isEqualToString:@"SpringBoard"]) return NO;
    if ([bid hasPrefix:@"com.apple.WebKit"] || [bid containsString:@"Keyboard"]) return NO;
    return YES;
}

__attribute__((constructor))
static void I27LGControlsInit(void) {
    @autoreleasepool {
        if (!I27LGProcessEligible()) return;
        dispatch_async(dispatch_get_main_queue(), ^{
            Class cls = NSClassFromString(@"LGControlsBootstrap");
            if (cls) {
                SEL sel = NSSelectorFromString(@"installIfEligible");
                if ([cls respondsToSelector:sel]) {
                    ((void (*)(id, SEL))objc_msgSend)(cls, sel);
                }
            }
        });
    }
}

// GlassSystemUI standalone: TabBar feature is not ported; provide the capture
// hooks LGMetalContext expects as a local depth counter (no system-tab capture).
static int I27TBStandaloneCaptureDepth = 0;
__attribute__((visibility("default"))) bool I27TBSystemTabIsCapturing(void) { return I27TBStandaloneCaptureDepth > 0; }
__attribute__((visibility("default"))) void I27TBSystemTabCaptureBegin(void) { I27TBStandaloneCaptureDepth++; }
__attribute__((visibility("default"))) void I27TBSystemTabCaptureEnd(void) { if (I27TBStandaloneCaptureDepth > 0) I27TBStandaloneCaptureDepth--; }
