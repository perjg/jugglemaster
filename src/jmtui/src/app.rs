//! The interactive terminal app: the juggler fills the screen above the quick bar, the menu panel on its left
//! while it is open.

use std::collections::hash_map::RandomState;
use std::collections::HashMap;
use std::hash::{BuildHasher, Hasher};
use std::io::{self, Write};
use std::ops::Range;
use std::path::{Path, PathBuf};
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

use ratatui::buffer::CellDiffOption;
use ratatui::crossterm::cursor::Show;
use ratatui::crossterm::event::{
    self, DisableMouseCapture, EnableMouseCapture, Event, KeyCode, KeyEvent, KeyEventKind, KeyModifiers, MouseButton,
    MouseEvent, MouseEventKind,
};
use ratatui::crossterm::terminal;
use ratatui::crossterm::ExecutableCommand;
use ratatui::layout::{Constraint, Layout, Rect};
use ratatui::prelude::CrosstermBackend;
use ratatui::style::{Color, Style};
use ratatui::text::Span;
use ratatui::widgets::{Block, Borders, Clear};
use ratatui::{Frame as TuiFrame, Terminal};
use serde_json::Value;

use crate::blocks::{self, Blocks};
use crate::core;
use crate::diagram::{self, Coloring, Look, Mode, Side};
use crate::engine::{CameraPreset, Engine, EngineType, Error, Frame};
use crate::ffi;
use crate::generator::{Generator, GeneratorResult};
use crate::graphics::{self, Encoder, Placement, Protocol};
use crate::halfblock::{self, HalfBlocks};
use crate::keys::{self, Command};
use crate::library::{Catalog, Pattern};
use crate::menu::{self, Choice, Export, Field, Menu, Outcome, Pick, Slider, Tab, Toggle, Validation};
use crate::output::{Output, Sink};
use crate::player::{self, Player, Refused};
use crate::quickbar::{self, Act, Bar, Control, Popup, Status, SPEED_STEPS};
use crate::recent::{self, RecentPattern, RecentSiteswap};
use crate::retro::{self, Retro};
use crate::settings::{self, AppSettings, Remembered};
use crate::sheet::{self, Kind, Sheet};
use crate::stage::{Overlays, Row};
use crate::stats::{Stage, Stats};
use crate::strings::{strings, Strings};

pub use crate::quickbar::speed_label;

/// Which renderer to start with.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum RendererChoice {
    /// The one saved for this terminal, else the one it draws best with ([`default_renderer`]).
    Auto,
    /// Images, or an error when the terminal shows none.
    Image,
    HalfBlock,
    Sextant,
    Octant,
    Retro,
    /// One image protocol, without asking the terminal.
    Forced(Protocol),
}

impl RendererChoice {
    pub fn parse(text: &str) -> Option<Self> {
        Some(match text {
            "auto" => Self::Auto,
            "image" => Self::Image,
            "halfblock" | "half-block" | "halfblocks" => Self::HalfBlock,
            "sextant" | "sextants" => Self::Sextant,
            "octant" | "octants" => Self::Octant,
            "retro" => Self::Retro,
            "kitty" => Self::Forced(Protocol::Kitty),
            "iterm2" => Self::Forced(Protocol::Iterm2),
            "sixel" => Self::Forced(Protocol::Sixel),
            _ => return None,
        })
    }

    /// The renderer to start with: the one asked for, else the one saved for this terminal (unless it is images
    /// and the terminal shows none), else the terminal's `default`.
    pub fn renderer(self, images: bool, saved: Option<Renderer>, default: Renderer) -> Renderer {
        match self {
            Self::Image | Self::Forced(_) => Renderer::Image,
            Self::HalfBlock => Renderer::HalfBlocks,
            Self::Sextant => Renderer::Sextants,
            Self::Octant => Renderer::Octants,
            Self::Retro => Renderer::Retro,
            Self::Auto => match saved {
                Some(Renderer::Image) if !images => default,
                Some(saved) => saved,
                None => default,
            },
        }
    }
}

/// How the juggler is drawn.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Renderer {
    /// The renderer's frames as images.
    Image,
    /// Two pixels a cell, in colour.
    HalfBlocks,
    /// Six pixels a cell in two colours each (Unicode 13's sextants); never the default, as the font may lack them.
    Sextants,
    /// Eight pixels a cell in two colours each (Unicode 16's octants); never the default either.
    Octants,
    /// The flat 2D view as ASCII art, after aajm.
    Retro,
}

impl Renderer {
    /// Its name in app.json.
    pub fn id(self) -> &'static str {
        match self {
            Self::Image => "image",
            Self::HalfBlocks => "halfblock",
            Self::Sextants => "sextant",
            Self::Octants => "octant",
            Self::Retro => "retro",
        }
    }

    /// Every renderer, in the order `g` goes through them.
    pub const ALL: [Self; 5] = [
        Self::Image,
        Self::HalfBlocks,
        Self::Sextants,
        Self::Octants,
        Self::Retro,
    ];

    pub fn of(id: &str) -> Option<Self> {
        Self::ALL.into_iter().find(|r| r.id() == id)
    }

    /// The renderers a terminal offers: images only where it shows them.
    pub fn offered(images: bool) -> impl Iterator<Item = Self> {
        Self::ALL.into_iter().filter(move |r| *r != Self::Image || images)
    }

    /// The one `g` goes to next: image, half-blocks, sextants, octants, retro and round again, past images where
    /// the terminal shows none.
    pub fn next(self, images: bool) -> Self {
        let at = Self::ALL.iter().position(|&r| r == self).unwrap_or(0);
        (1..=Self::ALL.len())
            .map(|i| Self::ALL[(at + i) % Self::ALL.len()])
            .find(|&r| r != Self::Image || images)
            .unwrap_or(Self::HalfBlocks)
    }

    /// The blocks a cell is split into, for sextants and octants.
    fn blocks(self) -> Option<blocks::Kind> {
        match self {
            Self::Sextants => Some(blocks::Kind::Sextants),
            Self::Octants => Some(blocks::Kind::Octants),
            _ => None,
        }
    }

    /// Its name as shown, an image's with the protocol.
    pub fn name(self, protocol: Option<Protocol>, s: &Strings) -> String {
        match (self, protocol) {
            (Self::Image, Some(protocol)) => format!("{} ({})", s.image, protocol.name()),
            (Self::Image, None) => s.image.to_owned(),
            (Self::HalfBlocks, _) => s.half_blocks.to_owned(),
            (Self::Sextants, _) => s.sextants.to_owned(),
            (Self::Octants, _) => s.octants.to_owned(),
            (Self::Retro, _) => s.retro.to_owned(),
        }
    }

    /// Its name as a title, as the quick bar shows it: capitalised, without what is in brackets.
    pub fn title(self, s: &Strings) -> String {
        let name = self.name(None, s);
        let name = name.split(" (").next().unwrap_or("");
        let mut chars = name.chars();
        chars
            .next()
            .map_or_else(String::new, |c| c.to_uppercase().chain(chars).collect())
    }
}

/// The renderer a terminal draws best with, given its image `protocol` and environment `var`. Kitty graphics
/// replaces one image in place, so images run smoothly; iTerm2 inline images and Sixel draw a new image over the
/// cells each frame, which flickers, so half-blocks. Without images, half-blocks send a 24-bit colour for every
/// cell, too much text for Terminal.app and wrong colours where there is no 24-bit colour, so retro there.
pub fn default_renderer(protocol: Option<Protocol>, var: impl Fn(&str) -> Option<String>) -> Renderer {
    match protocol {
        Some(Protocol::Kitty) => Renderer::Image,
        Some(Protocol::Iterm2 | Protocol::Sixel) => Renderer::HalfBlocks,
        None => {
            let apple = var("TERM_PROGRAM").is_some_and(|t| t == "Apple_Terminal");
            let truecolor = var("COLORTERM").is_some_and(|c| c == "truecolor" || c == "24bit")
                || var("TERM").is_some_and(|t| t.ends_with("-direct"));
            if apple || !truecolor {
                Renderer::Retro
            } else {
                Renderer::HalfBlocks
            }
        }
    }
}

/// The terminal the renderer chosen is remembered for: tmux or screen inside them (what they pass on is the same
/// whichever terminal they run in), else `TERM_PROGRAM`, else `TERM`.
pub fn terminal_id(var: impl Fn(&str) -> Option<String>) -> String {
    let term = var("TERM").filter(|t| !t.is_empty());
    if var("TMUX").is_some() {
        return "tmux".into();
    }
    if var("STY").is_some() || term.as_deref().is_some_and(|t| t.starts_with("screen")) {
        return "screen".into();
    }
    var("TERM_PROGRAM")
        .filter(|t| !t.is_empty())
        .or(term)
        .unwrap_or_else(|| "unknown".into())
}

/// The next step up (`up`) or down from a multiple that may lie between steps; past the last step, the last.
pub fn step_speed(multiple: f64, up: bool) -> f64 {
    const EPSILON: f64 = 0.001;
    let mut steps = SPEED_STEPS.iter().copied();
    if up {
        steps
            .find(|&s| s > multiple + EPSILON)
            .unwrap_or(SPEED_STEPS[SPEED_STEPS.len() - 1])
    } else {
        steps.rfind(|&s| s < multiple - EPSILON).unwrap_or(SPEED_STEPS[0])
    }
}

/// Frame rates: half-blocks are cheap to send; images are large, so they get fewer.
const HALFBLOCK_FPS: u32 = 60;
const IMAGE_FPS: u32 = 30;
/// How often the screen is redrawn while paused and nothing changes.
const IDLE: Duration = Duration::from_millis(250);

/// A cell's size in pixels when neither the window size nor the terminal tells.
const FALLBACK_CELL: (u16, u16) = (10, 20);

/// The image frame size for `cols` x `rows` cells of `cell` pixels; terminals that scale images get at most
/// `max_pixels`, which they scale up.
pub fn image_size(protocol: Protocol, cols: u16, rows: u16, cell: (u16, u16), max_pixels: u64) -> (u32, u32) {
    let (mut w, mut h) = (u32::from(cols) * u32::from(cell.0), u32::from(rows) * u32::from(cell.1));
    if protocol.scales() {
        let pixels = u64::from(w) * u64::from(h);
        if pixels > max_pixels {
            let scale = (max_pixels as f64 / pixels as f64).sqrt();
            w = (f64::from(w) * scale) as u32;
            h = (f64::from(h) * scale) as u32;
        }
    } else {
        // Sixel draws in bands of six rows; a partial band could spill into the line below.
        h -= h % 6;
    }
    (w.max(1), h.max(1))
}

/// The original pattern files the library was made from, which About saves.
const ORIGINAL_JM: &[u8] = include_bytes!(concat!(env!("CARGO_MANIFEST_DIR"), "/../../data/patterns.jm"));
const ORIGINAL_JS: &[u8] = include_bytes!(concat!(env!("CARGO_MANIFEST_DIR"), "/../../data/moresites.txt"));

/// The menu panel's width beside the juggler, and the least the juggler keeps beside it; narrower terminals give
/// the panel the whole width (the Mac's compact layout).
const PANEL_WIDTH: (u16, u16) = (36, 56);
const STAGE_MIN_WIDTH: u16 = 40;

/// Where the menu panel goes.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum PanelPlace {
    None,
    /// Beside the juggler, this many columns.
    Side(u16),
    /// The whole width.
    Full,
}

impl PanelPlace {
    fn for_width(open: bool, width: u16) -> Self {
        if !open {
            return Self::None;
        }
        let panel = (width * 2 / 5).clamp(PANEL_WIDTH.0, PANEL_WIDTH.1);
        if width < panel + STAGE_MIN_WIDTH {
            Self::Full
        } else {
            Self::Side(panel)
        }
    }
}

/// The camera presets in the apps' order: the camera commands 1 to 6 choose them.
pub const CAMERAS: [CameraPreset; 6] = [
    CameraPreset::Left,
    CameraPreset::Front,
    CameraPreset::Right,
    CameraPreset::High,
    CameraPreset::Back,
    CameraPreset::Top,
];

/// The object type after the one shown, round those offered: the pattern's own objects first where it has
/// them (`own`), then balls, clubs and rings.
pub fn next_object_type(current: i32, own: bool) -> i32 {
    let mut types = Vec::with_capacity(4);
    if own {
        types.push(ffi::JM_OBJECT_DEFAULT);
    }
    types.extend([ffi::JM_OBJECT_BALL, ffi::JM_OBJECT_CLUB, ffi::JM_OBJECT_RING]);
    let shown = match current {
        ffi::JM_OBJECT_FISH => ffi::JM_OBJECT_CLUB,
        ffi::JM_OBJECT_DEFAULT if !own => ffi::JM_OBJECT_BALL,
        other => other,
    };
    let next = types.iter().position(|&t| t == shown).map_or(0, |i| i + 1);
    types[next % types.len()]
}

/// The diagram after `current`: none, ladder, causal.
pub fn next_diagram(current: &str) -> &'static str {
    match current {
        "" => "ladder",
        "ladder" => "causal",
        _ => "",
    }
}

/// How long a pattern's name stays at the top after a switch to it.
const TITLE_TIME: Duration = Duration::from_secs(5);

/// The apps' zoom range.
const ZOOM_RANGE: (f32, f32) = (-0.8, 0.9);

/// The apps' zoom steps: in by a little, out by more, and a step towards the framed view (0) stops there, so
/// out then in comes back to it. The result stays in the apps' range.
pub fn zoom_step(zoom: f32, zoom_in: bool) -> f32 {
    const STEP: f32 = 0.05;
    const OUT_STEP: f32 = 0.2;
    const RANGE: (f32, f32) = ZOOM_RANGE;
    let delta = if zoom_in {
        if zoom < -0.005 {
            OUT_STEP.min(-zoom)
        } else {
            STEP
        }
    } else if zoom > 0.005 {
        -STEP.min(zoom)
    } else {
        -OUT_STEP
    };
    (zoom + delta).clamp(RANGE.0, RANGE.1) - zoom
}

/// The Mac's wheel zoom for a line of scrolling, which is what a terminal sends a wheel event for.
const WHEEL_ZOOM: f32 = 0.02;

/// What a mouse event does.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum MouseAction {
    None,
    /// A press on the juggler starts a drag; one with the right or middle button pans.
    Grab {
        pan: bool,
    },
    /// The camera turns by a drag across these shares of the view's width and height.
    Turn(f32, f32),
    /// The scene slides by a drag across these shares of the view's height.
    Pan(f32, f32),
    Release,
    Zoom {
        zoom_in: bool,
    },
}

/// A drag on the juggler: the cell it last moved to, whether its button pans (right or middle), and whether it
/// moved since the left button went down (else its release completes a click).
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Drag {
    pub at: (u16, u16),
    pub pan: bool,
    pub left: bool,
    pub moved: bool,
}

impl Drag {
    pub fn new(at: (u16, u16), pan: bool, left: bool) -> Self {
        Self {
            at,
            pan,
            left,
            moved: false,
        }
    }
}

/// What a mouse event at `(col, row)` does, as on the Mac: dragging on the view turns the camera from the cell
/// the drag last moved to, dragging with the right or middle button or with Shift held pans (a cell `aspect` times
/// as wide as tall), the wheel zooms over the view.
pub fn mouse_action(mouse: &MouseEvent, view: Rect, dragging: Option<Drag>, aspect: f32) -> MouseAction {
    let (col, row) = (mouse.column, mouse.row);
    let on_view = view.contains((col, row).into());
    match mouse.kind {
        MouseEventKind::Down(MouseButton::Left) if on_view => MouseAction::Grab { pan: false },
        MouseEventKind::Down(MouseButton::Right | MouseButton::Middle) if on_view => MouseAction::Grab { pan: true },
        MouseEventKind::Drag(_) => match dragging {
            Some(drag) if view.width > 0 && view.height > 0 => {
                let (dx, dy) = (
                    f32::from(col) - f32::from(drag.at.0),
                    f32::from(row) - f32::from(drag.at.1),
                );
                let height = f32::from(view.height);
                if drag.pan || mouse.modifiers.contains(KeyModifiers::SHIFT) {
                    MouseAction::Pan(dx * aspect / height, dy / height)
                } else {
                    MouseAction::Turn(dx / f32::from(view.width), dy / height)
                }
            }
            _ => MouseAction::None,
        },
        MouseEventKind::Up(_) if dragging.is_some() => MouseAction::Release,
        MouseEventKind::ScrollUp if on_view => MouseAction::Zoom { zoom_in: true },
        MouseEventKind::ScrollDown if on_view => MouseAction::Zoom { zoom_in: false },
        _ => MouseAction::None,
    }
}

/// How long a message stays above the quick bar.
const MESSAGE_TIME: Duration = Duration::from_secs(4);
/// How long the help hint shows, the once it does.
const HINT_TIME: Duration = Duration::from_secs(8);
/// While Randomize runs, the quick bar hides after this long without input.
const IDLE_DELAY: Duration = Duration::from_secs(4);
/// Two clicks on one cell this close together are a double click.
const DOUBLE_CLICK: Duration = Duration::from_millis(500);

struct Message {
    text: String,
    error: bool,
    /// Cut short at its start rather than its end (a path, whose end says the most).
    keep_end: bool,
    until: Instant,
}

/// A quick bar popup: what it holds, the stop the keyboard is on (line, stop) and the first line shown.
struct QuickPopup {
    popup: Popup,
    focus: Option<(usize, usize)>,
    top: usize,
}

