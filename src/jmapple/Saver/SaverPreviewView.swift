import AppKit
import JugglerKit
import OpenGL.GL3

/// Renders the engine offscreen and shows each frame as the layer's image. System Settings draws its small
/// preview in another process, where an NSOpenGLView's surface never shows up.
final class SaverPreviewView: NSView {
    /// Called once the engine is running at a new size.
    var onStart: (() -> Void)?
    /// Called after every rendered frame.
    var onFrame: (() -> Void)?

    private var target: MultisampleTarget?
    private var output: OffscreenFramebuffer?
    private var link: CADisplayLink?

    override init(frame frameRect: NSRect) {
        super.init(frame: frameRect)
        wantsLayer = true
        layer?.backgroundColor = .black
        layer?.contentsGravity = .resize
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) {
        fatalError("init(coder:) is not supported")
    }

    isolated deinit {
        link?.invalidate()
        target?.release()
        output?.release()
    }

    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow()
        link?.invalidate()
        link = nil
        guard window != nil else { return }
        let link = displayLink(target: self, selector: #selector(tick))
        link.add(to: .main, forMode: .common)
        self.link = link
    }

    @objc private func tick() {
        GLContext.shared.makeCurrent()
        updateTargets()
        guard let target, let output, Engine.shared.isStarted else { return }
        target.bind()
        Engine.shared.frame()
        target.resolve(into: output.framebuffer)
        layer?.contents = Self.image(of: output)
        onFrame?()
    }

    private func updateTargets() {
        let backing = convertToBacking(bounds)
        let width = GLsizei(backing.width.rounded())
        let height = GLsizei(backing.height.rounded())
        guard width > 0, height > 0, width != output?.width || height != output?.height else { return }

        target?.release()
        output?.release()
        target = MultisampleTarget(width: width, height: height)
        output = OffscreenFramebuffer(width: width, height: height)

        let engine = Engine.shared
        if engine.isStarted {
            engine.resize(width: Int(width), height: Int(height))
        } else {
            target?.bind()
            engine.start(width: Int(width), height: Int(height))
        }
        if engine.isStarted {
            onStart?()
        }
    }

    private static func image(of output: OffscreenFramebuffer) -> CGImage? {
        let width = Int(output.width)
        let height = Int(output.height)
        guard let provider = CGDataProvider(data: Data(output.readPixels()) as CFData) else { return nil }
        return CGImage(
            width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4,
            space: CGColorSpace(name: CGColorSpace.sRGB) ?? CGColorSpaceCreateDeviceRGB(),
            bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue), provider: provider,
            decode: nil, shouldInterpolate: true, intent: .defaultIntent)
    }
}
