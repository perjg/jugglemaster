//! The menu panel on the left of the stage (the Mac's MenuView, the web's Menu.tsx), with its four tabs: Siteswap
//! (the entry with live validation, quick settings, the generator, recent siteswaps), Pattern (search, the
//! category and pattern pickers, quick settings, recent patterns), Settings (every setting in the Mac's order) and
//! About (the credits and the library files).
//!
//! Its rows are lines of text with stops, as the quick bar's popups are: the keyboard moves between the stops and
//! uses them, the mouse clicks them. A drop-down of the apps is a list that opens over the panel.

use ratatui::crossterm::event::{KeyCode, KeyEvent, KeyModifiers};
use ratatui::layout::Rect;
use ratatui::style::{Modifier, Style};
use ratatui::widgets::{Block, Borders, Clear};
use ratatui::Frame;
use serde_json::Value;

use crate::generator::{self, Generator, GeneratorResult};
use crate::keys::Command;
use crate::library::{Catalog, Pattern};
use crate::quickbar::{
    self, button_style, choice, plain, width_of, Act as BarAct, Line, Status, Stop, BUTTON, POPUP_GROUND, SECONDARY,
    WHITE,
};
use crate::recent::{RecentPattern, RecentSiteswap};
use crate::stage::{blend, Rgb};
use crate::strings::Strings;

/// The menu's tabs, in their order.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Tab {
    Siteswap,
    Pattern,
    Settings,
    About,
}

impl Tab {
    pub const ALL: [Tab; 4] = [Tab::Siteswap, Tab::Pattern, Tab::Settings, Tab::About];

    /// The tab `by` places on, wrapping.
    pub fn step(self, by: i32) -> Tab {
        let at = Self::ALL.iter().position(|&t| t == self).unwrap_or(0) as i32;
        Self::ALL[(at + by).rem_euclid(Self::ALL.len() as i32) as usize]
    }

    /// As the segmented control shows it: Settings and About as the Mac's icons.
    fn label(self, s: &Strings) -> &'static str {
        match self {
            Tab::Siteswap => s.menu.tab_siteswap,
            Tab::Pattern => s.menu.tab_pattern,
            Tab::Settings => "⚙",
            Tab::About => "ⓘ",
        }
    }

    /// Its name, for the icons' hint.
    fn title(self, s: &Strings) -> &'static str {
        match self {
            Tab::Siteswap => s.menu.tab_siteswap,
            Tab::Pattern => s.menu.tab_pattern,
            Tab::Settings => s.menu.tab_settings,
            Tab::About => s.menu.tab_about,
        }
    }
}

/// The text fields.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Field {
    Siteswap,
    Search,
    /// The folder the library files are saved in.
    Folder,
}

/// The drop-downs.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Pick {
    Style,
    Category,
    Pattern,
    /// One of the link's settings with a few values (`jm_state_schema`'s choices).
    Setting(&'static str),
    /// How the juggler is drawn (the terminal's own).
    Renderer,
    /// Retro's screen and style.
    RetroScreen,
    RetroStyle,
}

/// The switches.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Toggle {
    /// One of the link's on/off settings.
    Setting(&'static str),
    GeneratorOpen,
    /// The line with the pattern's path above the siteswap (the terminal's own).
    PathBar,
    /// Retro's dithering.
    RetroDither,
    /// One of the generator's on/off choices.
    Generator(&'static str),
}

/// The sliders.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Slider {
    Speed,
    Interval,
    FeedWidth,
}

/// The library files.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Export {
    Jm,
    Js,
    OriginalJm,
    OriginalJs,
}

impl Export {
    /// The file's name: the classic files' own for the exports, as the Mac writes them, and the web's for the
    /// originals, so the two do not overwrite each other.
    pub fn file_name(self) -> &'static str {
        match self {
            Export::Jm => "patterns.jm",
            Export::Js => "moresites.txt",
            Export::OriginalJm => "patterns-original.jm",
            Export::OriginalJs => "moresites-original.txt",
        }
    }
}

/// What a stop of the menu does.
#[derive(Debug, Clone, PartialEq)]
pub enum Act {
    Tab(Tab),
    /// Puts the keyboard in a text field.
    Field(Field),
    Pick(Pick),
    Toggle(Toggle),
    /// A slider's step down (-1) or up (1).
    Slide(Slider, i32),
    /// A slider's value at a cell of its track.
    SlideTo(Slider, f64),
    /// One of the generator's counts (`objects`, `period`, `maxThrow`) down or up.
    Count(&'static str, i32),
    /// One of the generator's choices.
    Generator(&'static str, Value),
    /// Plays a pattern found by the search.
    Found(String),
    Generated(String),
    FavoriteGenerated(String),
    RecentSiteswap(usize),
    FavoriteSiteswap(usize),
    RemoveSiteswap(usize),
    RecentPattern(usize),
    FavoritePattern(usize),
    RemovePattern(usize),
    Export(Export),
    Notation,
    /// The Details sheet: the engines' history.
    Details,
}

fn menu(act: Act) -> BarAct {
    BarAct::Menu(act)
}

/// A line of text typed. The cursor stays at its end.
#[derive(Debug, Default, Clone, PartialEq)]
pub struct Input {
    pub text: String,
}

impl Input {
    /// Edits the text: a character, Backspace, Ctrl-U (clear) or Ctrl-W (the last word). True if it was a key
    /// for the text.
    pub fn key(&mut self, key: &KeyEvent) -> bool {
        let ctrl = key.modifiers.contains(KeyModifiers::CONTROL);
        let alt = key.modifiers.intersects(KeyModifiers::ALT | KeyModifiers::SUPER);
        match key.code {
            KeyCode::Char('u') if ctrl => self.text.clear(),
            KeyCode::Char('w') if ctrl => {
                let kept = self.text.trim_end().rfind(' ').map_or(0, |i| i + 1);
                self.text.truncate(kept);
            }
            KeyCode::Char(c) if !ctrl && !alt && !c.is_control() => self.text.push(c),
            KeyCode::Backspace => _ = self.text.pop(),
            _ => return false,
        }
        true
    }
}

/// What both engines say of a typed siteswap (`JugglerModel.validate`).
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Validation {
    pub jm: bool,
    pub js: bool,
    pub valid: bool,
}

/// A row of the panel: its line, the hint shown while one of its stops has the keyboard (the Mac's tooltips),
/// hints of its own for some stops, and where the cursor goes in a text field.
#[derive(Debug, Clone, Default)]
pub struct Row {
    pub line: Line,
    pub hint: Option<String>,
    pub stop_hints: Vec<(usize, String)>,
    pub cursor: Option<u16>,
}

impl Row {
    fn of(line: Line) -> Self {
        Self {
            line,
            ..Self::default()
        }
    }

    fn hinted(line: Line, hint: Option<&str>) -> Self {
        Self {
            line,
            hint: hint.map(str::to_owned),
            ..Self::default()
        }
    }

    fn hint_for(&self, stop: usize) -> Option<&str> {
        self.stop_hints
            .iter()
            .find(|(s, _)| *s == stop)
            .map(|(_, h)| h.as_str())
            .or(self.hint.as_deref())
    }
}

/// One choice of a drop-down; a heading when it has no value.
#[derive(Debug, Clone, PartialEq)]
pub struct Choice {
    pub label: String,
    pub value: Option<Value>,
    /// The value chosen now.
    pub chosen: bool,
}

impl Choice {
    pub fn new(label: impl Into<String>, value: Value, chosen: bool) -> Self {
        Self {
            label: label.into(),
            value: Some(value),
            chosen,
        }
    }

    pub fn heading(label: impl Into<String>) -> Self {
        Self {
            label: label.into(),
            value: None,
            chosen: false,
        }
    }
}

/// An open drop-down: its choices, the one the keyboard is on and the first shown; it opened from the row `row`.
#[derive(Debug, Clone)]
pub struct Picker {
    pub pick: Pick,
    pub choices: Vec<Choice>,
    pub at: usize,
    top: usize,
    row: usize,
    /// The view follows the keyboard's choice; off while the wheel scrolls it.
    follow: bool,
}

/// What a key or a click in the menu asks the app to do.
#[derive(Debug, Clone, PartialEq)]
pub enum Outcome {
    None,
    Close,
    /// A stop was used.
    Act(BarAct),
    /// A field's text changed.
    Typed(Field),
    /// Enter in a field.
    Submit(Field),
    /// A drop-down's choice was taken.
    Picked(Pick, Value),
    /// Not a key for the menu: the juggler's commands take it.
    Pass,
}

/// Where the keyboard is asked to go once the rows are next built.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
enum Wanted {
    TabRow,
    Field(Field),
    /// A drop-down of the Pattern tab, opened.
    Pick(Pick),
}

/// The panel as last drawn, for the mouse.
#[derive(Debug, Clone)]
struct Shown {
    area: Rect,
    /// Where the rows start.
    x: u16,
    /// The tab row's line.
    tabs_y: u16,
    /// The rows' lines: the first shown and how many.
    content: Rect,
    top: usize,
    picker: Option<(Rect, Rect, usize)>,
}

/// The menu panel's state: the tab, the keyboard's place, the fields' text and the category chosen.
pub struct Menu {
    pub tab: Tab,
    /// The row and stop the keyboard is on.
    pub focus: Option<(usize, usize)>,
    wanted: Option<Wanted>,
    top: usize,
    pub siteswap: Input,
    pub search: Input,
    pub folder: Input,
    /// The category picked in the category picker (the Mac's `categoryId`); None follows the pattern juggled.
    pub category: Option<String>,
    pub picker: Option<Picker>,
    /// The rows' width, from the last draw.
    pub width: u16,
    /// How many rows show, from the last draw.
    page: usize,
    shown: Option<Shown>,
    /// The field the keyboard was in when the rows were last settled, which shows its box lit.
    active: Option<Field>,
    /// Whether the rows scroll to keep the keyboard's place in view; the wheel turns it off until the next key.
    follow: bool,
}

impl Menu {
    /// The menu on `tab`, the folder field holding `folder`.
    pub fn new(tab: Tab, folder: String) -> Self {
        Self {
            tab,
            focus: None,
            wanted: Some(Wanted::TabRow),
            top: 0,
            siteswap: Input::default(),
            search: Input::default(),
            folder: Input { text: folder },
            category: None,
            picker: None,
            width: 40,
            page: 10,
            shown: None,
            active: None,
            follow: true,
        }
    }

    /// Shows `tab`, the keyboard on its tab in the tab row.
    pub fn show_tab(&mut self, tab: Tab) {
        if tab != self.tab {
            self.top = 0;
        }
        self.tab = tab;
        self.picker = None;
        self.wanted = Some(Wanted::TabRow);
        self.follow = true;
    }

    /// Takes the keyboard out of a field (a click on the juggler), so keys run the commands again.
    pub fn leave_field(&mut self) {
        if matches!(self.wanted, Some(Wanted::Field(_))) {
            self.wanted = None;
            self.focus = None;
        }
        if self.active.take().is_some() {
            self.focus = None;
        }
    }

    /// Shows the tab with `field`, the keyboard in it (`AppPanels.openMenu`).
    pub fn focus_field(&mut self, field: Field) {
        let tab = match field {
            Field::Siteswap => Tab::Siteswap,
            Field::Search => Tab::Pattern,
            Field::Folder => Tab::About,
        };
        self.show_tab(tab);
        self.wanted = Some(Wanted::Field(field));
    }

    /// Shows the Pattern tab with the keyboard on the category or pattern drop-down, which [`Menu::settle`] then
    /// asks to open; on the category one when the tab has no pattern drop-down. A search is cleared, as its results
    /// take the drop-downs' place.
    pub fn focus_picker(&mut self, pick: Pick) {
        self.search.text.clear();
        self.show_tab(Tab::Pattern);
        self.wanted = Some(Wanted::Pick(pick));
    }

    /// The field the keyboard is in, if any.
    pub fn field(&self, rows: &[Row]) -> Option<Field> {
        let (r, s) = self.focus?;
        match &rows.get(r)?.line.stops.get(s)?.act {
            BarAct::Menu(Act::Field(field)) => Some(*field),
            _ => None,
        }
    }

    pub fn input(&mut self, field: Field) -> &mut Input {
        match field {
            Field::Siteswap => &mut self.siteswap,
            Field::Search => &mut self.search,
            Field::Folder => &mut self.folder,
        }
    }

    /// Puts the keyboard where it was asked to go, and keeps it on a stop the rows have; the drop-down to open
    /// there, when one was asked for.
    pub fn settle(&mut self, rows: &[Row]) -> Option<Pick> {
        let find = |want: &dyn Fn(&BarAct) -> bool| {
            rows.iter().enumerate().find_map(|(r, row)| {
                let s = row.line.stops.iter().position(|stop| want(&stop.act))?;
                Some((r, s))
            })
        };
        let mut opened = None;
        match self.wanted.take() {
            Some(Wanted::TabRow) => {
                let tab = self.tab;
                self.focus = find(&|a| *a == menu(Act::Tab(tab)));
            }
            Some(Wanted::Field(field)) => self.focus = find(&|a| *a == menu(Act::Field(field))),
            Some(Wanted::Pick(pick)) => {
                let on = |pick: Pick| find(&|a| *a == menu(Act::Pick(pick))).map(|at| (at, pick));
                let found = on(pick).or_else(|| on(Pick::Category));
                self.focus = found.map(|(at, _)| at);
                opened = found.map(|(_, pick)| pick);
            }
            None => {}
        }
        let valid = |(r, s): (usize, usize)| {
            rows.get(r)
                .and_then(|row| row.line.stops.get(s))
                .is_some_and(Stop::reachable)
        };
        if let Some(focus) = self.focus.filter(|&f| !valid(f)) {
            // A row that went (a recent entry removed) leaves the keyboard on the one now there, or above.
            let lines: Vec<Line> = rows.iter().map(|r| r.line.clone()).collect();
            self.focus = (0..=focus.0.min(rows.len().saturating_sub(1)))
                .rev()
                .find_map(|r| {
                    let stops = &rows[r].line.stops;
                    let s = focus.1.min(stops.len().saturating_sub(1));
                    stops.get(s).filter(|s| s.reachable()).map(|_| (r, s))
                })
                .or_else(|| quickbar::first_focus(&lines));
        }
        self.active = self.field(rows);
        opened
    }

    /// The hint for the stop the keyboard is on.
    pub fn hint<'a>(&self, rows: &'a [Row]) -> Option<&'a str> {
        let (r, s) = self.focus?;
        rows.get(r)?.hint_for(s)
    }