impl QuickPopup {
    fn new(popup: Popup) -> Self {
        Self {
            popup,
            focus: None,
            top: 0,
        }
    }
}

/// The quick bar as last drawn: the line, where it starts, its row.
struct BarShown {
    bar: Bar,
    x: u16,
    y: u16,
    /// The strip in the line above the bar while paused, and where it starts.
    strip: Option<(quickbar::Line, u16, u16)>,
}

impl BarShown {
    /// The bar's stops, then the strip's: the keyboard goes along them in that order.
    fn stops(&self) -> Vec<&quickbar::Stop> {
        let strip = self.strip.iter().flat_map(|(line, ..)| line.stops.iter());
        self.bar.line.stops.iter().chain(strip).collect()
    }
}

/// A popup as last drawn: its box, the cells its lines start in, the lines and the first shown.
struct PopupShown {
    area: Rect,
    inner: Rect,
    lines: Vec<quickbar::Line>,
    top: usize,
}

impl PopupShown {
    /// The line and stop at a cell.
    fn stop_at(&self, (col, row): (u16, u16)) -> Option<(usize, usize)> {
        if !self.inner.contains((col, row).into()) {
            return None;
        }
        let line = self.top + usize::from(row - self.inner.y);
        let stop = self.lines.get(line)?.stop_at(col - self.inner.x)?;
        Some((line, stop))
    }
}

/// A site as the siteswap display shows it, and where each byte of the engine's site falls in it.
struct ShownSite {
    text: String,
    positions: Vec<usize>,
}

struct App {
    engine: Engine,
    player: Player,
    remembered: Remembered,
    /// The query last saved, to save again only on change.
    saved_query: String,
    save_failed: bool,
    /// The sheet up over the juggler and the menu, which takes the keys and the mouse (`isShowingSheet`).
    sheet: Option<Sheet>,
    /// The folder the pattern sheet was last saved in, typed in it.
    sheet_folder: String,
    menu: Option<Menu>,
    /// The menu as it was closed, its fields and choices kept for the next opening (the Mac's sidebar stays).
    parked_menu: Option<Menu>,
    generator: Generator,
    /// The search last made and the patterns it found.
    found: (String, Vec<&'static Pattern>),
    /// The siteswap last validated and what the engines say of it.
    validated: (String, Option<Validation>),
    /// The left button went down on the menu, so a drag along a slider is the menu's.
    menu_press: bool,
    message: Option<Message>,
    /// The sites shown, by engine and the engine's site.
    shown_sites: HashMap<(EngineType, String), ShownSite>,
    /// The name and site last juggled, and the title shown for a switch to them until it goes.
    shown_pattern: (String, String),
    title: Option<(String, Instant)>,
    frame: Frame,
    pixels: Vec<[u8; 3]>,
    /// Retro's cells, each as its four quarters' greys, and each one's character and colour.
    quarters: Vec<[u8; 4]>,
    glyphs: Vec<u8>,
    colors: Vec<[u8; 3]>,
    /// Sextants' or octants' cells.
    cells: Vec<blocks::Cell>,
    /// The terminal's output, with the writer thread; dropped before the screen is restored.
    output: Output,
    /// The image protocol the terminal speaks, if any.
    protocol: Option<Protocol>,
    /// What the renderer chosen is remembered under ([`terminal_id`]).
    terminal: String,
    renderer: Renderer,
    /// The cell size the terminal answered, for when the window size has no pixels.
    probed_cell: Option<(u16, u16)>,
    default_speed: f64,
    dragging: Option<Drag>,
    /// The last click on the juggler, for a double click.
    last_click: Option<(Instant, (u16, u16))>,
    /// The camera preset chosen last, by its place in the apps' order; None once the camera was moved.
    camera: Option<usize>,
    /// The diagram throw the animation pauses at and the diagram's clock when last looked at.
    pause_target: Option<(f64, f64)>,
    /// The diagram strip as last drawn: its cells, side and layout, for clicks on it.
    strip_shown: Option<(Rect, Side, Value)>,
    /// Where the left button went down on the strip, for a tap there.
    strip_press: Option<(u16, u16)>,
    /// The bar's row, also while the bar is hidden.
    bar_row: Option<u16>,
    /// The controls the bar showed last, whose change moves the keyboard's place in it.
    bar_fit: Vec<Control>,
    app_settings: AppSettings,
    app_settings_unsaved: bool,
    pinned: Vec<Control>,
    /// The quick bar's stop the keyboard is on, while the bar has the focus.
    bar_focus: Option<usize>,
    quick: Option<QuickPopup>,
    bar_shown: Option<BarShown>,
    popup_shown: Option<PopupShown>,
    /// The screen's width at the last draw, which the bar is fitted to.
    bar_width: u16,
    last_input: Instant,
    /// The hint shown above the bar, until when.
    hint: Option<(&'static str, Instant)>,
    /// The juggler's area last drawn, and whether as an image.
    shown: Option<(Rect, bool)>,
    /// When Randomize picks the next pattern.
    next_random: Option<Instant>,
    /// Something besides the animation changed since the last draw.
    dirty: bool,
    quit: bool,
    stats: Stats,
}

/// Set by SIGTERM, SIGHUP and SIGINT, which then quit like `q` does.
static STOPPED: AtomicBool = AtomicBool::new(false);

extern "C" fn stop(_signal: libc::c_int) {
    STOPPED.store(true, Ordering::Relaxed);
}

fn catch_stop_signals() {
    let handler = stop as extern "C" fn(libc::c_int) as libc::sighandler_t;
    for signal in [libc::SIGTERM, libc::SIGHUP, libc::SIGINT] {
        unsafe { libc::signal(signal, handler) };
    }
}

/// Exits once the terminal hangs up (an empty write fails with EIO): crossterm's reader would spin on it forever.
fn exit_when_terminal_closes() {
    std::thread::spawn(|| loop {
        std::thread::sleep(Duration::from_millis(500));
        let written = unsafe { libc::write(libc::STDOUT_FILENO, [0u8].as_ptr().cast(), 0) };
        if written < 0 && io::Error::last_os_error().raw_os_error() == Some(libc::EIO) {
            graphics::remove_local_objects();
            unsafe { libc::_exit(129) };
        }
    });
}

/// The terminal, written to through [`Output`].
type Tui = Terminal<CrosstermBackend<Sink>>;

/// Restores the terminal, mouse reporting included, when dropped, also on early returns and errors.
struct Screen(Tui);

impl Drop for Screen {
    fn drop(&mut self) {
        graphics::remove_local_objects();
        _ = io::stdout().execute(DisableMouseCapture);
        _ = io::stdout().execute(Show);
        ratatui::restore();
    }
}

/// A seed for Randomize's choices, different each call.
fn random_seed() -> u32 {
    let mut hasher = RandomState::new().build_hasher();
    let now = SystemTime::now().duration_since(UNIX_EPOCH).map_or(0, |d| d.as_nanos());
    hasher.write_u128(now);
    hasher.finish() as u32
}

/// The end of `text` that fits in `width` characters, so what is typed stays in view.
pub fn tail(text: &str, width: usize) -> String {
    let count = text.chars().count();
    text.chars().skip(count.saturating_sub(width)).collect()
}

/// The OSC 52 sequence that puts `text` on the clipboard.
pub fn osc52(text: &str) -> Vec<u8> {
    let mut out = b"\x1b]52;c;".to_vec();
    graphics::base64(text.as_bytes(), &mut out);
    out.push(0x07);
    out
}

/// `text` cut to `width` characters, an ellipsis ending it where it is cut.
pub fn shorten(text: &str, width: usize) -> String {
    if text.chars().count() <= width {
        return text.to_owned();
    }
    let mut out: String = text.chars().take(width.saturating_sub(1)).collect();
    out.push('…');
    out
}

/// `text` cut to `width` characters from its start, an ellipsis starting it where it is cut.
/// Whether Randomize's next pick, due `at`, comes `now`: none comes while paused.
fn randomize_due(at: Option<Instant>, now: Instant, paused: bool) -> bool {
    !paused && at.is_some_and(|at| now >= at)
}

/// When Randomize's next pick comes after playing on `now`: a whole `interval` later, while it runs.
fn after_resume(at: Option<Instant>, now: Instant, interval: Duration) -> Option<Instant> {
    at.map(|_| now + interval)
}

pub fn shorten_start(text: &str, width: usize) -> String {
    if text.chars().count() <= width {
        return text.to_owned();
    }
    format!("…{}", tail(text, width.saturating_sub(1)))
}

/// The pins to start with: those saved, with the controls added since that are pinned at first (Look once into
/// pins saved before it was a control, noted in app.json, and those not among the controls saved with the pins,
/// so that unpinning them sticks), else the default ones; and whether the settings changed.
pub fn start_pins(settings: &mut AppSettings) -> (Vec<Control>, bool) {
    let controls = quickbar::controls();
    let added = std::mem::replace(&mut settings.look_added, true);
    let Some(saved) = &settings.quickbar else {
        return (controls.default_pinned.clone(), !added);
    };
    let pinned = controls.pinned(saved, settings.quickbar_known.as_deref());
    let pinned = if added { pinned } else { controls.with_look(&pinned) };
    let (pins, known) = (quickbar::saved(&pinned), quickbar::saved(&controls.available));
    let changed = !added || *saved != pins || settings.quickbar_known.as_deref() != Some(known.as_str());
    settings.quickbar = Some(pins);
    settings.quickbar_known = Some(known);
    (pinned, changed)
}

/// The hint a start shows, noted as shown: where the shortcuts are the first time, how to change the look the
/// next time (one hint a start), then none.
pub fn next_hint(settings: &mut AppSettings, s: &Strings) -> Option<&'static str> {
    if !settings.help_hint {
        settings.help_hint = true;
        Some(s.help_hint)
    } else if !settings.look_hint {
        settings.look_hint = true;
        Some(s.look_hint)
    } else {
        None
    }
}

/// The front camera's place in the apps' order, the camera a pattern starts with.
const FRONT: usize = 1;

/// Juggles `link` (or the default pattern, with the remembered settings) until the user quits.
pub fn run(link: Option<&str>, choice: RendererChoice) -> Result<(), Error> {
    let engine = Engine::new(64, 64)?;
    engine.set_fixed_frame_rate(0.0);
    let library = Catalog::leak_embedded().map_err(|e| Error(format!("{}: {e}", strings().err_library)))?;
    let mut player = Player::new(&engine, Some(library));
    let config = settings::config_dir(|k| std::env::var(k).ok());
    let remembered = Remembered::load(config.clone());
    let mut app_settings = AppSettings::load(config);
    let (pinned, pins_changed) = start_pins(&mut app_settings);
    let query = remembered.merge(core::query_of(link.unwrap_or("")));
    player.load_or_default(&engine, core::state_from_query(&query))?;
    let default_speed = core::schema()
        .defaults
        .get("speed")
        .and_then(Value::as_f64)
        .filter(|s| *s > 0.0)
        .unwrap_or(1.0);

    catch_stop_signals();
    exit_when_terminal_closes();
    // Raw mode and the alternate screen, restored on a panic; all output goes through the writer thread.
    drop(ratatui::try_init().map_err(io_error)?);
    let hook = std::panic::take_hook();
    std::panic::set_hook(Box::new(move |info| {
        graphics::remove_local_objects();
        hook(info);
    }));
    let stats = Stats::from_env();
    let probe = graphics::probe(Duration::from_millis(500));
    let protocol = match choice {
        RendererChoice::Forced(p) => Some(p),
        _ => graphics::protocol_from_env(|k| std::env::var(k).ok()).or(probe.protocol()),
    };
    let encoder = protocol.map(|p| Encoder::new(p, probe.transfer()));
    let output = Output::new(encoder, stats.clone());
    let mut screen = Screen(Terminal::new(CrosstermBackend::new(output.sink())).map_err(io_error)?);
    io::stdout().execute(EnableMouseCapture).map_err(io_error)?;
    if choice == RendererChoice::Image && protocol.is_none() {
        drop(screen);
        return Err(Error(strings().err_no_images.into()));
    }
    let terminal = terminal_id(|k| std::env::var(k).ok());
    let saved = app_settings.renderers.get(&terminal).and_then(|id| Renderer::of(id));
    let default = default_renderer(protocol, |k| std::env::var(k).ok());
    let renderer = choice.renderer(protocol.is_some(), saved, default);

    let mut app = App {
        engine,
        player,
        remembered,
        saved_query: String::new(),
        save_failed: false,
        sheet: None,
        sheet_folder: std::env::current_dir().map_or_else(|_| ".".to_owned(), |d| d.display().to_string()),
        menu: None,
        parked_menu: None,
        generator: Generator::new(app_settings.generator.as_ref()),
        found: (String::new(), Vec::new()),
        validated: (String::new(), None),
        menu_press: false,
        message: None,
        shown_sites: HashMap::new(),
        shown_pattern: (String::new(), String::new()),
        title: None,
        frame: Frame::default(),
        pixels: Vec::new(),
        quarters: Vec::new(),
        glyphs: Vec::new(),
        colors: Vec::new(),
        cells: Vec::new(),
        output,
        protocol,
        terminal,
        renderer: Renderer::HalfBlocks,
        probed_cell: probe.cell,
        default_speed,
        dragging: None,
        last_click: None,
        camera: Some(FRONT),
        pause_target: None,
        strip_shown: None,
        strip_press: None,
        bar_row: None,
        bar_fit: Vec::new(),
        app_settings,
        app_settings_unsaved: false,
        pinned,
        bar_focus: None,
        quick: None,
        bar_shown: None,
        popup_shown: None,
        bar_width: 0,
        last_input: Instant::now(),
        hint: None,
        shown: None,
        next_random: None,
        dirty: true,
        quit: false,
        stats,
    };
    app.shown_pattern = app.pattern();
    app.set_renderer(renderer)?;
    if app.player.randomizing() {
        app.next_random = Some(Instant::now());
    }
    if pins_changed {
        app.save_app_settings();
    }
    app.show_hint_once();
    app.persist();
    let result = app.run(&mut screen.0);
    app.persist();
    if app.app_settings_unsaved {
        _ = app.app_settings.save();
    }
    let mut bytes = Vec::new();
    if let Some(protocol) = app.protocol {
        graphics::clear(protocol, &mut bytes);
    }
    _ = app.output.sink().write_all(&bytes);
    app.output.finish();
    drop(screen);
    app.stats.finish();
    result
}

impl App {
    fn run(&mut self, terminal: &mut Tui) -> Result<(), Error> {
        let mut next = Instant::now();
        while !self.quit && !STOPPED.load(Ordering::Relaxed) {
            let now = Instant::now();
            if randomize_due(self.next_random, now, self.engine.is_paused()) {
                self.pick_random();
            }
            // A terminal slower than the half-blocks' frame rate gets fewer frames rather than a growing queue.
            if !self.dirty && now >= next && !self.shows_image() && self.output.backlogged() {
                next = now + Duration::from_millis(2);
            }
            if self.dirty || now >= next {
                self.dirty = false;
                self.draw(terminal)?;
                let fps = if self.shows_image() { IMAGE_FPS } else { HALFBLOCK_FPS };
                // Playing on to the next throw, and a camera change easing in, take frames while paused.
                let still = !self.engine.is_stepping() && !self.engine.is_camera_moving();
                let interval = if self.engine.is_paused() && still {
                    IDLE
                } else {
                    Duration::from_secs(1) / fps
                };
                next = (now + interval).max(Instant::now());
            }
            if event::poll(next.saturating_duration_since(Instant::now())).map_err(io_error)? {
                self.handle(event::read().map_err(io_error)?)?;
                while !self.quit && event::poll(Duration::ZERO).map_err(io_error)? {
                    self.handle(event::read().map_err(io_error)?)?;
                }
                self.persist();
            }
        }
        Ok(())
    }

    /// Saves the remembered settings when they changed.
    fn persist(&mut self) {
        let query = self.player.query();
        if query == self.saved_query {
            return;
        }
        match self.remembered.save(&query) {
            Ok(()) => self.saved_query = query,
            // Shown once; the next change or quitting tries again.
            Err(_) if self.save_failed => {}
            Err(_) => {
                self.save_failed = true;
                self.show(strings().not_saved, true);
            }
        }
    }

    fn show(&mut self, text: impl Into<String>, error: bool) {
        self.message = Some(Message {
            text: text.into(),
            error,
            keep_end: false,
            until: Instant::now() + MESSAGE_TIME,
        });
    }

    /// The hint for this start ([`next_hint`]), shown for a while.
    fn show_hint_once(&mut self) {
        if let Some(text) = next_hint(&mut self.app_settings, strings()) {
            self.hint = Some((text, Instant::now() + HINT_TIME));
            self.save_app_settings();
        }
    }

    /// Saves the pins and the hint's flag; quitting tries again when this fails.
    fn save_app_settings(&mut self) {
        self.app_settings_unsaved = self.app_settings.save().is_err();
        if self.app_settings_unsaved && !self.save_failed {
            self.save_failed = true;
            self.show(strings().not_saved, true);
        }
    }

    /// Mouse or keyboard input: the quick bar shows again if Randomize hid it.
    fn note_input(&mut self) {
        self.dirty |= self.bar_hidden();
        self.last_input = Instant::now();
    }

    /// Whether the quick bar is hidden: while Randomize runs without input, and no popup of it is open.
    fn bar_hidden(&self) -> bool {
        self.next_random.is_some() && self.quick.is_none() && self.last_input.elapsed() >= IDLE_DELAY
    }

