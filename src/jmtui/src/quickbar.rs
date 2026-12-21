//! The quick bar along the bottom of the stage (the Mac's QuickBar.swift, the web's QuickBar.tsx): the pinned
//! controls in the command table's order, each with its value where the apps show one and its key; the rest of
//! them, and the pinned ones that do not fit the width, under More. A control with choices opens them in a popup
//! above it; More holds the edit mode, a checkbox per control for being in the bar.
//!
//! Bar and popups are built as lines of text with stops: the parts that do something when clicked or chosen.

use std::sync::OnceLock;

use ratatui::buffer::Buffer;
use ratatui::layout::Rect;
use ratatui::style::{Color, Modifier, Style};
use ratatui::text::Span;

use crate::core::{self, CommandTable, State};
use crate::ffi;
use crate::keys::{self, Command};
use crate::menu::Pick;
use crate::player;
use crate::retro::{self, Screen};
use crate::stage::{blend, Rgb};
use crate::strings::Strings;

/// A control the quick bar can show: the command table's quick controls this app has.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Control {
    Category,
    Pattern,
    Speed,
    Objects,
    Scene,
    View,
    /// The renderer and its options (the terminal's own).
    Look,
    Mode,
    Engine,
    Info,
    Share,
    Randomize,
    Pause,
    Diagram,
    Siteswap,
    Trails,
    Help,
    Settings,
}

impl Control {
    /// The control for a table id; None for those this app does not have (full screen, the passing editor).
    pub fn of(id: &str) -> Option<Self> {
        Some(match id {
            "category" => Self::Category,
            "pattern" => Self::Pattern,
            "speed" => Self::Speed,
            "objects" => Self::Objects,
            "scene" => Self::Scene,
            "view" => Self::View,
            "look" => Self::Look,
            "mode" => Self::Mode,
            "engine" => Self::Engine,
            "info" => Self::Info,
            "share" => Self::Share,
            "randomize" => Self::Randomize,
            "pause" => Self::Pause,
            "diagram" => Self::Diagram,
            "siteswap" => Self::Siteswap,
            "trails" => Self::Trails,
            "help" => Self::Help,
            "settings" => Self::Settings,
            _ => return None,
        })
    }

    pub fn id(self) -> &'static str {
        match self {
            Self::Category => "category",
            Self::Pattern => "pattern",
            Self::Speed => "speed",
            Self::Objects => "objects",
            Self::Scene => "scene",
            Self::View => "view",
            Self::Look => "look",
            Self::Mode => "mode",
            Self::Engine => "engine",
            Self::Info => "info",
            Self::Share => "share",
            Self::Randomize => "randomize",
            Self::Pause => "pause",
            Self::Diagram => "diagram",
            Self::Siteswap => "siteswap",
            Self::Trails => "trails",
            Self::Help => "help",
            Self::Settings => "settings",
        }
    }

    pub fn title(self, s: &Strings) -> &'static str {
        match self {
            Self::Category => s.quick_category,
            Self::Pattern => s.quick_pattern,
            Self::Speed => s.quick_speed,
            Self::Objects => s.quick_objects,
            Self::Scene => s.quick_scene,
            Self::View => s.quick_view,
            Self::Look => s.quick_look,
            Self::Mode => s.setting("mode"),
            Self::Engine => s.setting("engine"),
            Self::Trails => s.setting("trails"),
            Self::Info => Command::Info.title(s),
            Self::Share => Command::Share.title(s),
            Self::Randomize => s.setting("randomize"),
            Self::Pause => Command::Pause.title(s),
            Self::Diagram => Command::NextDiagram.title(s),
            Self::Siteswap => Command::SiteswapOverlay.title(s),
            Self::Help => Command::Help.title(s),
            Self::Settings => s.menu.tab_settings,
        }
    }

    /// Whether its choices open in a popup above it.
    pub fn is_panel(self) -> bool {
        matches!(
            self,
            Self::Speed | Self::Objects | Self::Scene | Self::View | Self::Look
        )
    }

    /// The commands of a control that is buttons.
    fn commands(self) -> &'static [Command] {
        match self {
            Self::Category => &[Command::PreviousCategory, Command::NextCategory],
            Self::Pattern => &[Command::PreviousPattern, Command::NextPattern],
            Self::Info => &[Command::Info],
            Self::Share => &[Command::Share],
            Self::Randomize => &[Command::Randomize],
            Self::Pause => &[Command::Pause],
            Self::Diagram => &[Command::NextDiagram],
            Self::Siteswap => &[Command::SiteswapOverlay],
            Self::Help => &[Command::Help],
            Self::Speed
            | Self::Objects
            | Self::Scene
            | Self::View
            | Self::Look
            | Self::Mode
            | Self::Engine
            | Self::Trails
            | Self::Settings => &[],
        }
    }
}

/// The quick controls a terminal has, in the table's order, and those pinned at first.
pub struct Controls {
    pub available: Vec<Control>,
    pub default_pinned: Vec<Control>,
}

impl Controls {
    /// The table's controls but those that need something of the platform (a full-screen window) and those this
    /// app leaves out, with the terminal's Look after View, pinned at first.
    pub fn of(table: &CommandTable) -> Self {
        let mut available: Vec<Control> = table
            .quick_controls
            .iter()
            .filter(|c| c.needs.is_none())
            .filter_map(|c| Control::of(&c.id))
            .collect();
        let look_at = available
            .iter()
            .position(|&c| c == Control::View)
            .map_or(available.len(), |i| i + 1);
        available.insert(look_at, Control::Look);
        let default_pinned = available
            .iter()
            .copied()
            .filter(|&c| c == Control::Look || table.default_pinned.iter().any(|id| id == c.id()))
            .collect();
        Self {
            available,
            default_pinned,
        }
    }

    /// The pinned controls as saved: their ids, comma-separated (the Mac's `jm_quickbar`). A control the app did
    /// not have when they were saved (`known`, saved the same way: the Mac's `jm_quickbar_known`; pins saved without
    /// it knew all but Scene) is pinned if it is at first.
    pub fn pinned(&self, saved: &str, known: Option<&str>) -> Vec<Control> {
        let ids: Vec<&str> = saved.split(',').collect();
        let knew = |c: Control| known.map_or(c != Control::Scene, |k| k.split(',').any(|id| id == c.id()));
        self.available
            .iter()
            .copied()
            .filter(|&c| ids.contains(&c.id()) || (!knew(c) && self.default_pinned.contains(&c)))
            .collect()
    }

    /// Pins saved before Look was a control, with Look pinned as it is at first.
    pub fn with_look(&self, pinned: &[Control]) -> Vec<Control> {
        if pinned.contains(&Control::Look) {
            pinned.to_vec()
        } else {
            self.toggled(pinned, Control::Look)
        }
    }

    /// The pins with `control` pinned or unpinned, in the table's order.
    pub fn toggled(&self, pinned: &[Control], control: Control) -> Vec<Control> {
        self.available
            .iter()
            .copied()
            .filter(|&c| {
                if c == control {
                    !pinned.contains(&c)
                } else {
                    pinned.contains(&c)
                }
            })
            .collect()
    }
}

/// The pins as saved.
pub fn saved(pinned: &[Control]) -> String {
    pinned.iter().map(|c| c.id()).collect::<Vec<_>>().join(",")
}

/// The quick controls, read once.
pub fn controls() -> &'static Controls {
    static CONTROLS: OnceLock<Controls> = OnceLock::new();
    CONTROLS.get_or_init(|| Controls::of(&core::commands()))
}

/// The speed choices the speed popup offers (Apple's `SpeedMultiple.choices`).
pub const SPEED_CHOICES: [f64; 4] = [0.25, 0.5, 0.75, 1.0];