    /// Handles a key, `rows` being the panel's rows now.
    pub fn key(&mut self, key: &KeyEvent, rows: &[Row]) -> Outcome {
        self.follow = true;
        if self.picker.is_some() {
            return self.picker_key(key);
        }
        match key.code {
            KeyCode::Esc => return Outcome::Close,
            KeyCode::Tab | KeyCode::BackTab => {
                let by = if key.code == KeyCode::Tab { 1 } else { -1 };
                self.show_tab(self.tab.step(by));
                return Outcome::None;
            }
            _ => {}
        }
        let lines: Vec<Line> = rows.iter().map(|r| r.line.clone()).collect();
        let field = self.field(rows);
        if matches!(key.code, KeyCode::PageUp | KeyCode::PageDown) {
            self.scroll_page(rows, key.code == KeyCode::PageDown);
            return Outcome::None;
        }
        let dy = match key.code {
            KeyCode::Up => -1,
            KeyCode::Down => 1,
            _ => 0,
        };
        if dy != 0 {
            self.move_focus(&lines, dy);
            return Outcome::None;
        }
        if let Some(field) = field {
            return match key.code {
                KeyCode::Enter => Outcome::Submit(field),
                _ if self.input(field).key(key) => Outcome::Typed(field),
                _ => Outcome::None,
            };
        }
        let on_tabs = self.focus.is_some_and(|(r, _)| r == 0);
        match key.code {
            KeyCode::Left | KeyCode::Right => {
                let by = if key.code == KeyCode::Left { -1 } else { 1 };
                if on_tabs {
                    self.show_tab(self.tab.step(by));
                } else if let Some(at) = self.focus {
                    self.focus = quickbar::move_focus(&lines, at, by, 0).or(Some(at));
                } else {
                    self.focus = quickbar::first_focus(&lines);
                }
                Outcome::None
            }
            KeyCode::Enter | KeyCode::Char(' ') => {
                let stop = self.focus.and_then(|(r, s)| rows.get(r)?.line.stops.get(s));
                match stop {
                    Some(stop) if stop.enabled => Outcome::Act(stop.act.clone()),
                    Some(_) => Outcome::None,
                    // With no control to use, Space pauses as on the juggler.
                    None if key.code == KeyCode::Char(' ') => Outcome::Pass,
                    None => Outcome::None,
                }
            }
            _ => Outcome::Pass,
        }
    }

    /// Scrolls the rows a page (so text without controls can be read too), the keyboard on the first control
    /// then in view, if any.
    fn scroll_page(&mut self, rows: &[Row], down: bool) {
        let page = self.page.max(1);
        let last = rows.len().saturating_sub(1 + page);
        self.top = if down {
            (self.top + page).min(last)
        } else {
            self.top.saturating_sub(page)
        };
        let first = 1 + self.top;
        self.focus = (first..(first + page).min(rows.len())).find_map(|r| {
            let s = rows[r].line.stops.iter().position(Stop::reachable)?;
            Some((r, s))
        });
    }

    /// Moves the keyboard `dy` rows up or down.
    fn move_focus(&mut self, lines: &[Line], dy: i32) {
        let Some(mut at) = self.focus else {
            self.focus = quickbar::first_focus(lines);
            return;
        };
        for _ in 0..dy.unsigned_abs() {
            match quickbar::move_focus(lines, at, 0, dy.signum()) {
                Some(next) => at = next,
                None => break,
            }
        }
        self.focus = Some(at);
    }

    /// Opens a drop-down from the row the keyboard is on (or `row`), the keyboard on the value chosen.
    pub fn open_picker(&mut self, pick: Pick, choices: Vec<Choice>, row: Option<usize>) {
        let at = choices
            .iter()
            .position(|c| c.chosen)
            .or_else(|| choices.iter().position(|c| c.value.is_some()))
            .unwrap_or(0);
        let row = row.or(self.focus.map(|(r, _)| r)).unwrap_or(0);
        self.picker = Some(Picker {
            pick,
            choices,
            at,
            top: 0,
            row,
            follow: true,
        });
    }

    fn picker_key(&mut self, key: &KeyEvent) -> Outcome {
        let Some(picker) = &mut self.picker else {
            return Outcome::None;
        };
        picker.follow = true;
        let step = |picker: &mut Picker, by: i32| {
            let mut at = picker.at as i32;
            let mut moved = at;
            for _ in 0..by.unsigned_abs() {
                let mut next = moved + by.signum();
                while next >= 0
                    && (next as usize) < picker.choices.len()
                    && picker.choices[next as usize].value.is_none()
                {
                    next += by.signum();
                }
                if next < 0 || next as usize >= picker.choices.len() {
                    break;
                }
                moved = next;
            }
            at = moved;
            picker.at = at as usize;
        };
        let page = self.page.saturating_sub(2).max(1) as i32;
        match key.code {
            KeyCode::Esc => self.picker = None,
            KeyCode::Up => step(picker, -1),
            KeyCode::Down => step(picker, 1),
            KeyCode::PageUp => step(picker, -page),
            KeyCode::PageDown => step(picker, page),
            KeyCode::Home => step(picker, -(picker.choices.len() as i32)),
            KeyCode::End => step(picker, picker.choices.len() as i32),
            KeyCode::Enter | KeyCode::Char(' ') => {
                let picked = picker.choices.get(picker.at).and_then(|c| c.value.clone());
                let pick = picker.pick;
                self.picker = None;
                if let Some(value) = picked {
                    return Outcome::Picked(pick, value);
                }
            }
            _ => {}
        }
        Outcome::None
    }