    fn handle(&mut self, event: Event) -> Result<(), Error> {
        match event {
            Event::Key(key) if key.kind != KeyEventKind::Release => {
                if key.code == KeyCode::Char('c') && key.modifiers.contains(KeyModifiers::CONTROL) {
                    self.quit = true;
                    return Ok(());
                }
                self.note_input();
                self.handle_key(key)?;
                self.dirty = true;
            }
            Event::Mouse(mouse) => {
                let hidden = self.bar_hidden();
                self.note_input();
                self.dirty |= self.handle_mouse(mouse, hidden)?;
            }
            Event::Resize(..) => self.dirty = true,
            _ => {}
        }
        Ok(())
    }

    /// Handles a mouse event; false when it did nothing (most moves), so nothing needs drawing. A click on the
    /// quick bar while it was `hidden` only shows it again.
    fn handle_mouse(&mut self, mouse: MouseEvent, hidden: bool) -> Result<bool, Error> {
        let at = (mouse.column, mouse.row);
        let click = mouse.kind == MouseEventKind::Down(MouseButton::Left);
        let press = matches!(mouse.kind, MouseEventKind::Down(_));
        // An open popup takes the mouse over it; a press elsewhere closes it, unless it is on the bar.
        if self.quick.is_some() {
            let over = self.popup_shown.as_ref().filter(|p| p.area.contains(at.into()));
            // Dragging along the speed slider sets the speed as it goes.
            let slide = mouse.kind == MouseEventKind::Drag(MouseButton::Left);
            match mouse.kind {
                _ if (click || slide) && over.is_some() => {
                    let hit = over.and_then(|shown| {
                        let (line, stop) = shown.stop_at(at)?;
                        let s = &shown.lines[line].stops[stop];
                        (s.enabled && (click || !s.keyboard)).then(|| (line, stop, s.act.clone()))
                    });
                    if let Some((line, stop, act)) = hit {
                        if let Some(quick) = &mut self.quick {
                            quick.focus = Some((line, stop));
                        }
                        self.act(act)?;
                    }
                    return Ok(true);
                }
                _ if press && over.is_some() => return Ok(false),
                MouseEventKind::ScrollUp | MouseEventKind::ScrollDown if over.is_some() => {
                    if let Some(quick) = &mut self.quick {
                        // The wheel moves the lines, not the keyboard's choice, which would hold them.
                        quick.focus = None;
                        quick.top = if mouse.kind == MouseEventKind::ScrollUp {
                            quick.top.saturating_sub(1)
                        } else {
                            quick.top + 1
                        };
                    }
                    return Ok(true);
                }
                _ if press => {
                    match self.bar_act_at(at).filter(|_| click) {
                        Some(act) => self.act(act)?,
                        None => self.quick = None,
                    }
                    return Ok(true);
                }
                _ => {}
            }
        }
        if self.sheet.is_some() {
            return self.sheet_mouse(&mouse);
        }
        if self.menu.is_some() {
            if let Some(used) = self.menu_mouse(&mouse)? {
                return Ok(used);
            }
        }
        if click {
            if !hidden {
                if let Some(act) = self.bar_act_at(at) {
                    self.act(act)?;
                    return Ok(true);
                }
            }
            if self.bar_row == Some(at.1) {
                return Ok(hidden);
            }
            if let Some((area, ..)) = &self.strip_shown {
                if area.contains(at.into()) {
                    self.strip_press = Some(at);
                    return Ok(false);
                }
            }
        }
        if let MouseEventKind::Up(_) = mouse.kind {
            // A tap on the diagram: pressed and let go on one cell.
            if self.strip_press.take() == Some(at) {
                if let Some((area, ..)) = &self.strip_shown {
                    if area.contains(at.into()) {
                        let cell = (at.0 - area.x, at.1 - area.y);
                        self.tap_diagram(cell);
                        return Ok(true);
                    }
                }
            }
        }
        let view = self.shown.map_or(Rect::default(), |(view, _)| view);
        let aspect = self.cell().map_or(0.5, |(w, h)| f32::from(w) / f32::from(h));
        match mouse_action(&mouse, view, self.dragging, aspect) {
            MouseAction::None => return Ok(false),
            MouseAction::Grab { pan } => {
                self.dragging = Some(Drag::new(at, pan, click));
                self.bar_focus = None;
                if let Some(menu) = &mut self.menu {
                    menu.leave_field();
                }
            }
            MouseAction::Turn(dx, dy) => {
                self.camera = None;
                self.player.orbit(&self.engine, dx, dy);
                self.moved_to(at);
            }
            MouseAction::Pan(dx, dy) => {
                self.camera = None;
                self.engine.pan(dx, dy);
                self.moved_to(at);
            }
            MouseAction::Release => {
                let drag = self.dragging.take();
                if drag.is_some_and(|d| d.left && !d.moved) {
                    self.click_on_juggler(at);
                }
            }
            MouseAction::Zoom { zoom_in } => {
                self.engine.zoom(if zoom_in { WHEEL_ZOOM } else { -WHEEL_ZOOM });
            }
        }
        Ok(true)
    }

    /// The mouse on the menu: a click uses a stop (dragging along a slider sets it as it goes), the wheel scrolls;
    /// with a drop-down open any press is the drop-down's. None when the event is not the menu's.
    fn menu_mouse(&mut self, mouse: &MouseEvent) -> Result<Option<bool>, Error> {
        let at = (mouse.column, mouse.row);
        let Some(m) = &self.menu else {
            return Ok(None);
        };
        // A camera drag ends where it ends.
        if self.dragging.is_some() {
            return Ok(None);
        }
        let picker = m.picker.is_some();
        let over = m.contains(at);
        let slide = mouse.kind == MouseEventKind::Drag(MouseButton::Left) && self.menu_press;
        if matches!(mouse.kind, MouseEventKind::Down(_) | MouseEventKind::Up(_)) {
            self.menu_press = mouse.kind == MouseEventKind::Down(MouseButton::Left) && over && !picker;
        }
        match mouse.kind {
            MouseEventKind::Down(_) if picker => {}
            MouseEventKind::Down(MouseButton::Left) if over => {}
            _ if slide && over => {}
            MouseEventKind::ScrollUp | MouseEventKind::ScrollDown if over || picker => {
                let by = if mouse.kind == MouseEventKind::ScrollUp { -1 } else { 1 };
                let used = self.menu.as_mut().is_some_and(|m| m.scroll(at, by));
                return Ok(Some(used));
            }
            _ if over => return Ok(Some(false)),
            _ => return Ok(None),
        }
        let rows = self.menu_rows();
        let Some(m) = &mut self.menu else {
            return Ok(None);
        };
        let outcome = m.click(at, &rows);
        // Along a slider only its track's cells take a drag.
        let outcome = match outcome {
            Outcome::Act(Act::Menu(menu::Act::SlideTo(..))) => outcome,
            _ if slide => Outcome::None,
            other => other,
        };
        self.menu_outcome(outcome, None)?;
        Ok(Some(true))
    }

    fn moved_to(&mut self, at: (u16, u16)) {
        if let Some(drag) = &mut self.dragging {
            drag.moved |= drag.at != at;
            drag.at = at;
        }
    }

    /// A click on the juggler that did not drag; a second on the same cell soon after toggles auto-rotation (the
    /// Mac's double click).
    fn click_on_juggler(&mut self, at: (u16, u16)) {
        let now = Instant::now();
        let double = self
            .last_click
            .is_some_and(|(when, cell)| cell == at && now.duration_since(when) <= DOUBLE_CLICK);
        if double {
            self.last_click = None;
            self.player.toggle_rotate(&self.engine);
        } else {
            self.last_click = Some((now, at));
        }
    }

    /// The name and site juggled, as the link holds them.
    fn pattern(&self) -> (String, String) {
        let text = |key| {
            self.player
                .state
                .get(key)
                .and_then(Value::as_str)
                .unwrap_or("")
                .to_owned()
        };
        (text("name"), text("pattern"))
    }

    /// A switch to another pattern shows its name for a while, unless the name only repeats the site.
    fn note_pattern(&mut self) {
        let now = self.pattern();
        if now != self.shown_pattern {
            self.title = core::pattern_title(&now.0, &now.1).map(|t| (t, Instant::now() + TITLE_TIME));
            self.shown_pattern = now;
            self.new_pattern();
        }
        if self.title.as_ref().is_some_and(|(_, until)| Instant::now() >= *until) {
            self.title = None;
        }
    }

    /// A pattern set re-centres the camera on the front (a tour goes on), and forgets a throw the diagram was to
    /// pause at.
    fn new_pattern(&mut self) {
        self.camera = (!self.engine.on_tour()).then_some(FRONT);
        self.pause_target = None;
    }

    fn zoom(&mut self, zoom_in: bool) {
        let delta = zoom_step(self.engine.zoom_level(), zoom_in);
        self.engine.zoom(delta);
    }

    /// Randomize's next pick, and when the one after is due.
    fn pick_random(&mut self) {
        if self.player.randomize(&self.engine, random_seed) {
            // Every pick shows its name, the same pattern again too.
            self.shown_pattern = self.pattern();
            let (name, site) = &self.shown_pattern;
            self.title = core::pattern_title(name, site).map(|t| (t, Instant::now() + TITLE_TIME));
            self.new_pattern();
        } else {
            self.show(strings().nothing_to_pick, true);
        }
        self.next_random = Some(Instant::now() + self.random_interval());
        self.dirty = true;
    }

    /// A pattern chosen by hand ends a Randomize run, and the title of its last pick.
    fn stop_randomizing(&mut self) {
        if self.player.randomizing() {
            self.title = None;
        }
        self.player.stop_randomizing(&self.engine);
        self.next_random = None;
    }

    /// Starts or stops Randomize as the settings now say.
    fn sync_randomizing(&mut self) {
        match (self.player.randomizing(), self.next_random.is_some()) {
            (true, false) => {
                self.next_random = Some(Instant::now());
                self.last_input = Instant::now();
            }
            (false, true) => self.stop_randomizing(),
            _ => {}
        }
    }

    fn random_interval(&self) -> Duration {
        let seconds = self
            .player
            .state
            .get("randomizeInterval")
            .and_then(Value::as_f64)
            .unwrap_or(20.0);
        Duration::from_secs_f64(seconds.max(1.0))
    }

    fn handle_key(&mut self, key: KeyEvent) -> Result<(), Error> {
        if self.quick.is_some() {
            return self.popup_key(key);
        }
        if let Some(sheet) = &mut self.sheet {
            if let Some(act) = sheet.key(&key) {
                self.sheet_act(act)?;
            }
            return Ok(());
        }
        if self.menu.is_some() {
            let rows = self.menu_rows();
            self.settle_menu(&rows);
            let Some(menu) = &mut self.menu else {
                return Ok(());
            };
            let outcome = menu.key(&key, &rows);
            return self.menu_outcome(outcome, Some(key));
        }
        if self.bar_key(key)? {
            return Ok(());
        }
        self.handle_juggler_key(key);
        Ok(())
    }

    /// The command table's keys, and the terminal's own: `q` quits, `m` opens or closes the menu, `g` goes to the
    /// next renderer, ← → step through the patterns and ↑ ↓ change the speed.
    fn handle_juggler_key(&mut self, key: KeyEvent) {
        if key
            .modifiers
            .intersects(KeyModifiers::CONTROL | KeyModifiers::ALT | KeyModifiers::SUPER)
        {
            return;
        }
        self.message = None;
        let command = match key.code {
            KeyCode::Char(c) => match keys::table().for_key(c) {
                Some(command) => command,
                None => {
                    match c.to_ascii_lowercase() {
                        'q' => self.quit = true,
                        'g' => self.look(self.renderer.next(self.protocol.is_some())),
                        'm' => self.toggle_menu(),
                        _ => {}
                    }
                    return;
                }
            },
            KeyCode::Left => Command::PreviousPattern,
            KeyCode::Right => Command::NextPattern,
            KeyCode::Up => Command::Faster,
            KeyCode::Down => Command::Slower,
            _ => return,
        };
        self.run_command(command);
    }

    /// Does what the command does in the Mac app (`JugglerModel.run` and `AppPanels.run`); the menu, the pattern
    /// info, the share sheet and the help are the panel and sheets this app has for them.
    fn run_command(&mut self, command: Command) {
        let s = strings();
        match command {
            Command::PatternBrowser => self.open_menu(Field::Search),
            Command::SiteswapEntry => self.open_menu(Field::Siteswap),
            Command::PreviousPattern | Command::NextPattern => {
                let step = if command == Command::PreviousPattern { -1 } else { 1 };
                self.step_pattern(step);
            }
            Command::PreviousCategory | Command::NextCategory => {
                let step = if command == Command::PreviousCategory { -1 } else { 1 };
                // The menu's category picker follows the category stepped to, the closed menu's too.
                for menu in [&mut self.menu, &mut self.parked_menu].into_iter().flatten() {
                    menu.category = None;
                }
                if self.player.library().is_some() {
                    self.stop_randomizing();
                    if self.player.step_category(&self.engine, step) {
                        self.new_pattern();
                    }
                }
            }
            // A pick now, Randomize on and its interval counted from this pick.
            Command::Randomize => {
                if self.player.library().is_some() {
                    if !self.player.randomizing() {
                        self.change("randomize", true.into());
                    }
                    self.pick_random();
                }
            }
            Command::Pause => self.set_paused(!self.engine.is_paused()),
            Command::NextThrow => {
                self.pause_target = None;
                self.engine.play_to_next_throw();
                self.dirty = true;
            }
            Command::NextFrame => {
                self.pause_target = None;
                self.engine.next_frame();
                self.dirty = true;
            }
            Command::Slower | Command::Faster => {
                let multiple = self.speed() / self.default_speed;
                self.set_speed_multiple(step_speed(multiple, command == Command::Faster));
            }
            Command::BaseSpeed => self.set_speed_multiple(1.0),
            Command::NextObject => {
                let own = self.player.has_own_objects(&self.engine);
                let next = next_object_type(self.engine.object_type(), own);
                self.player.choose_object_type(&self.engine, next);
            }
            Command::Camera1
            | Command::Camera2
            | Command::Camera3
            | Command::Camera4
            | Command::Camera5
            | Command::Camera6 => {
                if let Some(i) = command.camera_index() {
                    self.player.set_camera_preset(&self.engine, CAMERAS[i]);
                    self.camera = Some(i);
                }
            }
            Command::ZoomIn => self.zoom(true),
            Command::ZoomOut => self.zoom(false),
            Command::ZoomReset => self.engine.reset_zoom(),
            Command::AutoRotate => self.player.toggle_rotate(&self.engine),
            Command::CameraMotion => {
                self.player.cycle_camera_motion(&self.engine);
                self.leave_preset_on_tour();
            }
            Command::Follow => self.player.cycle_follow(&self.engine),
            Command::Info => {
                let info = sheet::read_info(&self.engine, &self.player, s);
                self.open_sheet(Kind::Info(info));
            }
            Command::Share => {
                if let Some(share) = sheet::read_share(&self.engine, &self.player) {
                    self.open_sheet(Kind::Share(Box::new(share)));
                }
            }
            Command::NextDiagram => {
                let current = self.player.state.get("diagram").and_then(Value::as_str).unwrap_or("");
                self.change("diagram", next_diagram(current).into());
            }
            Command::SiteswapOverlay => {
                let on = self.player.state.get("showSiteswap").and_then(Value::as_bool) == Some(true);
                self.change("showSiteswap", (!on).into());
            }
            Command::Help => self.open_sheet(Kind::Help),
        }
    }

    /// Opens the menu (on Pattern for a library pattern, else on Siteswap) and puts the keyboard in `field`, its
    /// tab shown (`AppPanels.openMenu`).
    fn open_menu(&mut self, field: Field) {
        let first = self.first_menu();
        self.quick = None;
        self.bar_focus = None;
        opened_menu(&mut self.menu, &mut self.parked_menu, first).focus_field(field);
    }

    /// The bar's category or pattern name: opens the menu on the Pattern tab with that drop-down open.
    fn browse(&mut self, pick: Pick) {
        let first = self.first_menu();
        self.quick = None;
        self.bar_focus = None;
        opened_menu(&mut self.menu, &mut self.parked_menu, first).focus_picker(pick);
    }

    /// Puts the menu's keyboard where it was asked to go on `rows`, opening the drop-down asked for there.
    fn settle_menu(&mut self, rows: &[menu::Row]) {
        let Some(pick) = self.menu.as_mut().and_then(|m| m.settle(rows)) else {
            return;
        };
        let choices = self.choices(pick);
        if let Some(menu) = &mut self.menu {
            menu.open_picker(pick, choices, None);
        }
    }

    /// The menu button: closes the menu, or opens it on the tab used last.
    fn toggle_menu(&mut self) {
        let first = self.first_menu();
        self.quick = None;
        self.bar_focus = None;
        toggle_menu(&mut self.menu, &mut self.parked_menu, first);
    }

    /// The menu as it first opens: on Pattern for a library pattern, else on Siteswap.
    fn first_menu(&self) -> impl FnOnce() -> Menu {
        let tab = if self.player.current_pattern().is_some() {
            Tab::Pattern
        } else {
            Tab::Siteswap
        };
        move || {
            let folder = std::env::current_dir().map_or_else(|_| ".".to_owned(), |d| d.display().to_string());
            Menu::new(tab, folder)
        }
    }

