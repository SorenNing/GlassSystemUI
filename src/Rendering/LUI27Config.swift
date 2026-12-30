import Foundation

// Swift types have GlassSystemUIPlatter module-qualified runtime names. No
// No globally named Objective-C config singleton or integrated preference domain is exported/read.
enum LGFeatureModule: Int {
    case controls = 0
    case systemGlass = 5
}

/// Integrated SystemGlass defaults, not a second set of hand-tuned optics.
/// Optical coefficients remain in the unmodified LiquidGlassEngine.swift.
/// Existing standalone preferences control placement/features, not these recipes.
final class LUI27Config {
    static let shared = LUI27Config()
    let systemGlassMaterialMode = 0 // Integrated default: Regular
    let systemGlassAppearanceMode = 0 // Integrated default: Auto (local traits)
    let fingerGlowEnabled = true // No finger light is set by SystemGlass.

    private init() {}

    func materialMode(for module: LGFeatureModule) -> Int {
        systemGlassMaterialMode
    }

    func appearanceMode(for module: LGFeatureModule) -> Int {
        systemGlassAppearanceMode
    }
}
