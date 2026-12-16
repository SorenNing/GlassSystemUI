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
- (void)resetGS {
    NSUserDefaults *d=self.store; [d removePersistentDomainForName:@"com.ning.glasssystemui"]; [d synchronize]; notify_post("com.ning.glasssystemui.changed"); [self.navigationController popViewControllerAnimated:YES];
}
@end