    /// Draws with `renderer` from now on, and saves it as the one to start with; false (with the error shown)
    /// when it cannot, or cannot save it.
    fn choose_renderer(&mut self, renderer: Renderer) -> bool {
        if let Err(e) = self.set_renderer(renderer) {
            self.show(e.0, true);
            return false;
        }
        self.app_settings
            .renderers
            .insert(self.terminal.clone(), renderer.id().to_owned());
        self.save_app_settings();
        if self.app_settings_unsaved {
            self.show(strings().not_saved, true);
            return false;
        }
        true
    }

    /// Draws with `renderer` from now on: retro draws the flat 2D view in its own way, its pixels whole.
    fn set_renderer(&mut self, renderer: Renderer) -> Result<(), Error> {
        let renderer = match renderer {
            Renderer::Image if self.protocol.is_none() => Renderer::HalfBlocks,
            other => other,
        };
        let retro = renderer == Renderer::Retro;
        self.engine.set_multisample(!retro)?;
        self.player
            .set_retro(&self.engine, retro, self.app_settings.retro.color);
        self.renderer = renderer;
        Ok(())
    }

    /// Draws retro with `options` from now on, and saves them.
    fn set_retro_options(&mut self, options: retro::Options) {
        self.app_settings.retro = options;
        if self.renderer == Renderer::Retro {
            self.player.set_retro(&self.engine, true, options.color);
        }
        self.save_app_settings();
    }

    /// `g`, the Look popup's renderers and the Settings row: draws with `renderer`, saying which.
    fn look(&mut self, renderer: Renderer) {
        if self.choose_renderer(renderer) {
            self.show(renderer.name(self.protocol, strings()), false);
        }
    }

    /// Where the generated pattern juggled is in the generator's list, which the pattern steps then go through.
    fn generated_index(&self) -> Option<usize> {
        if !self.player.playing_generated || self.player.current_pattern().is_some() {
            return None;
        }
        let site = self.player.state.get("pattern").and_then(Value::as_str)?;
        self.generator.listed()?.patterns.iter().position(|p| p.site == site)
    }

    /// The pattern `step` places on: in the generator's list for a generated pattern, else in the library
    /// pattern's category (`JugglerModel.stepPattern`).
    fn step_pattern(&mut self, step: i32) {
        if self.player.playing_generated {
            self.generator.result(&self.engine);
        }
        if let Some(index) = self.generated_index() {
            let Some(sites) = self.generator.listed().map(|r| r.patterns.len()) else {
                return;
            };
            let next = (index as i32 + step).rem_euclid(sites as i32) as usize;
            let site = self
                .generator
                .listed()
                .map(|r| r.patterns[next].site.clone())
                .unwrap_or_default();
            self.stop_randomizing();
            if self.player.play_generated(&self.engine, &site) {
                self.new_pattern();
            }
            return;
        }
        if self.player.current_category().is_some() {
            self.stop_randomizing();
            if self.player.step_pattern(&self.engine, step) {
                self.new_pattern();
            }
        }
    }

    /// Pauses or plays on; Randomize waits while paused, its next pick coming a whole interval after playing on.
    fn set_paused(&mut self, pause: bool) {
        let resumed = !pause && self.engine.is_paused();
        self.engine.set_paused(pause);
        if resumed {
            self.next_random = after_resume(self.next_random, Instant::now(), self.random_interval());
        }
    }

    /// A click on the diagram strip's `cell`, as the Mac's `tapDiagram`: resumes when paused, otherwise pauses
    /// when the throw clicked comes round.
    fn tap_diagram(&mut self, cell: (u16, u16)) {
        if self.engine.is_paused() {
            self.pause_target = None;
            self.set_paused(false);
            return;
        }
        let Some((_, side, layout)) = &self.strip_shown else {
            return;
        };
        let (Some(time), Some(period)) = (diagram::throw_at(layout, *side, cell), self.diagram_period()) else {
            return;
        };
        let now = f64::from(self.engine.diagram_time());
        let target = if time < now {
            time + ((now - time) / period).ceil() * period
        } else {
            time
        };
        self.pause_target = Some((target, now));
    }

    /// The diagram's period in beats.
    fn diagram_period(&self) -> Option<f64> {
        let diagram: Value = serde_json::from_str(&self.engine.diagram()).ok()?;
        diagram.get("period")?.as_f64().filter(|p| *p > 0.0)
    }

    /// Pauses once the diagram's clock reaches the throw clicked; the clock wraps round each period.
    fn check_diagram_pause(&mut self) {
        let (Some((mut target, last)), Some(period)) = (self.pause_target, self.diagram_period()) else {
            self.pause_target = None;
            return;
        };
        let now = f64::from(self.engine.diagram_time());
        if now < last {
            target -= period;
        }
        if now >= target {
            self.pause_target = None;
            self.set_paused(true);
            self.dirty = true;
        } else {
            self.pause_target = Some((target, now));
        }
    }

    // The quick bar

    /// What the bar and its popups show.
    fn status(&self) -> Status<'_> {
        use ffi::{JM_OBJECT_BALL as BALL, JM_OBJECT_CLUB as CLUB, JM_OBJECT_RING as RING};
        let own = self.player.has_own_objects(&self.engine);
        let kind = match self.engine.object_type() {
            ffi::JM_OBJECT_FISH => CLUB,
            t @ (BALL | CLUB | RING) => t,
            _ => ffi::JM_OBJECT_DEFAULT,
        };
        let shown_kind = if !own && kind == ffi::JM_OBJECT_DEFAULT {
            BALL
        } else {
            kind
        };
        let mut object_kinds = Vec::with_capacity(4);
        if own {
            object_kinds.push(ffi::JM_OBJECT_DEFAULT);
        }
        object_kinds.extend([BALL, CLUB, RING]);
        let styled_kinds = if shown_kind == ffi::JM_OBJECT_DEFAULT {
            self.engine.object_kinds()
        } else {
            vec![shown_kind]
        };
        let zoom = self.engine.zoom_level();
        let state = &self.player.state;
        Status {
            state,
            speed: self.speed() / self.default_speed,
            paused: self.engine.is_paused(),
            randomizing: self.player.randomizing(),
            can_randomize: self.player.library().is_some(),
            can_step_pattern: self.player.current_category().is_some() || self.generated_index().is_some(),
            three_d: state.get("mode").and_then(Value::as_str) != Some("2d"),
            juggle_saver: self.engine.engine_type() == EngineType::JuggleSaver,
            can_switch_engine: self.player.can_switch_engine(&self.engine),
            jugglers: self.engine.juggler_count(),
            object_kinds,
            fish: self.engine.object_type() == ffi::JM_OBJECT_FISH,
            shown_kind,
            styled_kinds,
            camera: self.camera,
            can_zoom_in: zoom < ZOOM_RANGE.1 - 0.005,
            can_zoom_out: zoom > ZOOM_RANGE.0 + 0.005,
            looks: Renderer::offered(self.protocol.is_some())
                .map(|r| (r.id(), r.title(strings())))
                .collect(),
            look: self.renderer.id(),
            retro: (self.renderer == Renderer::Retro).then_some(self.app_settings.retro),
        }
    }

    /// The bar for the screen's width.
    fn build_bar(&self) -> Bar {
        quickbar::bar(&self.pinned, &self.status(), strings(), self.bar_width)
    }

    /// A popup's lines as shown: wrapped to fit the screen.
    fn shown_lines(&self, popup: Popup) -> Vec<quickbar::Line> {
        quickbar::wrap(self.popup_lines(popup), self.bar_width.saturating_sub(4))
    }

    /// A popup's lines, More's buttons wrapped to fit the screen.
    fn popup_lines(&self, popup: Popup) -> Vec<quickbar::Line> {
        let s = strings();
        let st = self.status();
        match popup {
            Popup::Panel(control) => quickbar::panel(control, &st, s),
            Popup::More => {
                let shown = self.build_bar().shown;
                let rest: Vec<Control> = quickbar::controls()
                    .available
                    .iter()
                    .copied()
                    .filter(|c| !shown.iter().any(|(s, ..)| s == c))
                    .collect();
                quickbar::more(&rest, &st, s, self.bar_width.saturating_sub(4))
            }
            Popup::Editor => quickbar::editor(&self.pinned, s),
        }
    }

    /// What the bar's stop at a cell does, if the bar shows and the stop can be used.
    fn bar_act_at(&self, (col, row): (u16, u16)) -> Option<Act> {
        let shown = self.bar_shown.as_ref()?;
        let (line, x) = match &shown.strip {
            Some((strip, x, y)) if *y == row => (strip, *x),
            _ if shown.y == row => (&shown.bar.line, shown.x),
            _ => return None,
        };
        let stop = &line.stops[line.stop_at(col.checked_sub(x)?)?];
        stop.enabled.then(|| stop.act.clone())
    }

    /// Keys for the bar: `Tab` moves into it and along it, ← → along it while it has the focus, `Enter` uses
    /// the control and `Esc` leaves. False for other keys, which the juggler takes.
    fn bar_key(&mut self, key: KeyEvent) -> Result<bool, Error> {
        let focused = self.bar_focus.is_some();
        let step = match key.code {
            KeyCode::Tab => 1,
            KeyCode::BackTab => -1,
            KeyCode::Right if focused => 1,
            KeyCode::Left if focused => -1,
            KeyCode::Esc if focused => {
                self.bar_focus = None;
                return Ok(true);
            }
            KeyCode::Enter if focused => {
                let line = self.focus_line();
                let stop = self.bar_focus.and_then(|i| line.stops.get(i));
                if let Some(stop) = stop.filter(|s| s.enabled) {
                    self.act(stop.act.clone())?;
                    // A popup opened from the keyboard starts at its first choice.
                    if let Some(popup) = self.quick.as_ref().map(|q| q.popup) {
                        let first = quickbar::first_focus(&self.shown_lines(popup));
                        if let Some(quick) = &mut self.quick {
                            quick.focus = first;
                        }
                    }
                }
                return Ok(true);
            }
            _ => return Ok(false),
        };
        self.bar_focus = quickbar::bar_focus(&self.focus_line(), self.bar_focus, step);
        Ok(true)
    }

    /// The bar as the keyboard goes along it: its stops, then those of the strip shown while paused.
    fn focus_line(&self) -> quickbar::Line {
        let mut line = self.build_bar().line;
        if let Some((strip, ..)) = self.bar_shown.as_ref().and_then(|b| b.strip.as_ref()) {
            line.append(strip.clone());
        }
        line
    }

    /// Keys in a popup: the arrows move between its choices, `Enter` or `Space` takes one, `Esc` closes it.
    fn popup_key(&mut self, key: KeyEvent) -> Result<(), Error> {
        let Some(popup) = self.quick.as_ref().map(|q| q.popup) else {
            return Ok(());
        };
        let lines = self.shown_lines(popup);
        let focus = self.quick.as_ref().and_then(|q| q.focus);
        let (dx, dy) = match key.code {
            KeyCode::Esc => {
                self.quick = None;
                return Ok(());
            }
            KeyCode::Left => (-1, 0),
            KeyCode::Right => (1, 0),
            KeyCode::Up => (0, -1),
            KeyCode::Down => (0, 1),
            KeyCode::Enter | KeyCode::Char(' ') => {
                let stop = focus.and_then(|(l, s)| lines.get(l)?.stops.get(s));
                if let Some(stop) = stop.filter(|s| s.enabled) {
                    self.act(stop.act.clone())?;
                }
                // Into the edit mode and out of it, the keyboard starts at the top.
                let now = self.quick.as_ref().map(|q| q.popup);
                if let Some(now) = now.filter(|&p| p != popup) {
                    let first = quickbar::first_focus(&self.shown_lines(now));
                    if let Some(quick) = &mut self.quick {
                        quick.focus = first;
                    }
                }
                return Ok(());
            }
            // The shared keys still run their commands (the web's, with a choice focused).
            _ => {
                self.handle_juggler_key(key);
                return Ok(());
            }
        };
        let moved = match focus {
            Some(at) => quickbar::move_focus(&lines, at, dx, dy).or(Some(at)),
            None => quickbar::first_focus(&lines),
        };
        if let Some(quick) = &mut self.quick {
            quick.focus = moved;
        }
        Ok(())
    }

    /// Opens a popup, or closes it when it is open.
    fn toggle_popup(&mut self, popup: Popup) {
        let open = self.quick.as_ref().map(|q| q.popup);
        let same = open == Some(popup) || (popup == Popup::More && open == Some(Popup::Editor));
        self.quick = (!same).then(|| QuickPopup::new(popup));
    }

    /// Does what a stop of the bar or a popup does.
    fn act(&mut self, act: Act) -> Result<(), Error> {
        match act {
            Act::Run(command) => {
                // A command that shows something else closes More first.
                if matches!(command, Command::Info | Command::Share | Command::Help) {
                    self.quick = None;
                }
                self.run_command(command);
            }
            Act::Open(control) => self.toggle_popup(Popup::Panel(control)),
            Act::More => self.toggle_popup(Popup::More),
            Act::Speed(multiple) => self.set_speed_multiple(multiple),
            Act::ToggleRandomize => {
                if self.player.randomizing() {
                    self.title = None;
                    self.change("randomize", false.into());
                } else {
                    self.run_command(Command::Randomize);
                }
            }
            Act::ToggleMode => {
                let two_d = self.player.state.get("mode").and_then(Value::as_str) == Some("2d");
                self.change("mode", if two_d { "3d" } else { "2d" }.into());
            }
            Act::ToggleEngine => {
                let js = self.engine.engine_type() == EngineType::JuggleSaver;
                self.change("engine", if js { "jm" } else { "js" }.into());
            }
            Act::NextTrails => {
                let trails = self.player.state.get("trails").and_then(Value::as_str).unwrap_or("off");
                let next = match trails {
                    "off" => "air",
                    "air" => "full",
                    _ => "off",
                };
                self.change("trails", next.into());
            }
            Act::Set(key, value) => self.change(key, value.into()),
            Act::SetFlag(key, on) => self.change(key, on.into()),
            Act::Object(kind) => self.player.choose_object_type(&self.engine, kind),
            Act::Look(id) => {
                if let Some(renderer) = Renderer::of(id) {
                    self.look(renderer);
                }
            }
            Act::Retro(options) => self.set_retro_options(options),
            Act::Edit => self.quick = Some(QuickPopup::new(Popup::Editor)),
            Act::Done => self.quick = Some(QuickPopup::new(Popup::More)),
            Act::Pin(control) => {
                self.pinned = quickbar::controls().toggled(&self.pinned, control);
                self.app_settings.quickbar = Some(quickbar::saved(&self.pinned));
                self.app_settings.quickbar_known = Some(quickbar::saved(&quickbar::controls().available));
                self.save_app_settings();
                self.bar_focus = None;
            }
            Act::ToggleMenu => self.toggle_menu(),
            Act::Settings => {
                let first = self.first_menu();
                self.quick = None;
                self.bar_focus = None;
                opened_menu(&mut self.menu, &mut self.parked_menu, first).show_tab(Tab::Settings);
            }
            Act::Browse(pick) => self.browse(pick),
            Act::Menu(act) => self.menu_act(act),
            Act::Sheet(act) => self.sheet_act(act)?,
        }
        Ok(())
    }

    // The sheets

    /// Puts a sheet up over the juggler and the menu; a popup of the bar closes first.
    fn open_sheet(&mut self, kind: Kind) {
        self.quick = None;
        self.bar_focus = None;
        self.sheet = Some(Sheet::new(kind, &self.sheet_folder));
    }

    fn sheet_act(&mut self, act: sheet::Act) -> Result<(), Error> {
        let Some(open) = &mut self.sheet else {
            return Ok(());
        };
        match act {
            sheet::Act::Close => {
                self.sheet_folder = open.folder.text.clone();
                self.sheet = None;
            }
            sheet::Act::Folder => {}
            sheet::Act::Copy => {
                if let Kind::Share(share) = &open.kind {
                    let output = &self.output;
                    match output
                        .sink()
                        .write_all(&osc52(&share.url))
                        .and_then(|()| output.send(None))
                    {
                        Ok(()) => open.copied = true,
                        Err(e) => open.notice = Some((e.to_string(), true)),
                    }
                }
            }
            sheet::Act::Save => {
                if let Kind::Share(share) = &open.kind {
                    let folder = open.folder.text.trim();
                    let folder = expand_home(if folder.is_empty() { "." } else { folder });
                    open.notice = Some(save_sheet(share, &folder, strings()));
                    self.sheet_folder = open.folder.text.clone();
                }
            }
        }
        Ok(())
    }

    /// The mouse while a sheet is up: a click uses its buttons, the wheel scrolls it; nothing reaches what is
    /// under it, as on the Mac, where a sheet is modal.
    fn sheet_mouse(&mut self, mouse: &MouseEvent) -> Result<bool, Error> {
        let at = (mouse.column, mouse.row);
        let Some(open) = &mut self.sheet else {
            return Ok(false);
        };
        match mouse.kind {
            MouseEventKind::Down(MouseButton::Left) => {
                if let Some(act) = open.click(at) {
                    self.sheet_act(act)?;
                }
                Ok(true)
            }
            MouseEventKind::ScrollUp => Ok(open.wheel(at, -1)),
            MouseEventKind::ScrollDown => Ok(open.wheel(at, 1)),
            MouseEventKind::Up(_) => {
                self.dragging = None;
                self.strip_press = None;
                Ok(false)
            }
            _ => Ok(false),
        }
    }

    // The menu panel