    /// A click at a cell: on a stop it puts the keyboard there and uses it (a field only takes the keyboard); in
    /// an open drop-down it takes the choice, outside it closes it.
    pub fn click(&mut self, (col, row): (u16, u16), rows: &[Row]) -> Outcome {
        self.follow = true;
        let Some(shown) = self.shown.clone() else {
            return Outcome::None;
        };
        if let Some((area, inner, top)) = shown.picker {
            if area.contains((col, row).into()) {
                if inner.contains((col, row).into()) {
                    let i = top + usize::from(row - inner.y);
                    if let Some(picker) = &mut self.picker {
                        if let Some(value) = picker.choices.get(i).and_then(|c| c.value.clone()) {
                            let pick = picker.pick;
                            self.picker = None;
                            return Outcome::Picked(pick, value);
                        }
                    }
                }
                return Outcome::None;
            }
            self.picker = None;
            return Outcome::None;
        }
        if !shown.area.contains((col, row).into()) || col < shown.x {
            return Outcome::None;
        }
        let r = if row == shown.tabs_y {
            0
        } else if shown.content.contains((col, row).into()) {
            1 + shown.top + usize::from(row - shown.content.y)
        } else {
            return Outcome::None;
        };
        let Some(line) = rows.get(r).map(|r| &r.line) else {
            return Outcome::None;
        };
        let Some(s) = line.stop_at(col - shown.x) else {
            return Outcome::None;
        };
        let stop = &line.stops[s];
        if stop.keyboard {
            self.focus = Some((r, s));
        }
        match &stop.act {
            // A field only takes the keyboard.
            BarAct::Menu(Act::Field(field)) => {
                self.active = Some(*field);
                Outcome::None
            }
            act if stop.enabled => Outcome::Act(act.clone()),
            _ => Outcome::None,
        }
    }

    /// The wheel over the panel scrolls it, or the open drop-down.
    pub fn scroll(&mut self, (col, row): (u16, u16), by: i32) -> bool {
        let Some(shown) = &self.shown else {
            return false;
        };
        if shown.picker.is_some_and(|(a, ..)| a.contains((col, row).into())) {
            if let Some(picker) = &mut self.picker {
                picker.top = picker.top.saturating_add_signed(by as isize);
                picker.follow = false;
            }
            return true;
        }
        if !shown.area.contains((col, row).into()) {
            return false;
        }
        self.top = self.top.saturating_add_signed(by as isize);
        self.follow = false;
        // A field keeps the keyboard while the wheel moves the rows.
        if self.active.is_none() {
            self.focus = None;
        }
        true
    }

    /// Whether a cell is the panel's.
    pub fn contains(&self, at: (u16, u16)) -> bool {
        self.shown.as_ref().is_some_and(|s| s.area.contains(at.into()))
    }

    /// Draws the panel into `area`: the tab row on top, the rows below it scrolled to keep the keyboard's place in
    /// view, the hint for that place at the bottom, and an open drop-down over them. `border` draws its right edge.
    /// Returns where the cursor goes when a field has the keyboard.
    pub fn render(&mut self, f: &mut Frame, area: Rect, rows: &[Row], border: bool) -> Option<(u16, u16)> {
        f.render_widget(Clear, area);
        let ground = plain(WHITE, POPUP_GROUND);
        f.buffer_mut().set_style(area, ground);
        if area.width < 4 || area.height < 4 {
            self.shown = None;
            return None;
        }
        if border {
            let edge = area.right() - 1;
            for y in area.top()..area.bottom() {
                f.buffer_mut()[(edge, y)]
                    .set_char('│')
                    .set_style(plain(BUTTON, POPUP_GROUND));
            }
        }
        let x = area.x + 1;
        let width = self.width;
        let tabs_y = area.y;
        let content = Rect {
            x: area.x,
            y: area.y + 2,
            width: area.width,
            height: area.height.saturating_sub(4),
        };
        let shown_rows = usize::from(content.height);
        self.page = shown_rows;
        if let Some((r, _)) = self.focus.filter(|(r, _)| *r > 0 && self.follow) {
            let r = r - 1;
            if r < self.top {
                self.top = r;
            } else if r >= self.top + shown_rows {
                self.top = r + 1 - shown_rows;
            }
        }
        let content_rows = rows.len().saturating_sub(1);
        self.top = self.top.min(content_rows.saturating_sub(shown_rows));
        // A field with the keyboard shows the cursor rather than reversed.
        let focus = self.focus.filter(|_| self.field(rows).is_none());
        let focus_on = |r: usize| focus.filter(|(fr, _)| *fr == r).map(|(_, s)| s);
        let field_row = self.focus.map(|(r, _)| r).filter(|_| self.field(rows).is_some());
        let mut cursor = None;
        if let Some(tabs) = rows.first() {
            tabs.line.render(f.buffer_mut(), x, tabs_y, width, focus_on(0));
        }
        for y in [area.y + 1, area.bottom() - 2] {
            for cx in x..x + width {
                f.buffer_mut()[(cx, y)]
                    .set_char('─')
                    .set_style(plain(BUTTON, POPUP_GROUND));
            }
        }
        for (i, row) in rows.iter().enumerate().skip(1 + self.top).take(shown_rows) {
            let y = content.y + (i - 1 - self.top) as u16;
            row.line.render(f.buffer_mut(), x, y, width, focus_on(i));
            if let (Some(c), Some(_)) = (row.cursor, field_row.filter(|&r| r == i)) {
                cursor = Some((x + c, y));
            }
        }
        // Arrows on the separators where there are more rows above or below.
        let corner = x + width.saturating_sub(2);
        if self.top > 0 {
            f.buffer_mut()[(corner, area.y + 1)].set_char('▲');
        }
        if self.top + shown_rows < content_rows {
            f.buffer_mut()[(corner, area.bottom() - 2)].set_char('▼');
        }
        if let Some(hint) = self.hint(rows) {
            let text = crate::app::shorten(hint, usize::from(width));
            f.buffer_mut().set_stringn(
                x,
                area.bottom() - 1,
                text,
                usize::from(width),
                plain(SECONDARY, POPUP_GROUND),
            );
        }
        let picker = self.render_picker(f, area, content);
        self.shown = Some(Shown {
            area,
            x,
            tabs_y,
            content,
            top: self.top,
            picker,
        });
        if self.picker.is_some() {
            None
        } else {
            cursor
        }
    }

    /// The open drop-down, under its row if it fits there, else above it; its box, the cells its choices are in
    /// and the first shown.
    fn render_picker(&mut self, f: &mut Frame, area: Rect, content: Rect) -> Option<(Rect, Rect, usize)> {
        let top_row = self.top;
        let picker = self.picker.as_mut()?;
        let width = picker
            .choices
            .iter()
            .map(|c| width_of(&c.label) + 4)
            .max()
            .unwrap_or(10)
            .max(16)
            .min(area.width.saturating_sub(2));
        let height = (picker.choices.len() as u16 + 2)
            .min(area.height.saturating_sub(2))
            .max(3);
        let row_y = if picker.row == 0 {
            area.y
        } else {
            content.y + (picker.row.saturating_sub(1 + top_row)) as u16
        };
        let below = row_y + 1;
        let y = if below + height <= area.bottom() {
            below
        } else {
            row_y.saturating_sub(height).max(area.y)
        };
        let x = (area.x + 1 + self.width.saturating_sub(width)).min(area.right().saturating_sub(width));
        let box_area = Rect { x, y, width, height };
        let inner = Rect {
            x: x + 1,
            y: y + 1,
            width: width.saturating_sub(2),
            height: height.saturating_sub(2),
        };
        let shown = usize::from(inner.height);
        if picker.follow {
            if picker.at < picker.top {
                picker.top = picker.at;
            } else if picker.at >= picker.top + shown {
                picker.top = picker.at + 1 - shown;
            }
        }
        picker.top = picker.top.min(picker.choices.len().saturating_sub(shown));
        f.render_widget(Clear, box_area);
        let style = plain(WHITE, BUTTON);
        f.render_widget(Block::new().borders(Borders::ALL).style(style), box_area);
        for (i, choice) in picker.choices.iter().enumerate().skip(picker.top).take(shown) {
            let cy = inner.y + (i - picker.top) as u16;
            let (text, mut style) = match &choice.value {
                Some(_) => {
                    let mark = if choice.chosen { "✓ " } else { "  " };
                    (format!("{mark}{}", choice.label), style)
                }
                None => (
                    choice.label.clone(),
                    plain(SECONDARY, BUTTON).add_modifier(Modifier::BOLD),
                ),
            };
            if i == picker.at {
                style = style.add_modifier(Modifier::REVERSED);
            }
            let text = crate::app::shorten(&text, usize::from(inner.width));
            let pad = usize::from(inner.width).saturating_sub(width_of(&text).into());
            f.buffer_mut().set_stringn(
                inner.x,
                cy,
                format!("{text}{}", " ".repeat(pad)),
                usize::from(inner.width),
                style,
            );
        }
        let corner = box_area.right().saturating_sub(3);
        if picker.top > 0 {
            f.buffer_mut()[(corner, box_area.y)].set_char('▲');
        }
        if picker.top + shown < picker.choices.len() {
            f.buffer_mut()[(corner, box_area.bottom() - 1)].set_char('▼');
        }
        Some((box_area, inner, picker.top))
    }
}

// Building the rows