/// What a stop does.
#[derive(Debug, Clone, PartialEq)]
pub enum Act {
    Run(Command),
    /// Opens the menu on the tab used last, or closes it.
    ToggleMenu,
    Settings,
    /// Opens the menu on the Pattern tab with this drop-down open, the keyboard in it.
    Browse(Pick),
    /// Opens or closes a control's popup.
    Open(Control),
    More,
    /// Sets the speed to a multiple of the base speed.
    Speed(f64),
    ToggleMode,
    ToggleEngine,
    NextTrails,
    /// Starts Randomize (with a pick now) or stops it.
    ToggleRandomize,
    /// Sets one of the link's settings to a value.
    Set(&'static str, &'static str),
    /// Turns one of the link's settings on or off.
    SetFlag(&'static str, bool),
    /// Chooses an object type (`JM_OBJECT_*`).
    Object(i32),
    /// Draws with a renderer, by its id in app.json.
    Look(&'static str),
    /// Sets retro's options.
    Retro(retro::Options),
    /// More's edit mode, and back.
    Edit,
    Done,
    Pin(Control),
    /// What a stop of the menu panel does.
    Menu(crate::menu::Act),
    /// What a stop of a sheet does.
    Sheet(crate::sheet::Act),
}

/// What the bar and its popups show of the app.
pub struct Status<'a> {
    pub state: &'a State,
    /// The speed as a multiple of the base speed.
    pub speed: f64,
    pub paused: bool,
    pub randomizing: bool,
    pub can_randomize: bool,
    pub can_step_pattern: bool,
    pub three_d: bool,
    pub juggle_saver: bool,
    pub can_switch_engine: bool,
    /// The jugglers in the pattern.
    pub jugglers: usize,
    /// The object kinds offered (`JM_OBJECT_DEFAULT` first for a site with its own objects), the one shown, and
    /// those whose styles are offered.
    pub object_kinds: Vec<i32>,
    /// Whether the clubs shown are fish.
    pub fish: bool,
    pub shown_kind: i32,
    pub styled_kinds: Vec<i32>,
    /// The camera preset chosen last, by its place in the apps' order; None once the camera was moved.
    pub camera: Option<usize>,
    pub can_zoom_in: bool,
    pub can_zoom_out: bool,
    /// The renderers offered, by id with their titles, and the one drawing.
    pub looks: Vec<(&'static str, String)>,
    pub look: &'static str,
    /// Retro's options, while retro draws.
    pub retro: Option<retro::Options>,
}

impl Status<'_> {
    fn text(&self, key: &str) -> &str {
        self.state.get(key).and_then(|v| v.as_str()).unwrap_or("")
    }

    fn flag(&self, key: &str) -> bool {
        self.state.get(key).and_then(|v| v.as_bool()) == Some(true)
    }
}

pub(crate) const WHITE: Rgb = (0xff, 0xff, 0xff);
/// The bar's ground: the overlays' black at 45% over the stage's dark grey.
pub const GROUND: Rgb = (0x12, 0x12, 0x12);
/// A control that is on: purple at 85% (the web's purple-600).
pub(crate) const ON: Rgb = (0x93, 0x33, 0xea);
/// More's buttons sit on black at 75%.
const MORE_GROUND: Rgb = (0x08, 0x08, 0x08);
pub(crate) const POPUP_GROUND: Rgb = (0x26, 0x26, 0x26);
pub(crate) const BUTTON: Rgb = (0x40, 0x40, 0x40);
pub(crate) const SECONDARY: Rgb = (0x9a, 0x9a, 0x9a);

pub(crate) fn color((r, g, b): Rgb) -> Color {
    Color::Rgb(r, g, b)
}

pub(crate) fn width_of(text: &str) -> u16 {
    Span::raw(text).width() as u16
}

/// A part of a line that does something.
#[derive(Debug, Clone, PartialEq)]
pub struct Stop {
    pub x: u16,
    pub width: u16,
    pub act: Act,
    pub enabled: bool,
    /// Whether the keyboard reaches it (a slider's steps only take the mouse).
    pub keyboard: bool,
}

impl Stop {
    /// Whether the keyboard can move to it.
    pub fn reachable(&self) -> bool {
        self.keyboard && self.enabled
    }

    fn center(&self) -> u16 {
        self.x + self.width / 2
    }
}

/// A line of text with its stops, x counted from its start.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Line {
    pub spans: Vec<(String, Style)>,
    pub stops: Vec<Stop>,
    pub width: u16,
}

impl Line {
    pub fn push(&mut self, text: impl Into<String>, style: Style) {
        let text = text.into();
        self.width += width_of(&text);
        self.spans.push((text, style));
    }

    pub fn stop(&mut self, text: impl Into<String>, style: Style, act: Act, enabled: bool) {
        let x = self.width;
        self.push(text, style);
        self.stops.push(Stop {
            x,
            width: self.width - x,
            act,
            enabled,
            keyboard: true,
        });
    }

    /// A stop the mouse uses and the keyboard does not reach.
    pub fn mouse_stop(&mut self, text: impl Into<String>, style: Style, act: Act) {
        self.stop(text, style, act, true);
        if let Some(stop) = self.stops.last_mut() {
            stop.keyboard = false;
        }
    }

    /// `other` at the end of this line.
    pub fn append(&mut self, other: Line) {
        let at = self.width;
        self.stops
            .extend(other.stops.into_iter().map(|s| Stop { x: s.x + at, ..s }));
        self.spans.extend(other.spans);
        self.width += other.width;
    }

    /// The part from `from` to `to`, with its stops.
    fn slice(&self, from: u16, to: u16) -> Line {
        let mut out = Line::default();
        let mut x = 0;
        for (text, style) in &self.spans {
            let mut piece = String::new();
            for c in text.chars() {
                let w = width_of(c.encode_utf8(&mut [0; 4]));
                if x >= from && x + w <= to {
                    piece.push(c);
                }
                x += w;
            }
            if !piece.is_empty() {
                out.push(piece, *style);
            }
        }
        out.stops = self
            .stops
            .iter()
            .filter(|s| s.x >= from && s.x < to)
            .map(|s| Stop {
                x: s.x - from,
                ..s.clone()
            })
            .collect();
        out
    }

    /// The stop at `x`, if any.
    pub fn stop_at(&self, x: u16) -> Option<usize> {
        self.stops.iter().position(|s| x >= s.x && x < s.x + s.width)
    }

    /// Draws the line at `(x, y)` on `ground`, at most `max` cells of it; the stop `focus` shows reversed.
    pub fn render(&self, buf: &mut Buffer, x: u16, y: u16, max: u16, focus: Option<usize>) {
        let mut at = x;
        for (text, style) in &self.spans {
            let left = (x + max).saturating_sub(at);
            if left == 0 {
                break;
            }
            let (end, _) = buf.set_stringn(at, y, text, usize::from(left), *style);
            at = end;
        }
        if let Some(stop) = focus.and_then(|i| self.stops.get(i)) {
            let end = (x + stop.x + stop.width).min(x + max);
            for cx in (x + stop.x)..end {
                let cell = &mut buf[(cx, y)];
                cell.set_style(cell.style().add_modifier(Modifier::REVERSED));
            }
        }
    }
}

pub(crate) fn plain(fg: Rgb, bg: Rgb) -> Style {
    Style::new().fg(color(fg)).bg(color(bg))
}

/// The key shown for a command (Space, letters in capitals).
fn key_label(command: Command, s: &Strings) -> String {
    keys::table().entry(command).map_or_else(String::new, |e| e.label(s))
}