    /// The menu's rows for what is juggled now; none while it is closed.
    fn menu_rows(&mut self) -> Vec<menu::Row> {
        let Some(m) = &self.menu else {
            return Vec::new();
        };
        let (tab, search, siteswap, width) = (m.tab, m.search.text.clone(), m.siteswap.text.clone(), m.width);
        if tab == Tab::Pattern && self.found.0 != search {
            let found = if search.trim().is_empty() {
                Vec::new()
            } else {
                self.player.search(&self.engine, &search)
            };
            self.found = (search, found);
        }
        if self.validated.0 != siteswap {
            self.validated = (siteswap.clone(), validate(&self.engine, &siteswap));
        }
        if tab == Tab::Siteswap && self.app_settings.generator_open {
            self.generator.result(&self.engine);
        }
        let s = strings();
        let recent_patterns: Vec<(RecentPattern, String)> = self
            .app_settings
            .recent_patterns
            .iter()
            .map(|item| (item.clone(), self.player.category_label(item)))
            .collect();
        let feed_widths: Vec<String> = if self.engine.is_feed() {
            (0..self.engine.feed_width_count())
                .map(|w| format!("{:.1} m", self.engine.feed_width_metres(w)).replace('.', s.menu.decimal))
                .collect()
        } else {
            Vec::new()
        };
        let interval = core::schema().ranges.get("randomizeInterval");
        let interval_range = interval.map_or((10.0, 60.0, 5.0), |r| (r.min, r.max, r.step.unwrap_or(1.0)));
        let renderer = (self.renderer.name(self.protocol, s), true);
        let style = self.player.selected_style();
        let site = self.player.state.get("pattern").and_then(Value::as_str).unwrap_or("");
        let own_throws = site.contains("@(") || site.contains(">(");
        let as_written = style == "Normal" && self.engine.engine_type() == EngineType::JuggleSaver && own_throws;
        let empty = GeneratorResult::default();
        let playing_generated = self
            .generated_index()
            .and_then(|_| self.player.state.get("pattern").and_then(Value::as_str));
        let st = self.status();
        let Some(library) = self.player.library() else {
            return Vec::new();
        };
        let view = menu::View {
            st: &st,
            s,
            library,
            validation: self.validated.1,
            style,
            as_written,
            current_pattern: self.player.current_pattern(),
            current_category: self.player.current_category(),
            found: &self.found.1,
            generator: &self.generator,
            generated: self.generator.listed().unwrap_or(&empty),
            generator_open: self.app_settings.generator_open,
            path_bar: self.app_settings.path_bar,
            playing_generated,
            recent_siteswaps: &self.app_settings.recent_siteswaps,
            recent_patterns: &recent_patterns,
            juggler_count: self.engine.juggler_count(),
            is_feed: self.engine.is_feed(),
            feed_widths: &feed_widths,
            speed_range: menu::SPEED_SLIDER,
            interval_range,
            renderer,
            retro: (self.renderer == Renderer::Retro).then_some(self.app_settings.retro),
        };
        let Some(m) = &self.menu else {
            return Vec::new();
        };
        menu::rows(m, &view, width)
    }

    /// Does what a key or a click in the menu asked; `key` goes to the juggler's commands when the menu passes it.
    fn menu_outcome(&mut self, outcome: Outcome, key: Option<KeyEvent>) -> Result<(), Error> {
        match outcome {
            Outcome::None | Outcome::Typed(_) => {}
            Outcome::Close => self.parked_menu = self.menu.take(),
            Outcome::Act(act) => self.act(act)?,
            Outcome::Submit(Field::Siteswap) => self.submit_siteswap(),
            Outcome::Submit(_) => {}
            Outcome::Picked(pick, value) => self.picked(pick, value),
            Outcome::Pass => {
                if let Some(key) = key {
                    self.handle_juggler_key(key);
                }
            }
        }
        Ok(())
    }

    /// Juggles the siteswap typed, if an engine juggles it, and adds it to the recent ones (`submitSiteswap`).
    fn submit_siteswap(&mut self) {
        let Some(text) = self.menu.as_ref().map(|m| m.siteswap.text.trim().to_owned()) else {
            return;
        };
        self.stop_randomizing();
        if let Some(style) = self.player.play_siteswap(&self.engine, &text, None) {
            self.push_siteswap(RecentSiteswap {
                site: text,
                style,
                favorite: false,
            });
            if let Some(menu) = &mut self.menu {
                menu.siteswap.text.clear();
            }
            self.new_pattern();
        }
    }

    fn push_siteswap(&mut self, item: RecentSiteswap) {
        recent::push(&mut self.app_settings.recent_siteswaps, item);
        self.save_app_settings();
    }

    /// Adds a library pattern played to the recent ones; a favourite keeps the objects it was saved with.
    fn push_pattern(&mut self, mut item: RecentPattern) {
        let items = &mut self.app_settings.recent_patterns;
        item.object = items
            .iter()
            .find(|e| recent::RecentItem::same_entry(*e, &item))
            .and_then(|e| e.object.clone());
        recent::push(items, item);
        self.save_app_settings();
    }

    /// Juggles a library pattern chosen in the menu, browsed in `category`, and adds it to the recent ones.
    fn play_chosen(&mut self, pattern: &'static Pattern, category: Option<&str>) {
        self.stop_randomizing();
        if let Some(item) = self.player.play_pattern(&self.engine, pattern, category) {
            self.push_pattern(item);
            self.new_pattern();
        }
    }

    /// Does what a stop of the menu does.
    fn menu_act(&mut self, act: menu::Act) {
        use menu::Act as M;
        match act {
            M::Tab(tab) => {
                if let Some(menu) = &mut self.menu {
                    menu.show_tab(tab);
                }
            }
            M::Field(_) => {}
            M::Pick(pick) => {
                let choices = self.choices(pick);
                if let Some(menu) = &mut self.menu {
                    menu.open_picker(pick, choices, None);
                }
            }
            M::Toggle(Toggle::Setting(key)) => {
                let on = self.player.state.get(key).and_then(Value::as_bool) == Some(true);
                self.change(key, (!on).into());
            }
            M::Toggle(Toggle::RetroDither) => {
                let options = self.app_settings.retro;
                self.set_retro_options(retro::Options {
                    dither: !options.dither,
                    ..options
                });
            }
            M::Toggle(Toggle::PathBar) => {
                self.app_settings.path_bar = !self.app_settings.path_bar;
                self.save_app_settings();
            }
            M::Toggle(Toggle::GeneratorOpen) => {
                self.app_settings.generator_open = !self.app_settings.generator_open;
                self.save_app_settings();
            }
            M::Toggle(Toggle::Generator(key)) => {
                let on = self.generator.flag(key);
                self.set_generator(key, (!on).into());
            }
            M::Generator(key, value) => self.set_generator(key, value),
            M::Count(key, by) => {
                let n = self.generator.number(key) + i64::from(by);
                self.set_generator(key, n.into());
            }
            M::Slide(slider, by) => {
                let (value, step) = self.slider(slider);
                self.slide_to(slider, value + step * f64::from(by));
            }
            M::SlideTo(slider, value) => self.slide_to(slider, value),
            M::Found(id) => {
                let Some(pattern) = self.player.library().and_then(|l| l.pattern(&id)) else {
                    return;
                };
                if let Some(menu) = &mut self.menu {
                    menu.category = pattern.categories.first().cloned();
                }
                self.play_chosen(pattern, None);
            }
            M::Generated(site) => {
                self.stop_randomizing();
                if self.player.play_generated(&self.engine, &site) {
                    let style = self.player.selected_style();
                    self.push_siteswap(RecentSiteswap {
                        site,
                        style,
                        favorite: false,
                    });
                    self.new_pattern();
                }
            }
            M::FavoriteGenerated(site) => {
                let items = &mut self.app_settings.recent_siteswaps;
                match items.iter().find(|i| i.site == site).cloned() {
                    Some(item) => recent::toggle_favorite(items, &item, |_, _| {}),
                    None => {
                        let style = self.player.selected_style();
                        recent::push(
                            items,
                            RecentSiteswap {
                                site,
                                style,
                                favorite: true,
                            },
                        );
                    }
                }
                self.save_app_settings();
            }
            M::RecentSiteswap(i) => {
                let Some(item) = self.app_settings.recent_siteswaps.get(i).cloned() else {
                    return;
                };
                self.stop_randomizing();
                if self
                    .player
                    .play_siteswap(&self.engine, &item.site, Some(&item.style))
                    .is_some()
                {
                    self.push_siteswap(item);
                    self.new_pattern();
                }
            }
            M::FavoriteSiteswap(i) => {
                let items = &mut self.app_settings.recent_siteswaps;
                if let Some(item) = items.get(i).cloned() {
                    recent::toggle_favorite(items, &item, |_, _| {});
                    self.save_app_settings();
                }
            }
            M::RemoveSiteswap(i) => {
                let items = &mut self.app_settings.recent_siteswaps;
                if let Some(item) = items.get(i).cloned() {
                    recent::remove(items, &item);
                    self.save_app_settings();
                }
            }
            M::RecentPattern(i) => {
                let Some(item) = self.app_settings.recent_patterns.get(i).cloned() else {
                    return;
                };
                self.stop_randomizing();
                if let Some(pushed) = self.player.play_recent_pattern(&self.engine, &item) {
                    recent::push(&mut self.app_settings.recent_patterns, pushed);
                    self.save_app_settings();
                    self.new_pattern();
                }
            }
            M::FavoritePattern(i) => {
                let Some(item) = self.app_settings.recent_patterns.get(i).cloned() else {
                    return;
                };
                // A favourite keeps the objects chosen for the pattern juggled.
                let current = self.player.is_current(&item);
                let object = self
                    .player
                    .state
                    .get("object")
                    .and_then(Value::as_str)
                    .unwrap_or("")
                    .to_owned();
                recent::toggle_favorite(&mut self.app_settings.recent_patterns, &item, |entry, on| {
                    if !on {
                        entry.object = None;
                    } else if current {
                        entry.object = Some(object.clone());
                    }
                });
                self.save_app_settings();
            }
            M::RemovePattern(i) => {
                let items = &mut self.app_settings.recent_patterns;
                if let Some(item) = items.get(i).cloned() {
                    recent::remove(items, &item);
                    self.save_app_settings();
                }
            }
            M::Export(export) => self.export(export),
            M::Notation => self.open_sheet(Kind::Notation),
            M::Details => self.open_sheet(Kind::Details),
        }
    }

    fn set_generator(&mut self, key: &str, value: Value) {
        if self.generator.set(key, value) {
            self.app_settings.generator = Some(self.generator.options.clone());
            self.save_app_settings();
        }
    }

    /// A slider's value and step.
    fn slider(&self, slider: Slider) -> (f64, f64) {
        let number = |key: &str| self.player.state.get(key).and_then(Value::as_f64).unwrap_or(0.0);
        match slider {
            Slider::Speed => (self.speed() / self.default_speed, menu::SPEED_STEP),
            Slider::Interval => {
                let step = core::schema().ranges.get("randomizeInterval").and_then(|r| r.step);
                (number("randomizeInterval"), step.unwrap_or(1.0))
            }
            Slider::FeedWidth => (number("feedWidth"), 1.0),
        }
    }

    /// Sets a slider's value, kept to its range and steps.
    fn slide_to(&mut self, slider: Slider, value: f64) {
        match slider {
            Slider::Speed => {
                let (min, max) = menu::SPEED_SLIDER;
                let stepped = (value / menu::SPEED_STEP).round() * menu::SPEED_STEP;
                self.set_speed_multiple(stepped.clamp(min, max));
            }
            Slider::Interval => {
                let range = core::schema().ranges.get("randomizeInterval");
                let (min, max, step) = range.map_or((10.0, 60.0, 5.0), |r| (r.min, r.max, r.step.unwrap_or(1.0)));
                let value = ((value - min) / step).round() * step + min;
                let before = self.random_interval();
                self.change("randomizeInterval", (value.clamp(min, max) as i64).into());
                // The pick under way waits the new time.
                if self.next_random.is_some() && self.random_interval() != before {
                    self.next_random = Some(Instant::now() + self.random_interval());
                }
            }
            Slider::FeedWidth => {
                let widest = self.engine.feed_width_count().saturating_sub(1);
                self.change("feedWidth", (value.round() as i32).clamp(0, widest).into());
            }
        }
    }

    /// A drop-down's choices, the value chosen marked.
    fn choices(&self, pick: Pick) -> Vec<Choice> {
        let s = strings();
        let state = &self.player.state;
        match pick {
            Pick::Style => {
                let chosen = self.player.selected_style();
                let site = state.get("pattern").and_then(Value::as_str).unwrap_or("");
                let own_throws = site.contains("@(") || site.contains(">(");
                let js = self.engine.engine_type() == EngineType::JuggleSaver;
                self.player
                    .style_choices()
                    .into_iter()
                    .map(|style| {
                        let title = if style == "Normal" && js && own_throws {
                            s.menu.style_as_written.to_owned()
                        } else {
                            style.clone()
                        };
                        let on = style == chosen;
                        Choice::new(title, style.into(), on)
                    })
                    .collect()
            }
            Pick::Category => {
                let Some(library) = self.player.library() else {
                    return Vec::new();
                };
                let shown = self
                    .menu
                    .as_ref()
                    .and_then(|m| m.category.clone().or_else(|| self.player.current_category()));
                let mut choices = vec![Choice::new(s.menu.select_category, Value::Null, shown.is_none())];
                for group in &library.groups {
                    choices.push(Choice::heading(group.title.clone()));
                    for id in &group.categories {
                        let name = library.category(id).map_or(id.as_str(), |c| c.name.as_str());
                        choices.push(Choice::new(name, id.clone().into(), shown.as_ref() == Some(id)));
                    }
                }
                choices
            }
            Pick::Pattern => {
                let (Some(library), Some(category)) = (self.player.library(), self.shown_category()) else {
                    return Vec::new();
                };
                let current = self.player.current_pattern().map(|p| p.id.clone());
                let patterns = library.patterns_in(&category);
                let mut choices = Vec::new();
                if !patterns.iter().any(|p| Some(&p.id) == current.as_ref()) {
                    choices.push(Choice::new(s.menu.select_pattern, Value::Null, true));
                }
                // Each choice holds the category it was listed in, which it is played in.
                choices.extend(patterns.iter().map(|p| {
                    let value = serde_json::json!([p.id, category]);
                    Choice::new(p.name.clone(), value, Some(&p.id) == current.as_ref())
                }));
                choices
            }
            Pick::Setting(key) => {
                let now = state.get(key).cloned().unwrap_or(Value::Null);
                let now_text = now.as_str().unwrap_or("");
                let mut values: Vec<&core::Choice> = core::schema().choices.get(key).into_iter().flatten().collect();
                if key == "follow" {
                    let offered = player::follow_choices(self.engine.juggler_count());
                    values.retain(|c| offered.contains(&c.value.as_str().unwrap_or("")));
                }
                // The Mac's orders where they are not the schema's.
                let order: &[&str] = match key {
                    "fixedEngine" => &["", "js", "jm"],
                    "diagramSide" => &["left", "bottom", "right"],
                    _ => &[],
                };
                if !order.is_empty() {
                    values.sort_by_key(|c| order.iter().position(|o| c.value.as_str().unwrap_or("") == *o));
                }
                values
                    .into_iter()
                    .map(|c| {
                        let text = c.value.as_str().unwrap_or("");
                        let label = s.value(key, text).unwrap_or(text);
                        Choice::new(label, c.value.clone(), text == now_text)
                    })
                    .collect()
            }
            Pick::Renderer => Renderer::offered(self.protocol.is_some())
                .map(|r| Choice::new(r.name(self.protocol, s), r.id().into(), r == self.renderer))
                .collect(),
            Pick::RetroScreen => retro::Screen::ALL
                .iter()
                .zip(s.retro_screens)
                .map(|(&screen, title)| {
                    Choice::new(title, screen.id().into(), screen == self.app_settings.retro.screen)
                })
                .collect(),
            Pick::RetroStyle => [false, true]
                .iter()
                .zip(s.retro_styles)
                .map(|(&color, title)| Choice::new(title, color.into(), color == self.app_settings.retro.color))
                .collect(),
        }
    }

    /// The category the menu's category picker shows.
    fn shown_category(&self) -> Option<String> {
        let library = self.player.library()?;
        let id = self
            .menu
            .as_ref()?
            .category
            .clone()
            .or_else(|| self.player.current_category())?;
        library.category(&id).map(|c| c.id.clone())
    }

    /// Does what a drop-down's choice asks.
    fn picked(&mut self, pick: Pick, value: Value) {
        match pick {
            Pick::Style => {
                if let Some(style) = value.as_str() {
                    self.player.set_style(&self.engine, style);
                    self.pause_target = None;
                }
            }
            Pick::Category => {
                let id = value.as_str().map(str::to_owned);
                if let Some(menu) = &mut self.menu {
                    menu.category = id.clone();
                }
                // A category picked starts juggling its first pattern.
                let first = id
                    .as_deref()
                    .and_then(|id| Some((self.player.library()?.patterns_in(id).first().copied()?, id)));
                if let Some((first, id)) = first {
                    let id = id.to_owned();
                    self.play_chosen(first, Some(&id));
                }
            }
            Pick::Pattern => {
                let (id, category) = (value[0].as_str(), value[1].as_str().map(str::to_owned));
                let pattern = id.and_then(|id| self.player.library()?.pattern(id));
                if let Some(pattern) = pattern {
                    self.play_chosen(pattern, category.as_deref());
                }
            }
            Pick::Setting(key) => self.change(key, value),
            Pick::Renderer => {
                if let Some(renderer) = value.as_str().and_then(Renderer::of) {
                    self.choose_renderer(renderer);
                }
            }
            Pick::RetroScreen => {
                if let Some(screen) = value.as_str().and_then(retro::Screen::of) {
                    self.set_retro_options(retro::Options {
                        screen,
                        ..self.app_settings.retro
                    });
                }
            }
            Pick::RetroStyle => {
                if let Some(color) = value.as_bool() {
                    self.set_retro_options(retro::Options {
                        color,
                        ..self.app_settings.retro
                    });
                }
            }
        }
    }

