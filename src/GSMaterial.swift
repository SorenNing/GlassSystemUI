import UIKit

@_cdecl("GSCreatePlatter")
@MainActor
public func GSCreatePlatter() -> UnsafeMutableRawPointer {
    let glass = GSGlassPlatterView(frame: .zero)
    glass.accessibilityElementsHidden = true
    return Unmanaged.passRetained(glass).toOpaque()
}

@_cdecl("GSCreateNavBarPlatter")
@MainActor
public func GSCreateNavBarPlatter() -> UnsafeMutableRawPointer {
    let glass = GSGlassPlatterView(frame: .zero)
    glass.useScrubbedBlur = true
    glass.accessibilityElementsHidden = true
    return Unmanaged.passRetained(glass).toOpaque()
}

@_cdecl("GSConfigurePlatter")
@MainActor
public func GSConfigurePlatter(_ pointer: UnsafeMutableRawPointer, _ radius: Double, _ transparency: Double, _ glow: Double, _ shade: Double, _ shadow: Double) {
    let glass = Unmanaged<GSGlassPlatterView>.fromOpaque(pointer).takeUnretainedValue()
    glass.cornerRadius = CGFloat(radius)
    glass.strengths(glow, shade, shadow)
    glass.transparency = CGFloat(transparency)
}