/// A control as the bar (and More's buttons) show it, on `ground`: its title or value, on when it is, dimmed when
/// it cannot be used, then its keys.
pub fn chip(control: Control, st: &Status, s: &Strings, ground: Rgb) -> Line {
    let mut line = Line::default();
    let label = |on: bool, enabled: bool| {
        let bg = if on { blend(ON, ground, 0.85) } else { ground };
        let fg = if enabled { WHITE } else { blend(WHITE, ground, 0.35) };
        plain(fg, bg)
    };
    let key_style = plain(SECONDARY, ground);
    let keys = |commands: &[Command]| commands.iter().map(|&c| key_label(c, s)).collect::<Vec<_>>().join(" ");
    let single = |line: &mut Line, text: String, act: Act, on: bool, enabled: bool, key: String| {
        let x = line.width;
        line.push(text, label(on, enabled));
        if !key.is_empty() {
            line.push(format!(" {key}"), key_style);
        }
        line.stops.push(Stop {
            x,
            width: line.width - x,
            act,
            enabled,
            keyboard: true,
        });
    };
    match control {
        Control::Category | Control::Pattern => {
            let [back, on] = control.commands() else {
                return line;
            };
            let (back_mark, on_mark) = if control == Control::Category {
                ("‹‹", "››")
            } else {
                ("‹", "›")
            };
            let enabled = control == Control::Category || st.can_step_pattern;
            line.stop(back_mark, label(false, enabled), Act::Run(*back), enabled);
            let pick = if control == Control::Category {
                Pick::Category
            } else {
                Pick::Pattern
            };
            line.stop(
                format!(" {} ", control.title(s)),
                label(false, true),
                Act::Browse(pick),
                true,
            );
            line.stop(on_mark, label(false, enabled), Act::Run(*on), enabled);
            // The keys take clicks too, each its button's.
            for command in [*back, *on] {
                line.push(" ", key_style);
                line.stop(key_label(command, s), key_style, Act::Run(command), enabled);
                if let Some(stop) = line.stops.last_mut() {
                    stop.keyboard = false;
                }
            }
        }
        Control::Speed => single(
            &mut line,
            format!("{} {}", control.title(s), speed_label(st.speed)),
            Act::Open(control),
            false,
            true,
            String::new(),
        ),
        Control::Objects => {
            let kind = if st.fish {
                s.value("clubStyle", "fish")
            } else {
                s.value("object", object_value(st.shown_kind))
            };
            let kind = kind.unwrap_or("");
            let text = format!("{}: {kind}", control.title(s));
            single(
                &mut line,
                text,
                Act::Open(control),
                false,
                true,
                keys(&[Command::NextObject]),
            );
        }
        Control::Scene | Control::View => single(
            &mut line,
            control.title(s).to_owned(),
            Act::Open(control),
            false,
            true,
            String::new(),
        ),
        Control::Look => {
            let title = st
                .looks
                .iter()
                .find(|(id, _)| *id == st.look)
                .map_or("", |(_, t)| t.as_str());
            let text = format!("{}: {title}", control.title(s));
            single(&mut line, text, Act::Open(control), false, true, "G".to_owned());
        }
        Control::Mode => {
            let mode = s.value("mode", if st.three_d { "3d" } else { "2d" }).unwrap_or("");
            let text = format!("{}: {mode}", control.title(s));
            single(&mut line, text, Act::ToggleMode, false, true, String::new());
        }
        Control::Engine => {
            let text = format!("{}: {}", control.title(s), if st.juggle_saver { "JS" } else { "JM" });
            single(
                &mut line,
                text,
                Act::ToggleEngine,
                false,
                st.can_switch_engine,
                String::new(),
            );
        }
        Control::Settings => single(
            &mut line,
            control.title(s).to_owned(),
            Act::Settings,
            false,
            true,
            String::new(),
        ),
        Control::Trails => single(
            &mut line,
            control.title(s).to_owned(),
            Act::NextTrails,
            st.text("trails") != "off" && !st.text("trails").is_empty(),
            true,
            String::new(),
        ),
        _ => {
            let command = control.commands()[0];
            let (on, enabled) = match control {
                Control::Randomize => (st.randomizing, st.can_randomize),
                Control::Pause => (st.paused, true),
                Control::Diagram => (!st.text("diagram").is_empty(), true),
                Control::Siteswap => (st.flag("showSiteswap"), true),
                _ => (false, true),
            };
            // R picks a new pattern rather than mirroring the toggle, so the toggle shows no key.
            let (act, key) = match control {
                Control::Randomize => (Act::ToggleRandomize, String::new()),
                _ => (Act::Run(command), keys(&[command])),
            };
            let text = control.title(s).to_owned();
            single(&mut line, text, act, on, enabled, key);
        }
    }
    line
}

/// "1×", "0.5×", "1.25×".
pub fn speed_label(multiple: f64) -> String {
    let rounded = (multiple * 100.0).round() / 100.0;
    format!("{rounded}×")
}

/// The link's `object` for an object type.
fn object_value(kind: i32) -> &'static str {
    match kind {
        ffi::JM_OBJECT_BALL => "ball",
        ffi::JM_OBJECT_CLUB | ffi::JM_OBJECT_FISH => "club",
        ffi::JM_OBJECT_RING => "ring",
        _ => "",
    }
}

/// Cells between the bar's controls, and around them.
const GAP: u16 = 2;
const PADDING: u16 = 1;

/// The menu button's symbol (the web's and the iPhone's).
pub const MENU_SYMBOL: &str = "☰";

/// The bar: the menu button, the pinned controls that fit `width` beside More, in order, and the line drawn for
/// them.
pub struct Bar {
    pub line: Line,
    /// The controls shown, and where each starts and ends in the line.
    pub shown: Vec<(Control, u16, u16)>,
    /// Where More is in the line.
    pub more: (u16, u16),
}

/// The bar for a row `width` cells wide: the menu button first, then like the Mac's, the pinned controls in order
/// until one does not fit beside More.
pub fn bar(pinned: &[Control], st: &Status, s: &Strings, width: u16) -> Bar {
    let more = more_chip(s, GROUND);
    let mut menu = Line::default();
    menu.stop(MENU_SYMBOL, plain(WHITE, GROUND), Act::ToggleMenu, true);
    menu.push(" M", plain(SECONDARY, GROUND));
    if let Some(stop) = menu.stops.last_mut() {
        stop.width = menu.width;
    }
    let mut room = i32::from(width) - 2 * i32::from(PADDING) - i32::from(more.width) - i32::from(menu.width + GAP);
    let mut line = Line::default();
    line.push(" ".repeat(usize::from(PADDING)), plain(WHITE, GROUND));
    line.append(menu);
    line.push(" ".repeat(usize::from(GAP)), plain(WHITE, GROUND));
    let mut shown = Vec::new();
    for &control in pinned {
        let chip = chip(control, st, s, GROUND);
        room -= i32::from(chip.width + GAP);
        if room < 0 {
            break;
        }
        let start = line.width;
        line.append(chip);
        shown.push((control, start, line.width));
        line.push(" ".repeat(usize::from(GAP)), plain(WHITE, GROUND));
    }
    let start = line.width;
    line.append(more);
    let more = (start, line.width);
    line.push(" ".repeat(usize::from(PADDING)), plain(WHITE, GROUND));
    Bar { line, shown, more }
}