    /// Saves a library file in the folder the About tab names, saying where.
    fn export(&mut self, export: Export) {
        let s = strings();
        let folder = self
            .menu
            .as_ref()
            .map_or(String::new(), |m| m.folder.text.trim().to_owned());
        let path = expand_home(if folder.is_empty() { "." } else { &folder }).join(export.file_name());
        let library = self.player.library();
        let bytes: Vec<u8> = match export {
            Export::Jm => library.map(|l| l.core.export_jm()).unwrap_or_default().into_bytes(),
            Export::Js => library.map(|l| l.core.export_js()).unwrap_or_default().into_bytes(),
            Export::OriginalJm => ORIGINAL_JM.to_vec(),
            Export::OriginalJs => ORIGINAL_JS.to_vec(),
        };
        match sheet::write_new(&path, &bytes) {
            Ok(()) => {
                let shown = std::fs::canonicalize(&path).unwrap_or(path);
                self.show(Strings::fill(s.menu.saved_to, &[&shown.display().to_string()]), false);
                if let Some(message) = &mut self.message {
                    message.keep_end = true;
                }
            }
            Err(e) => {
                let text = Strings::fill(s.menu.file_not_saved, &[&path.display().to_string(), &e.to_string()]);
                self.show(text, true);
                if let Some(message) = &mut self.message {
                    message.keep_end = true;
                }
            }
        }
    }

    /// Changes a setting, telling why when it cannot, and starts or stops Randomize as the settings then say.
    fn change(&mut self, key: &str, value: Value) {
        let engine = self.engine.engine_type();
        if let Err(Refused::EngineFixed) = self.player.change(&self.engine, key, value) {
            self.show(strings().engine_fixed, true);
        }
        // Another engine juggles the pattern anew.
        if self.engine.engine_type() != engine {
            self.new_pattern();
        }
        if key == "camera" {
            self.leave_preset_on_tour();
        }
        self.sync_randomizing();
    }

    /// A tour takes the camera away from the preset chosen last.
    fn leave_preset_on_tour(&mut self) {
        if self.engine.on_tour() {
            self.camera = None;
        }
    }

    /// The speed as the link holds it.
    fn speed(&self) -> f64 {
        let speed = self.player.state.get("speed").and_then(Value::as_f64);
        speed.unwrap_or_else(|| f64::from(self.engine.speed()))
    }

    /// Sets the speed to a multiple of the default speed, to the hundredth, within the speeds the link allows.
    fn set_speed_multiple(&mut self, multiple: f64) {
        let speed = (multiple * self.default_speed * 100.0).round() / 100.0;
        let speed = match core::schema().ranges.get("speed") {
            Some(range) => speed.clamp(range.min, range.max),
            None => speed,
        };
        self.player.set_speed(&self.engine, speed);
    }

    /// Whether the juggler is drawn as an image now: not under a popup, which an image would cover.
    fn shows_image(&self) -> bool {
        self.renderer == Renderer::Image && self.protocol.is_some() && self.sheet.is_none() && self.quick.is_none()
    }

    /// The diagram shown, if any, with the engine's diagram JSON and the strip's thickness in cells.
    fn strip(&self) -> Option<(Mode, Side, String, u16)> {
        let state = &self.player.state;
        let mode = Mode::of(state.get("diagram")?)?;
        let side = Side::of(state.get("diagramSide").unwrap_or(&Value::Null));
        let json = self.engine.diagram();
        let thickness = diagram::thickness(mode, &json, side);
        (thickness > 0).then_some((mode, side, json, thickness))
    }

    /// The diagram drawn into `area`, animated at the engine's diagram clock, and its layout.
    fn draw_strip(&self, mode: Mode, side: Side, json: &str, area: Rect) -> Option<(diagram::Grid, Value)> {
        let coloring = Coloring::of(self.player.state.get("diagramColoring").unwrap_or(&Value::Null));
        let now = self.engine.diagram_time();
        let objects = (coloring == Coloring::Object).then(|| self.engine.diagram_objects());
        let (width, height) = diagram::layout_size(area.width, area.height, side);
        let layout = core::layout_diagram(mode.name(), json, objects.as_deref(), f64::from(now), width, height)?;
        let jugglers = self.engine.juggler_count();
        let look = Look {
            coloring,
            side,
            jugglers,
            juggler_colors: (0..jugglers).map(|j| self.engine.juggler_color(j)).collect(),
            pause_at: self.pause_target.map(|(target, _)| target),
            still: false,
        };
        let grid = diagram::draw(mode, &layout, area.width as usize, area.height as usize, &look);
        Some((grid, layout))
    }

    /// Retro's top line (aajm's site, style and objects) and its paused text while paused.
    fn retro_lines(&self) -> (String, Option<String>) {
        let s = strings();
        let (site, _) = self.engine.site();
        // The link's site, which the count reads; the engine's is written for showing.
        let juggled = self.player.state.get("pattern").and_then(Value::as_str).unwrap_or("");
        let objects = self.engine.object_count(juggled).to_string();
        let style = self.engine.style();
        let status = Strings::fill(s.retro_status, &[&site, &style, &objects]);
        let status = status.chars().map(|c| if c.is_control() { ' ' } else { c }).collect();
        (status, self.engine.is_paused().then(|| s.retro_paused.to_owned()))
    }

    /// Deletes the image and clears the screen, for the next draw to fill again.
    fn clear_screen(&mut self, terminal: &mut Tui) -> Result<(), Error> {
        if let Some(protocol) = self.protocol {
            let mut bytes = Vec::new();
            graphics::clear(protocol, &mut bytes);
            self.output.sink().write_all(&bytes).map_err(io_error)?;
        }
        terminal.clear().map_err(io_error)
    }

    /// The cell size in pixels: from the window size, else from the terminal's answer.
    fn cell(&self) -> Option<(u16, u16)> {
        terminal::window_size()
            .ok()
            .filter(|s| s.width > 0 && s.height > 0)
            .map(|s| (s.width / s.columns.max(1), s.height / s.rows.max(1)))
            .filter(|&(w, h)| w > 0 && h > 0)
            .or(self.probed_cell)
    }

    fn draw(&mut self, terminal: &mut Tui) -> Result<(), Error> {
        let size = terminal.size().map_err(io_error)?;
        self.note_pattern();
        let strip = self.strip();
        let show_siteswap = self.player.state.get("showSiteswap").and_then(Value::as_bool) == Some(true);
        let row_count = if show_siteswap { self.engine.site_rows() } else { 0 };
        let path = self.path();
        let shows_image = self.shows_image();
        // An image covers what is drawn over it, so the overlays get lines of their own above it, the title's
        // kept so that it does not move the image when it comes and goes (the path takes it while it shows, the
        // title then being left out); and so does the line above the bar that the hint and the messages show
        // in.
        let top = if shows_image { row_count as u16 + 1 } else { 0 };
        let place = PanelPlace::for_width(self.menu.is_some(), size.width);
        let areas = layout(
            size.into(),
            place,
            strip.as_ref().map(|(_, side, _, n)| (*side, *n)),
            top,
            // A strip along the bottom stays clear of the notices, as on the Mac, where it sits above the bar.
            u16::from(shows_image || strip.as_ref().is_some_and(|(_, side, ..)| *side == Side::Bottom)),
        );
        let view = areas.view;
        // An image left where the juggler no longer is, or under a popup, goes first; and what was drawn as text
        // goes before an image takes its place, as some terminals keep text under images.
        if let Some((last_view, last_image)) = self.shown {
            if last_image != shows_image || (last_image && last_view != view) {
                self.clear_screen(terminal)?;
            }
        }
        self.shown = Some((view, shows_image));
        let drawn = match (&strip, areas.strip) {
            (Some((mode, side, json, _)), Some(area)) => self
                .draw_strip(*mode, *side, json, area)
                .map(|(grid, layout)| (grid, (area, *side, layout))),
            _ => None,
        };
        let (grid, strip_shown) = drawn.unzip();
        self.strip_shown = strip_shown;
        let cell = self.cell();
        let protocol = self.protocol.filter(|_| shows_image);
        let retro = self.renderer == Renderer::Retro;
        let blocks_kind = self.renderer.blocks();
        let mut image = None;
        if view.width > 0 && view.height > 0 {
            match protocol {
                Some(protocol) => {
                    let (w, h) = image_size(
                        protocol,
                        view.width,
                        view.height,
                        cell.unwrap_or(FALLBACK_CELL),
                        self.output.budget(),
                    );
                    self.engine.resize(w, h)?;
                    self.stats.time(Stage::Render, || self.engine.frame());
                    self.stats
                        .time(Stage::Readback, || self.engine.read_into(&mut self.frame))?;
                    let at = Placement {
                        col: view.x,
                        row: view.y,
                        cols: view.width,
                        rows: view.height,
                    };
                    image = Some(at);
                }
                None => {
                    let (cols, rows) = (view.width as usize, view.height as usize);
                    let (w, h) = match (retro, self.renderer.blocks()) {
                        (true, _) => retro::frame_size(view.width, view.height, cell),
                        (false, Some(_)) => blocks::frame_size(view.width, view.height, cell),
                        (false, None) => halfblock::frame_size(view.width, view.height, cell),
                    };
                    self.engine.resize(w, h)?;
                    self.stats.time(Stage::Render, || self.engine.frame());
                    self.stats
                        .time(Stage::Readback, || self.engine.read_into(&mut self.frame))?;
                    // What the frame becomes in cells counts as its encoding.
                    let options = self.app_settings.retro;
                    let (frame, pixels) = (&self.frame, &mut self.pixels);
                    let (quarters, glyphs, colors, cells) =
                        (&mut self.quarters, &mut self.glyphs, &mut self.colors, &mut self.cells);
                    self.stats
                        .time(Stage::Encode, || match (retro, self.renderer.blocks()) {
                            (true, _) => {
                                retro::quarters(frame, cols, rows, quarters, options.color.then_some(&mut *colors));
                                retro::glyphs(quarters, cols, options.dither, glyphs);
                            }
                            (false, Some(kind)) => {
                                halfblock::downsample(frame, cols * 2, rows * kind.rows(), pixels);
                                blocks::fit_all(pixels, cols, rows, kind, cells);
                            }
                            (false, None) => halfblock::downsample(frame, cols, rows * 2, pixels),
                        });
                }
            }
        }
        if self.pause_target.is_some() {
            self.check_diagram_pause();
        }

        // Read with the frame they go with.
        let rows = if show_siteswap { self.site_rows() } else { Vec::new() };
        let now = Instant::now();
        if self.message.as_ref().is_some_and(|m| now >= m.until) {
            self.message = None;
        }
        if self.hint.is_some_and(|(_, until)| now >= until) {
            self.hint = None;
        }
        self.place_bar(&areas);
        let panel_rows = match (areas.panel, &mut self.menu) {
            (Some(panel), Some(menu)) => {
                // A side panel's right edge is its border.
                let border = u16::from(matches!(place, PanelPlace::Side(_)));
                menu.width = panel.width.saturating_sub(2 + border);
                let rows = self.menu_rows();
                self.settle_menu(&rows);
                rows
            }
            _ => Vec::new(),
        };
        let notice = self.notice();
        let bar_focus = self.bar_focus;
        let popup_focus = self.quick.as_ref().and_then(|q| q.focus);
        let popup_title = self
            .quick
            .as_ref()
            .and_then(|q| quickbar::popup_title(q.popup, strings()));
        let mut overlays = Overlays {
            path: &path,
            rows: &rows,
            // The path names the pattern already.
            title: self.title.as_ref().filter(|_| path.is_empty()).map(|(t, _)| t.as_str()),
            paused: self.engine.is_paused(),
        };
        // Retro has aajm's top line, and its paused text in place of the badge: two lines under the top line as
        // aajm has it, or under the overlays when they reach that far; the badge where there is no room for it.
        let retro_lines = retro.then(|| {
            let (status, paused) = self.retro_lines();
            let row = (1 + overlays.height()).max(3);
            let paused = paused
                .filter(|_| view.height > row && view.width > 1)
                .map(|text| (row, text));
            if paused.is_some() {
                overlays.paused = false;
            }
            (status, paused)
        });
        // Over an image they show only on lines of their own; in retro, under its top line.
        let overlay_area = match areas.top {
            Some(top) => top,
            None if shows_image => Rect::default(),
            None if retro => Rect {
                y: view.y + 1,
                height: view.height.saturating_sub(1),
                ..view
            },
            None => view,
        };
        let mut resized = false;
        terminal
            .draw(|f: &mut TuiFrame| {
                // The terminal may have changed size since the frame was rendered for it.
                if f.area() != Rect::from(size) {
                    resized = true;
                    return;
                }
                if shows_image {
                    skip(f, view);
                } else if let Some((status, paused)) = &retro_lines {
                    let options = self.app_settings.retro;
                    f.render_widget(
                        Retro {
                            quarters: &self.quarters,
                            glyphs: &self.glyphs,
                            colors: if options.color { &self.colors } else { &[] },
                            width: view.width as usize,
                            options,
                        },
                        view,
                    );
                    let buf = f.buffer_mut();
                    let width = usize::from(view.width);
                    let style = options.screen.text_style();
                    if view.height > 0 {
                        buf.set_stringn(view.x, view.y, status, width, style);
                    }
                    if let Some((row, text)) = paused {
                        buf.set_stringn(view.x + 1, view.y + *row, text, width - 1, style);
                    }
                } else if let Some(kind) = blocks_kind {
                    f.render_widget(
                        Blocks {
                            cells: &self.cells,
                            width: view.width as usize,
                            kind,
                        },
                        view,
                    );
                } else {
                    f.render_widget(
                        HalfBlocks {
                            pixels: &self.pixels,
                            width: view.width as usize,
                        },
                        view,
                    );
                }
                let pixels = &self.pixels;
                let cells = &self.cells;
                let under = |x: u16, y: u16| {
                    if shows_image || retro || !view.contains((x, y).into()) {
                        return None;
                    }
                    let (col, row) = (usize::from(x - view.x), usize::from(y - view.y));
                    let width = usize::from(view.width);
                    if let Some(kind) = blocks_kind {
                        let [r, g, b] = cells.get(row * width + col)?.mean(kind);
                        return Some((r, g, b));
                    }
                    let top = pixels.get(row * 2 * width + col)?;
                    let bottom = pixels.get((row * 2 + 1) * width + col)?;
                    let mean = |i: usize| ((u16::from(top[i]) + u16::from(bottom[i])) / 2) as u8;
                    Some((mean(0), mean(1), mean(2)))
                };
                overlays.render(f.buffer_mut(), overlay_area, &under);
                let s = strings();
                if let (Some(grid), Some(area)) = (&grid, areas.strip) {
                    f.render_widget(grid, area);
                }
                let mut cursor = None;
                if let (Some(area), Some(menu)) = (areas.panel, &mut self.menu) {
                    cursor = menu.render(f, area, &panel_rows, matches!(place, PanelPlace::Side(_)));
                }
                if let (Some((text, style, keep_end)), Some(area)) = (&notice, areas.notice) {
                    let room = usize::from(area.width.saturating_sub(2));
                    let text = if *keep_end {
                        shorten_start(text, room)
                    } else {
                        shorten(text, room)
                    };
                    let text = format!(" {text} ");
                    let width = Span::raw(text.as_str()).width() as u16;
                    let x = area.x + area.width.saturating_sub(width) / 2;
                    f.buffer_mut()
                        .set_stringn(x, area.y, &text, usize::from(area.width), *style);
                }
                if let Some(shown) = &self.bar_shown {
                    let max = areas.bar.right().saturating_sub(shown.x);
                    let count = shown.bar.line.stops.len();
                    let in_bar = bar_focus.filter(|&i| i < count);
                    shown.bar.line.render(f.buffer_mut(), shown.x, shown.y, max, in_bar);
                    if let Some((strip, x, y)) = &shown.strip {
                        let max = areas.bar.right().saturating_sub(*x);
                        let in_strip = bar_focus.and_then(|i| i.checked_sub(count));
                        strip.render(f.buffer_mut(), *x, *y, max, in_strip);
                    }
                }
                if let Some(popup) = &self.popup_shown {
                    render_popup(f, popup, popup_title, popup_focus);
                }
                let whole = f.area();
                match &mut self.sheet {
                    // Over everything, the quick bar too, as the Mac's sheets are: the QR code needs the rows.
                    Some(open) => {
                        if let Some(cursor) = open.render(f.buffer_mut(), whole, s) {
                            f.set_cursor_position(cursor);
                        }
                    }
                    None => {
                        if let Some(cursor) = cursor.filter(|_| self.popup_shown.is_none()) {
                            f.set_cursor_position(cursor);
                        }
                    }
                }
            })
            .map_err(io_error)?;
        self.dirty |= resized;
        let image = image.filter(|_| !resized).map(|at| (&mut self.frame, at));
        self.output.send(image).map_err(io_error)
    }

