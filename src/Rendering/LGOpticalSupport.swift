import Foundation

@inline(__always)
func lgClamp(_ v: Float, _ low: Float = 0, _ high: Float = 1) -> Float {
    min(high, max(low, v))
}

struct LGFingerLight {
    var amount: Float
    var fill: Float
    var x: Float
    var y: Float
    var radius: Float
}