/// The strip in the line above the bar while paused (the web's): what it says, then Play, Next throw and Next
/// frame, each with its key.
pub fn paused_strip(s: &Strings) -> Line {
    let mut line = Line::default();
    let key_style = plain(SECONDARY, GROUND);
    line.push(" ".repeat(usize::from(PADDING)), plain(WHITE, GROUND));
    line.push(s.quick_paused, key_style);
    let buttons = [
        (Command::Pause, s.quick_play),
        (Command::NextThrow, Command::NextThrow.title(s)),
        (Command::NextFrame, Command::NextFrame.title(s)),
    ];
    for (command, title) in buttons {
        line.push(" ".repeat(usize::from(GAP)), plain(WHITE, GROUND));
        let x = line.width;
        line.push(title, plain(WHITE, GROUND));
        line.push(format!(" {}", key_label(command, s)), key_style);
        line.stops.push(Stop {
            x,
            width: line.width - x,
            act: Act::Run(command),
            enabled: true,
            keyboard: true,
        });
    }
    line.push(" ".repeat(usize::from(PADDING)), plain(WHITE, GROUND));
    line
}

fn more_chip(s: &Strings, ground: Rgb) -> Line {
    let mut line = Line::default();
    line.stop(s.quick_more, plain(WHITE, ground), Act::More, true);
    line
}

/// What a popup holds.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Popup {
    Panel(Control),
    More,
    /// More's edit mode.
    Editor,
}

/// A popup's title, where it has one.
pub fn popup_title(popup: Popup, s: &Strings) -> Option<&'static str> {
    match popup {
        Popup::Panel(control) => Some(control.title(s)),
        Popup::More | Popup::Editor => None,
    }
}

pub(crate) fn heading(text: &str) -> Line {
    let mut line = Line::default();
    line.push(text, plain(SECONDARY, POPUP_GROUND));
    line
}

/// One of a row of choices: prominent when selected, bordered otherwise (`ChoiceButton`).
pub(crate) fn button_style(selected: bool, enabled: bool) -> Style {
    let bg = if selected {
        blend(ON, POPUP_GROUND, 0.85)
    } else {
        BUTTON
    };
    let fg = if enabled { WHITE } else { blend(WHITE, bg, 0.35) };
    plain(fg, bg)
}

/// A choice in `cell` cells, centred.
pub(crate) fn choice(line: &mut Line, text: &str, cell: u16, act: Act, selected: bool, enabled: bool) {
    if !line.spans.is_empty() {
        line.push(" ", plain(WHITE, POPUP_GROUND));
    }
    let pad = cell.saturating_sub(width_of(text));
    let label = format!(
        "{}{text}{}",
        " ".repeat(usize::from(pad / 2)),
        " ".repeat(usize::from(pad - pad / 2))
    );
    line.stop(label, button_style(selected, enabled), act, enabled);
}

/// Choices as rows of buttons of one width: in rows of `columns`, or all in one row when `columns` is None.
pub(crate) fn choice_grid(choices: &[(String, Act, bool, bool)], columns: Option<usize>) -> Vec<Line> {
    let cell = choices.iter().map(|(t, ..)| width_of(t)).max().unwrap_or(0) + 2;
    let per_row = columns.unwrap_or(choices.len()).max(1);
    choices
        .chunks(per_row)
        .map(|row| {
            let mut line = Line::default();
            for (text, act, selected, enabled) in row {
                choice(&mut line, text, cell, act.clone(), *selected, *enabled);
            }
            line
        })
        .collect()
}

/// A setting's choices under its label: three to a row when there are more than four (`choiceRow`).
fn choice_row(label: &str, key: &'static str, values: &[&'static str], st: &Status, s: &Strings) -> Vec<Line> {
    let current = st.text(key);
    let choices: Vec<_> = values
        .iter()
        .map(|&v| {
            let title = s.value(key, v).unwrap_or(v).to_owned();
            (title, Act::Set(key, v), current == v, true)
        })
        .collect();
    let mut lines = vec![heading(label)];
    lines.extend(choice_grid(&choices, (choices.len() > 4).then_some(3)));
    lines
}

/// A kind's styles under their title, three to a row (`ObjectTypePicker.choices`).
fn style_rows(label: &str, key: &'static str, values: &[&'static str], st: &Status, s: &Strings) -> Vec<Line> {
    let current = st.text(key);
    let choices: Vec<_> = values
        .iter()
        .map(|&v| {
            let title = s.value(key, v).unwrap_or(v).to_owned();
            (title, Act::Set(key, v), current == v, true)
        })
        .collect();
    let mut lines = vec![heading(label)];
    lines.extend(choice_grid(&choices, Some(3)));
    lines
}

/// The ball styles, Random last.
const BALL_STYLES: [&str; 5] = ["solid", "beanbag", "stage", "silicone", "random"];
const CLUB_STYLES: [&str; 4] = ["standard", "slim", "fish", "random"];
const RING_STYLES: [&str; 3] = ["standard", "two-tone", "random"];
const DECORATIONS: [&str; 8] = [
    "standard",
    "white-handle",
    "stripes",
    "bands",
    "single",
    "spiral",
    "glitter",
    "random",
];

/// The camera commands in the apps' order.
const CAMERAS: [Command; 6] = [
    Command::Camera1,
    Command::Camera2,
    Command::Camera3,
    Command::Camera4,
    Command::Camera5,
    Command::Camera6,
];

/// A panel's lines: the speed's choices and steps, the objects and how they are coloured, what the juggling is
/// shown in, or 2D or 3D with the camera presets, the zoom, the camera's motion and whom the camera follows.
pub fn panel(control: Control, st: &Status, s: &Strings) -> Vec<Line> {
    match control {
        Control::Speed => speed_panel(st),
        Control::Objects => objects_panel(st, s),
        Control::Scene => scene_panel(st, s),
        Control::View => view_panel(st, s),
        Control::Look => look_panel(st, s),
        _ => Vec::new(),
    }
}

/// The renderers, and retro's options under them while retro draws.
fn look_panel(st: &Status, s: &Strings) -> Vec<Line> {
    let looks: Vec<_> = st
        .looks
        .iter()
        .map(|(id, title)| (title.clone(), Act::Look(id), *id == st.look, true))
        .collect();
    let mut lines = choice_grid(&looks, None);
    let Some(o) = st.retro else {
        return lines;
    };
    let mut options = |label: &str, choices: Vec<(&str, retro::Options)>| {
        let choices: Vec<_> = choices
            .into_iter()
            .map(|(title, options)| (title.to_owned(), Act::Retro(options), options == o, true))
            .collect();
        lines.push(Line::default());
        lines.push(heading(label));
        lines.extend(choice_grid(&choices, None));
    };
    let screens = Screen::ALL
        .iter()
        .zip(s.retro_screens)
        .map(|(&screen, title)| (title, retro::Options { screen, ..o }))
        .collect();
    options(s.retro_screen, screens);
    let off_on = [false, true].map(|dither| {
        let title = s.value("*", if dither { "on" } else { "off" }).unwrap_or("");
        (title, retro::Options { dither, ..o })
    });
    options(s.retro_dither, off_on.to_vec());
    let styles = [false, true]
        .iter()
        .zip(s.retro_styles)
        .map(|(&color, title)| (title, retro::Options { color, ..o }))
        .collect();
    options(s.retro_style, styles);
    lines
}

/// The speed steps, Slower and Faster go through (Apple's `SpeedMultiple.steps`).
pub const SPEED_STEPS: [f64; 10] = [0.1, 0.25, 0.5, 0.75, 1.0, 1.25, 1.5, 2.0, 2.5, 3.0];

/// The step at or above a multiple, for the stepped slider.
pub fn speed_index(multiple: f64) -> usize {
    SPEED_STEPS
        .iter()
        .position(|&s| s >= multiple - 0.001)
        .unwrap_or(SPEED_STEPS.len() - 1)
}