/// What the menu shows of the app.
pub struct View<'a> {
    pub st: &'a Status<'a>,
    pub s: &'static Strings,
    pub library: &'static Catalog,
    pub validation: Option<Validation>,
    /// The style chosen, and whether the picker calls it "As written".
    pub style: String,
    pub as_written: bool,
    pub current_pattern: Option<&'static Pattern>,
    /// The category the pattern juggled is browsed in.
    pub current_category: Option<String>,
    /// The library's patterns found for the search, all of them.
    pub found: &'a [&'static Pattern],
    pub generator: &'a Generator,
    pub generated: &'a GeneratorResult,
    pub generator_open: bool,
    /// Whether the pattern's path shows above the siteswap.
    pub path_bar: bool,
    /// The generated pattern juggled.
    pub playing_generated: Option<&'a str>,
    pub recent_siteswaps: &'a [RecentSiteswap],
    /// The recent patterns with their category labels.
    pub recent_patterns: &'a [(RecentPattern, String)],
    pub juggler_count: usize,
    pub is_feed: bool,
    /// The feed widths' range and each one's title.
    pub feed_widths: &'a [String],
    pub speed_range: (f64, f64),
    pub interval_range: (f64, f64, f64),
    /// The renderer's name, and whether it can be switched.
    pub renderer: (String, bool),
    /// Retro's options, while retro draws.
    pub retro: Option<crate::retro::Options>,
}

impl View<'_> {
    fn text(&self, key: &str) -> &str {
        self.st.state.get(key).and_then(Value::as_str).unwrap_or("")
    }

    fn flag(&self, key: &str) -> bool {
        self.st.state.get(key).and_then(Value::as_bool) == Some(true)
    }

    fn number(&self, key: &str) -> f64 {
        self.st
            .state
            .get(key)
            .and_then(Value::as_f64)
            .or_else(|| crate::core::schema().defaults.get(key).and_then(Value::as_f64))
            .unwrap_or(0.0)
    }
}

/// The Mac's system green and red, for a siteswap the engines juggle or do not.
const GREEN: Rgb = (0x30, 0xd1, 0x58);
const RED: Rgb = (0xff, 0x45, 0x3a);
const YELLOW: Rgb = (0xff, 0xd6, 0x0a);

fn ground() -> Style {
    plain(WHITE, POPUP_GROUND)
}

fn secondary() -> Style {
    plain(SECONDARY, POPUP_GROUND)
}

fn dimmed() -> Style {
    plain(blend(WHITE, POPUP_GROUND, 0.35), POPUP_GROUND)
}

fn blank() -> Row {
    Row::default()
}

fn heading(text: &str) -> Row {
    let mut line = Line::default();
    line.push(text, secondary().add_modifier(Modifier::BOLD));
    Row::of(line)
}

/// `text` broken into lines of at most `width` cells, at spaces where it can be.
pub fn wrap_text(text: &str, width: u16) -> Vec<String> {
    let width = usize::from(width.max(1));
    let mut lines = Vec::new();
    let mut line = String::new();
    for word in text.split_whitespace() {
        let fits = width_of(&line) as usize + usize::from(!line.is_empty()) + width_of(word) as usize <= width;
        if !line.is_empty() && !fits {
            lines.push(std::mem::take(&mut line));
        }
        if !line.is_empty() {
            line.push(' ');
        }
        line.push_str(word);
        while width_of(&line) as usize > width {
            let cut: String = line.chars().take(width).collect();
            let rest: String = line.chars().skip(width).collect();
            lines.push(cut);
            line = rest;
        }
    }
    if !line.is_empty() {
        lines.push(line);
    }
    lines
}

fn paragraph(text: &str, width: u16, style: Style) -> Vec<Row> {
    wrap_text(text, width)
        .into_iter()
        .map(|t| {
            let mut line = Line::default();
            line.push(t, style);
            Row::of(line)
        })
        .collect()
}

/// A stop over the line from `from` to its end.
fn stop_from(line: &mut Line, from: u16, act: BarAct, enabled: bool) {
    line.stops.push(Stop {
        x: from,
        width: line.width - from,
        act,
        enabled,
        keyboard: true,
    });
}

/// `left` and then `right` at the right edge of `width` cells, as one stop when `act` is given.
fn spread(left: &[(String, Style)], right: &[(String, Style)], width: u16, act: Option<(BarAct, bool)>) -> Line {
    let mut line = Line::default();
    let right_width: u16 = right.iter().map(|(t, _)| width_of(t)).sum();
    let room = width.saturating_sub(right_width + 1);
    let mut used = 0;
    for (text, style) in left {
        let left = room.saturating_sub(used);
        if left == 0 {
            break;
        }
        let text = crate::app::shorten(text, usize::from(left));
        used += width_of(&text);
        line.push(text, *style);
    }
    line.push(
        " ".repeat(usize::from(width.saturating_sub(used + right_width))),
        ground(),
    );
    for (text, style) in right {
        line.push(text.clone(), *style);
    }
    if let Some((act, enabled)) = act {
        stop_from(&mut line, 0, act, enabled);
    }
    line
}

fn label_style(enabled: bool) -> Style {
    if enabled {
        ground()
    } else {
        dimmed()
    }
}

/// A drop-down's row: its label, and its value with the drop-down's mark.
fn picker_row(label: &str, value: &str, act: BarAct, enabled: bool, width: u16) -> Line {
    let style = label_style(enabled);
    // The value gives way before the label's first cells, so the row keeps its width.
    let room = width.saturating_sub(width_of(label).min(width / 3) + 3);
    let value = crate::app::shorten(value, usize::from(room));
    spread(
        &[(label.to_owned(), style)],
        &[(format!("{value} ▾"), if enabled { secondary() } else { dimmed() })],
        width,
        Some((act, enabled)),
    )
}

/// A switch's row: its label, a value where the Mac shows one, and the switch.
fn toggle_row(label: &str, value: Option<&str>, on: bool, act: BarAct, enabled: bool, width: u16) -> Line {
    let style = label_style(enabled);
    let mut right = Vec::new();
    if let Some(value) = value {
        right.push((format!("{value}  "), if enabled { secondary() } else { dimmed() }));
    }
    right.push((if on { "[x]" } else { "[ ]" }.to_owned(), style));
    spread(&[(label.to_owned(), style)], &right, width, Some((act, enabled)))
}

/// A slider: its label and value, then its track between − and + (the track's cells take the mouse).
fn slider_rows(label: &str, value: &str, at: f64, range: (f64, f64, f64), slider: Slider, width: u16) -> Vec<Line> {
    let (min, max, step) = range;
    let top = spread(
        &[(label.to_owned(), ground())],
        &[(value.to_owned(), secondary())],
        width,
        None,
    );
    let mut line = Line::default();
    line.stop(
        " − ",
        button_style(false, at > min + 1e-9),
        menu(Act::Slide(slider, -1)),
        at > min + 1e-9,
    );
    line.push(" ", ground());
    let cells = width.saturating_sub(8).max(2);
    let share = if max > min {
        ((at - min) / (max - min)).clamp(0.0, 1.0)
    } else {
        0.0
    };
    let knob = (share * f64::from(cells - 1)).round() as u16;
    for i in 0..cells {
        let value = min + (max - min) * f64::from(i) / f64::from(cells - 1);
        let value = ((value - min) / step).round() * step + min;
        let text = match i.cmp(&knob) {
            std::cmp::Ordering::Less => "━",
            std::cmp::Ordering::Equal => "●",
            std::cmp::Ordering::Greater => "─",
        };
        line.mouse_stop(text, ground(), menu(Act::SlideTo(slider, value.clamp(min, max))));
    }
    line.push(" ", ground());
    line.stop(
        " + ",
        button_style(false, at < max - 1e-9),
        menu(Act::Slide(slider, 1)),
        at < max - 1e-9,
    );
    vec![top, line]
}

/// A count with − and + buttons (the Mac's Stepper).
fn stepper_row(label: &str, key: &'static str, value: i64, range: generator::Range, width: u16) -> Line {
    let mut buttons = Line::default();
    buttons.push(format!("{value}  "), secondary());
    buttons.stop(
        " − ",
        button_style(false, value > range.min),
        menu(Act::Count(key, -1)),
        value > range.min,
    );
    buttons.push(" ", ground());
    buttons.stop(
        " + ",
        button_style(false, value < range.max),
        menu(Act::Count(key, 1)),
        value < range.max,
    );
    let mut line = spread(
        &[(label.to_owned(), ground())],
        &[],
        width.saturating_sub(buttons.width),
        None,
    );
    line.append(buttons);
    line
}

/// A segmented choice: its label, then its choices as buttons.
fn segmented_row(label: &str, choices: &[(String, BarAct, bool)], enabled: bool, width: u16) -> Vec<Line> {
    let mut buttons = Line::default();
    let cell = choices.iter().map(|(t, ..)| width_of(t)).max().unwrap_or(0) + 2;
    for (text, act, selected) in choices {
        choice(&mut buttons, text, cell, act.clone(), *selected, enabled);
    }
    let label_width = width_of(label) + 2;
    if label_width + buttons.width <= width {
        let mut line = spread(
            &[(label.to_owned(), label_style(enabled))],
            &[],
            width - buttons.width,
            None,
        );
        line.append(buttons);
        vec![line]
    } else {
        let mut line = Line::default();
        line.push(label, label_style(enabled));
        let mut lines = vec![line];
        lines.extend(quickbar::wrap(vec![buttons], width));
        lines
    }
}

