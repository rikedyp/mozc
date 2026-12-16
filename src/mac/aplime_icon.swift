// Copyright 2026, Dyalog Ltd.
// SPDX-License-Identifier: BSD-3-Clause

// Draws the icons of the APL input method (the glyph U+2374).
//   swiftc -O aplime_icon.swift -o mkicon
//   mkicon <size> 0 <out.png>   application icon, for iconutil
//   mkicon <size> 1 <out.png>   black menu bar icon, for tiffutil
import AppKit
import CoreText
let args = CommandLine.arguments
let size = CGFloat(Int(args[1])!)
let template = args[2] == "1"
let cs = CGColorSpaceCreateDeviceRGB()
let ctx = CGContext(data: nil, width: Int(size), height: Int(size), bitsPerComponent: 8, bytesPerRow: 0, space: cs, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
var fg = CGColor(red: 0, green: 0, blue: 0, alpha: 1)
if !template {
  let r = CGRect(x: 0, y: 0, width: size, height: size).insetBy(dx: size * 0.06, dy: size * 0.06)
  ctx.addPath(CGPath(roundedRect: r, cornerWidth: size * 0.2, cornerHeight: size * 0.2, transform: nil))
  ctx.setFillColor(CGColor(red: 0.13, green: 0.36, blue: 0.42, alpha: 1))
  ctx.fillPath()
  fg = CGColor(red: 1, green: 1, blue: 1, alpha: 1)
}
let font = CTFontCreateWithName("Menlo-Bold" as CFString, size * (template ? 1.0 : 0.72), nil)
let attrs: [NSAttributedString.Key: Any] = [NSAttributedString.Key(kCTFontAttributeName as String): font, NSAttributedString.Key(kCTForegroundColorAttributeName as String): fg]
let line = CTLineCreateWithAttributedString(NSAttributedString(string: "\u{2374}", attributes: attrs))
let b = CTLineGetBoundsWithOptions(line, .useGlyphPathBounds)
ctx.textPosition = CGPoint(x: (size - b.width) / 2 - b.minX, y: (size - b.height) / 2 - b.minY)
CTLineDraw(line, ctx)
let rep = NSBitmapImageRep(cgImage: ctx.makeImage()!)
try! rep.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: args[3]))
