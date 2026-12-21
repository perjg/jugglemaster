//! The engine (`jm_capi.h`) drawing into an offscreen GL framebuffer that is read back as RGBA frames.
//!
//! jmlib keeps one engine per process, with GL objects cached for the process lifetime, so there is at most one
//! [`Engine`] per process, and it stays on the thread that made it (it is neither `Send` nor `Sync`).

use std::ffi::{c_char, c_int, CStr};
use std::fmt;
use std::ptr::NonNull;
use std::sync::atomic::{AtomicBool, Ordering};

use crate::core::{c, owned};
use crate::ffi;

#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Error(pub String);

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for Error {}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RenderMode {
    TwoD,
    ThreeD,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum EngineType {
    JuggleMaster,
    JuggleSaver,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum CameraPreset {
    Front,
    Left,
    Back,
    Right,
    High,
    /// Straight down, for passing patterns.
    Top,
}

/// One frame: RGBA8, top row first.
#[derive(Debug, Clone, PartialEq, Eq, Default)]
pub struct Frame {
    pub width: u32,
    pub height: u32,
    pub rgba: Vec<u8>,
}

/// Set once an engine has been made; jmlib's GL state cannot move to a second context.
static ENGINE_MADE: AtomicBool = AtomicBool::new(false);

const ERR_LEN: usize = 256;

fn err_text(buf: &[c_char]) -> String {
    unsafe { CStr::from_ptr(buf.as_ptr()) }.to_string_lossy().into_owned()
}

/// The GL context and its framebuffers; destroyed on drop.
struct Gl(NonNull<ffi::JmtuiGl>);

impl Gl {
    fn new() -> Result<Self, Error> {
        let mut err = [0 as c_char; ERR_LEN];
        let raw = unsafe { ffi::jmtui_gl_create(err.as_mut_ptr(), ERR_LEN) };
        NonNull::new(raw)
            .map(Gl)
            .ok_or_else(|| Error(format!("OpenGL: {}", err_text(&err))))
    }

    fn set_size(&self, width: u32, height: u32) -> Result<(), Error> {
        let (w, h) = dims(width, height)?;
        let mut err = [0 as c_char; ERR_LEN];
        if unsafe { ffi::jmtui_gl_set_size(self.0.as_ptr(), w, h, err.as_mut_ptr(), ERR_LEN) } == 1 {
            Ok(())
        } else {
            Err(Error(format!("OpenGL: {}", err_text(&err))))
        }
    }

    fn set_multisample(&self, on: bool) -> Result<(), Error> {
        let mut err = [0 as c_char; ERR_LEN];
        if unsafe { ffi::jmtui_gl_set_multisample(self.0.as_ptr(), c_int::from(on), err.as_mut_ptr(), ERR_LEN) } == 1 {
            Ok(())
        } else {
            Err(Error(format!("OpenGL: {}", err_text(&err))))
        }
    }

    /// Makes the context current with the engine's framebuffer bound.
    fn activate(&self) {
        unsafe {
            if ffi::jmtui_gl_make_current(self.0.as_ptr()) != 1 {
                panic!("the GL context could not be made current");
            }
            ffi::jmtui_gl_bind(self.0.as_ptr());
        }
    }
}

impl Drop for Gl {
    fn drop(&mut self) {
        unsafe { ffi::jmtui_gl_destroy(self.0.as_ptr()) }
    }
}

fn dims(width: u32, height: u32) -> Result<(c_int, c_int), Error> {
    match (c_int::try_from(width), c_int::try_from(height)) {
        (Ok(w), Ok(h)) if w > 0 && h > 0 => Ok((w, h)),
        _ => Err(Error(format!("size {width}x{height} is not valid"))),
    }
}

/// The juggling engine with its own offscreen GL context. Every call makes that context current first, as
/// setters may create or delete GL objects.
pub struct Engine {
    gl: Gl,
    width: u32,
    height: u32,
}

impl Engine {
    /// The process's engine, drawing frames of width x height pixels. Fails if one was made before.
    pub fn new(width: u32, height: u32) -> Result<Self, Error> {
        let (w, h) = dims(width, height)?;
        if ENGINE_MADE.swap(true, Ordering::SeqCst) {
            return Err(Error("jmlib allows one engine per process".into()));
        }
        let gl = match Gl::new().and_then(|gl| gl.set_size(width, height).map(|()| gl)) {
            Ok(gl) => gl,
            Err(e) => {
                ENGINE_MADE.store(false, Ordering::SeqCst);
                return Err(e);
            }
        };
        gl.activate();
        if unsafe { ffi::jm_capi_init(w, h) } != 1 {
            return Err(Error("the engine did not start".into()));
        }
        Ok(Self { gl, width, height })
    }

    pub fn size(&self) -> (u32, u32) {
        (self.width, self.height)
    }

    /// Frames from now on are width x height pixels.
    pub fn resize(&mut self, width: u32, height: u32) -> Result<(), Error> {
        let (w, h) = dims(width, height)?;
        if (width, height) == (self.width, self.height) {
            return Ok(());
        }
        self.gl.set_size(width, height)?;
        self.gl.activate();
        unsafe { ffi::jm_resize(w, h) };
        self.width = width;
        self.height = height;
        Ok(())
    }

    /// Whether frames are drawn multisampled (smooth edges, the default) or a pixel is either drawn or not.
    pub fn set_multisample(&self, on: bool) -> Result<(), Error> {
        self.gl.set_multisample(on)?;
        self.gl.activate();
        Ok(())
    }

    fn gl<T>(&self, body: impl FnOnce() -> T) -> T {
        self.gl.activate();
        body()
    }

    // Frames

    /// Advances and draws, or only draws while paused.
    pub fn frame(&self) {
        self.gl(|| unsafe { ffi::jm_frame() })
    }

    /// Draws the current state without advancing.
    pub fn draw(&self) {
        self.gl(|| unsafe { ffi::jm_draw() })
    }

    /// Advances and draws `n` frames.
    pub fn step(&self, frames: u32) {
        let n = c_int::try_from(frames).unwrap_or(c_int::MAX);
        self.gl(|| unsafe { ffi::jm_step_frames(n) })
    }

    /// The last frame drawn.
    pub fn read(&self) -> Result<Frame, Error> {
        let mut frame = Frame::default();
        self.read_into(&mut frame)?;
        Ok(frame)
    }

    /// The last frame drawn, into `frame`, reusing its buffer.
    pub fn read_into(&self, frame: &mut Frame) -> Result<(), Error> {
        let len = self.width as usize * self.height as usize * 4;
        frame.width = self.width;
        frame.height = self.height;
        frame.rgba.resize(len, 0);
        self.gl.activate();
        if unsafe { ffi::jmtui_gl_read(self.gl.0.as_ptr(), frame.rgba.as_mut_ptr(), len) } == 1 {
            Ok(())
        } else {
            Err(Error("OpenGL: the frame could not be read".into()))
        }
    }

    pub fn set_paused(&self, paused: bool) {
        unsafe { ffi::jm_set_paused(paused as c_int) }
    }

    pub fn is_paused(&self) -> bool {
        unsafe { ffi::jm_get_paused() != 0 }
    }

    /// Pauses, then plays on with each frame until the pattern's next throw has been made, and stays paused.
    pub fn play_to_next_throw(&self) {
        self.gl(|| unsafe { ffi::jm_play_to_next_throw() })
    }

    /// Whether it is still playing on to the next throw.
    pub fn is_stepping(&self) -> bool {
        unsafe { ffi::jm_get_stepping() != 0 }
    }

    /// Pauses and moves on one frame (a 60th of a second at the speed set), drawing it.
    pub fn next_frame(&self) {
        self.gl(|| unsafe { ffi::jm_next_frame() })
    }

    /// Pins the animation clock (fps > 0) for reproducible frames; 0 goes back to wall-clock time.
    pub fn set_fixed_frame_rate(&self, fps: f32) {
        self.gl(|| unsafe { ffi::jm_set_fixed_framerate(fps) })
    }

    // Pattern

    /// False, keeping the current pattern, when no engine juggles `site`. `hr` and `dr` are a pattern file's
    /// height and dwell ratios (0.17 and 0.5 by default).
    pub fn set_pattern(&self, name: &str, site: &str, hr: f32, dr: f32) -> bool {
        let (name, site) = (c(name), c(site));
        self.gl(|| unsafe { ffi::jm_set_pattern_ex(name.as_ptr(), site.as_ptr(), hr, dr) == 1 })
    }

    pub fn set_style(&self, style: &str) {
        let style = c(style);
        self.gl(|| unsafe { ffi::jm_set_style(style.as_ptr()) })
    }

    /// A pattern file's style, as rows of catch x, catch y, throw x, throw y, for `set_style` to find by name.
    pub fn define_style(&self, name: &str, rows: &[i8]) {
        let name = c(name);
        let count = c_int::try_from(rows.len() / 4).unwrap_or(0).min(255);
        if count > 0 {
            self.gl(|| unsafe { ffi::jm_define_style(name.as_ptr(), rows.as_ptr(), count) })
        }
    }

    pub fn pattern_name(&self) -> String {
        unsafe { owned(ffi::jm_get_pattern_name()) }.unwrap_or_default()
    }

    pub fn style(&self) -> String {
        unsafe { owned(ffi::jm_get_style()) }.unwrap_or_default()
    }

    pub fn engine_type(&self) -> EngineType {
        engine_type(unsafe { ffi::jm_get_engine() })
    }

    /// The engine `set_pattern` picked for the current pattern.
    pub fn pattern_engine_type(&self) -> EngineType {
        engine_type(unsafe { ffi::jm_get_pattern_engine() })
    }

    /// Juggles the current pattern with `engine` if it can, keeping the style; true if it does.
    pub fn set_engine_type(&self, engine: EngineType) -> bool {
        let e = match engine {
            EngineType::JuggleMaster => ffi::JM_ENGINE_JUGGLEMASTER,
            EngineType::JuggleSaver => ffi::JM_ENGINE_JUGGLESAVER,
        };
        self.gl(|| unsafe { ffi::jm_set_engine(e) == 1 })
    }

    /// Whether both engines juggle the current pattern.
    pub fn can_switch_engine(&self) -> bool {
        unsafe { ffi::jm_can_switch_engine() == 1 }
    }

    pub fn speed(&self) -> f32 {
        unsafe { ffi::jm_get_speed() }
    }

    pub fn set_speed(&self, speed: f32) {
        self.gl(|| unsafe { ffi::jm_set_speed(speed) })
    }

    /// Whether `set_pattern` would take `site`.
    pub fn is_valid_pattern(&self, site: &str) -> bool {
        let site = c(site);
        unsafe { ffi::jm_is_valid_pattern(site.as_ptr()) == 1 }
    }

    /// Whether the JuggleMaster engine juggles `site`.
    pub fn is_valid_jm_pattern(&self, site: &str) -> bool {
        let site = c(site);
        unsafe { ffi::jm_is_valid_jm_pattern(site.as_ptr()) == 1 }
    }

    /// Whether the JuggleSaver engine juggles `site`.
    pub fn is_valid_js_pattern(&self, site: &str) -> bool {
        let site = c(site);
        unsafe { ffi::jm_is_valid_js_pattern(site.as_ptr()) == 1 }
    }

    /// The generator's patterns for `jm_generate`'s arguments, as its JSON:
    /// `{"patterns":[{"site":"744","ground":1},...],"more":0}`.
    pub fn generate(&self, args: &crate::core::GeneratorArgs) -> String {
        let a = args;
        self.gl(|| unsafe {
            owned(ffi::jm_generate(
                a.kind,
                a.objects,
                a.max_period,
                a.max_throw,
                a.multiplex,
                a.bounce,
                a.flags,
                a.limit,
            ))
        })
        .unwrap_or_default()
    }

    /// The site's throws as text, equal for two sites juggling the same pattern; "" for an invalid site.
    pub fn pattern_key(&self, site: &str) -> String {
        let site = c(site);
        unsafe { owned(ffi::jm_get_pattern_key(site.as_ptr())) }.unwrap_or_default()
    }

    /// The siteswap shown, and the current throw in it as a byte range.
    pub fn site(&self) -> (String, std::ops::Range<usize>) {
        let site = unsafe { owned(ffi::jm_get_site()) }.unwrap_or_default();
        let start = unsafe { ffi::jm_get_sitepos_start() }.max(0) as usize;
        let stop = unsafe { ffi::jm_get_sitepos_stop() }.max(0) as usize;
        let stop = stop.min(site.len());
        (site, start.min(stop)..stop)
    }

    /// How many rows the siteswap display has: one, or one per juggler for passing patterns written per juggler.
    pub fn site_rows(&self) -> usize {
        unsafe { ffi::jm_get_site_rows() }.max(1) as usize
    }

    /// A row's site and the throw being made in it, as a byte range, when the display has several rows.
    pub fn row_site(&self, row: usize) -> (String, std::ops::Range<usize>) {
        let row = c_int::try_from(row).unwrap_or(c_int::MAX);
        let site = unsafe { owned(ffi::jm_get_row_site(row)) }.unwrap_or_default();
        let start = unsafe { ffi::jm_get_row_sitepos_start(row) };
        let stop = unsafe { ffi::jm_get_row_sitepos_stop(row) };
        (site, span(start, stop))
    }

    /// In a routine, the part being juggled, as a byte range of the site; None otherwise.
    pub fn part(&self) -> Option<std::ops::Range<usize>> {
        let (start, stop) = unsafe { (ffi::jm_get_part_start(), ffi::jm_get_part_stop()) };
        (stop > start).then(|| span(start, stop))
    }

    /// In a routine, the throw a juggler is making in the part; None where there is none.
    pub fn part_throw(&self, juggler: usize) -> Option<std::ops::Range<usize>> {
        let juggler = c_int::try_from(juggler).ok()?;
        let (start, stop) = unsafe {
            (
                ffi::jm_get_part_throw_start(juggler),
                ffi::jm_get_part_throw_stop(juggler),
            )
        };
        (stop > start).then(|| span(start, stop))
    }

    /// A juggler's body colour as 0xRRGGBB, whether or not the jugglers are coloured.
    pub fn body_color(&self, juggler: usize) -> u32 {
        let juggler = c_int::try_from(juggler).unwrap_or(0);
        unsafe { ffi::jm_get_juggler_color(juggler) as u32 }
    }

    /// A JuggleSaver site as the siteswap display shows it, without what styles its throws; unchanged for
    /// JuggleMaster's.
    pub fn shown_site(&self, site: &str) -> String {
        let site_c = c(site);
        unsafe { owned(ffi::jm_shown_site(site_c.as_ptr())) }.unwrap_or_else(|| site.to_owned())
    }

    /// Where byte `pos` of `site` falls in `shown_site(site)`.
    pub fn shown_site_pos(&self, site: &str, pos: usize) -> usize {
        let site = c(site);
        let pos = c_int::try_from(pos).unwrap_or(c_int::MAX);
        unsafe { ffi::jm_shown_site_pos(site.as_ptr(), pos) }.max(0) as usize
    }

    /// The ladder/causal diagram's period as JSON ("{}" when there is none).
    pub fn diagram(&self) -> String {
        unsafe { owned(ffi::jm_get_diagram()) }.unwrap_or_else(|| "{}".into())
    }

    /// The current pattern as a sheet to read and print, as JSON ("{}" when there is none).
    pub fn pattern_sheet(&self) -> String {
        unsafe { owned(ffi::jm_get_pattern_sheet()) }.unwrap_or_else(|| "{}".into())
    }

    /// The objects `site` juggles, 0 if no engine juggles it; changes nothing.
    pub fn object_count(&self, site: &str) -> usize {
        let site = c(site);
        unsafe { ffi::jm_get_object_count(site.as_ptr()) }.max(0) as usize
    }

    /// The clock on the diagram, in beats.
    pub fn diagram_time(&self) -> f32 {
        unsafe { ffi::jm_get_diagram_time() }
    }

    /// The objects as juggled now, for colouring the diagram, as JSON.
    pub fn diagram_objects(&self) -> String {
        unsafe { owned(ffi::jm_get_diagram_objects()) }.unwrap_or_else(|| "[]".into())
    }

    // Rendering and camera

    pub fn set_render_mode(&self, mode: RenderMode) {
        let m = match mode {
            RenderMode::TwoD => ffi::JM_RENDER_2D,
            RenderMode::ThreeD => ffi::JM_RENDER_3D,
        };
        self.gl(|| unsafe { ffi::jm_set_render_mode(m) })
    }

    /// The objects juggled: `JM_OBJECT_DEFAULT` (the site's own), a kind (`JM_OBJECT_BALL`, `_CLUB`, `_RING`) or
    /// `JM_OBJECT_FISH`.
    pub fn set_object_type(&self, kind: i32) {
        self.gl(|| unsafe { ffi::jm_set_object_type(kind) })
    }

    pub fn object_type(&self) -> i32 {
        unsafe { ffi::jm_get_object_type() }
    }

    /// The kinds of object juggled now: balls, clubs and rings (`JM_OBJECT_*`), in that order.
    pub fn object_kinds(&self) -> Vec<i32> {
        let bits = unsafe { ffi::jm_get_object_kinds() };
        [ffi::JM_OBJECT_BALL, ffi::JM_OBJECT_CLUB, ffi::JM_OBJECT_RING]
            .into_iter()
            .filter(|&kind| bits & (1 << kind) != 0)
            .collect()
    }

    /// How the objects of a kind look: `JM_STYLE_RANDOM` or one of the kind's styles (jm_capi.h).
    pub fn set_object_style(&self, kind: i32, style: i32) {
        self.gl(|| unsafe { ffi::jm_set_object_style(kind, style) })
    }

    /// A library pattern's own object style (its `objectStyle`), or None; setting a pattern clears it.
    pub fn set_pattern_object_style(&self, style: Option<&str>) {
        let style = c(style.unwrap_or(""));
        self.gl(|| unsafe { ffi::jm_set_pattern_object_style(style.as_ptr()) })
    }

    pub fn set_club_decoration(&self, decoration: i32) {
        self.gl(|| unsafe { ffi::jm_set_club_decoration(decoration) })
    }

    pub fn set_hands(&self, on: bool) {
        self.gl(|| unsafe { ffi::jm_set_hands(on as c_int) })
    }

    pub fn set_juggler_colors(&self, on: bool) {
        self.gl(|| unsafe { ffi::jm_set_juggler_colors(on as c_int) })
    }

    pub fn set_smooth_changes(&self, on: bool) {
        self.gl(|| unsafe { ffi::jm_set_smooth_changes(on as c_int) })
    }

    /// Off (0), on (1) or for patterns that bounce (2).
    pub fn set_floor(&self, mode: i32) {
        self.gl(|| unsafe { ffi::jm_set_floor(mode) })
    }

    pub fn set_shadows(&self, mode: i32) {
        self.gl(|| unsafe { ffi::jm_set_shadows(mode) })
    }

    pub fn set_legs(&self, mode: i32) {
        self.gl(|| unsafe { ffi::jm_set_legs(mode) })
    }

    pub fn set_object_coloring(&self, mode: i32) {
        self.gl(|| unsafe { ffi::jm_set_object_coloring(mode) })
    }

    pub fn set_stage(&self, stage: i32) {
        self.gl(|| unsafe { ffi::jm_set_stage(stage) })
    }

    pub fn set_trails(&self, mode: i32) {
        self.gl(|| unsafe { ffi::jm_set_trails(mode) })
    }

    pub fn set_feed_width(&self, width: i32) {
        self.gl(|| unsafe { ffi::jm_set_feed_width(width) })
    }

    pub fn set_camera_preset(&self, preset: CameraPreset) {
        let p = match preset {
            CameraPreset::Front => ffi::JM_CAMERA_FRONT,
            CameraPreset::Left => ffi::JM_CAMERA_LEFT,
            CameraPreset::Back => ffi::JM_CAMERA_BACK,
            CameraPreset::Right => ffi::JM_CAMERA_RIGHT,
            CameraPreset::High => ffi::JM_CAMERA_HIGH,
            CameraPreset::Top => ffi::JM_CAMERA_TOP,
        };
        self.gl(|| unsafe { ffi::jm_set_camera_preset(p) })
    }

    /// Turns the camera by a drag across `dx` of the view's width and `dy` of its height.
    pub fn orbit(&self, dx: f32, dy: f32) {
        self.gl(|| unsafe { ffi::jm_orbit_camera(dx, dy) })
    }

    /// Slides the scene by a drag across `dx` and `dy` of the view's height, keeping the camera's angle.
    pub fn pan(&self, dx: f32, dy: f32) {
        self.gl(|| unsafe { ffi::jm_pan_camera(dx, dy) })
    }

    /// Zooms in (positive) or out by `delta`; the engine keeps the zoom within its range.
    pub fn zoom(&self, delta: f32) {
        self.gl(|| unsafe { ffi::jm_zoom(delta) })
    }

    pub fn reset_zoom(&self) {
        self.gl(|| unsafe { ffi::jm_reset_zoom() })
    }

    /// 0 for the framed view; positive zoomed in.
    pub fn zoom_level(&self) -> f32 {
        unsafe { ffi::jm_get_zoom() }
    }

    /// Whether a camera change (a preset, a reset, a follow, a tour starting) is still easing in.
    pub fn is_camera_moving(&self) -> bool {
        unsafe { ffi::jm_get_camera_moving() != 0 }
    }

    /// Sets how the camera moves on its own while the pattern plays (`JM_MOTION_*`).
    pub fn set_camera_motion(&self, motion: i32) {
        self.gl(|| unsafe { ffi::jm_set_camera_motion(motion) })
    }

    /// How the camera moves on its own; `JM_MOTION_STILL` once a preset or turning the camera stopped it.
    pub fn camera_motion(&self) -> i32 {
        unsafe { ffi::jm_get_camera_motion() }
    }

    /// Whether the camera is on a tour (glide, sweep, zoom or random), which goes on through new patterns.
    pub fn on_tour(&self) -> bool {
        self.camera_motion() >= ffi::JM_MOTION_GLIDE
    }

    /// Whom the camera follows: `JM_FOLLOW_OFF`, `JM_FOLLOW_ALL` or `JM_FOLLOW_JUGGLER` + the juggler.
    pub fn set_follow(&self, follow: i32) {
        self.gl(|| unsafe { ffi::jm_set_follow(follow) })
    }

    pub fn follow(&self) -> i32 {
        unsafe { ffi::jm_get_follow() }
    }

    // Jugglers

    /// Jugglers sharing the current pattern; 1 for solo patterns.
    pub fn juggler_count(&self) -> usize {
        unsafe { ffi::jm_get_juggler_count() }.max(1) as usize
    }

    /// Whether the pattern is a feed (one juggler passing to several).
    pub fn is_feed(&self) -> bool {
        unsafe { ffi::jm_get_is_feed() == 1 }
    }

    /// How many feed widths there are: 0 (narrowest) to this less one (widest).
    pub fn feed_width_count(&self) -> i32 {
        unsafe { ffi::jm_get_feed_width_count() }
    }

    /// How far apart the jugglers being fed stand at a feed width, in metres.
    pub fn feed_width_metres(&self, width: i32) -> f32 {
        unsafe { ffi::jm_get_feed_width_metres(width) }
    }

    /// A juggler's body colour as 0xRRGGBB, when several jugglers get different colours.
    pub fn juggler_color(&self, juggler: usize) -> Option<u32> {
        let on = unsafe { ffi::jm_get_juggler_colors() } != 0;
        let juggler = c_int::try_from(juggler).ok()?;
        on.then(|| unsafe { ffi::jm_get_juggler_color(juggler) } as u32)
    }
}

/// `start..stop` from the engine, negative values as 0.
fn span(start: c_int, stop: c_int) -> std::ops::Range<usize> {
    let (start, stop) = (start.max(0) as usize, stop.max(0) as usize);
    start.min(stop)..stop
}

fn engine_type(raw: c_int) -> EngineType {
    if raw == ffi::JM_ENGINE_JUGGLESAVER {
        EngineType::JuggleSaver
    } else {
        EngineType::JuggleMaster
    }
}