/// A text field in a box: the box's border `border`, its ground `fill`, the text or a placeholder; the box's
/// middle row is the field's stop.
fn field_rows(text: &str, placeholder: &str, field: Field, tint: Option<Rgb>, active: bool, width: u16) -> Vec<Row> {
    // The Mac's field: its tint's border and a faint ground of it; else a plain box, lit with the keyboard in it.
    let (border, fill) = match tint {
        Some(tint) => (tint, blend(tint, POPUP_GROUND, 0.15)),
        None if active => (SECONDARY, POPUP_GROUND),
        None => (BUTTON, POPUP_GROUND),
    };
    let inner = width.saturating_sub(4);
    let edge = plain(border, POPUP_GROUND);
    let mut top = Line::default();
    top.push(format!("╭{}╮", "─".repeat(usize::from(width.saturating_sub(2)))), edge);
    let mut bottom = Line::default();
    bottom.push(format!("╰{}╯", "─".repeat(usize::from(width.saturating_sub(2)))), edge);
    let mut middle = Line::default();
    middle.push("│", edge);
    let shown = crate::app::tail(text, usize::from(inner.saturating_sub(1)));
    let (content, style) = if text.is_empty() {
        (
            crate::app::shorten(placeholder, usize::from(inner)),
            plain(SECONDARY, fill),
        )
    } else {
        (shown.clone(), plain(WHITE, fill))
    };
    let pad = usize::from(inner).saturating_sub(width_of(&content).into());
    let from = middle.width;
    middle.push(" ", plain(WHITE, fill));
    middle.push(content, style);
    middle.push(" ".repeat(pad + 1), plain(WHITE, fill));
    middle.stops.push(Stop {
        x: from,
        width: middle.width - from,
        act: menu(Act::Field(field)),
        enabled: true,
        keyboard: true,
    });
    middle.push("│", edge);
    let cursor = 2 + width_of(if text.is_empty() { "" } else { &shown });
    vec![
        Row::of(top),
        Row {
            line: middle,
            cursor: Some(cursor),
            ..Row::default()
        },
        Row::of(bottom),
    ]
}

/// The tab row: the segmented control.
fn tab_row(tab: Tab, s: &Strings, width: u16) -> Row {
    let cell = Tab::ALL
        .iter()
        .map(|t| width_of(t.label(s)))
        .max()
        .unwrap_or(0)
        .saturating_add(2)
        .min(width.saturating_sub(3) / 4);
    let mut line = Line::default();
    let mut hints = Vec::new();
    for (i, t) in Tab::ALL.iter().enumerate() {
        choice(&mut line, t.label(s), cell, menu(Act::Tab(*t)), *t == tab, true);
        hints.push((i, t.title(s).to_owned()));
    }
    let pad = width.saturating_sub(line.width) / 2;
    let mut centred = Line::default();
    centred.push(" ".repeat(usize::from(pad)), ground());
    centred.append(line);
    Row {
        line: centred,
        stop_hints: hints,
        ..Row::default()
    }
}

/// A star for a favourite (yellow) or not.
fn star(line: &mut Line, on: bool, act: BarAct) {
    let style = if on { plain(YELLOW, POPUP_GROUND) } else { secondary() };
    line.stop(if on { "★" } else { "☆" }, style, act, true);
}

/// The panel's rows for its tab: the tab row first.
pub fn rows(menu_state: &Menu, v: &View, width: u16) -> Vec<Row> {
    let mut rows = vec![tab_row(menu_state.tab, v.s, width)];
    match menu_state.tab {
        Tab::Siteswap => {
            siteswap_rows(&mut rows, menu_state, v, width);
            quick_settings(&mut rows, v, width);
            generator_rows(&mut rows, v, width);
            recent_siteswaps(&mut rows, v, width);
        }
        Tab::Pattern => {
            pattern_rows(&mut rows, menu_state, v, width);
            quick_settings(&mut rows, v, width);
            recent_patterns(&mut rows, v, width);
        }
        Tab::Settings => settings_rows(&mut rows, v, width),
        Tab::About => about_rows(&mut rows, menu_state, v, width),
    }
    rows
}

fn badge(line: &mut Line, text: &str) {
    line.push(" ", ground());
    line.push(format!(" {text} "), plain(SECONDARY, BUTTON));
}

fn siteswap_rows(rows: &mut Vec<Row>, m: &Menu, v: &View, width: u16) {
    let s = &v.s.menu;
    let mut badges = Line::default();
    badges.stop(" ? ", button_style(false, true), menu(Act::Notation), true);
    if let Some(valid) = v.validation.filter(|v| v.valid) {
        // Each badge that fits beside the heading.
        for (on, text) in [(valid.jm, s.badge_jm), (valid.js, s.badge_js)] {
            if on && width >= width_of(s.enter_siteswap) + 1 + badges.width + width_of(text) + 3 {
                badge(&mut badges, text);
            }
        }
    }
    let mut title = spread(
        &[(s.enter_siteswap.to_owned(), ground().add_modifier(Modifier::BOLD))],
        &[],
        width.saturating_sub(badges.width),
        None,
    );
    title.append(badges);
    rows.push(Row::of(title));
    let tint = v.validation.map(|v| if v.valid { GREEN } else { RED });
    let active = m.active == Some(Field::Siteswap);
    rows.extend(field_rows(
        &m.siteswap.text,
        s.siteswap_placeholder,
        Field::Siteswap,
        tint,
        active,
        width,
    ));
}

/// Style, engine, mode and objects, at hand next to the pattern.
fn quick_settings(rows: &mut Vec<Row>, v: &View, width: u16) {
    let s = v.s;
    rows.push(blank());
    let style = if v.as_written {
        s.menu.style_as_written
    } else {
        v.style.as_str()
    };
    rows.push(Row::of(picker_row(
        s.menu.style,
        style,
        menu(Act::Pick(Pick::Style)),
        true,
        width,
    )));
    let engine = s
        .value("engine", if v.st.juggle_saver { "js" } else { "jm" })
        .unwrap_or("");
    // Reachable while it can not switch, for its hint; using it then says why.
    let mut line = toggle_row(
        s.setting("engine"),
        Some(engine),
        v.st.juggle_saver,
        BarAct::ToggleEngine,
        true,
        width,
    );
    if !v.st.can_switch_engine {
        for (_, style) in &mut line.spans {
            *style = dimmed();
        }
    }
    rows.push(Row::hinted(line, (!v.st.can_switch_engine).then_some(s.engine_fixed)));
    rows.push(mode_row(v, width));
    objects_rows(rows, v, width);
}

fn mode_row(v: &View, width: u16) -> Row {
    let mode = if v.st.three_d { "3D" } else { "2D" };
    Row::of(toggle_row(
        v.s.setting("mode"),
        Some(mode),
        v.st.three_d,
        BarAct::ToggleMode,
        true,
        width,
    ))
}

fn objects_rows(rows: &mut Vec<Row>, v: &View, width: u16) {
    let mut line = Line::default();
    line.push(v.s.setting("object"), ground());
    rows.push(Row::of(line));
    let picker = quickbar::wrap(quickbar::object_picker(v.st, v.s, false), width);
    rows.extend(picker.into_iter().map(Row::of));
}

fn generator_rows(rows: &mut Vec<Row>, v: &View, width: u16) {
    let s = &v.s.menu;
    let g = v.generator;
    rows.push(blank());
    let mut line = Line::default();
    let mark = if v.generator_open { "▾ " } else { "▸ " };
    line.push(format!("{mark}{}", s.generator), ground().add_modifier(Modifier::BOLD));
    line.push(" ".repeat(usize::from(width.saturating_sub(line.width))), ground());
    stop_from(&mut line, 0, menu(Act::Toggle(Toggle::GeneratorOpen)), true);
    rows.push(Row::of(line));
    if !v.generator_open {
        return;
    }
    let kinds = [
        ("async", s.generator_async),
        ("sync", s.generator_sync),
        ("passing", s.generator_passing),
    ];
    let choices: Vec<_> = kinds
        .iter()
        .map(|(k, t)| {
            (
                t.to_string(),
                menu(Act::Generator("kind", (*k).into())),
                g.text("kind") == *k,
            )
        })
        .collect();
    rows.extend(
        segmented_row(s.generator_kind, &choices, true, width)
            .into_iter()
            .map(Row::of),
    );
    let multiplex = g.flag("multiplex");
    let choices = [
        (
            s.generator_off.to_owned(),
            menu(Act::Generator("multiplex", false.into())),
            !multiplex,
        ),
        (
            s.generator_multiplex_two.to_owned(),
            menu(Act::Generator("multiplex", true.into())),
            multiplex,
        ),
    ];
    rows.extend(
        segmented_row(s.generator_multiplex, &choices, true, width)
            .into_iter()
            .map(Row::of),
    );
    let bounces = [
        ("off", s.generator_off),
        ("lift", s.generator_lift),
        ("force", s.generator_force),
    ];
    let choices: Vec<_> = bounces
        .iter()
        .map(|(b, t)| {
            (
                t.to_string(),
                menu(Act::Generator("bounce", (*b).into())),
                g.bounce() == *b,
            )
        })
        .collect();
    let lines = segmented_row(s.generator_bounce, &choices, !multiplex, width);
    rows.extend(lines.into_iter().map(|l| Row::hinted(l, Some(s.generator_bounce_hint))));
    for (key, label) in [
        ("objects", s.generator_objects),
        ("period", s.generator_period),
        ("maxThrow", s.generator_max_throw),
    ] {
        rows.push(Row::of(stepper_row(
            label,
            key,
            g.number(key),
            generator::range(key),
            width,
        )));
    }
    let toggles = [
        ("prime", s.generator_prime, Some(s.generator_prime_hint)),
        ("ground", s.generator_ground, Some(s.generator_ground_hint)),
        ("no0", s.generator_no0, None),
        ("no2", s.generator_no2, None),
    ];
    for (key, label, hint) in toggles {
        let line = toggle_row(
            label,
            None,
            g.flag(key),
            menu(Act::Toggle(Toggle::Generator(key))),
            true,
            width,
        );
        rows.push(Row::hinted(line, hint));
    }
    let result = v.generated;
    let count = result.patterns.len();
    let count_text = match (count, result.more) {
        (0, true) => s.generator_timed_out.to_owned(),
        (0, false) => s.generator_none.to_owned(),
        (n, true) => Strings::fill(s.generator_first, &[&n.to_string()]),
        (1, false) => s.generator_count_one.to_owned(),
        (n, false) => Strings::fill(s.generator_count, &[&n.to_string()]),
    };
    let mut line = Line::default();
    line.push(count_text, secondary());
    rows.push(Row::of(line));
    for pattern in &result.patterns {
        let playing = v.playing_generated == Some(pattern.site.as_str());
        let favorite = v.recent_siteswaps.iter().any(|r| r.site == pattern.site && r.favorite);
        let mut right = Vec::new();
        if !pattern.ground {
            right.push((format!("{} ", s.generator_excited), secondary()));
        }
        let mark = if playing { "✓ " } else { "  " };
        let mut line = spread(
            &[
                (mark.to_owned(), plain(CHECK, POPUP_GROUND)),
                (pattern.site.clone(), ground()),
            ],
            &right,
            width.saturating_sub(2),
            Some((menu(Act::Generated(pattern.site.clone())), true)),
        );
        line.push(" ", ground());
        star(&mut line, favorite, menu(Act::FavoriteGenerated(pattern.site.clone())));
        let star_hint = if favorite { s.unfavorite } else { s.favorite };
        rows.push(Row {
            line,
            hint: (!pattern.ground).then(|| s.generator_excited_hint.to_owned()),
            stop_hints: vec![(1, star_hint.to_owned())],
            cursor: None,
        });
    }
}