fn speed_panel(st: &Status) -> Vec<Line> {
    let choices: Vec<_> = SPEED_CHOICES
        .iter()
        .map(|&m| (speed_label(m), Act::Speed(m), (st.speed - m).abs() < 0.001, true))
        .collect();
    let mut lines = choice_grid(&choices, None);
    let mut slider = Line::default();
    slider.stop(" − ", button_style(false, true), Act::Run(Command::Slower), true);
    slider.push(" ", plain(WHITE, POPUP_GROUND));
    let at = speed_index(st.speed);
    for (i, &step) in SPEED_STEPS.iter().enumerate() {
        let text = match i.cmp(&at) {
            std::cmp::Ordering::Less => "━━",
            std::cmp::Ordering::Equal => "━●",
            std::cmp::Ordering::Greater => "──",
        };
        slider.stop(text, plain(WHITE, POPUP_GROUND), Act::Speed(step), true);
        if let Some(stop) = slider.stops.last_mut() {
            stop.keyboard = false;
        }
    }
    slider.push(" ", plain(WHITE, POPUP_GROUND));
    slider.stop(" + ", button_style(false, true), Act::Run(Command::Faster), true);
    lines.push(Line::default());
    lines.push(slider);
    lines
}

/// Rows of a panel, a blank line between each.
fn sections(rows: impl IntoIterator<Item = Vec<Line>>) -> Vec<Line> {
    let mut lines = Vec::new();
    for row in rows {
        if !lines.is_empty() {
            lines.push(Line::default());
        }
        lines.extend(row);
    }
    lines
}

fn objects_panel(st: &Status, s: &Strings) -> Vec<Line> {
    sections([
        choice_row(
            s.setting("objectColoring"),
            "objectColoring",
            &["object", "throw", "thrower"],
            st,
            s,
        ),
        object_picker(st, s, true),
    ])
}

/// What the juggling is shown in, the stage nearest the bar.
fn scene_panel(st: &Status, s: &Strings) -> Vec<Line> {
    let mut rows = vec![choice_row(
        s.setting("trails"),
        "trails",
        &["off", "air", "full"],
        st,
        s,
    )];
    let flag_row = |key: &'static str| {
        let on = st.flag(key);
        let choices: Vec<_> = [true, false]
            .iter()
            .map(|&v| {
                let title = s.value("*", if v { "on" } else { "off" }).unwrap_or("").to_owned();
                (title, Act::SetFlag(key, v), on == v, true)
            })
            .collect();
        let mut row = vec![heading(s.setting(key))];
        row.extend(choice_grid(&choices, None));
        row
    };
    if st.jugglers > 1 {
        rows.push(flag_row("colorJugglers"));
    }
    rows.push(choice_row(s.setting("body"), "body", &["auto", "torso", "full"], st, s));
    rows.push(flag_row("hands"));
    rows.push(choice_row(
        s.setting("shadows"),
        "shadows",
        &["auto", "on", "off"],
        st,
        s,
    ));
    rows.push(choice_row(s.setting("floor"), "floor", &["auto", "on", "off"], st, s));
    rows.push(choice_row(
        s.setting("stage"),
        "stage",
        &["plain", "studio", "night", "hall", "theatre", "park"],
        st,
        s,
    ));
    sections(rows)
}

/// The kinds of object, and the styles of the kinds juggled (Random last), for clubs their decorations too
/// (`ObjectTypePicker`): with `styles_first` the styles are above the kinds, a club's decorations first, so the
/// kind is chosen nearest a bar below; otherwise the kinds are first.
pub fn object_picker(st: &Status, s: &Strings, styles_first: bool) -> Vec<Line> {
    let mut lines = Vec::new();
    let section = |rows: Vec<Line>, lines: &mut Vec<Line>| {
        if !lines.is_empty() {
            lines.push(Line::default());
        }
        lines.extend(rows);
    };
    let kinds: Vec<_> = st
        .object_kinds
        .iter()
        .map(|&k| {
            let title = s.value("object", object_value(k)).unwrap_or("").to_owned();
            (title, Act::Object(k), st.shown_kind == k, true)
        })
        .collect();
    let kinds = choice_grid(&kinds, None);
    if !styles_first {
        section(kinds.clone(), &mut lines);
    }
    let styled: Vec<i32> = if styles_first {
        st.styled_kinds.iter().rev().copied().collect()
    } else {
        st.styled_kinds.clone()
    };
    for kind in styled {
        match kind {
            ffi::JM_OBJECT_BALL => section(
                style_rows(s.setting("ballStyle"), "ballStyle", &BALL_STYLES, st, s),
                &mut lines,
            ),
            ffi::JM_OBJECT_CLUB => {
                let decorations = style_rows(s.setting("decoration"), "decoration", &DECORATIONS, st, s);
                let styles = style_rows(s.setting("clubStyle"), "clubStyle", &CLUB_STYLES, st, s);
                if styles_first {
                    section(decorations, &mut lines);
                    section(styles, &mut lines);
                } else {
                    section(styles, &mut lines);
                    section(decorations, &mut lines);
                }
            }
            ffi::JM_OBJECT_RING => section(
                style_rows(s.setting("ringStyle"), "ringStyle", &RING_STYLES, st, s),
                &mut lines,
            ),
            _ => {}
        }
    }
    if styles_first {
        section(kinds, &mut lines);
    }
    lines
}

fn view_panel(st: &Status, s: &Strings) -> Vec<Line> {
    let modes: Vec<_> = ["2d", "3d"]
        .iter()
        .map(|&v| {
            let title = s.value("mode", v).unwrap_or(v).to_owned();
            (title, Act::Set("mode", v), st.three_d == (v == "3d"), true)
        })
        .collect();
    let mut lines = vec![heading(s.setting("mode"))];
    lines.extend(choice_grid(&modes, None));
    lines.push(Line::default());
    let presets: Vec<_> = CAMERAS
        .iter()
        .enumerate()
        .map(|(i, &c)| (s.camera_titles[i].to_owned(), Act::Run(c), st.camera == Some(i), true))
        .collect();
    lines.extend(choice_grid(&presets, Some(3)));
    let tools = [
        (Command::ZoomOut, st.can_zoom_out),
        (Command::ZoomIn, st.can_zoom_in),
        (Command::ZoomReset, true),
    ];
    let mut line = Line::default();
    for (command, enabled) in tools {
        choice(
            &mut line,
            command.title(s),
            width_of(command.title(s)) + 2,
            Act::Run(command),
            false,
            enabled,
        );
    }
    lines.push(Line::default());
    lines.push(line);
    lines.push(Line::default());
    lines.extend(choice_row(s.setting("camera"), "camera", &player::MOTIONS, st, s));
    if st.jugglers > 1 {
        let follows = player::follow_choices(st.jugglers);
        lines.push(Line::default());
        lines.extend(choice_row(s.setting("follow"), "follow", follows, st, s));
    }
    lines
}

/// More's buttons wrap at this width at least, about the Mac's popover's.
const MORE_WIDTH: u16 = 40;

