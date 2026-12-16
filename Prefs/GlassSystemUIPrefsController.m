#import <UIKit/UIKit.h>
#import <notify.h>

@interface PSSpecifier : NSObject
- (id)propertyForKey:(NSString *)key;
@end

@interface PSListController : UIViewController {
    NSArray *_specifiers;
}
- (NSArray *)loadSpecifiersFromPlistName:(NSString *)name target:(id)target;
@end

@interface GlassSystemUIPrefsController : PSListController
@property(nonatomic,strong) NSMutableDictionary *pageValues;
@end

@implementation GlassSystemUIPrefsController
- (NSArray *)specifiers {
    if (!_specifiers) _specifiers = [self loadSpecifiersFromPlistName:@"Root" target:self];
    return _specifiers;
}

- (NSUserDefaults *)store { return [[NSUserDefaults alloc] initWithSuiteName:@"com.ning.glasssystemui"]; }
- (id)readPreferenceValue:(PSSpecifier *)s { return [self.store objectForKey:[s propertyForKey:@"key"]] ?: [s propertyForKey:@"default"]; }
- (void)setPreferenceValue:(id)v specifier:(PSSpecifier *)s {
    NSUserDefaults *d=self.store; [d setObject:v forKey:[s propertyForKey:@"key"]]; [d synchronize]; notify_post("com.ning.glasssystemui.changed");
}
- (void)showHintGS:(NSString *)text {
    UIView *host = self.navigationController.view ?: self.view;
    if (!host) return;
    UILabel *pill = [[UILabel alloc] init];
    pill.text = text;
    pill.textColor = UIColor.whiteColor;
    pill.backgroundColor = [UIColor colorWithWhite:0.1 alpha:0.82];
    pill.font = [UIFont systemFontOfSize:13 weight:UIFontWeightMedium];
    pill.textAlignment = NSTextAlignmentCenter;
    pill.layer.cornerRadius = 16;
    pill.clipsToBounds = YES;
    [pill sizeToFit];
    CGFloat w = MIN(host.bounds.size.width - 40, pill.bounds.size.width + 28);
    pill.frame = CGRectMake((host.bounds.size.width - w) * 0.5, host.bounds.size.height - host.safeAreaInsets.bottom - 76, w, 32);
    pill.alpha = 0;
    [host addSubview:pill];
    [UIView animateWithDuration:0.18 animations:^{ pill.alpha = 1; } completion:^(__unused BOOL f){
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1.5 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            [UIView animateWithDuration:0.2 animations:^{ pill.alpha = 0; } completion:^(__unused BOOL d){ [pill removeFromSuperview]; }];
        });
    }];
}
- (void)copyLogsGS {
    NSArray *logs = [self.store arrayForKey:@"DiagnosticLogs"];
    if (![logs isKindOfClass:NSArray.class] || !logs.count) {
        [self showHintGS:@"暂无诊断日志"];
        return;
    }
    UIPasteboard.generalPasteboard.string = [logs componentsJoinedByString:@"\n"];
    [self showHintGS:[NSString stringWithFormat:@"已复制 %lu 条诊断日志", (unsigned long)logs.count]];
}
- (void)clearLogsGS {
    NSUserDefaults *d = self.store;
    [d removeObjectForKey:@"DiagnosticLogs"];
    [d synchronize];
    [self showHintGS:@"诊断日志已清空"];
}
- (void)resetGS {
    NSUserDefaults *d=self.store; [d removePersistentDomainForName:@"com.ning.glasssystemui"]; [d synchronize]; notify_post("com.ning.glasssystemui.changed"); [self.navigationController popViewControllerAnimated:YES];
}
@end
