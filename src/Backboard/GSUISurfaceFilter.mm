// Standalone native-filter installation helper. Author: Ning.
// Compile into the UI/Swift dylib only; no feature hooks or preferences.
#import <Foundation/Foundation.h>
#import <QuartzCore/QuartzCore.h>

@interface GSUISurfaceFilter : NSObject
+ (NSNumber *)installFilter:(id)filter onLayer:(CALayer *)layer;
@end

@implementation GSUISurfaceFilter
+ (NSNumber *)installFilter:(id)filter onLayer:(CALayer *)layer {
    if (!filter || !layer) return @NO;
    @try {
        layer.filters = @[filter];
        return @(layer.filters.count == 1);
    } @catch (__unused NSException *exception) {
        return @NO;
    }
}
@end