/// The check mark's colour, the apps' tint.
const CHECK: Rgb = quickbar::ON;

/// A recent entry: its label (one stop, as wide as the row allows), its star and its remove button.
fn recent_row(label: &[(String, Style)], favorite: bool, acts: [BarAct; 3], s: &Strings, width: u16) -> Row {
    let [apply, toggle, remove] = acts;
    let mut line = spread(label, &[], width.saturating_sub(4), Some((apply, true)));
    line.push(" ", ground());
    star(&mut line, favorite, toggle);
    line.push(" ", ground());
    line.stop("×", secondary(), remove, true);
    let star_hint = if favorite { s.menu.unfavorite } else { s.menu.favorite };
    Row {
        line,
        stop_hints: vec![(1, star_hint.to_owned()), (2, s.menu.remove.to_owned())],
        ..Row::default()
    }
}

fn recent_siteswaps(rows: &mut Vec<Row>, v: &View, width: u16) {
    if v.recent_siteswaps.is_empty() {
        return;
    }
    rows.push(blank());
    rows.push(heading(v.s.menu.recent));
    for (i, item) in v.recent_siteswaps.iter().enumerate() {
        let label = [
            (item.site.clone(), ground()),
            (format!("  {}", item.style), secondary()),
        ];
        let acts = [
            menu(Act::RecentSiteswap(i)),
            menu(Act::FavoriteSiteswap(i)),
            menu(Act::RemoveSiteswap(i)),
        ];
        rows.push(recent_row(&label, item.favorite, acts, v.s, width));
    }
}

fn recent_patterns(rows: &mut Vec<Row>, v: &View, width: u16) {
    if v.recent_patterns.is_empty() {
        return;
    }
    rows.push(blank());
    rows.push(heading(v.s.menu.recent));
    for (i, (item, category)) in v.recent_patterns.iter().enumerate() {
        let acts = [
            menu(Act::RecentPattern(i)),
            menu(Act::FavoritePattern(i)),
            menu(Act::RemovePattern(i)),
        ];
        rows.push(recent_row(&[(item.title(), ground())], item.favorite, acts, v.s, width));
        // The category under the name takes clicks too.
        let room = usize::from(width.saturating_sub(4));
        let category = crate::app::shorten(category, room);
        let pad = room.saturating_sub(width_of(&category).into());
        let mut line = Line::default();
        line.mouse_stop(
            format!("{category}{}", " ".repeat(pad)),
            secondary(),
            menu(Act::RecentPattern(i)),
        );
        rows.push(Row::of(line));
    }
}

/// How many search results show (`PatternSection.maxSearchResults`).
pub const MAX_RESULTS: usize = 50;

fn pattern_rows(rows: &mut Vec<Row>, m: &Menu, v: &View, width: u16) {
    let s = &v.s.menu;
    let active = m.active == Some(Field::Search);
    rows.extend(field_rows(
        &m.search.text,
        s.search_placeholder,
        Field::Search,
        None,
        active,
        width,
    ));
    if m.search.text.trim().is_empty() {
        category_rows(rows, m, v, width);
        return;
    }
    if v.found.is_empty() {
        let mut line = Line::default();
        line.push(s.search_no_results, secondary());
        rows.push(Row::of(line));
    }
    let current = v.current_pattern.map(|p| p.id.as_str());
    for pattern in v.found.iter().take(MAX_RESULTS) {
        let act = menu(Act::Found(pattern.id.clone()));
        let check = if current == Some(pattern.id.as_str()) {
            "✓"
        } else {
            ""
        };
        let line = spread(
            &[(pattern.name.clone(), ground())],
            &[(check.to_owned(), plain(CHECK, POPUP_GROUND))],
            width,
            Some((act.clone(), true)),
        );
        rows.push(Row::of(line));
        let mut extra = Vec::new();
        if let Some(site) = pattern.shown_site() {
            extra.push(site.to_owned());
        }
        if let Some(home) = pattern.categories.first().and_then(|id| v.library.category(id)) {
            extra.push(home.label.clone());
        }
        for text in extra {
            let mut line = Line::default();
            let text = crate::app::shorten(&text, usize::from(width));
            let pad = usize::from(width.saturating_sub(width_of(&text)));
            line.mouse_stop(format!("{text}{}", " ".repeat(pad)), secondary(), act.clone());
            rows.push(Row::of(line));
        }
    }
    if v.found.len() > MAX_RESULTS {
        let text = Strings::fill(
            s.search_truncated,
            &[&MAX_RESULTS.to_string(), &v.found.len().to_string()],
        );
        rows.extend(paragraph(&text, width, secondary()));
    }
}

/// The category the picker shows: the one picked, else the one the pattern juggled is browsed in.
pub fn shown_category(m: &Menu, v: &View) -> Option<String> {
    let id = m.category.clone().or_else(|| v.current_category.clone())?;
    v.library.category(&id).map(|c| c.id.clone())
}

fn category_rows(rows: &mut Vec<Row>, m: &Menu, v: &View, width: u16) {
    let s = &v.s.menu;
    let category = shown_category(m, v);
    let name = category
        .as_deref()
        .and_then(|id| v.library.category(id))
        .map_or(s.select_category.to_owned(), |c| c.name.clone());
    rows.push(stepped_picker(
        ("‹‹", Command::PreviousCategory, true),
        (s.category, &name, menu(Act::Pick(Pick::Category))),
        ("››", Command::NextCategory, true),
        v.s,
        width,
    ));
    let Some(id) = category else {
        let mut line = Line::default();
        line.push(s.no_category, secondary());
        rows.push(Row::of(line));
        return;
    };
    let patterns = v.library.patterns_in(&id);
    let current = v.current_pattern.map(|p| p.id.as_str());
    let name = patterns
        .iter()
        .find(|p| Some(p.id.as_str()) == current)
        .map_or(s.select_pattern.to_owned(), |p| p.name.clone());
    let can_step = v.st.can_step_pattern;
    rows.push(stepped_picker(
        ("‹", Command::PreviousPattern, can_step),
        (s.pattern, &name, menu(Act::Pick(Pick::Pattern))),
        ("›", Command::NextPattern, can_step),
        v.s,
        width,
    ));
}

/// A drop-down with step buttons either side, their names as their hints.
fn stepped_picker(
    back: (&str, Command, bool),
    middle: (&str, &str, BarAct),
    on: (&str, Command, bool),
    s: &Strings,
    width: u16,
) -> Row {
    let hints = vec![(0, back.1.title(s).to_owned()), (2, on.1.title(s).to_owned())];
    let mut line = Line::default();
    let button = |line: &mut Line, (text, command, enabled): (&str, Command, bool)| {
        line.stop(
            format!(" {text} "),
            button_style(false, enabled),
            BarAct::Run(command),
            enabled,
        );
    };
    button(&mut line, back);
    line.push(" ", ground());
    let mut end = Line::default();
    end.push(" ", ground());
    button(&mut end, on);
    let (label, value, act) = middle;
    let room = width.saturating_sub(line.width + end.width);
    line.append(picker_row(label, value, act, true, room));
    line.append(end);
    Row {
        line,
        stop_hints: hints,
        ..Row::default()
    }
}

/// A setting with a few values as a drop-down row.
fn setting_picker(v: &View, key: &'static str, hint: Option<&str>, width: u16) -> Row {
    let value = v.st.state.get(key).cloned().unwrap_or(Value::Null);
    let text = value.as_str().unwrap_or("");
    let shown = v.s.value(key, text).unwrap_or(text);
    Row::hinted(
        picker_row(
            v.s.setting(key),
            shown,
            menu(Act::Pick(Pick::Setting(key))),
            true,
            width,
        ),
        hint,
    )
}

fn setting_toggle(v: &View, key: &'static str, label: &str, hint: Option<&str>, width: u16) -> Row {
    let line = toggle_row(
        label,
        None,
        v.flag(key),
        menu(Act::Toggle(Toggle::Setting(key))),
        true,
        width,
    );
    Row::hinted(line, hint)
}

/// The renderer and, while retro draws, its options (the terminal's own).
fn look_rows(rows: &mut Vec<Row>, v: &View, width: u16) {
    let s = v.s;
    let (renderer, switchable) = &v.renderer;
    rows.push(Row::of(picker_row(
        s.menu.renderer,
        renderer,
        menu(Act::Pick(Pick::Renderer)),
        *switchable,
        width,
    )));
    let Some(o) = v.retro else {
        return;
    };
    let screen = crate::retro::Screen::ALL
        .iter()
        .position(|&x| x == o.screen)
        .map_or("", |i| s.retro_screens[i]);
    rows.push(Row::of(picker_row(
        s.retro_screen,
        screen,
        menu(Act::Pick(Pick::RetroScreen)),
        true,
        width,
    )));
    rows.push(Row::of(toggle_row(
        s.retro_dither,
        None,
        o.dither,
        menu(Act::Toggle(Toggle::RetroDither)),
        true,
        width,
    )));
    rows.push(Row::of(picker_row(
        s.retro_style,
        s.retro_styles[usize::from(o.color)],
        menu(Act::Pick(Pick::RetroStyle)),
        true,
        width,
    )));
}

