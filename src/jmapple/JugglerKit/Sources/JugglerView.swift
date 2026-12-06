import SwiftUI

/// Pointer and touch input on the juggler, in the web's terms: drag deltas are normalized to the view size,
/// pan deltas to its height.
public struct PointerHandlers {
    public var drag: (Float, Float) -> Void
    public var pan: (Float, Float) -> Void
    public var doubleTap: () -> Void
    public var zoom: (Float) -> Void
}

/// The juggler, rendered by `GLRenderView` and kept in sync with `model`. With `interactive`, dragging
/// orbits, dragging with two fingers (on macOS with the right mouse button or Shift) pans, a double tap/click toggles
/// auto-rotation and pinching (or the scroll wheel on macOS) zooms.
public struct JugglerView: View {
    private let model: JugglerModel
    private let interactive: Bool

    public init(model: JugglerModel, interactive: Bool = false) {
        self.model = model
        self.interactive = interactive
    }

    public var body: some View {
        RenderView(model: model, pointer: interactive ? handlers : nil)
    }

    private var handlers: PointerHandlers {
        PointerHandlers(
            drag: { [model] dx, dy in model.orbit(dx: dx, dy: dy) },
            pan: { [model] dx, dy in model.pan(dx: dx, dy: dy) },
            doubleTap: { [model] in model.toggleAutoRotate() },
            zoom: { [model] delta in model.zoom(by: delta) })
    }
}

@MainActor
private func configure(_ view: GLRenderView, model: JugglerModel) {
    view.onStart = { [model] in model.engineDidStart() }
    view.onFrame = { [model] in model.frameDidRender() }
}

#if canImport(UIKit)
private struct RenderView: UIViewRepresentable {
    let model: JugglerModel
    let pointer: PointerHandlers?

    func makeUIView(context: Context) -> GLRenderView {
        let view = GLRenderView(frame: .zero)
        configure(view, model: model)
        #if os(iOS)
        context.coordinator.install(on: view)
        #endif
        return view
    }

    func updateUIView(_ view: GLRenderView, context: Context) {
        configure(view, model: model)
        context.coordinator.pointer = pointer
    }

    func makeCoordinator() -> PointerCoordinator { PointerCoordinator() }
}

/// Turns touches (and an iPad's pointer) into `PointerHandlers` calls.
@MainActor
final class PointerCoordinator: NSObject, UIGestureRecognizerDelegate {
    var pointer: PointerHandlers?

    #if os(iOS)
    /// The two-finger gestures, which hold the orbit while they run.
    private var twoFingers: [UIGestureRecognizer] = []

    func install(on view: UIView) {
        let orbit = UIPanGestureRecognizer(target: self, action: #selector(orbit(_:)))
        orbit.maximumNumberOfTouches = 1
        let pan = UIPanGestureRecognizer(target: self, action: #selector(pan(_:)))
        pan.minimumNumberOfTouches = 2
        // two-finger scrolling on an iPad's trackpad
        pan.allowedScrollTypesMask = .continuous
        let pinch = UIPinchGestureRecognizer(target: self, action: #selector(pinch(_:)))
        let doubleTap = UITapGestureRecognizer(target: self, action: #selector(doubleTap(_:)))
        doubleTap.numberOfTapsRequired = 2
        twoFingers = [pan, pinch]
        for recognizer in [orbit, pan, pinch, doubleTap] as [UIGestureRecognizer] {
            recognizer.delegate = self
            view.addGestureRecognizer(recognizer)
        }
    }

    @objc private func orbit(_ recognizer: UIPanGestureRecognizer) {
        guard let pointer, let view = recognizer.view, view.bounds.width > 0, view.bounds.height > 0 else { return }
        let delta = recognizer.translation(in: view)
        recognizer.setTranslation(.zero, in: view)
        guard !twoFingers.contains(where: { $0.state == .began || $0.state == .changed }) else { return }
        pointer.drag(Float(delta.x / view.bounds.width), Float(delta.y / view.bounds.height))
    }

    @objc private func pan(_ recognizer: UIPanGestureRecognizer) {
        guard let pointer, let view = recognizer.view, view.bounds.height > 0 else { return }
        let delta = recognizer.translation(in: view)
        recognizer.setTranslation(.zero, in: view)
        pointer.pan(Float(delta.x / view.bounds.height), Float(delta.y / view.bounds.height))
    }

    @objc private func pinch(_ recognizer: UIPinchGestureRecognizer) {
        guard let pointer else { return }
        pointer.zoom(Float(recognizer.scale - 1) * 0.5)
        recognizer.scale = 1
    }

    @objc private func doubleTap(_ recognizer: UITapGestureRecognizer) {
        if recognizer.state == .ended { pointer?.doubleTap() }
    }

    /// Panning and pinching go together, and the stage's own gestures (noting input) still see the touches.
    func gestureRecognizer(
        _ gestureRecognizer: UIGestureRecognizer,
        shouldRecognizeSimultaneouslyWith otherGestureRecognizer: UIGestureRecognizer
    ) -> Bool {
        true
    }

    func gestureRecognizerShouldBegin(_ gestureRecognizer: UIGestureRecognizer) -> Bool {
        pointer != nil
    }
    #endif
}
#else
private struct RenderView: NSViewRepresentable {
    let model: JugglerModel
    let pointer: PointerHandlers?

    func makeNSView(context: Context) -> GLRenderView {
        let view = GLRenderView(frame: .zero)
        updateNSView(view, context: context)
        return view
    }

    func updateNSView(_ view: GLRenderView, context: Context) {
        configure(view, model: model)
        view.pointer = pointer
    }
}
#endif