/// More: the controls not in the bar, the buttons first on a dark ground, wrapped to the panels' width (at most
/// `max_width`), then the panels' choices, then the edit mode's button (`QuickBar.more`).
pub fn more(rest: &[Control], st: &Status, s: &Strings, max_width: u16) -> Vec<Line> {
    let mut panels = Vec::new();
    for &control in rest.iter().filter(|c| c.is_panel()) {
        panels.push(Line::default());
        panels.push(heading(control.title(s)));
        panels.extend(panel(control, st, s));
    }
    let width = panels
        .iter()
        .map(|l| l.width)
        .max()
        .unwrap_or(0)
        .max(MORE_WIDTH)
        .min(max_width);
    // The buttons, then mode, engine and trails, as on the Mac.
    let toggles = [Control::Mode, Control::Engine, Control::Trails];
    let buttons = rest
        .iter()
        .filter(|c| !c.is_panel() && !toggles.contains(c))
        .chain(toggles.iter().filter(|c| rest.contains(c)));
    let ground = plain(WHITE, MORE_GROUND);
    let mut rows: Vec<Line> = Vec::new();
    let mut line = Line::default();
    for &control in buttons {
        let chip = chip(control, st, s, MORE_GROUND);
        if line.width > 0 && line.width + GAP + chip.width + 1 > width {
            rows.push(std::mem::take(&mut line));
        }
        line.push(if line.width > 0 { "  " } else { " " }, ground);
        line.append(chip);
    }
    if line.width > 0 {
        rows.push(line);
    }
    let block = rows.iter().map(|l| l.width + 1).max().unwrap_or(0);
    let mut lines: Vec<Line> = rows
        .into_iter()
        .map(|mut l| {
            l.push(" ".repeat(usize::from(block - l.width)), ground);
            l
        })
        .collect();
    if lines.is_empty() {
        panels.drain(..panels.len().min(1));
    }
    lines.extend(panels);
    if !lines.is_empty() {
        lines.push(Line::default());
    }
    let mut edit = Line::default();
    choice(
        &mut edit,
        s.quick_edit,
        width_of(s.quick_edit) + 2,
        Act::Edit,
        false,
        true,
    );
    lines.push(edit);
    lines
}

/// The edit mode: a checkbox per control, checked ones in the bar (`QuickBar.editor`).
pub fn editor(pinned: &[Control], s: &Strings) -> Vec<Line> {
    let mut lines = vec![heading(s.quick_edit_hint)];
    for &control in &controls().available {
        let mark = if pinned.contains(&control) { "[x]" } else { "[ ]" };
        let mut line = Line::default();
        line.stop(
            format!("{mark} {}", control.title(s)),
            plain(WHITE, POPUP_GROUND),
            Act::Pin(control),
            true,
        );
        lines.push(line);
    }
    lines.push(Line::default());
    let mut done = Line::default();
    choice(
        &mut done,
        s.quick_done,
        width_of(s.quick_done) + 2,
        Act::Done,
        true,
        true,
    );
    lines.push(done);
    lines
}

/// Lines wider than `width` broken before each stop that would run past it, so every choice shows.
pub fn wrap(lines: Vec<Line>, width: u16) -> Vec<Line> {
    let mut out = Vec::with_capacity(lines.len());
    for line in lines {
        if width == 0 || line.width <= width {
            out.push(line);
            continue;
        }
        let mut starts = vec![0];
        for stop in &line.stops {
            let start = starts[starts.len() - 1];
            if stop.x > start && stop.x + stop.width - start > width {
                starts.push(stop.x);
            }
        }
        for (i, &from) in starts.iter().enumerate() {
            let to = starts.get(i + 1).copied().unwrap_or(line.width);
            out.push(line.slice(from, to));
        }
    }
    out
}

/// The popup's ground.
pub fn popup_style() -> Style {
    plain(WHITE, POPUP_GROUND)
}

/// Where the keyboard goes in a popup's lines from `at` (line, stop), by `dx` stops along a line or `dy` lines
/// up or down (to the stop nearest across); None where there is nowhere to go.
pub fn move_focus(lines: &[Line], at: (usize, usize), dx: i32, dy: i32) -> Option<(usize, usize)> {
    let (line, stop) = at;
    if dx != 0 {
        let stops = &lines.get(line)?.stops;
        let mut i = stop as i32 + dx;
        while i >= 0 && (i as usize) < stops.len() {
            if stops[i as usize].reachable() {
                return Some((line, i as usize));
            }
            i += dx;
        }
        return None;
    }
    let x = lines.get(line)?.stops.get(stop).map_or(0, Stop::center);
    let mut l = line as i32 + dy;
    while l >= 0 && (l as usize) < lines.len() {
        let stops = &lines[l as usize].stops;
        let nearest = stops
            .iter()
            .enumerate()
            .filter(|(_, s)| s.reachable())
            .min_by_key(|(_, s)| (i32::from(s.center()) - i32::from(x)).abs());
        if let Some((i, _)) = nearest {
            return Some((l as usize, i));
        }
        l += dy;
    }
    None
}

/// The first stop the keyboard reaches in a popup's lines.
pub fn first_focus(lines: &[Line]) -> Option<(usize, usize)> {
    lines
        .iter()
        .enumerate()
        .find_map(|(l, line)| line.stops.iter().position(Stop::reachable).map(|s| (l, s)))
}

/// The next stop the keyboard reaches in the bar from `at` by `step` (wrapping round); the first or last when
/// nothing has the focus.
pub fn bar_focus(line: &Line, at: Option<usize>, step: i32) -> Option<usize> {
    let count = line.stops.len() as i32;
    if count == 0 {
        return None;
    }
    let mut i = match at {
        Some(i) => i as i32,
        None if step > 0 => -1,
        None => count,
    };
    for _ in 0..count {
        i = (i + step).rem_euclid(count);
        if line.stops[i as usize].reachable() {
            return Some(i as usize);
        }
    }
    None
}