/// The Settings tab: the terminal's look first, then the Mac's order.
fn settings_rows(rows: &mut Vec<Row>, v: &View, width: u16) {
    let s = v.s;
    let m = &s.menu;
    look_rows(rows, v, width);
    rows.push(mode_row(v, width));
    rows.push(setting_picker(v, "fixedEngine", None, width));
    rows.push(setting_picker(v, "camera", None, width));
    if v.juggler_count > 1 {
        rows.push(setting_picker(v, "follow", None, width));
    }
    rows.push(setting_toggle(
        v,
        "showSiteswap",
        s.setting("showSiteswap"),
        None,
        width,
    ));
    let line = toggle_row(
        m.show_path,
        None,
        v.path_bar,
        menu(Act::Toggle(Toggle::PathBar)),
        true,
        width,
    );
    rows.push(Row::of(line));
    rows.push(setting_picker(v, "diagram", None, width));
    if !v.text("diagram").is_empty() {
        rows.push(setting_picker(v, "diagramColoring", None, width));
        rows.push(setting_picker(v, "diagramSide", None, width));
    }
    rows.push(setting_picker(v, "body", Some(m.body_auto_hint), width));
    rows.push(setting_toggle(v, "hands", s.setting("hands"), None, width));
    let stage = v.text("stage");
    let stage_hint = m.stage_hints.iter().find(|(k, _)| *k == stage).map(|(_, h)| *h);
    rows.push(setting_picker(v, "stage", stage_hint, width));
    let trails_hint = if v.text("trails") == "full" {
        m.trails_full_hint
    } else {
        m.trails_air_hint
    };
    rows.push(setting_picker(v, "trails", Some(trails_hint), width));
    rows.push(setting_picker(v, "floor", Some(m.scene_auto_hint), width));
    rows.push(setting_picker(v, "shadows", Some(m.shadows_auto_hint), width));
    let coloring_hint = if v.text("objectColoring") == "thrower" {
        m.object_color_thrower_hint
    } else {
        m.object_color_throw_hint
    };
    rows.push(setting_picker(v, "objectColoring", Some(coloring_hint), width));
    if v.juggler_count > 1 {
        rows.push(setting_toggle(
            v,
            "colorJugglers",
            s.setting("colorJugglers"),
            None,
            width,
        ));
    }
    if v.is_feed && !v.feed_widths.is_empty() {
        let at = v.number("feedWidth");
        let title = v.feed_widths.get(at as usize).cloned().unwrap_or_default();
        let range = (0.0, (v.feed_widths.len() - 1) as f64, 1.0);
        let lines = slider_rows(s.setting("feedWidth"), &title, at, range, Slider::FeedWidth, width);
        rows.extend(lines.into_iter().map(Row::of));
    }
    let (min, max) = v.speed_range;
    let lines = slider_rows(
        s.setting("speed"),
        &quickbar::speed_label(v.st.speed),
        v.st.speed,
        (min, max, SPEED_STEP),
        Slider::Speed,
        width,
    );
    rows.extend(lines.into_iter().map(Row::of));
    let interval = v.number("randomizeInterval");
    let lines = slider_rows(
        s.setting("randomizeInterval"),
        &format!("{interval} s"),
        interval,
        v.interval_range,
        Slider::Interval,
        width,
    );
    rows.extend(
        lines
            .into_iter()
            .map(|l| Row::hinted(l, Some(m.randomize_interval_hint))),
    );
    objects_rows(rows, v, width);
    rows.push(blank());
    rows.push(heading(m.experimental));
    rows.push(setting_toggle(
        v,
        "smooth",
        s.setting("smooth"),
        Some(m.smooth_hint),
        width,
    ));
}

/// The Settings slider's step and range for the speed, as multiples of the base speed (`SpeedMultiple`).
pub const SPEED_STEP: f64 = 0.05;
pub const SPEED_SLIDER: (f64, f64) = (0.05, 3.3);

/// Who made JuggleMaster and its patterns, kept in step with the Mac's `Credits` and the web's About tab.
pub const AUTHORS: [&str; 4] = [
    "Per Johan Groland",
    "Ken Matsuoka",
    "Brian Apps",
    "Gary Briggs (Chunky Kibbles)",
];

pub const CONTRIBUTORS: [&str; 10] = [
    "Barton Chittenden",
    "Aidan Burns",
    "Jorgen Cederlof",
    "Paul Norton",
    "Tim Gradwell",
    "Tom Davie (Scotch Tom)",
    "Simon Elliston Ball",
    "Arkanes",
    "Greg Gilbert",
    "catstar",
];

const JM_PATTERN_AUTHORS: [&str; 9] = [
    "Isaac Orr",
    "Barton Chittenden (JMPatt)",
    "JAG",
    "Toshiyuki Mori",
    "Paul Norton",
    "Chunky Kibbles",
    "Tim Andrews",
    "Ryuhan",
    "Tom Davie",
];

const JS_PATTERN_AUTHORS: [&str; 12] = [
    "Isaac Orr",
    "Greg Kennedy",
    "Brian Apps",
    "Matt Macauley",
    "Matt Shacklady",
    "Bendy Dan",
    "Bruce Tiemann",
    "Guy Tavori",
    "Steve Nagosky",
    "JAG",
    "Henrik Nilsson",
    "Duncan Hoyle",
];

const PASSING_SOURCES: [&str; 5] = [
    "Madison Area Jugglers' Pattern Book (Michael Newton and the Madison Area Jugglers; madjugglers.com/majpatternbook; CC BY 3.0, creativecommons.org/licenses/by/3.0)",
    "Modern Club Passing (Christian Kästner; modernpassing.com; CC BY 4.0, creativecommons.org/licenses/by/4.0)",
    "Juggling Lab's pattern lists (Jack Boyce and the Juggling Lab contributors)",
    "Juggloid",
    "Passing Patterns Compendium (Mark Weston)",
];

/// The pattern lines of the credits.
pub fn pattern_lines(s: &Strings) -> Vec<String> {
    let m = &s.menu;
    vec![
        format!("{} {}.", m.jm_library, JM_PATTERN_AUTHORS.join(", ")),
        format!("{} {}.", m.js_library, JS_PATTERN_AUTHORS.join(", ")),
        format!("{} Per Johan Groland.", m.passing_patterns),
        format!(
            "{} {}. {}",
            m.passing_sources,
            PASSING_SOURCES.join("; "),
            m.passing_sources_note
        ),
    ]
}

pub fn copyrights(s: &Strings) -> Vec<String> {
    let m = &s.menu;
    vec![
        "JuggleMaster 1.60 © 1995–1996 Ken Matsuoka".into(),
        "JuggleSaver, Juggler3D © 2005–2008 Brian Apps".into(),
        "jmlib © 2000–2008, 2025–2026 Per Johan Groland, © 2003 Gary Briggs".into(),
        "JMDlx © 2002–2008 Per Johan Groland, © 2003–2004 Gary Briggs".into(),
        format!("{} © 2025–2026 Per Johan Groland", m.copyright_apps),
        format!("{} © 1999 Isaac Orr", m.copyright_patterns),
        "gltrackball © 2002, 2005 Jamie Zawinski; trackball © 1993, 1994 Silicon Graphics, Inc.".into(),
    ]
}

/// The project's page, which the Details sheet names.
pub const PROJECT_URL: &str = "https://github.com/perjg/jugglemaster";
pub const WEB_URL: &str = "https://jugglemaster.net";

/// The Details sheet's text: the project page, the engines' history and the major enhancements; None for a
/// heading.
pub fn details_lines(s: &Strings, width: u16) -> Vec<(bool, String)> {
    let m = &s.menu;
    let mut lines = Vec::new();
    let mut add = |text: &str, heading: bool| {
        if !lines.is_empty() {
            lines.push((false, String::new()));
        }
        lines.extend(wrap_text(text, width).into_iter().map(|t| (heading, t)));
    };
    add(&format!("{}: {PROJECT_URL}", m.project_page), false);
    add(&format!("{}: {WEB_URL}", m.web_version), false);
    for p in m.history {
        add(p, false);
    }
    add(m.enhancements_title, true);
    for e in m.enhancements {
        lines.extend(wrap_text(&format!("• {e}"), width).into_iter().map(|t| (false, t)));
    }
    lines
}