    /// Where the library pattern juggled sits in the library (as the menu browses it), while the path bar is on;
    /// empty for a typed or generated siteswap.
    fn path(&self) -> Vec<String> {
        let (Some(library), Some(pattern)) = (self.player.library(), self.player.current_pattern()) else {
            return Vec::new();
        };
        if !self.app_settings.path_bar {
            return Vec::new();
        }
        library.path(pattern, self.player.current_category().as_deref())
    }

    /// Fits the bar to the bar's row and places the open popup above its control; no bar while Randomize hides
    /// it.
    fn place_bar(&mut self, areas: &Areas) {
        let row = areas.bar;
        self.bar_width = row.width;
        self.bar_row = Some(row.y);
        // The strip takes the line above the bar while paused, a message coming first.
        let strip_row = areas
            .notice
            .filter(|_| self.engine.is_paused() && self.message.is_none());
        self.bar_shown = (!self.bar_hidden()).then(|| {
            let bar = self.build_bar();
            let x = row.x + row.width.saturating_sub(bar.line.width) / 2;
            let strip = strip_row.map(|area| {
                let strip = quickbar::paused_strip(strings());
                let x = area.x + area.width.saturating_sub(strip.width) / 2;
                (strip, x, area.y)
            });
            BarShown {
                bar,
                x,
                y: row.y,
                strip,
            }
        });
        if let Some(shown) = &self.bar_shown {
            // Other controls in the bar (a resize, a value's width) put other stops at the keyboard's place.
            let fit: Vec<Control> = shown.bar.shown.iter().map(|(c, ..)| *c).collect();
            if fit != self.bar_fit || self.bar_focus.is_some_and(|i| i >= shown.stops().len()) {
                self.bar_focus = None;
            }
            self.bar_fit = fit;
        }
        self.popup_shown = None;
        let Some(popup) = self.quick.as_ref().map(|q| q.popup) else {
            return;
        };
        // A panel goes with its control when the control no longer fits the bar.
        if let (Popup::Panel(control), Some(b)) = (popup, &self.bar_shown) {
            if !b.bar.shown.iter().any(|(c, ..)| *c == control) {
                self.quick = None;
                return;
            }
        }
        let lines = quickbar::wrap(self.popup_lines(popup), row.width.saturating_sub(4));
        let middle = (row.x + row.width / 2, row.x + row.width / 2);
        let anchor = self.bar_shown.as_ref().and_then(|b| {
            let (start, end) = match popup {
                Popup::Panel(control) => b
                    .bar
                    .shown
                    .iter()
                    .find(|(c, ..)| *c == control)
                    .map(|(_, s, e)| (*s, *e)),
                Popup::More | Popup::Editor => Some(b.bar.more),
            }?;
            Some((b.x + start, b.x + end))
        });
        let width = lines.iter().map(|l| l.width).max().unwrap_or(0) + 4;
        let height = lines.len() as u16 + 2;
        let bottom = areas.notice.map_or(row.y, |n| n.y);
        let screen = Rect {
            x: row.x,
            y: 0,
            width: row.width,
            height: bottom,
        };
        let area = quickbar::place(screen, anchor.unwrap_or(middle), width, height, bottom);
        let inner = Rect {
            x: area.x + 2,
            y: area.y + 1,
            width: area.width.saturating_sub(4),
            height: area.height.saturating_sub(2),
        };
        let Some(quick) = &mut self.quick else {
            return;
        };
        if inner.width == 0 || inner.height == 0 {
            return;
        }
        let valid = |(l, s): (usize, usize)| lines.get(l).is_some_and(|line| s < line.stops.len());
        quick.focus = quick.focus.filter(|&f| valid(f));
        // The keyboard's choice kept in view.
        let shown = usize::from(inner.height);
        if let Some((line, _)) = quick.focus {
            if line < quick.top {
                quick.top = line;
            } else if line >= quick.top + shown {
                quick.top = line + 1 - shown;
            }
        }
        quick.top = quick.top.min(lines.len().saturating_sub(shown));
        self.popup_shown = Some(PopupShown {
            area,
            inner,
            lines,
            top: quick.top,
        });
    }

    /// What shows in the line above the bar: a message, else the help hint while the bar shows.
    fn notice(&self) -> Option<(String, Style, bool)> {
        let ground = Style::new().bg(Color::Rgb(quickbar::GROUND.0, quickbar::GROUND.1, quickbar::GROUND.2));
        if let Some(m) = &self.message {
            let fg = if m.error {
                Color::Rgb(0xff, 0x44, 0x44)
            } else {
                Color::White
            };
            return Some((m.text.clone(), ground.fg(fg), m.keep_end));
        }
        // The paused strip has the line while paused.
        let hint = self
            .hint
            .filter(|_| self.bar_shown.as_ref().is_some_and(|b| b.strip.is_none()));
        hint.map(|(text, _)| (text.to_owned(), ground.fg(Color::White), false))
    }

    /// The engine's site as the siteswap display shows it, and where the bytes of `ranges` fall in it.
    fn shown(&mut self, site: String, ranges: &[Range<usize>]) -> (String, Vec<Range<usize>>) {
        let key = (self.engine.engine_type(), site);
        if !self.shown_sites.contains_key(&key) {
            // A new pattern's sites take the place of the last one's.
            if self.shown_sites.len() > 32 {
                self.shown_sites.clear();
            }
            let site = &key.1;
            let positions = (0..=site.len())
                .map(|pos| self.engine.shown_site_pos(site, pos))
                .collect();
            let text = self.engine.shown_site(site);
            self.shown_sites.insert(key.clone(), ShownSite { text, positions });
        }
        let shown = &self.shown_sites[&key];
        let at = |pos: usize| shown.positions.get(pos).copied().unwrap_or(0).min(shown.text.len());
        let ranges = ranges
            .iter()
            .map(|r| {
                let start = at(r.start);
                start..at(r.end).max(start)
            })
            .collect();
        (shown.text.clone(), ranges)
    }

    /// The siteswap's rows as the web and Apple apps show them: the throws being made in each, in a routine the
    /// part juggled, and for passing patterns written per juggler a row per juggler. None while there is no site.
    fn site_rows(&mut self) -> Vec<Row> {
        let count = self.engine.site_rows();
        let rows = if count <= 1 {
            let (site, throw) = self.engine.site();
            match self.engine.part() {
                None => {
                    let (text, ranges) = self.shown(site, &[throw]);
                    vec![Row::from_bytes(text, &ranges, None)]
                }
                Some(part) => {
                    // each juggler's throw in the routine's part, or the part itself where there are none
                    let throws: Vec<_> = (0..self.engine.juggler_count())
                        .filter_map(|j| self.engine.part_throw(j))
                        .collect();
                    let thrown = !throws.is_empty();
                    let mut ranges = if thrown { throws } else { vec![part.clone()] };
                    ranges.push(part);
                    let (text, mut ranges) = self.shown(site, &ranges);
                    let part = ranges.pop().filter(|_| thrown);
                    vec![Row::from_bytes(text, &ranges, part)]
                }
            }
        } else {
            (0..count)
                .map(|r| {
                    let (site, throw) = self.engine.row_site(r);
                    let (text, ranges) = self.shown(site, &[throw]);
                    let mut row = Row::from_bytes(text, &ranges, None);
                    row.juggler = Some((r, self.engine.body_color(r)));
                    row
                })
                .collect()
        };
        if rows.first().is_some_and(|r| r.site.is_empty()) {
            Vec::new()
        } else {
            rows
        }
    }
}

/// What both engines say of a typed siteswap; None for no text (`JugglerModel.validate`).
fn validate(engine: &Engine, text: &str) -> Option<Validation> {
    let site = text.trim();
    (!site.is_empty()).then(|| Validation {
        jm: engine.is_valid_jm_pattern(site),
        js: engine.is_valid_js_pattern(site),
        valid: engine.is_valid_pattern(site),
    })
}

/// The menu open: the one open, else the one closed last as it was, else `first`.
fn opened_menu<'a>(
    open: &'a mut Option<Menu>,
    parked: &mut Option<Menu>,
    first: impl FnOnce() -> Menu,
) -> &'a mut Menu {
    if open.is_none() {
        *open = Some(parked.take().unwrap_or_else(first));
    }
    open.as_mut().expect("opened")
}

/// The menu button: an open menu closes, kept for the next opening; a closed one opens on the tab used last with
/// the keyboard on the tab row, so that ← → go on to the other tabs.
fn toggle_menu(open: &mut Option<Menu>, parked: &mut Option<Menu>, first: impl FnOnce() -> Menu) {
    if open.is_some() {
        *parked = open.take();
        return;
    }
    let menu = opened_menu(open, parked, first);
    menu.show_tab(menu.tab);
}

/// A folder typed, `~` standing for the home folder.
fn expand_home(folder: &str) -> PathBuf {
    match (folder.strip_prefix('~'), std::env::var_os("HOME")) {
        (Some(rest), Some(home)) if rest.is_empty() || rest.starts_with('/') => {
            Path::new(&home).join(rest.trim_start_matches('/'))
        }
        _ => PathBuf::from(folder),
    }
}

#[derive(Debug, PartialEq)]
struct Areas {
    view: Rect,
    panel: Option<Rect>,
    strip: Option<Rect>,
    /// Lines kept free above the juggler for the overlays.
    top: Option<Rect>,
    /// The line above the bar, for the help hint and the messages.
    notice: Option<Rect>,
    /// The quick bar's row, under the stage.
    bar: Rect,
}

/// The juggler's area; the menu panel's on its left, or over the whole width (with the line under it for the
/// notices); `top` lines above the juggler for the overlays and `bottom` lines below it for the notices; the diagram
/// strip, `strip`'s side and thickness, next to the juggler and within those lines (it takes at most half the height
/// or a third of the width); and the quick bar's row.
fn layout(area: Rect, panel: PanelPlace, strip: Option<(Side, u16)>, top: u16, bottom: u16) -> Areas {
    let [above, bar] = Layout::vertical([Constraint::Min(0), Constraint::Length(1)]).areas(area);
    let (panel, mut rest) = match panel {
        PanelPlace::None => (None, above),
        PanelPlace::Side(width) => {
            let width = width.min(above.width);
            let [panel, rest] = Layout::horizontal([Constraint::Length(width), Constraint::Min(0)]).areas(above);
            (Some(panel), rest)
        }
        PanelPlace::Full => {
            let [panel, notice] = Layout::vertical([Constraint::Min(0), Constraint::Length(1)]).areas(above);
            return Areas {
                view: Rect::default(),
                panel: Some(panel),
                strip: None,
                top: None,
                notice: Some(notice),
                bar,
            };
        }
    };
    let stage = rest;
    // As many as fit, leaving the juggler a line.
    let top = top.min(rest.height.saturating_sub(1));
    let top = (top > 0).then(|| {
        let [lines, view] = Layout::vertical([Constraint::Length(top), Constraint::Min(0)]).areas(rest);
        rest = view;
        lines
    });
    let bottom = bottom.min(rest.height.saturating_sub(1));
    if bottom > 0 {
        let [view, _] = Layout::vertical([Constraint::Min(0), Constraint::Length(bottom)]).areas(rest);
        rest = view;
    }
    let strip = strip.map(|(side, thickness)| {
        let (strip, view) = match side {
            Side::Bottom => {
                let n = thickness.min(rest.height / 2);
                let [view, strip] = Layout::vertical([Constraint::Min(0), Constraint::Length(n)]).areas(rest);
                (strip, view)
            }
            Side::Left => {
                let n = thickness.min(rest.width / 3);
                let [strip, view] = Layout::horizontal([Constraint::Length(n), Constraint::Min(0)]).areas(rest);
                (strip, view)
            }
            Side::Right => {
                let n = thickness.min(rest.width / 3);
                let [view, strip] = Layout::horizontal([Constraint::Min(0), Constraint::Length(n)]).areas(rest);
                (strip, view)
            }
        };
        rest = view;
        strip
    });
    let notice = (stage.height > 0).then(|| Rect {
        y: stage.bottom() - 1,
        height: 1,
        ..stage
    });
    Areas {
        view: rest,
        panel,
        strip: strip.filter(|s| s.width > 0 && s.height > 0),
        top,
        notice,
        bar: Rect {
            x: stage.x,
            width: stage.width,
            ..bar
        },
    }
}

/// A quick bar popup: a box with its title, if it has one, its lines from the first shown, the keyboard's
/// choice reversed.
fn render_popup(f: &mut TuiFrame, popup: &PopupShown, title: Option<&str>, focus: Option<(usize, usize)>) {
    f.render_widget(Clear, popup.area);
    let mut block = Block::new().borders(Borders::ALL).style(quickbar::popup_style());
    if let Some(title) = title {
        block = block.title(format!(" {title} "));
    }
    f.render_widget(block, popup.area);
    let inner = popup.inner;
    // Arrows on the border where there are more lines above or below.
    let corner = popup.area.right().saturating_sub(3);
    if popup.top > 0 {
        f.buffer_mut()[(corner, popup.area.y)].set_char('▲');
    }
    if popup.top + usize::from(inner.height) < popup.lines.len() {
        f.buffer_mut()[(corner, popup.area.bottom() - 1)].set_char('▼');
    }
    for (i, line) in popup
        .lines
        .iter()
        .enumerate()
        .skip(popup.top)
        .take(usize::from(inner.height))
    {
        let y = inner.y + (i - popup.top) as u16;
        let focus = focus.filter(|(l, _)| *l == i).map(|(_, s)| s);
        line.render(f.buffer_mut(), inner.x, y, inner.width, focus);
    }
}

/// Leaves `area`'s cells to the image drawn over them.
fn skip(f: &mut TuiFrame, area: Rect) {
    let buf = f.buffer_mut();
    for y in area.top()..area.bottom() {
        for x in area.left()..area.right() {
            buf[(x, y)].set_diff_option(CellDiffOption::Skip);
        }
    }
}

/// Saves the pattern sheet in `folder` as text, and its QR code as a PNG beside it (the Mac's Print): what to say
/// of it, and whether it failed.
fn save_sheet(share: &sheet::Share, folder: &Path, s: &Strings) -> (String, bool) {
    let base = sheet::file_name(&share.name);
    let text = folder.join(format!("{base}.txt"));
    let image = folder.join(format!("{base}-qr.png"));
    let failed = |path: &Path, e: &dyn std::fmt::Display| {
        let text = Strings::fill(s.menu.file_not_saved, &[&path.display().to_string(), &e.to_string()]);
        (text, true)
    };
    // Both or neither, so that a save that failed can be tried again.
    let exists = io::Error::from(io::ErrorKind::AlreadyExists);
    for path in [&text, &image] {
        if path.exists() {
            return failed(path, &exists);
        }
    }
    let png = match share.qr.as_ref().map(sheet::Qr::png).transpose() {
        Ok(png) => png,
        Err(e) => return failed(&image, &e),
    };
    if let Err(e) = sheet::write_new(&text, sheet::sheet_text(share, &s.sheet).as_bytes()) {
        return failed(&text, &e);
    }
    let shown = std::fs::canonicalize(&text).unwrap_or_else(|_| text.clone());
    let mut saved = shown.display().to_string();
    if let Some(png) = png {
        if let Err(e) = sheet::write_new(&image, &png) {
            _ = std::fs::remove_file(&text);
            return failed(&image, &e);
        }
        saved += &format!(
            ", {}",
            image
                .file_name()
                .map_or(String::new(), |n| n.to_string_lossy().into_owned())
        );
    }
    (Strings::fill(s.menu.saved_to, &[&saved]), false)
}