/// Where a popup `width` x `height` goes: above the row `bottom`, centred on the cells `anchor` of the screen's
/// columns, kept on `area`.
pub fn place(area: Rect, anchor: (u16, u16), width: u16, height: u16, bottom: u16) -> Rect {
    let width = width.min(area.width);
    let height = height.min(bottom.saturating_sub(area.y));
    let center = (anchor.0 + anchor.1) / 2;
    let x = center
        .saturating_sub(width / 2)
        .clamp(area.x, area.right().saturating_sub(width));
    Rect {
        x,
        y: bottom.saturating_sub(height),
        width,
        height,
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::strings::{EN, NB};
    use serde_json::Value;

    fn status(state: &State) -> Status<'_> {
        Status {
            state,
            speed: 1.0,
            paused: false,
            randomizing: false,
            can_randomize: true,
            can_step_pattern: true,
            three_d: true,
            juggle_saver: false,
            can_switch_engine: true,
            jugglers: 1,
            object_kinds: vec![ffi::JM_OBJECT_BALL, ffi::JM_OBJECT_CLUB, ffi::JM_OBJECT_RING],
            fish: false,
            shown_kind: ffi::JM_OBJECT_BALL,
            styled_kinds: vec![ffi::JM_OBJECT_BALL],
            camera: Some(1),
            can_zoom_in: true,
            can_zoom_out: true,
            looks: vec![("halfblock", "Half-blocks".into()), ("retro", "Retro".into())],
            look: "halfblock",
            retro: None,
        }
    }

    fn text(line: &Line) -> String {
        line.spans.iter().map(|(t, _)| t.as_str()).collect()
    }

    #[test]
    fn the_core_table_gives_the_controls_and_pins() {
        let c = controls();
        let ids: Vec<_> = c.available.iter().map(|c| c.id()).collect();
        assert_eq!(
            ids,
            [
                "category",
                "pattern",
                "pause",
                "speed",
                "objects",
                "scene",
                "view",
                "look",
                "mode",
                "engine",
                "info",
                "share",
                "randomize",
                "diagram",
                "siteswap",
                "trails",
                "help",
                "settings"
            ]
        );
        let pins: Vec<_> = c.default_pinned.iter().map(|c| c.id()).collect();
        assert_eq!(
            pins,
            ["category", "pattern", "pause", "speed", "objects", "scene", "view", "look", "share"]
        );
        assert!(Control::of("fullScreen").is_none() && Control::of("editor").is_none());
    }

    #[test]
    fn the_paused_strip_plays_on_and_steps() {
        let strip = paused_strip(&EN);
        assert_eq!(text(&strip), " Paused  Play Space  Next throw N  Next frame ; ");
        let acts: Vec<_> = strip.stops.iter().map(|s| s.act.clone()).collect();
        assert_eq!(
            acts,
            [
                Act::Run(Command::Pause),
                Act::Run(Command::NextThrow),
                Act::Run(Command::NextFrame)
            ]
        );
        assert!(strip.stops.iter().all(Stop::reachable));
        assert_eq!(text(&strip).chars().count(), usize::from(strip.width));
        assert!(text(&paused_strip(&NB)).contains("Satt på pause  Spill Mellomrom  Neste kast N  Neste bilde ;"));
    }

    #[test]
    fn the_bars_randomize_starts_and_stops_and_its_key_picks() {
        let state = State::new();
        for randomizing in [false, true] {
            let st = Status {
                randomizing,
                ..status(&state)
            };
            let line = super::chip(Control::Randomize, &st, &EN, GROUND);
            assert_eq!(text(&line), "Randomize");
            assert_eq!(line.stops[0].act, Act::ToggleRandomize);
        }
        assert_eq!(Control::Randomize.commands(), [Command::Randomize]);
    }

    #[test]
    fn pins_save_and_load_in_the_tables_order() {
        let c = controls();
        let known = saved(&c.available);
        assert_eq!(
            c.pinned("speed,category,fullScreen,nonsense", Some(&known)),
            [Control::Category, Control::Speed]
        );
        assert_eq!(c.pinned("", Some(&known)), []);
        let pinned = c.toggled(&[Control::Speed], Control::Category);
        assert_eq!(pinned, [Control::Category, Control::Speed]);
        assert_eq!(c.toggled(&pinned, Control::Speed), [Control::Category]);
        assert_eq!(saved(&pinned), "category,speed");
        // Pins saved before Look get it once, in its place; pinned already, they stay.
        let old = c.pinned("speed,view,engine", Some(&known));
        assert_eq!(
            c.with_look(&old),
            [Control::Speed, Control::View, Control::Look, Control::Engine]
        );
        assert_eq!(c.with_look(&c.with_look(&old)), c.with_look(&old));
        assert_eq!(c.with_look(&[]), [Control::Look]);
    }

    #[test]
    fn a_control_added_since_the_pins_were_saved_is_pinned_if_it_is_at_first() {
        let c = controls();
        let known = saved(&c.available);
        assert_eq!(
            c.pinned("speed,objects", None),
            [Control::Speed, Control::Objects, Control::Scene],
            "pins saved before Scene"
        );
        assert_eq!(
            c.pinned("speed,objects", Some(&known)),
            [Control::Speed, Control::Objects],
            "unpinned since"
        );
    }

    #[test]
    fn the_look_popup_offers_the_renderers_and_retros_options() {
        let state = core::schema().defaults.clone();
        let st = status(&state);
        assert_eq!(text(&chip(Control::Look, &st, &EN, GROUND)), "Look: Half-blocks G");
        let lines = panel(Control::Look, &st, &EN);
        assert_eq!(lines.len(), 1, "no options but retro's");
        assert_eq!(lines[0].stops[1].act, Act::Look("retro"));
        let retro = Status {
            look: "retro",
            retro: Some(retro::Options::default()),
            ..status(&state)
        };
        assert_eq!(text(&chip(Control::Look, &retro, &NB, GROUND)), "Utseende: Retro G");
        let lines = panel(Control::Look, &retro, &EN);
        let all: String = lines.iter().map(|l| text(l) + "\n").collect();
        for word in [
            "Screen",
            "Green phosphor",
            "Amber phosphor",
            "Dithering",
            "On",
            "Style",
            "Color (libcaca)",
        ] {
            assert!(all.contains(word), "{word} in\n{all}");
        }
        let acts: Vec<_> = lines.iter().flat_map(|l| &l.stops).map(|s| s.act.clone()).collect();
        assert!(acts.contains(&Act::Retro(retro::Options {
            screen: Screen::Amber,
            ..Default::default()
        })));
        assert!(acts.contains(&Act::Retro(retro::Options {
            dither: true,
            ..Default::default()
        })));
        let chosen = acts
            .iter()
            .filter(|a| **a == Act::Retro(retro::Options::default()))
            .count();
        assert_eq!(chosen, 3, "the options as they are, one in each row");
    }

    #[test]
    fn every_control_has_a_title() {
        for s in [&EN, &NB] {
            for &c in &controls().available {
                assert!(!c.title(s).is_empty() && c.title(s) != c.id(), "{}", c.id());
            }
        }
        assert_eq!(Control::Speed.title(&NB), "Fart");
        assert_eq!(Control::Mode.title(&EN), "Mode");
    }

    #[test]
    fn chips_show_their_value_and_keys() {
        let state = core::schema().defaults.clone();
        let st = status(&state);
        let chip = |c| text(&chip(c, &st, &EN, GROUND));
        assert_eq!(chip(Control::Category), "‹‹ Category ›› { }");
        let fish = Status {
            fish: true,
            ..status(&state)
        };
        assert_eq!(
            text(&super::chip(Control::Objects, &fish, &EN, GROUND)),
            "Objects: Fish O"
        );
        assert_eq!(chip(Control::Pattern), "‹ Pattern › [ ]");
        assert_eq!(chip(Control::Speed), "Speed 1×");
        assert_eq!(chip(Control::Objects), "Objects: Balls O");
        assert_eq!(chip(Control::Mode), "Mode: 3D");
        assert_eq!(chip(Control::Engine), "Engine: JM");
        assert_eq!(chip(Control::Pause), "Pause or play Space");
        let category = super::chip(Control::Category, &st, &EN, GROUND);
        assert_eq!(category.stops.len(), 5);
        assert_eq!(category.stop_at(0), Some(0));
        assert_eq!(
            category.stops[1].act,
            Act::Browse(Pick::Category),
            "the title between the buttons"
        );
        assert_eq!(category.stop_at(5), Some(1));
        assert!(category.stops[1].reachable());
        assert_eq!(category.stops[2].act, Act::Run(Command::NextCategory));
        assert_eq!(category.stops[4].act, Act::Run(Command::NextCategory), "its key");
        assert!(!category.stops[4].keyboard);
        let blocked = Status {
            can_step_pattern: false,
            ..status(&state)
        };
        let pattern = super::chip(Control::Pattern, &blocked, &EN, GROUND);
        assert_eq!(pattern.stops[1].act, Act::Browse(Pick::Pattern));
        assert!(
            pattern.stops[1].enabled && !pattern.stops[0].enabled,
            "the list opens without steps"
        );
    }

    #[test]
    fn pins_that_do_not_fit_go_under_more() {
        let state = core::schema().defaults.clone();
        let st = status(&state);
        let pinned = &controls().default_pinned;
        let wide = bar(pinned, &st, &EN, 200);
        assert_eq!(wide.shown.len(), pinned.len());
        assert!(text(&wide.line).ends_with("More "));
        let narrow = bar(pinned, &st, &EN, 60);
        assert!(narrow.shown.len() < pinned.len() && !narrow.shown.is_empty());
        assert!(narrow.line.width <= 60, "{}", narrow.line.width);
        assert_eq!(bar(pinned, &st, &EN, 8).shown.len(), 0, "More alone");
    }

    #[test]
    fn the_panels_offer_the_apps_choices() {
        let mut state = core::schema().defaults.clone();
        state.insert("stage".into(), Value::from("park"));
        let st = status(&state);
        let speed = panel(Control::Speed, &st, &EN);
        assert_eq!(speed[0].stops.len(), 4);
        assert_eq!(speed[0].stops[2].act, Act::Speed(0.75));
        assert_eq!(speed[0].stops[3].act, Act::Speed(1.0));
        assert!(speed[2].stops.iter().filter(|s| !s.keyboard).count() == SPEED_STEPS.len());
        let objects = panel(Control::Objects, &st, &EN);
        let all: String = objects.iter().map(|l| text(l) + "\n").collect();
        for word in ["Object colors", "Ball style", "Silicone", "Rings"] {
            assert!(all.contains(word), "{word} in\n{all}");
        }
        for word in ["Floor", "Juggler", "Theatre"] {
            assert!(!all.contains(word), "{word} not in\n{all}");
        }
        let scene = panel(Control::Scene, &st, &EN);
        let headings: Vec<_> = scene
            .iter()
            .filter(|l| l.stops.is_empty() && l.width > 0)
            .map(text)
            .collect();
        assert_eq!(headings, ["Trails", "Juggler", "Hands", "Shadows", "Floor", "Stage"]);
        let park = scene
            .iter()
            .flat_map(|l| &l.stops)
            .find(|s| s.act == Act::Set("stage", "park"))
            .unwrap();
        assert!(park.enabled);
        let several = Status {
            jugglers: 2,
            ..status(&state)
        };
        let scene_of_two = panel(Control::Scene, &several, &EN);
        assert!(scene_of_two.iter().any(|l| text(l) == "Color-coded jugglers"));
        assert!(scene_of_two
            .iter()
            .flat_map(|l| &l.stops)
            .any(|s| s.act == Act::SetFlag("colorJugglers", false)));
        let view = panel(Control::View, &st, &EN);
        assert_eq!(text(&view[0]), "Mode");
        assert_eq!(view[1].stops[0].act, Act::Set("mode", "2d"));
        assert!(view[1].stops[1].reachable() && st.three_d);
        assert_eq!(view[3].stops[0].act, Act::Run(Command::Camera1));
        assert_eq!(view[6].stops.len(), 3, "the zoom's");
        assert_eq!(view[6].stops[2].act, Act::Run(Command::ZoomReset));
        assert_eq!(text(&view[8]), "Camera motion");
        let motions: Vec<_> = view[9..11]
            .iter()
            .flat_map(|l| &l.stops)
            .map(|s| s.act.clone())
            .collect();
        assert_eq!(
            motions,
            ["still", "rotate", "glide", "sweep", "zoom", "random"].map(|v| Act::Set("camera", v)),
        );
        assert_eq!(view[9].spans[0].1, button_style(true, true), "still chosen");
        assert_eq!(view.len(), 11, "no follow for a solo");
        let view_of_three = panel(
            Control::View,
            &Status {
                jugglers: 3,
                ..status(&state)
            },
            &EN,
        );
        assert_eq!(text(&view_of_three[12]), "Follow");
        let follows: Vec<_> = view_of_three[13..]
            .iter()
            .flat_map(|l| &l.stops)
            .map(|s| s.act.clone())
            .collect();
        assert_eq!(follows, ["off", "all", "a", "b", "c"].map(|v| Act::Set("follow", v)),);
        assert!(text(&view_of_three[14]).contains(" B "), "{}", text(&view_of_three[14]));
        // Every setting value offered is one the link has.
        let schema = core::schema();
        for stop in objects
            .iter()
            .chain(&scene)
            .chain(&view)
            .chain(&view_of_three)
            .flat_map(|l| &l.stops)
        {
            if let Act::Set(key, value) = stop.act {
                let choices = &schema.choices[key];
                assert!(choices.iter().any(|c| c.value == value), "{key}={value}");
            }
        }
    }

    #[test]
    fn more_and_the_editor() {
        let state = core::schema().defaults.clone();
        let st = status(&state);
        let rest = [Control::Mode, Control::Info, Control::Speed];
        let lines = more(&rest, &st, &EN, 100);
        assert!(text(&lines[0]).starts_with(" Pattern info I"), "buttons, then mode");
        assert!(text(&lines[0]).contains("  Mode: 3D"));
        assert!(lines[0].width <= MORE_WIDTH, "{}", lines[0].width);
        assert_eq!(text(&lines[1]), "", "between the buttons and the panels");
        assert!(lines.iter().any(|l| text(l) == "Speed"));
        assert_eq!(lines.last().unwrap().stops[0].act, Act::Edit);
        let editor = editor(&[Control::Speed], &EN);
        assert_eq!(text(&editor[0]), "Unchecked go under More");
        assert!(editor.iter().any(|l| text(l) == "[x] Speed"));
        assert!(editor.iter().any(|l| text(l) == "[ ] Category"));
        assert_eq!(editor.last().unwrap().stops[0].act, Act::Done);
    }

    #[test]
    fn the_keyboard_moves_between_stops() {
        let state = core::schema().defaults.clone();
        let st = status(&state);
        let lines = panel(Control::View, &st, &EN);
        let first = first_focus(&lines).unwrap();
        assert_eq!(first, (1, 0));
        assert_eq!(move_focus(&lines, first, 1, 0), Some((1, 1)));
        assert_eq!(move_focus(&lines, first, -1, 0), None);
        assert_eq!(move_focus(&lines, (3, 0), 0, 1), Some((4, 0)));
        assert_eq!(move_focus(&lines, (4, 0), 0, 1), Some((6, 0)), "over the blank line");
        let speed = panel(Control::Speed, &st, &EN);
        assert_eq!(
            move_focus(&speed, (2, 0), 1, 0),
            Some((2, 11)),
            "past the slider's steps"
        );
        let bar = bar(&controls().default_pinned, &st, &EN, 200);
        assert_eq!(bar_focus(&bar.line, None, 1), Some(0));
        let last = bar.line.stops.len() - 1;
        assert_eq!(bar_focus(&bar.line, Some(last), 1), Some(0), "round");
        assert_eq!(bar_focus(&bar.line, None, -1), Some(last));
    }

    #[test]
    fn wide_lines_wrap_before_a_choice() {
        let state = core::schema().defaults.clone();
        let st = status(&state);
        let view = panel(Control::View, &st, &EN);
        let tools = &view[6];
        assert!(tools.width > 30);
        let wrapped = wrap(vec![tools.clone()], 30);
        assert!(wrapped.len() > 1);
        assert!(
            wrapped.iter().all(|l| l.width <= 30),
            "{:?}",
            wrapped.iter().map(|l| l.width).collect::<Vec<_>>()
        );
        let stops: Vec<_> = wrapped
            .iter()
            .flat_map(|l| l.stops.iter().map(|s| s.act.clone()))
            .collect();
        let all: Vec<_> = tools.stops.iter().map(|s| s.act.clone()).collect();
        assert_eq!(stops, all, "every choice, in order");
        assert_eq!(wrapped[1].stops[0].x, 0, "a line starts at a choice");
        assert_eq!(wrap(vec![tools.clone()], 200).len(), 1);
    }

    #[test]
    fn popups_open_above_their_control() {
        let area = Rect::new(0, 0, 80, 30);
        assert_eq!(place(area, (40, 50), 20, 6, 28), Rect::new(35, 22, 20, 6));
        assert_eq!(place(area, (0, 4), 20, 6, 28).x, 0, "kept on the screen");
        assert_eq!(place(area, (76, 80), 20, 6, 28).x, 60);
        assert_eq!(place(area, (40, 50), 20, 40, 28).height, 28, "as tall as there is room");
    }
}
