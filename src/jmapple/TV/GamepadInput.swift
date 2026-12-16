import GameController
import JugglerKit
import QuartzCore

/// A game controller's (PlayStation, Xbox, MFi: any extended gamepad) own buttons and sticks. The system already
/// moves focus with the D-pad and the left stick, clicks with A and goes back with B and Menu, as on the remote;
/// this adds the rest: the right stick and the touchpad turn the camera, L2 and R2 zoom, R3 brings the camera to
/// the front, and while watching or with the controls up, L1 and R1 step the category, X pauses, Y changes the
/// camera motion, and Options opens the help.
@MainActor
@Observable
final class GamepadInput {
    /// The controller connected, if any.
    private(set) var gamepad: GCExtendedGamepad?

    /// Whether the buttons act: while watching or with the controls up, not in a panel.
    @ObservationIgnored var buttonsActive = true
    @ObservationIgnored var onOrbit: (Float, Float) -> Void = { _, _ in }
    @ObservationIgnored var onZoom: (Float) -> Void = { _ in }
    @ObservationIgnored var onFront: () -> Void = {}
    @ObservationIgnored var onCategory: (Int) -> Void = { _ in }
    @ObservationIgnored var onPause: () -> Void = {}
    @ObservationIgnored var onCameraMotion: () -> Void = {}
    @ObservationIgnored var onHelp: () -> Void = {}

    /// How far the right stick turns the camera in a second, pushed all the way, in view widths (as `orbit`).
    static let orbitSpeed: Float = 0.6
    /// How far a trigger zooms in a second, pulled all the way.
    static let zoomSpeed: Float = 0.8
    /// How far a swipe across the whole touchpad turns the camera, in view widths, about as a swipe across the
    /// remote does.
    static let touchpadOrbit: Float = 1
    static let deadZone: Float = 0.15

    @ObservationIgnored private var displayLink: CADisplayLink?
    @ObservationIgnored private var lastTouch: (x: Float, y: Float)?
    @ObservationIgnored private var observers: [NSObjectProtocol] = []

    func start() {
        guard observers.isEmpty else { return }
        let center = NotificationCenter.default
        for name in [
            Notification.Name.GCControllerDidConnect, .GCControllerDidDisconnect, .GCControllerDidBecomeCurrent,
        ] {
            observers.append(
                center.addObserver(forName: name, object: nil, queue: .main) { [weak self] _ in
                    MainActor.assumeIsolated { self?.connect() }
                })
        }
        connect()
    }

    /// Takes the controller last used that is a gamepad (the Siri Remote is not one).
    private func connect() {
        let next = ([GCController.current] + GCController.controllers()).lazy.compactMap { $0?.extendedGamepad }.first
        guard next !== gamepad else { return }
        if let gamepad { Self.unbind(gamepad) }
        gamepad = next
        lastTouch = nil
        displayLink?.invalidate()
        displayLink = nil
        guard let next else { return }
        bindButtons(next)
        let link = CADisplayLink(target: self, selector: #selector(tick))
        link.add(to: .main, forMode: .common)
        displayLink = link
    }

    private func bindButtons(_ pad: GCExtendedGamepad) {
        func onPress(_ button: GCControllerButtonInput?, _ action: @escaping @MainActor (GamepadInput) -> Void) {
            button?.pressedChangedHandler = { [weak self] _, _, pressed in
                MainActor.assumeIsolated {
                    guard pressed, let self, self.buttonsActive else { return }
                    action(self)
                }
            }
        }
        onPress(pad.leftShoulder) { $0.onCategory(-1) }
        onPress(pad.rightShoulder) { $0.onCategory(1) }
        onPress(pad.buttonX) { $0.onPause() }
        onPress(pad.buttonY) { $0.onCameraMotion() }
        onPress(pad.buttonOptions) { $0.onHelp() }
        pad.rightThumbstickButton?.pressedChangedHandler = { [weak self] _, _, pressed in
            MainActor.assumeIsolated { if pressed { self?.onFront() } }
        }
        if let touchpad = Self.touchpad(pad) {
            touchpad.valueChangedHandler = { [weak self] _, x, y in
                MainActor.assumeIsolated { self?.touch(x: x, y: y) }
            }
        }
    }

    private static func unbind(_ pad: GCExtendedGamepad) {
        for button in [
            pad.leftShoulder, pad.rightShoulder, pad.buttonX, pad.buttonY, pad.buttonOptions, pad.rightThumbstickButton,
        ] {
            button?.pressedChangedHandler = nil
        }
        touchpad(pad)?.valueChangedHandler = nil
    }

    /// The first finger on a PlayStation controller's touchpad.
    static func touchpad(_ pad: GCExtendedGamepad) -> GCControllerDirectionPad? {
        (pad as? GCDualSenseGamepad)?.touchpadPrimary ?? (pad as? GCDualShockGamepad)?.touchpadPrimary
    }

    /// Turns the camera as a finger moves on the touchpad, which reads 0, 0 when the finger is lifted.
    private func touch(x: Float, y: Float) {
        defer { lastTouch = x == 0 && y == 0 ? nil : (x, y) }
        guard let last = lastTouch, x != 0 || y != 0 else { return }
        // the touchpad reads -1 to 1 across, and y up; a jump is a finger put down elsewhere
        let dx = (x - last.x) / 2
        let dy = (last.y - y) / 2
        guard abs(dx) < 0.25, abs(dy) < 0.25 else { return }
        onOrbit(dx * Self.touchpadOrbit, dy * Self.touchpadOrbit)
    }

    @objc private func tick(_ link: CADisplayLink) {
        guard let pad = gamepad else { return }
        let dt = Float(min(link.targetTimestamp - link.timestamp, 0.1))
        let x = Self.dead(pad.rightThumbstick.xAxis.value)
        let y = Self.dead(pad.rightThumbstick.yAxis.value)
        // as in games: right turns the camera round to the right, up looks up
        if x != 0 || y != 0 { onOrbit(-x * Self.orbitSpeed * dt, -y * Self.orbitSpeed * dt) }
        let zoom = Self.dead(pad.rightTrigger.value) - Self.dead(pad.leftTrigger.value)
        if zoom != 0 { onZoom(zoom * Self.zoomSpeed * dt) }
    }

    private static func dead(_ value: Float) -> Float {
        abs(value) < deadZone ? 0 : (value - deadZone * (value > 0 ? 1 : -1)) / (1 - deadZone)
    }
}