fn about_rows(rows: &mut Vec<Row>, m: &Menu, v: &View, width: u16) {
    let s = &v.s.menu;
    rows.extend(paragraph(s.tagline, width, ground()));
    let mut line = Line::default();
    line.stop(
        format!(" ⓘ {} ", s.details),
        button_style(false, true),
        menu(Act::Details),
        true,
    );
    rows.push(Row::of(line));
    rows.push(blank());
    rows.push(heading(s.authors));
    for (name, role) in AUTHORS.iter().zip(s.roles) {
        rows.extend(paragraph(name, width, ground()));
        rows.extend(paragraph(role, width, secondary()));
    }
    rows.push(blank());
    rows.push(heading(s.contributors));
    rows.extend(paragraph(&format!("{}:", s.contributors_note), width, secondary()));
    rows.extend(paragraph(&CONTRIBUTORS.join(", "), width, ground()));
    rows.push(blank());
    rows.push(heading(s.patterns));
    for (i, text) in pattern_lines(v.s).iter().enumerate() {
        if i > 0 {
            rows.push(blank());
        }
        rows.extend(paragraph(text, width, ground()));
    }
    rows.push(blank());
    rows.push(heading(s.copyright));
    for text in copyrights(v.s) {
        rows.extend(paragraph(&text, width, ground()));
    }
    rows.extend(paragraph(s.license, width, secondary()));
    rows.push(blank());
    rows.push(heading(s.library_files));
    rows.extend(paragraph(&format!("{}:", s.library_files_note), width, secondary()));
    let mut line = Line::default();
    line.push(s.save_in, ground());
    rows.push(Row::of(line));
    let active = m.active == Some(Field::Folder);
    rows.extend(field_rows(&m.folder.text, ".", Field::Folder, None, active, width));
    for (export, title) in [
        (Export::Jm, s.export_jm),
        (Export::Js, s.export_js),
        (Export::OriginalJm, s.original_jm),
        (Export::OriginalJs, s.original_js),
    ] {
        let mut line = Line::default();
        let text = crate::app::shorten(&format!(" ↓ {title} "), usize::from(width));
        line.stop(text, button_style(false, true), menu(Act::Export(export)), true);
        rows.push(Row::hinted(line, Some(export.file_name())));
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::strings::{EN, NB};

    #[test]
    fn settings_start_with_the_look() {
        let state = crate::core::schema().defaults.clone();
        let st = Status {
            state: &state,
            speed: 1.0,
            paused: false,
            randomizing: false,
            can_randomize: true,
            can_step_pattern: true,
            three_d: true,
            juggle_saver: false,
            can_switch_engine: true,
            jugglers: 1,
            object_kinds: vec![crate::ffi::JM_OBJECT_BALL],
            fish: false,
            shown_kind: crate::ffi::JM_OBJECT_BALL,
            styled_kinds: vec![crate::ffi::JM_OBJECT_BALL],
            camera: Some(1),
            can_zoom_in: true,
            can_zoom_out: true,
            looks: Vec::new(),
            look: "retro",
            retro: None,
        };
        let generator = Generator::new(None);
        let generated = GeneratorResult::default();
        let view = |retro| View {
            st: &st,
            s: &EN,
            library: Catalog::leak_embedded().unwrap(),
            validation: None,
            style: "Normal".into(),
            as_written: false,
            current_pattern: None,
            current_category: None,
            found: &[],
            generator: &generator,
            generated: &generated,
            generator_open: false,
            path_bar: true,
            playing_generated: None,
            recent_siteswaps: &[],
            recent_patterns: &[],
            juggler_count: 1,
            is_feed: false,
            feed_widths: &[],
            speed_range: SPEED_SLIDER,
            interval_range: (10.0, 60.0, 5.0),
            renderer: ("retro (aajm)".into(), true),
            retro,
        };
        let text = |rows: &[Row], i: usize| -> String { rows[i].line.spans.iter().map(|(t, _)| t.as_str()).collect() };
        let mut rows = Vec::new();
        settings_rows(&mut rows, &view(None), 50);
        assert!(text(&rows, 0).starts_with("Renderer") && text(&rows, 0).contains("retro (aajm) ▾"));
        assert!(text(&rows, 1).starts_with("Mode"), "{}", text(&rows, 1));
        let renderers = (0..rows.len()).filter(|&i| text(&rows, i).starts_with("Renderer"));
        assert_eq!(renderers.count(), 1, "not again at the end");
        let camera = (0..rows.len())
            .position(|i| text(&rows, i).starts_with("Camera motion"))
            .unwrap();
        assert!(
            text(&rows, camera - 1).starts_with("Juggling Engine"),
            "where auto-rotate was"
        );
        assert!(text(&rows, camera).contains("Still ▾"), "{}", text(&rows, camera));
        assert!(!(0..rows.len()).any(|i| text(&rows, i).starts_with("Auto-rotate")));
        assert!(!(0..rows.len()).any(|i| text(&rows, i).starts_with("Follow")), "a solo");
        rows.clear();
        let two = View {
            juggler_count: 2,
            ..view(None)
        };
        settings_rows(&mut rows, &two, 50);
        assert!(text(&rows, camera + 1).starts_with("Follow"));
        assert_eq!(
            rows[camera + 1].line.stops[0].act,
            BarAct::Menu(Act::Pick(Pick::Setting("follow")))
        );
        let options = crate::retro::Options {
            screen: crate::retro::Screen::Amber,
            dither: true,
            color: false,
        };
        rows.clear();
        settings_rows(&mut rows, &view(Some(options)), 50);
        assert!(text(&rows, 1).starts_with("Screen") && text(&rows, 1).contains("Amber phosphor ▾"));
        assert!(text(&rows, 2).starts_with("Dithering") && text(&rows, 2).ends_with("[x]"));
        assert!(text(&rows, 3).starts_with("Style") && text(&rows, 3).contains("Monochrome (aajm) ▾"));
        assert!(text(&rows, 4).starts_with("Mode"));
        assert_eq!(
            rows[2].line.stops[0].act,
            BarAct::Menu(Act::Toggle(Toggle::RetroDither))
        );
    }

    #[test]
    fn tabs_go_round() {
        assert_eq!(Tab::Siteswap.step(1), Tab::Pattern);
        assert_eq!(Tab::Siteswap.step(-1), Tab::About);
        assert_eq!(Tab::About.step(1), Tab::Siteswap);
    }

    #[test]
    fn a_tab_shown_puts_the_keyboard_on_the_tab_row() {
        let key = |code| KeyEvent::new(code, KeyModifiers::NONE);
        let rows = |tab| {
            let mut rows = vec![tab_row(tab, &EN, 40)];
            rows.extend(field_rows("", "", Field::Siteswap, None, false, 40));
            rows
        };
        let mut m = Menu::new(Tab::Siteswap, ".".into());
        m.show_tab(Tab::Settings);
        m.settle(&rows(Tab::Settings));
        assert_eq!(m.focus, Some((0, 2)), "on Settings in the tab row");
        assert_eq!(
            m.key(&key(KeyCode::Char('m')), &rows(Tab::Settings)),
            Outcome::Pass,
            "m is the app's"
        );
        assert_eq!(m.key(&key(KeyCode::Right), &rows(Tab::Settings)), Outcome::None);
        assert_eq!(m.tab, Tab::About);
        m.settle(&rows(Tab::About));
        assert_eq!(m.focus, Some((0, 3)));
        assert_eq!(m.key(&key(KeyCode::Left), &rows(Tab::About)), Outcome::None);
        assert_eq!(m.tab, Tab::Settings);

        // In a field, m is typed.
        m.focus_field(Field::Siteswap);
        m.settle(&rows(Tab::Siteswap));
        let typed = m.key(&key(KeyCode::Char('m')), &rows(Tab::Siteswap));
        assert_eq!(typed, Outcome::Typed(Field::Siteswap));
        assert_eq!(m.siteswap.text, "m");
    }

    #[test]
    fn the_bars_names_open_their_drop_down() {
        let picker = |pick| {
            let mut line = Line::default();
            line.stop(
                " ‹ ",
                button_style(false, true),
                BarAct::Run(Command::PreviousPattern),
                true,
            );
            line.append(picker_row("Pick", "value", menu(Act::Pick(pick)), true, 30));
            Row::of(line)
        };
        let both = vec![
            tab_row(Tab::Pattern, &EN, 40),
            picker(Pick::Category),
            picker(Pick::Pattern),
        ];
        let mut m = Menu::new(Tab::Siteswap, ".".into());
        m.picker = Some(Picker {
            pick: Pick::Style,
            choices: Vec::new(),
            at: 0,
            top: 0,
            row: 0,
            follow: true,
        });
        m.search.text = "mills".into();
        m.focus_picker(Pick::Pattern);
        assert_eq!(m.tab, Tab::Pattern);
        assert!(m.search.text.is_empty(), "the drop-downs show instead of the results");
        assert!(m.picker.is_none(), "an open drop-down closes");
        assert_eq!(m.settle(&both), Some(Pick::Pattern), "asks for the pattern drop-down");
        assert_eq!(m.focus, Some((2, 1)), "the keyboard on it");
        assert_eq!(m.settle(&both), None, "once");
        m.open_picker(
            Pick::Pattern,
            vec![Choice::new("Cascade", Value::from("3"), true)],
            None,
        );
        assert_eq!(m.picker.as_ref().map(|p| (p.pick, p.row)), Some((Pick::Pattern, 2)));

        m.focus_picker(Pick::Category);
        assert_eq!(m.settle(&both), Some(Pick::Category));
        assert_eq!(m.focus, Some((1, 1)));
        // With no category shown there is no pattern drop-down: the category one opens.
        let no_pattern = vec![tab_row(Tab::Pattern, &EN, 40), picker(Pick::Category)];
        m.focus_picker(Pick::Pattern);
        assert_eq!(m.settle(&no_pattern), Some(Pick::Category));
        assert_eq!(m.focus, Some((1, 1)));
    }

    #[test]
    fn text_wraps_at_spaces() {
        assert_eq!(wrap_text("a bb ccc dddd", 6), ["a bb", "ccc", "dddd"]);
        assert_eq!(wrap_text("abcdefgh", 3), ["abc", "def", "gh"]);
        assert!(wrap_text("", 5).is_empty());
    }

    #[test]
    fn fields_take_typing() {
        let mut input = Input::default();
        let key = |c| KeyEvent::new(KeyCode::Char(c), KeyModifiers::NONE);
        for c in "53 1".chars() {
            assert!(input.key(&key(c)));
        }
        assert_eq!(input.text, "53 1");
        input.key(&KeyEvent::new(KeyCode::Backspace, KeyModifiers::NONE));
        assert_eq!(input.text, "53 ");
        input.key(&KeyEvent::new(KeyCode::Char('w'), KeyModifiers::CONTROL));
        assert_eq!(input.text, "");
        assert!(!input.key(&KeyEvent::new(KeyCode::Up, KeyModifiers::NONE)));
    }

    #[test]
    fn the_details_and_credits_are_in_both_languages() {
        for s in [&EN, &NB] {
            let lines = details_lines(s, 60);
            assert!(lines.iter().any(|(_, t)| t.contains(PROJECT_URL)));
            assert!(lines.iter().any(|(h, _)| *h));
            assert_eq!(pattern_lines(s).len(), 4);
            assert_eq!(copyrights(s).len(), 7);
        }
    }
}