fn io_error(e: io::Error) -> Error {
    Error(format!("terminal: {e}"))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn speed_steps() {
        assert_eq!(step_speed(1.0, true), 1.25);
        assert_eq!(step_speed(1.0, false), 0.75);
        assert_eq!(step_speed(1.1, true), 1.25);
        assert_eq!(step_speed(1.1, false), 1.0);
        assert_eq!(step_speed(3.0, true), 3.0);
        assert_eq!(step_speed(0.1, false), 0.1);
        assert_eq!(step_speed(5.0, false), 3.0);
        assert_eq!(step_speed(5.0, true), 3.0, "past the last step");
        assert_eq!(step_speed(0.05, false), 0.1, "below the first step");
        assert_eq!(step_speed(0.05, true), 0.1);
        assert_eq!(speed_label(1.0), "1×");
        assert_eq!(speed_label(0.25), "0.25×");
        assert_eq!(speed_label(1.0 / 3.0), "0.33×");
    }

    #[test]
    fn links_go_on_the_clipboard_with_osc_52() {
        assert_eq!(osc52("hi"), b"\x1b]52;c;aGk=\x07");
    }

    #[test]
    fn randomize_waits_while_paused() {
        let now = Instant::now();
        let due = Some(now - Duration::from_secs(1));
        assert!(randomize_due(due, now, false));
        assert!(!randomize_due(due, now, true), "no pick while paused");
        assert!(!randomize_due(None, now, false), "not randomizing");
        let interval = Duration::from_secs(20);
        assert_eq!(
            after_resume(due, now, interval),
            Some(now + interval),
            "a whole interval after playing on"
        );
        assert_eq!(after_resume(None, now, interval), None);
    }

    #[test]
    fn long_labels_are_shortened() {
        assert_eq!(shorten("531", 5), "531");
        assert_eq!(shorten("97531", 4), "975…");
        assert_eq!(shorten_start("/a/b/c.jm", 5), "…c.jm");
        assert_eq!(shorten_start("531", 5), "531");
    }

    #[test]
    fn inputs_show_their_end() {
        assert_eq!(tail("97531", 3), "531");
        assert_eq!(tail("97531", 9), "97531");
        assert_eq!(tail("ab", 0), "");
    }

    #[test]
    fn look_is_pinned_once_into_older_pins() {
        let dir = std::env::temp_dir().join(format!("jmtui-test-{}-pins", std::process::id()));
        _ = std::fs::remove_dir_all(&dir);
        // A first start: the default pins, Look among them, noted.
        let mut fresh = AppSettings::load(Some(dir.clone()));
        let (pins, changed) = start_pins(&mut fresh);
        assert!(changed && fresh.look_added);
        assert!(pins.contains(&Control::Look));
        // Pins saved before Look: it goes in after View, once.
        let mut old = AppSettings::load(Some(dir.clone()));
        old.quickbar = Some("speed,view,engine".into());
        old.save().unwrap();
        let mut settings = AppSettings::load(Some(dir.clone()));
        let (pins, changed) = start_pins(&mut settings);
        assert!(changed);
        // Pins saved before Look and Scene: both go in, in their places, once.
        assert_eq!(
            pins,
            [
                Control::Speed,
                Control::Scene,
                Control::View,
                Control::Look,
                Control::Engine
            ]
        );
        assert_eq!(settings.quickbar.as_deref(), Some("speed,scene,view,look,engine"));
        settings.save().unwrap();
        // Unpinned, it stays unpinned.
        settings.quickbar = Some("speed,view,engine".into());
        settings.save().unwrap();
        let mut again = AppSettings::load(Some(dir.clone()));
        let (pins, changed) = start_pins(&mut again);
        assert!(!changed);
        assert_eq!(pins, [Control::Speed, Control::View, Control::Engine]);
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn the_look_hint_comes_the_start_after_the_help_hint() {
        use crate::strings::EN;
        let mut settings = AppSettings::load(None);
        assert_eq!(next_hint(&mut settings, &EN), Some("Press ? for shortcuts"));
        assert_eq!(next_hint(&mut settings, &EN), Some("Press g to change the look"));
        assert_eq!(next_hint(&mut settings, &EN), None);
        assert!(settings.help_hint && settings.look_hint);
    }

    #[test]
    fn renderer_choices() {
        assert_eq!(RendererChoice::parse("auto"), Some(RendererChoice::Auto));
        assert_eq!(RendererChoice::parse("halfblock"), Some(RendererChoice::HalfBlock));
        assert_eq!(
            RendererChoice::parse("sixel"),
            Some(RendererChoice::Forced(Protocol::Sixel))
        );
        assert_eq!(RendererChoice::parse("png"), None);
        assert_eq!(RendererChoice::parse("retro"), Some(RendererChoice::Retro));
        assert_eq!(RendererChoice::parse("sextant"), Some(RendererChoice::Sextant));
        assert_eq!(RendererChoice::parse("octants"), Some(RendererChoice::Octant));
        assert_eq!(
            RendererChoice::Octant.renderer(true, Some(Renderer::Retro), Renderer::Image),
            Renderer::Octants
        );
    }

    #[test]
    fn renderers_go_round_and_start_as_chosen() {
        use crate::strings::{EN, NB};
        use Renderer::{HalfBlocks, Image, Octants, Retro, Sextants};
        assert_eq!(Image.next(true), HalfBlocks);
        assert_eq!(HalfBlocks.next(true), Sextants);
        assert_eq!(Sextants.next(true), Octants);
        assert_eq!(Octants.next(true), Retro);
        assert_eq!(Retro.next(true), Image);
        assert_eq!(Retro.next(false), HalfBlocks, "no images to go to");
        assert_eq!(Octants.next(false), Retro);
        assert_eq!(Image.next(false), HalfBlocks);
        for r in Renderer::ALL {
            assert_eq!(Renderer::of(r.id()), Some(r));
        }
        assert_eq!(
            Renderer::offered(false).collect::<Vec<_>>(),
            [HalfBlocks, Sextants, Octants, Retro]
        );
        assert_eq!(Renderer::of("sixel"), None);
        assert_eq!(Retro.name(None, &EN), "retro (aajm)");
        assert_eq!(
            (Sextants.name(None, &NB), Octants.name(None, &NB)),
            ("sekstanter".into(), "oktanter".into())
        );
        let titles: Vec<String> = Renderer::ALL.iter().map(|r| r.title(&EN)).collect();
        assert_eq!(titles, ["Image", "Half-blocks", "Sextants", "Octants", "Retro"]);
        assert_eq!(HalfBlocks.title(&NB), "Halvblokker");
        assert_eq!(Image.name(Some(Protocol::Kitty), &crate::strings::EN), "image (kitty)");

        let auto = RendererChoice::Auto;
        assert_eq!(auto.renderer(true, None, Image), Image, "the terminal's default");
        assert_eq!(auto.renderer(true, None, HalfBlocks), HalfBlocks);
        assert_eq!(auto.renderer(false, None, Retro), Retro);
        assert_eq!(auto.renderer(true, Some(Retro), Image), Retro, "the one saved");
        assert_eq!(auto.renderer(true, Some(Image), HalfBlocks), Image);
        assert_eq!(auto.renderer(false, Some(HalfBlocks), Retro), HalfBlocks);
        assert_eq!(auto.renderer(false, Some(Image), Retro), Retro, "no images here");
        assert_eq!(auto.renderer(false, Some(Image), HalfBlocks), HalfBlocks);
        assert_eq!(
            RendererChoice::Retro.renderer(true, Some(Image), Image),
            Retro,
            "asked for"
        );
        assert_eq!(RendererChoice::HalfBlock.renderer(true, Some(Retro), Retro), HalfBlocks);
        assert_eq!(
            RendererChoice::Forced(Protocol::Sixel).renderer(false, Some(Retro), Retro),
            Image
        );
    }

    fn env(pairs: &'static [(&str, &str)]) -> impl Fn(&str) -> Option<String> {
        move |k: &str| pairs.iter().find(|(key, _)| *key == k).map(|(_, v)| v.to_string())
    }

    #[test]
    fn each_terminal_starts_with_what_it_draws_best() {
        use Renderer::{HalfBlocks, Image, Retro};
        let truecolor = env(&[("COLORTERM", "truecolor")]);
        assert_eq!(
            default_renderer(Some(Protocol::Kitty), env(&[])),
            Image,
            "replaced in place"
        );
        assert_eq!(
            default_renderer(Some(Protocol::Iterm2), &truecolor),
            HalfBlocks,
            "drawn over"
        );
        assert_eq!(default_renderer(Some(Protocol::Sixel), &truecolor), HalfBlocks);
        assert_eq!(default_renderer(None, &truecolor), HalfBlocks);
        assert_eq!(default_renderer(None, env(&[("COLORTERM", "24bit")])), HalfBlocks);
        assert_eq!(default_renderer(None, env(&[])), Retro, "no 24-bit colour");
        assert_eq!(default_renderer(None, env(&[("COLORTERM", "yes")])), Retro);
        assert_eq!(
            default_renderer(None, env(&[("TERM", "xterm-direct")])),
            HalfBlocks,
            "terminfo's direct colour"
        );
        let apple = env(&[("TERM_PROGRAM", "Apple_Terminal"), ("COLORTERM", "truecolor")]);
        assert_eq!(default_renderer(None, apple), Retro, "slow text");
    }

    #[test]
    fn the_renderer_is_remembered_per_terminal() {
        assert_eq!(
            terminal_id(env(&[("TERM_PROGRAM", "ghostty"), ("TERM", "xterm-ghostty")])),
            "ghostty"
        );
        assert_eq!(
            terminal_id(env(&[("TERM_PROGRAM", "Apple_Terminal")])),
            "Apple_Terminal"
        );
        assert_eq!(terminal_id(env(&[("TERM", "xterm-kitty")])), "xterm-kitty");
        assert_eq!(terminal_id(env(&[("TERM_PROGRAM", ""), ("TERM", "foot")])), "foot");
        let tmux = env(&[
            ("TMUX", "/tmp/tmux-501/default,1,0"),
            ("TERM_PROGRAM", "tmux"),
            ("TERM", "screen"),
        ]);
        assert_eq!(terminal_id(tmux), "tmux");
        assert_eq!(
            terminal_id(env(&[("STY", "1.pts"), ("TERM_PROGRAM", "iTerm.app")])),
            "screen"
        );
        assert_eq!(terminal_id(env(&[("TERM", "screen.xterm-256color")])), "screen");
        assert_eq!(terminal_id(env(&[])), "unknown");
    }

    #[test]
    fn the_menu_button_opens_on_the_tab_used_last() {
        let (mut open, mut parked) = (None, None);
        let first = || Menu::new(Tab::Siteswap, ".".into());
        toggle_menu(&mut open, &mut parked, first);
        assert_eq!(
            open.as_ref().map(|m| m.tab),
            Some(Tab::Siteswap),
            "the first opening's tab"
        );
        open.as_mut().unwrap().show_tab(Tab::Settings);
        toggle_menu(&mut open, &mut parked, first);
        assert!(open.is_none(), "closed");
        assert_eq!(parked.as_ref().map(|m| m.tab), Some(Tab::Settings), "kept");
        toggle_menu(&mut open, &mut parked, || panic!("the kept menu opens"));
        assert_eq!(open.as_ref().map(|m| m.tab), Some(Tab::Settings), "the tab used last");
        assert!(parked.is_none());
        // `p` and `s` open the kept menu too, on their own tabs.
        toggle_menu(&mut open, &mut parked, first);
        opened_menu(&mut open, &mut parked, || panic!("kept")).focus_field(Field::Search);
        assert_eq!(open.as_ref().map(|m| m.tab), Some(Tab::Pattern));
        // So do the bar's category and pattern names, on the Pattern tab.
        toggle_menu(&mut open, &mut parked, first);
        open = None;
        parked.as_mut().unwrap().show_tab(Tab::Settings);
        opened_menu(&mut open, &mut parked, || panic!("kept")).focus_picker(Pick::Category);
        assert_eq!(open.as_ref().map(|m| m.tab), Some(Tab::Pattern));
    }

    #[test]
    fn objects_and_diagrams_go_round() {
        use ffi::{JM_OBJECT_BALL as BALL, JM_OBJECT_CLUB as CLUB, JM_OBJECT_DEFAULT as DEFAULT};
        use ffi::{JM_OBJECT_FISH as FISH, JM_OBJECT_RING as RING};
        assert_eq!(
            next_object_type(DEFAULT, false),
            CLUB,
            "a JuggleMaster site's own objects show as balls"
        );
        assert_eq!(next_object_type(BALL, false), CLUB);
        assert_eq!(next_object_type(RING, false), BALL);
        assert_eq!(next_object_type(RING, true), DEFAULT);
        assert_eq!(next_object_type(DEFAULT, true), BALL);
        assert_eq!(next_object_type(FISH, false), RING, "fish are clubs");
        assert_eq!(next_diagram(""), "ladder");
        assert_eq!(next_diagram("ladder"), "causal");
        assert_eq!(next_diagram("causal"), "");
        assert_eq!(CAMERAS[1], CameraPreset::Front, "2 is the front");
    }

    #[test]
    fn zoom_steps_stop_at_the_framed_view() {
        assert_eq!(zoom_step(0.0, true), 0.05);
        assert_eq!(zoom_step(0.0, false), -0.2);
        assert_eq!(zoom_step(-0.1, true), 0.1, "back to 0, not past it");
        assert_eq!(zoom_step(0.03, false), -0.03);
        assert!((zoom_step(0.88, true) - 0.02).abs() < 1e-6, "within the range");
    }

    #[test]
    fn dragging_turns_or_pans_and_the_wheel_zooms_on_the_view_only() {
        let view = Rect::new(10, 0, 100, 20);
        let event = |kind, (column, row): (u16, u16), modifiers| MouseEvent {
            kind,
            column,
            row,
            modifiers,
        };
        let act = |kind, at, dragging| mouse_action(&event(kind, at, KeyModifiers::NONE), view, dragging, 0.5);
        let left = MouseButton::Left;
        let turning = Some(Drag::new((50, 5), false, true));
        let panning = Some(Drag::new((50, 5), true, false));
        assert_eq!(
            act(MouseEventKind::Down(left), (50, 5), None),
            MouseAction::Grab { pan: false }
        );
        assert_eq!(
            mouse_action(
                &event(MouseEventKind::Drag(left), (60, 7), KeyModifiers::SHIFT),
                view,
                turning,
                0.5
            ),
            MouseAction::Pan(0.25, 0.1),
            "Shift held pans"
        );
        assert_eq!(
            act(MouseEventKind::Down(MouseButton::Right), (50, 5), None),
            MouseAction::Grab { pan: true }
        );
        assert_eq!(
            act(MouseEventKind::Down(left), (5, 5), None),
            MouseAction::None,
            "a panel"
        );
        assert_eq!(
            act(MouseEventKind::Drag(left), (60, 7), turning),
            MouseAction::Turn(0.1, 0.1)
        );
        assert_eq!(
            act(MouseEventKind::Drag(MouseButton::Right), (60, 7), panning),
            MouseAction::Pan(0.25, 0.1),
            "shares of the height, a cell half as wide as tall"
        );
        assert_eq!(act(MouseEventKind::Drag(left), (60, 7), None), MouseAction::None);
        assert_eq!(act(MouseEventKind::Up(left), (60, 7), turning), MouseAction::Release);
        assert_eq!(
            act(MouseEventKind::ScrollUp, (50, 5), None),
            MouseAction::Zoom { zoom_in: true }
        );
        assert_eq!(
            act(MouseEventKind::ScrollDown, (50, 5), None),
            MouseAction::Zoom { zoom_in: false }
        );
        assert_eq!(act(MouseEventKind::ScrollDown, (5, 5), None), MouseAction::None);
    }

    #[test]
    fn the_strip_and_the_overlay_lines_take_from_the_juggler() {
        let area = Rect::new(0, 0, 120, 40);
        let plain = layout(area, PanelPlace::None, None, 0, 0);
        assert_eq!(plain.view, Rect::new(0, 0, 120, 39));
        assert_eq!(plain.bar, Rect::new(0, 39, 120, 1));
        assert_eq!(plain.notice, Some(Rect::new(0, 38, 120, 1)), "over the juggler");
        assert_eq!(plain.top, None);
        let bottom = layout(area, PanelPlace::None, Some((Side::Bottom, 6)), 2, 0);
        assert_eq!(bottom.strip, Some(Rect::new(0, 33, 120, 6)));
        assert_eq!(bottom.top, Some(Rect::new(0, 0, 120, 2)));
        assert_eq!(bottom.view, Rect::new(0, 2, 120, 31));
        let image = layout(area, PanelPlace::None, Some((Side::Bottom, 6)), 2, 1);
        assert_eq!(image.strip, Some(Rect::new(0, 32, 120, 6)), "above the notices' line");
        assert_eq!(image.notice, Some(Rect::new(0, 38, 120, 1)));
        let short = layout(Rect::new(0, 0, 120, 3), PanelPlace::None, None, 4, 0);
        assert_eq!(short.top, Some(Rect::new(0, 0, 120, 1)), "as many as fit");
        assert_eq!(short.view.height, 1);
        let left = layout(area, PanelPlace::None, Some((Side::Left, 10)), 2, 0);
        assert_eq!(
            left.strip,
            Some(Rect::new(0, 2, 10, 37)),
            "a side strip starts below the overlays"
        );
        let right = layout(area, PanelPlace::Side(48), Some((Side::Right, 100)), 0, 0);
        let panel = right.panel.unwrap();
        assert_eq!(panel.x, 0);
        let strip = right.strip.unwrap();
        assert_eq!(strip.width, (120 - panel.width) / 3, "at most a third");
        assert_eq!(strip.right(), 120);
        assert_eq!(right.view.right(), strip.x);
        assert_eq!(right.view.x, panel.right());
        assert_eq!(right.bar.x, panel.right(), "the bar is the stage's");
    }

    #[test]
    fn image_sizes() {
        use crate::output::{MAX_IMAGE_PIXELS, MIN_IMAGE_PIXELS};
        assert_eq!(
            image_size(Protocol::Kitty, 100, 30, (10, 20), MAX_IMAGE_PIXELS),
            (1000, 600)
        );
        assert_eq!(
            image_size(Protocol::Sixel, 100, 31, (10, 19), MAX_IMAGE_PIXELS),
            (1000, 588)
        );
        let (w, h) = image_size(Protocol::Iterm2, 200, 60, (20, 40), MAX_IMAGE_PIXELS);
        assert!(u64::from(w) * u64::from(h) <= MAX_IMAGE_PIXELS);
        assert_eq!((w * 10 / h), (4000 * 10 / 2400), "the aspect stays");
        let (w, h) = image_size(Protocol::Kitty, 200, 60, (20, 40), MIN_IMAGE_PIXELS);
        assert!(u64::from(w) * u64::from(h) <= MIN_IMAGE_PIXELS, "a lower budget");
        let (w, h) = image_size(Protocol::Sixel, 200, 60, (20, 40), MIN_IMAGE_PIXELS);
        assert_eq!((w, h), (4000, 2400), "Sixel is not scaled by the terminal");
    }
}
