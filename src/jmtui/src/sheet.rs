//! The sheets over the juggler, as the Mac app's `AppPanels` shows them: the pattern info (`PatternInfoView`), the
//! pattern sheet that Share opens (`PatternSheetView`: the sheet, its link and QR code, copy and print), the
//! shortcuts (`HelpView`) and About's Details. While one is up it takes the keys and the mouse.
//!
//! A terminal has no print dialog, so the pattern sheet's Print saves the sheet as text and its QR code as a PNG
//! in a folder typed in the sheet.

use std::io::Write;

use ratatui::buffer::Buffer;
use ratatui::crossterm::event::{KeyCode, KeyEvent, KeyModifiers};
use ratatui::layout::Rect;
use ratatui::style::{Modifier, Style};
use serde::Deserialize;
use serde_json::Value;

use crate::core;
use crate::diagram::{self, Coloring, Look, Mode, Side};
use crate::engine::{Engine, EngineType};
use crate::keys;
use crate::menu::{self, Input};
use crate::player::Player;
use crate::quickbar::{self, button_style, color, plain, width_of, Line, BUTTON, POPUP_GROUND, SECONDARY, WHITE};
use crate::stage::{blend, Rgb};
use crate::strings::{SheetStrings, Strings};

/// What a stop of a sheet does.
#[derive(Debug, Clone, PartialEq)]
pub enum Act {
    Close,
    /// Copies the link (OSC 52).
    Copy,
    /// Saves the sheet and its QR code in the folder typed.
    Save,
    /// Puts the keyboard in the folder's field.
    Folder,
}

fn act(act: Act) -> quickbar::Act {
    quickbar::Act::Sheet(act)
}

// The pattern info

/// One labelled value of the info.
#[derive(Debug, Clone, PartialEq)]
pub struct Item {
    pub label: &'static str,
    pub text: String,
    /// A site or style data, shown on a ground of its own.
    pub code: bool,
}

/// The details of the pattern being juggled (`PatternInfo`): its site as written and as juggled, and its style.
#[derive(Debug, Clone, PartialEq)]
pub struct Info {
    pub name: String,
    pub items: Vec<Item>,
}

const NORMAL: &str = "Normal";

/// What is being juggled, read when the info opens (`JugglerModel.patternInfo`); the shown and juggled sites only
/// where they differ from the site.
pub fn read_info(engine: &Engine, player: &Player, s: &Strings) -> Info {
    let t = &s.sheet;
    let state = &player.state;
    let text = |key: &str| state.get(key).and_then(Value::as_str).unwrap_or("").to_owned();
    let library = player.library();
    let pattern = player.current_pattern();
    let engine_type = engine.engine_type();
    let style = engine.style();
    // JuggleSaver places its own throws unless a style other than Normal is chosen.
    let rows = match library {
        Some(library) if style != NORMAL || engine_type == EngineType::JuggleMaster => library.core.style_rows(&style),
        _ => None,
    };
    let default = |key: &str| core::schema().defaults.get(key).and_then(Value::as_f64);
    let version = |v: &Option<Value>, key: &str| v.as_ref().and_then(|v| v.get(key)).and_then(Value::as_f64);
    let ratios = pattern.and_then(|p| match engine_type {
        EngineType::JuggleMaster => {
            p.jm.as_ref()?;
            Some((
                version(&p.jm, "hr").or(default("hr"))?,
                version(&p.jm, "dr").or(default("dr"))?,
            ))
        }
        EngineType::JuggleSaver => Some((version(&p.js, "hr")?, default("dr")?)),
    });

    let site = text("pattern");
    let shown = engine.shown_site(&site);
    let (juggled, _) = engine.site();
    let mut items = Vec::new();
    let mut item = |label, text: String, code| items.push(Item { label, text, code });
    let category = pattern
        .and(player.current_category())
        .and_then(|id| Some(library?.category(&id)?.label.clone()));
    if let Some(category) = category {
        item(t.info_category, category, false);
    }
    if let Some(p) = pattern.filter(|p| !p.credits.is_empty()) {
        item(t.info_credits, p.credits.join(", "), false);
    }
    let engine_name = match engine_type {
        EngineType::JuggleMaster => "JuggleMaster",
        EngineType::JuggleSaver => "JuggleSaver",
    };
    item(t.info_engine, engine_name.to_owned(), false);
    let objects = engine.object_count(&site);
    if objects > 0 {
        item(t.info_objects, objects.to_string(), false);
    }
    item(t.info_jugglers, engine.juggler_count().to_string(), false);
    if let Some((hr, dr)) = ratios {
        let number = |v| number(v, s.menu.decimal);
        item(t.info_ratios, format!("{} / {}", number(hr), number(dr)), false);
    }
    item(t.info_site, site.clone(), true);
    if shown != site {
        item(t.info_shown_site, shown.clone(), true);
    }
    if juggled != site && juggled != shown {
        item(t.info_juggled_site, juggled, true);
    }
    item(t.info_style, style.clone(), false);
    let style_rows: Vec<String> = rows
        .map(|rows| core::style_block(&style, &rows).into_iter().skip(1).collect())
        .unwrap_or_default();
    if !style_rows.is_empty() {
        item(t.info_style_data, style_rows.join("\n"), true);
    }
    let name = text("name");
    Info {
        name: if name.is_empty() { engine.pattern_name() } else { name },
        items,
    }
}

/// A ratio with up to three decimals, none when whole.
pub fn number(value: f64, decimal: &str) -> String {
    let text = format!("{value:.3}");
    let text = text.trim_end_matches('0').trim_end_matches('.');
    text.replace('.', decimal)
}

// The pattern sheet

/// A throw of the sheet (`PatternSheet.Throw`).
#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct Throw {
    /// Beats in the air: "4.5", "3", "4x".
    #[serde(rename = "v")]
    pub value: String,
    #[serde(rename = "p", deserialize_with = "flag")]
    pub pass: bool,
    /// The catcher's letter, with more than two jugglers.
    #[serde(default)]
    pub to: String,
    /// "X" to the partner's same hand, "||" to the other hand, "" for a self.
    #[serde(rename = "m", default)]
    pub mark: String,
    /// The passers' name: "zap", "single", "heff"; "" when it has none.
    #[serde(rename = "w", default)]
    pub word: String,
}

fn flag<'de, D: serde::Deserializer<'de>>(d: D) -> Result<bool, D::Error> {
    Ok(i64::deserialize(d)? != 0)
}

/// The throws a juggler makes at one moment: one hand, or two for a juggler whose hands throw together; several
/// throws from a hand are a multiplex, none a 0.
pub type Beat = Vec<Vec<Throw>>;

#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct SheetRow {
    /// Objects in the left and right hand before the first throw.
    pub start: [i64; 2],
    /// Hands that make the pattern's first throw: 1 right, 2 left, 3 both.
    pub first: i64,
    pub beats: Vec<Beat>,
}

/// The current pattern as a sheet to read and print (`jm_get_pattern_sheet`): each juggler's start, throws and
/// the passers' names for them.
#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct PatternSheet {
    pub jugglers: usize,
    pub objects: usize,
    pub period: usize,
    pub rows: Vec<SheetRow>,
}

/// The words in the order passers learn them, for the legend.
pub const WORDS: [&str; 9] = [
    "zip", "flip", "zap", "self", "single", "heff", "double", "trelf", "triple",
];

impl PatternSheet {
    /// None for the engine's "{}" (no pattern) or anything that does not read.
    pub fn of(json: &str) -> Option<Self> {
        serde_json::from_str::<Self>(json).ok().filter(|s| !s.rows.is_empty())
    }

    fn throws(&self) -> impl Iterator<Item = &Throw> {
        self.rows.iter().flat_map(|r| r.beats.iter().flatten().flatten())
    }

    /// The words the sheet uses, in legend order.
    pub fn used_words(&self) -> Vec<&'static str> {
        WORDS
            .into_iter()
            .filter(|w| self.throws().any(|t| t.word == *w))
            .collect()
    }

    /// The pass marks the sheet uses, "X" before "||".
    pub fn used_marks(&self) -> Vec<&'static str> {
        ["X", "||"]
            .into_iter()
            .filter(|m| self.throws().any(|t| t.mark == *m))
            .collect()
    }
}

pub fn letter(juggler: usize) -> char {
    char::from(b'A' + (juggler % 26) as u8)
}

/// A beat's throws as one piece of text, each from `part`: "3", "[3/3p]", "(4,2x)", and "0" for none.
pub fn beat_text(beat: &Beat, part: impl Fn(&Throw) -> String) -> String {
    let hand = |list: &Vec<Throw>| match list.len() {
        0 => "0".to_owned(),
        1 => part(&list[0]),
        _ => format!("[{}]", list.iter().map(&part).collect::<Vec<_>>().join("/")),
    };
    match beat.len() {
        1 => hand(&beat[0]),
        _ => format!("({})", beat.iter().map(hand).collect::<Vec<_>>().join(",")),
    }
}

/// A beat's throws in pieces, those the Mac lowers (the catcher and the pass mark) marked: "4.5p" then "X".
pub fn beat_pieces(beat: &Beat) -> Vec<(String, bool)> {
    let throw = |t: &Throw, out: &mut Vec<(String, bool)>| {
        out.push((format!("{}{}", t.value, if t.pass { "p" } else { "" }), false));
        if !t.to.is_empty() || !t.mark.is_empty() {
            out.push((format!("{}{}", t.to, t.mark), true));
        }
    };
    let hand = |list: &Vec<Throw>, out: &mut Vec<(String, bool)>| match list.len() {
        0 => out.push(("0".into(), false)),
        1 => throw(&list[0], out),
        _ => {
            out.push(("[".into(), false));
            for (i, t) in list.iter().enumerate() {
                if i > 0 {
                    out.push(("/".into(), false));
                }
                throw(t, out);
            }
            out.push(("]".into(), false));
        }
    };
    let mut out = Vec::new();
    if beat.len() == 1 {
        hand(&beat[0], &mut out);
    } else {
        out.push(("(".into(), false));
        for (i, h) in beat.iter().enumerate() {
            if i > 0 {
                out.push((",".into(), false));
            }
            hand(h, &mut out);
        }
        out.push((")".into(), false));
    }
    out
}

/// What the pattern sheet shows, read from the engine when it opens (`PatternSheetSource`).
#[derive(Debug, Clone)]
pub struct Share {
    pub name: String,
    pub site: String,
    pub url: String,
    pub sheet: PatternSheet,
    /// The engine's diagram JSON and its period.
    pub diagram: String,
    pub period: f64,
    /// Per juggler, the colour its body is drawn in (None when the jugglers are not coloured).
    pub juggler_colors: Vec<Option<u32>>,
    pub qr: Option<Qr>,
}

/// The pattern sheet for what is juggled; None when the engine has no sheet or no diagram for it.
pub fn read_share(engine: &Engine, player: &Player) -> Option<Share> {
    let sheet = PatternSheet::of(&engine.pattern_sheet())?;
    let diagram = engine.diagram();
    let period = serde_json::from_str::<Value>(&diagram)
        .ok()?
        .get("period")
        .and_then(Value::as_f64)
        .filter(|p| *p > 0.0)?;
    let url = player.share_link(engine);
    Some(Share {
        name: engine.pattern_name(),
        site: engine.site().0,
        qr: Qr::new(&url),
        url,
        juggler_colors: (0..sheet.jugglers).map(|j| engine.juggler_color(j)).collect(),
        sheet,
        diagram,
        period,
    })
}

/// Who throws first: "A starts with the right hand", or for one juggler "Start with the right hand".
pub fn start_text(sheet: &PatternSheet, t: &SheetStrings) -> String {
    let hands = |first: i64| match first {
        3 => t.both_hands,
        2 => t.left_hand,
        _ => t.right_hand,
    };
    if sheet.jugglers <= 1 {
        return Strings::fill(t.start_solo, &[hands(sheet.rows[0].first)]);
    }
    let mut groups: Vec<(i64, Vec<String>)> = Vec::new();
    for (j, row) in sheet.rows.iter().enumerate().filter(|(_, r)| r.first != 0) {
        match groups.iter_mut().find(|(first, _)| *first == row.first) {
            Some((_, who)) => who.push(letter(j).to_string()),
            None => groups.push((row.first, vec![letter(j).to_string()])),
        }
    }
    groups
        .iter()
        .map(|(first, who)| {
            let (last, rest) = who.split_last().expect("a group has a juggler");
            if rest.is_empty() {
                Strings::fill(t.starts_one, &[last, hands(*first)])
            } else {
                let names = Strings::fill(t.and, &[&rest.join(", "), last]);
                Strings::fill(t.starts_many, &[&names, hands(*first)])
            }
        })
        .collect::<Vec<_>>()
        .join(". ")
}

/// "3 objects · 2 jugglers · period 4"
pub fn facts(sheet: &PatternSheet, t: &SheetStrings) -> String {
    let mut parts = vec![if sheet.objects == 1 {
        t.objects_one.to_owned()
    } else {
        Strings::fill(t.objects, &[&sheet.objects.to_string()])
    }];
    if sheet.jugglers > 1 {
        parts.push(Strings::fill(t.jugglers, &[&sheet.jugglers.to_string()]));
    }
    parts.push(Strings::fill(t.period, &[&sheet.period.to_string()]));
    parts.join(" · ")
}

// The QR code

/// A QR code's modules, dark or light, with error correction M as on the Mac (`ShareQRCode`).
#[derive(Debug, Clone, PartialEq)]
pub struct Qr {
    pub size: usize,
    dark: Vec<bool>,
}

/// Light modules round the code on screen, so that it scans on any terminal ground.
pub const QUIET: usize = 2;
/// The quiet zone of the saved image: the standard's four modules.
const PNG_QUIET: usize = 4;
/// Pixels per module in the saved image.
const PNG_SCALE: usize = 8;
const BLACK: Rgb = (0, 0, 0);

impl Qr {
    pub fn new(text: &str) -> Option<Self> {
        let code = qrcode::QrCode::with_error_correction_level(text.as_bytes(), qrcode::EcLevel::M).ok()?;
        let dark = code.to_colors().into_iter().map(|c| c == qrcode::Color::Dark).collect();
        Some(Self {
            size: code.width(),
            dark,
        })
    }

    /// Whether the module at (x, y) is dark; outside the code it is light.
    pub fn dark(&self, x: isize, y: isize) -> bool {
        let n = self.size as isize;
        (0..n).contains(&x) && (0..n).contains(&y) && self.dark[(y * n + x) as usize]
    }

    /// The code in half-blocks, black on white whatever the terminal's colours, with a quiet zone round it: a
    /// cell a module across and two down.
    pub fn lines(&self) -> Vec<Line> {
        let side = self.size + 2 * QUIET;
        let shade = |dark| color(if dark { BLACK } else { WHITE });
        (0..side.div_ceil(2))
            .map(|row| {
                let mut line = Line::default();
                for col in 0..side {
                    let x = col as isize - QUIET as isize;
                    let y = (row * 2) as isize - QUIET as isize;
                    let style = Style::new().fg(shade(self.dark(x, y))).bg(shade(self.dark(x, y + 1)));
                    line.push("▀", style);
                }
                line
            })
            .collect()
    }

    /// The code as an 8-bit greyscale PNG, black on white.
    pub fn png(&self) -> Result<Vec<u8>, png::EncodingError> {
        let side = (self.size + 2 * PNG_QUIET) * PNG_SCALE;
        let pixels: Vec<u8> = (0..side * side)
            .map(|i| {
                let x = (i % side / PNG_SCALE) as isize - PNG_QUIET as isize;
                let y = (i / side / PNG_SCALE) as isize - PNG_QUIET as isize;
                if self.dark(x, y) {
                    0
                } else {
                    255
                }
            })
            .collect();
        let mut out = Vec::new();
        let mut encoder = png::Encoder::new(&mut out, side as u32, side as u32);
        encoder.set_color(png::ColorType::Grayscale);
        encoder.set_depth(png::BitDepth::Eight);
        let mut writer = encoder.write_header()?;
        writer.write_image_data(&pixels)?;
        writer.finish()?;
        Ok(out)
    }
}

// Laying the sheets out

fn ground() -> Style {
    plain(WHITE, POPUP_GROUND)
}

fn secondary() -> Style {
    plain(SECONDARY, POPUP_GROUND)
}

/// The fill behind sites and style data (the Mac's quaternary).
fn code_ground() -> Rgb {
    blend(WHITE, POPUP_GROUND, 0.1)
}

fn text_line(text: impl Into<String>, style: Style) -> Line {
    let mut line = Line::default();
    line.push(text, style);
    line
}

/// The end of `text` that fits in `width` cells, so what is typed stays in view.
pub fn tail_cells(text: &str, width: u16) -> String {
    let mut out: Vec<char> = Vec::new();
    let mut used = 0;
    for c in text.chars().rev() {
        let w = width_of(c.encode_utf8(&mut [0; 4]));
        if used + w > width {
            break;
        }
        used += w;
        out.push(c);
    }
    out.into_iter().rev().collect()
}

/// `text` cut into lines of at most `width` cells anywhere, at its own line breaks too (a site or style data).
pub fn chop(text: &str, width: u16) -> Vec<String> {
    let width = width.max(1);
    let mut out = Vec::new();
    for part in text.split('\n') {
        let mut line = String::new();
        for c in part.chars() {
            let c = if c.is_control() { ' ' } else { c };
            if width_of(&line) + width_of(c.encode_utf8(&mut [0; 4])) > width {
                out.push(std::mem::take(&mut line));
            }
            line.push(c);
        }
        out.push(line);
    }
    out
}

fn wrapped(text: &str, width: u16, style: Style) -> Vec<Line> {
    menu::wrap_text(text, width)
        .into_iter()
        .map(|t| text_line(t, style))
        .collect()
}

/// A site or style data on its ground, the width across.
fn code(text: &str, width: u16) -> Vec<Line> {
    let fill = plain(WHITE, code_ground());
    chop(text, width.saturating_sub(2))
        .into_iter()
        .map(|t| {
            let pad = usize::from(width.saturating_sub(2 + width_of(&t)));
            text_line(format!(" {t}{} ", " ".repeat(pad)), fill)
        })
        .collect()
}

/// The info's lines: its name, then each item's label over its value.
pub fn info_lines(info: &Info, width: u16) -> Vec<Line> {
    let mut lines = wrapped(&info.name, width, ground().add_modifier(Modifier::BOLD));
    for item in &info.items {
        lines.push(Line::default());
        lines.push(text_line(item.label, secondary()));
        if item.code {
            lines.extend(code(&item.text, width));
        } else {
            lines.extend(wrapped(&item.text, width, ground()));
        }
    }
    lines
}

/// Pieces of a cell laid along lines of `width`, `gap` cells apart, each kept whole where it fits.
fn flow(pieces: &[Vec<(String, Style)>], width: u16, gap: u16) -> Vec<Line> {
    let mut lines = vec![Line::default()];
    for piece in pieces {
        let w: u16 = piece.iter().map(|(t, _)| width_of(t)).sum();
        let line = lines.last_mut().expect("a line");
        if line.width > 0 && line.width + gap + w > width {
            lines.push(Line::default());
        }
        let line = lines.last_mut().expect("a line");
        if line.width > 0 {
            line.push(" ".repeat(usize::from(gap)), ground());
        }
        for (text, style) in piece {
            line.push(text.clone(), *style);
        }
    }
    lines
}

/// `line` padded with the ground to `width` cells.
fn pad_to(line: &mut Line, width: u16) {
    if line.width < width {
        line.push(" ".repeat(usize::from(width - line.width)), ground());
    }
}

/// The table of starts, throws and (passing) the passers' words, the throws and words wrapping as the web's do.
fn table(share: &Share, t: &SheetStrings, width: u16, print: bool) -> Vec<Line> {
    let sheet = &share.sheet;
    let passing = sheet.jugglers > 1;
    const GAP: u16 = 2;
    let low = secondary();
    let throws: Vec<Vec<Vec<(String, Style)>>> = sheet
        .rows
        .iter()
        .map(|row| {
            row.beats
                .iter()
                .map(|beat| {
                    beat_pieces(beat)
                        .into_iter()
                        .map(|(text, lowered)| (text, if lowered { low } else { ground() }))
                        .collect()
                })
                .collect()
        })
        .collect();
    let words: Vec<Vec<Vec<(String, Style)>>> = sheet
        .rows
        .iter()
        .map(|row| {
            row.beats
                .iter()
                .map(|beat| {
                    let text = beat_text(beat, |t| {
                        if t.word.is_empty() {
                            t.value.clone()
                        } else {
                            t.word.clone()
                        }
                    });
                    vec![(text, ground())]
                })
                .collect()
        })
        .collect();
    let widest = |cells: &[Vec<Vec<(String, Style)>>]| {
        cells
            .iter()
            .flatten()
            .map(|p| p.iter().map(|(t, _)| width_of(t)).sum::<u16>())
            .max()
            .unwrap_or(0)
    };
    let natural = |cells: &[Vec<Vec<(String, Style)>>]| {
        cells
            .iter()
            .map(|row| {
                let w: u16 = row.iter().flatten().map(|(t, _)| width_of(t)).sum();
                w + GAP * (row.len().saturating_sub(1) as u16)
            })
            .max()
            .unwrap_or(0)
    };
    let starts: Vec<String> = sheet
        .rows
        .iter()
        .map(|r| format!("{}|{}", r.start[0], r.start[1]))
        .collect();
    let start_width = starts
        .iter()
        .map(|s| width_of(s))
        .chain([width_of(t.start)])
        .max()
        .unwrap_or(0);
    let letter_width = if passing { 1 + GAP } else { 0 };
    let room = width.saturating_sub(letter_width + start_width + GAP);
    // Where the throws and words cannot stand side by side, the words go under the throws, in their column.
    let stacked = passing && widest(&throws) + GAP + widest(&words).max(width_of(t.words)) > room;
    let (throws_width, words_width) = if !passing || stacked {
        (room.max(widest(&throws)), room.max(widest(&words)))
    } else {
        let (tn, wn) = (
            natural(&throws).max(width_of(t.throws)),
            natural(&words).max(width_of(t.words)),
        );
        if tn + GAP + wn <= room {
            (tn, wn)
        } else {
            let share_of =
                |n: u16| (u32::from(room.saturating_sub(GAP)) * u32::from(n) / u32::from(tn + wn).max(1)) as u16;
            let tw = share_of(tn).max(widest(&throws)).max(width_of(t.throws));
            (tw, room.saturating_sub(tw + GAP).max(widest(&words)))
        }
    };

    let mut lines = Vec::new();
    let mut header = Line::default();
    if passing {
        header.push(" ".repeat(usize::from(letter_width)), secondary());
    }
    header.push(t.start, secondary());
    pad_to(&mut header, letter_width + start_width + GAP);
    header.push(t.throws, secondary());
    if stacked && width_of(t.throws) + 3 + width_of(t.words) <= room {
        header.push(format!(" / {}", t.words), secondary());
    }
    if passing && !stacked {
        pad_to(&mut header, letter_width + start_width + GAP + throws_width + GAP);
        header.push(t.words, secondary());
    }
    lines.push(header);
    for (j, start) in starts.iter().enumerate() {
        let throw_lines = flow(&throws[j], throws_width, GAP);
        let mut throw_lines = throw_lines;
        let word_lines = match (passing, stacked) {
            (false, _) => Vec::new(),
            (true, false) => flow(&words[j], words_width, GAP),
            (true, true) => {
                throw_lines.extend(flow(&words[j], words_width, GAP));
                Vec::new()
            }
        };
        for k in 0..throw_lines.len().max(word_lines.len()) {
            let mut line = Line::default();
            if passing {
                let color = share.juggler_colors.get(j).copied().flatten().filter(|_| !print);
                let style = plain(color.map_or(WHITE, rgb), POPUP_GROUND).add_modifier(Modifier::BOLD);
                line.push(if k == 0 { letter(j).to_string() } else { " ".into() }, style);
                pad_to(&mut line, letter_width);
            }
            if k == 0 {
                line.push(start.clone(), ground());
            }
            pad_to(&mut line, letter_width + start_width + GAP);
            if let Some(throws) = throw_lines.get(k) {
                line.append(throws.clone());
            }
            if let Some(words) = word_lines.get(k) {
                pad_to(&mut line, letter_width + start_width + GAP + throws_width + GAP);
                line.append(words.clone());
            }
            lines.push(line);
        }
    }
    lines
}

/// The pass marks and the passers' words the sheet uses, with what they mean.
fn legend(share: &Share, t: &SheetStrings, width: u16) -> Vec<Line> {
    let mut entries: Vec<(&str, &str)> = share
        .sheet
        .used_marks()
        .into_iter()
        .map(|m| (m, if m == "X" { t.crossing } else { t.straight }))
        .collect();
    if share.sheet.jugglers > 1 {
        for word in share.sheet.used_words() {
            let i = WORDS.iter().position(|w| *w == word).unwrap_or(0);
            entries.push((word, t.word_meanings[i]));
        }
    }
    let key_width = entries.iter().map(|(k, _)| width_of(k)).max().unwrap_or(0);
    let mut lines = Vec::new();
    for (key, meaning) in entries {
        for (i, text) in menu::wrap_text(meaning, width.saturating_sub(key_width + 2))
            .into_iter()
            .enumerate()
        {
            let mut line = Line::default();
            line.push(if i == 0 { key } else { "" }, secondary());
            pad_to(&mut line, key_width + 2);
            line.push(text, secondary());
            lines.push(line);
        }
    }
    lines
}

fn rgb(c: u32) -> Rgb {
    ((c >> 16) as u8, (c >> 8) as u8, c as u8)
}

/// The causal diagram from the pattern's first throw, still (`SheetCausalDiagram`).
fn sheet_diagram(share: &Share, width: u16) -> Vec<Line> {
    let rows = diagram::thickness(Mode::Causal, &share.diagram, Side::Bottom);
    if rows == 0 || width < 8 {
        return Vec::new();
    }
    // The rows' labels' columns (as `diagram::draw` keeps them) and one more, as the Mac's inset.
    let inset: u16 = if share.sheet.jugglers > 1 { 5 } else { 3 };
    let (w, h) = diagram::layout_size(width - inset, rows, Side::Bottom);
    // "now" placed so that time 0 is at the left edge, then moved past the rows' labels.
    let before = core::layout_timeline(share.period, w).before;
    let Some(mut layout) = core::layout_diagram(Mode::Causal.name(), &share.diagram, None, before, w, h) else {
        return Vec::new();
    };
    shift_x(&mut layout, f64::from(inset) * 2.0);
    let look = Look {
        coloring: Coloring::Plain,
        side: Side::Bottom,
        jugglers: share.sheet.jugglers,
        juggler_colors: share.juggler_colors.clone(),
        pause_at: None,
        still: true,
    };
    let grid = diagram::draw(Mode::Causal, &layout, usize::from(width), usize::from(rows), &look);
    // Without the blank rows above and below what is drawn.
    let drawn: Vec<usize> = (0..grid.rows).filter(|&r| !grid.line(r).trim().is_empty()).collect();
    let (Some(&first), Some(&last)) = (drawn.first(), drawn.last()) else {
        return Vec::new();
    };
    (first..=last)
        .map(|row| {
            let mut line = Line::default();
            for col in 0..grid.cols {
                let cell = grid.cell(col, row);
                let fg = match cell.fg {
                    ratatui::style::Color::Reset => color(WHITE),
                    other => other,
                };
                let mut style = Style::new().fg(fg).bg(color(POPUP_GROUND));
                if cell.bold {
                    style = style.add_modifier(Modifier::BOLD);
                }
                line.push(cell.ch.to_string(), style);
            }
            line
        })
        .collect()
}

/// Moves every point of a layout `dx` along its x.
fn shift_x(layout: &mut Value, dx: f64) {
    match layout {
        Value::Object(map) => {
            for (key, value) in map.iter_mut() {
                match (key.as_str(), value.as_f64()) {
                    ("x", Some(x)) => *value = (x + dx).into(),
                    _ => shift_x(value, dx),
                }
            }
        }
        Value::Array(items) => items.iter_mut().for_each(|v| shift_x(v, dx)),
        _ => {}
    }
}

/// The sheet's own lines (`PatternSheetContent`): name, site, facts, who starts, the table, the legend and the
/// diagram; for print, black and white with the link at the end.
pub fn sheet_lines(share: &Share, t: &SheetStrings, width: u16, print: bool) -> Vec<Line> {
    let mut lines = wrapped(&share.name, width, ground().add_modifier(Modifier::BOLD));
    if share.site != share.name {
        lines.extend(chop(&share.site, width).into_iter().map(|l| text_line(l, ground())));
    }
    lines.extend(wrapped(&facts(&share.sheet, t), width, secondary()));
    lines.extend(wrapped(&start_text(&share.sheet, t), width, ground()));
    lines.push(Line::default());
    lines.extend(table(share, t, width, print));
    let legend = legend(share, t, width);
    if !legend.is_empty() {
        lines.push(Line::default());
        lines.extend(legend);
    }
    let diagram = sheet_diagram(share, width);
    if !diagram.is_empty() {
        lines.push(Line::default());
        lines.extend(diagram);
    }
    if print {
        // Whole, so that it can be copied from the file.
        lines.push(Line::default());
        lines.push(text_line(share.url.clone(), secondary()));
    }
    lines
}

/// The sheet as text to save: `sheet_lines` for print at 80 columns, the link on a line of its own.
pub fn sheet_text(share: &Share, t: &SheetStrings) -> String {
    let mut out = String::new();
    for line in sheet_lines(share, t, 80, true) {
        let text: String = line.spans.iter().map(|(t, _)| t.as_str()).collect();
        out.push_str(text.trim_end());
        out.push('\n');
    }
    out
}

/// Below the sheet, after a divider: the QR code with the link and what it is for beside it, or under it when
/// there is no room. A QR code that cannot show whole in `rows` would not scan, so it gives way to a note.
fn link_lines(share: &Share, t: &SheetStrings, width: u16, rows: usize) -> Vec<Line> {
    let mut lines = vec![text_line("─".repeat(usize::from(width)), plain(BUTTON, POPUP_GROUND))];
    let qr = share.qr.as_ref().map(Qr::lines).unwrap_or_default();
    let qr_width = qr.first().map_or(0, |l| l.width);
    if qr.is_empty() || qr_width > width || qr.len() > rows {
        lines.extend(wrapped(t.qr_too_big, width, secondary()));
        lines.extend(chop(&share.url, width).into_iter().map(|l| text_line(l, secondary())));
        return lines;
    }
    if width >= qr_width + 2 + 24 {
        let mut link = chop(&share.url, width - qr_width - 2);
        link.push(String::new());
        link.extend(menu::wrap_text(t.scan_hint, width - qr_width - 2));
        for i in 0..qr.len().max(link.len()) {
            let mut line = qr.get(i).cloned().unwrap_or_default();
            pad_to(&mut line, qr_width + 2);
            if let Some(text) = link.get(i) {
                line.push(text.clone(), secondary());
            }
            lines.push(line);
        }
    } else {
        lines.extend(qr);
        lines.extend(wrapped(t.scan_hint, width, secondary()));
        lines.extend(chop(&share.url, width).into_iter().map(|l| text_line(l, secondary())));
    }
    lines
}

/// The help's lines (`HelpView`): each group under its title, each command's title with its key on the right.
/// Where a title and its key do not fit on one line, the title wraps and the key goes on a line of its own.
fn help_lines(s: &Strings, width: u16) -> Vec<Line> {
    let mut lines = Vec::new();
    for (key, what) in keys::help_lines(s) {
        let Some(key) = key else {
            lines.push(text_line(what, secondary().add_modifier(Modifier::BOLD)));
            continue;
        };
        let cap = format!(" {} ", key.trim_end());
        let mut line = text_line(format!("  {what}"), ground());
        if line.width + 2 + width_of(&cap) > width {
            let mut wrapped: Vec<Line> = menu::wrap_text(&what, width.saturating_sub(2))
                .into_iter()
                .map(|t| text_line(format!("  {t}"), ground()))
                .collect();
            line = Line::default();
            lines.append(&mut wrapped);
        }
        pad_to(&mut line, width.saturating_sub(width_of(&cap)));
        line.push(cap, plain(WHITE, BUTTON));
        lines.push(line);
    }
    lines
}

/// The width the help needs: the widest title and key, a gap between.
fn help_width(s: &Strings) -> u16 {
    keys::help_lines(s)
        .iter()
        .map(|(key, what)| {
            let key = key.as_deref().map_or(0, |k| width_of(k.trim_end()) + 2);
            2 + width_of(what) + 2 + key
        })
        .max()
        .unwrap_or(0)
}

fn notation_lines(s: &Strings, width: u16) -> Vec<Line> {
    let mut lines = Vec::new();
    let column = s
        .notation
        .iter()
        .map(|(example, _)| width_of(example))
        .max()
        .unwrap_or(0)
        + 2;
    for &(example, meaning) in s.notation {
        if example.is_empty() {
            if !lines.is_empty() {
                lines.push(Line::default());
            }
            lines.push(text_line(meaning.to_owned(), secondary().add_modifier(Modifier::BOLD)));
            continue;
        }
        let indent = if width >= column + 24 { column } else { 0 };
        let mut line = text_line(example.to_owned(), plain(WHITE, BUTTON));
        if indent == 0 {
            lines.push(line);
            line = Line::default();
        }
        for part in menu::wrap_text(meaning, width.saturating_sub(indent)) {
            pad_to(&mut line, indent);
            line.push(part, ground());
            lines.push(std::mem::take(&mut line));
        }
    }
    lines
}

// The sheet

/// What a sheet shows.
#[derive(Debug, Clone)]
pub enum Kind {
    Info(Info),
    Share(Box<Share>),
    Help,
    Notation,
    /// About's Details: the engines' history.
    Details,
}

/// A sheet as last drawn, for the mouse.
#[derive(Debug, Clone, Default)]
struct Shown {
    area: Rect,
    /// The close button's cells on the top border.
    close: Rect,
    /// The footer's lines and where each starts.
    footer: Vec<((u16, u16), Line)>,
    /// The body's lines that fit.
    page: usize,
}

/// A sheet up over the juggler: its content, how far it is scrolled, the keyboard's place among its buttons, and
/// the pattern sheet's copy state, folder and last message.
#[derive(Debug, Clone)]
pub struct Sheet {
    pub kind: Kind,
    top: usize,
    /// The footer's stop the keyboard is on, counted over its keyboard stops.
    focus: Option<usize>,
    /// The link was copied (the Mac's Copy link then says Copied!).
    pub copied: bool,
    pub folder: Input,
    /// The outcome of the last save, and whether it failed.
    pub notice: Option<(String, bool)>,
    shown: Shown,
}

/// The cells between the content and the border, on each side.
const MARGIN: u16 = 1;

impl Sheet {
    pub fn new(kind: Kind, folder: &str) -> Self {
        Self {
            kind,
            top: 0,
            focus: None,
            copied: false,
            folder: Input {
                text: folder.to_owned(),
            },
            notice: None,
            shown: Shown::default(),
        }
    }

    fn title<'a>(&self, s: &'a Strings) -> &'a str {
        match self.kind {
            Kind::Info(_) => s.sheet.info_title,
            Kind::Share(_) => s.sheet.title,
            Kind::Help => s.help,
            Kind::Notation => s.notation_title,
            Kind::Details => s.menu.details,
        }
    }

    /// The frame's width at most, for `area` cells across (the Mac's ideal widths, in cells).
    fn width(&self, s: &Strings, area: u16) -> u16 {
        let wanted = match self.kind {
            Kind::Info(_) => 72,
            Kind::Share(_) => 100,
            Kind::Help => help_width(s) + 2 * MARGIN + 2,
            Kind::Notation => 72,
            Kind::Details => 80,
        };
        wanted.min(area)
    }

    /// The body's lines for `width` cells, with at most `rows` of them in view.
    fn body(&self, s: &Strings, width: u16, rows: usize) -> Vec<Line> {
        match &self.kind {
            Kind::Info(info) => info_lines(info, width),
            Kind::Share(share) => {
                let mut lines = sheet_lines(share, &s.sheet, width, false);
                lines.extend(link_lines(share, &s.sheet, width, rows));
                lines
            }
            Kind::Help => help_lines(s, width),
            Kind::Notation => notation_lines(s, width),
            Kind::Details => menu::details_lines(s, width)
                .into_iter()
                .map(|(heading, text)| {
                    let style = if heading {
                        ground().add_modifier(Modifier::BOLD)
                    } else {
                        ground()
                    };
                    text_line(text, style)
                })
                .collect(),
        }
    }

    /// The pattern sheet's buttons under its body: the folder to save in, Copy link and Save (the Mac's Print).
    fn footer(&self, s: &Strings, width: u16) -> Vec<Line> {
        if !matches!(self.kind, Kind::Share(_)) {
            return Vec::new();
        }
        let t = &s.sheet;
        let mut buttons = Line::default();
        let copy = if self.copied {
            format!(" ✓ {} ", t.copied)
        } else {
            format!(" {} ", t.copy_link)
        };
        buttons.stop(copy, button_style(false, true), act(Act::Copy), true);
        buttons.push(" ", ground());
        buttons.stop(format!(" {} ", t.save), button_style(false, true), act(Act::Save), true);

        let label = format!("{}: ", s.menu.save_in);
        let one_line = width >= width_of(&label) + 16 + 2 + buttons.width;
        let field_width = if one_line {
            width - width_of(&label) - 2 - buttons.width
        } else {
            width.saturating_sub(width_of(&label))
        };
        let mut field = text_line(label, secondary());
        let shown = tail_cells(&self.folder.text, field_width.saturating_sub(2));
        let at = field.width;
        field.push(format!(" {shown}"), plain(WHITE, code_ground()));
        let pad = field_width.saturating_sub(1 + width_of(&shown));
        field.push(" ".repeat(usize::from(pad)), plain(WHITE, code_ground()));
        field.stops.push(quickbar::Stop {
            x: at,
            width: field.width - at,
            act: act(Act::Folder),
            enabled: true,
            keyboard: true,
        });
        if one_line {
            field.push("  ", ground());
            field.append(buttons);
            vec![field]
        } else {
            let mut right = Line::default();
            right.push(" ".repeat(usize::from(width.saturating_sub(buttons.width))), ground());
            right.append(buttons);
            vec![field, right]
        }
    }

    /// The footer's keyboard stops, as (line, stop).
    fn stops(footer: &[Line]) -> Vec<(usize, usize)> {
        footer
            .iter()
            .enumerate()
            .flat_map(|(l, line)| {
                line.stops
                    .iter()
                    .enumerate()
                    .filter(|(_, s)| s.reachable())
                    .map(move |(i, _)| (l, i))
            })
            .collect()
    }

    fn focused_act(&self) -> Option<Act> {
        let footer = &self.shown.footer;
        let lines: Vec<Line> = footer.iter().map(|(_, l)| l.clone()).collect();
        let (l, i) = *Self::stops(&lines).get(self.focus?)?;
        match &lines[l].stops[i].act {
            quickbar::Act::Sheet(a) => Some(a.clone()),
            _ => None,
        }
    }

    /// Whether the keyboard is in the folder's field.
    pub fn editing(&self) -> bool {
        self.focused_act() == Some(Act::Folder)
    }

    fn scroll(&mut self, by: isize) {
        self.top = self.top.saturating_add_signed(by);
    }

    fn move_focus(&mut self, by: isize) {
        let n = self
            .shown
            .footer
            .iter()
            .map(|(_, l)| l.stops.iter().filter(|s| s.reachable()).count())
            .sum::<usize>();
        if n == 0 {
            return;
        }
        let n = n as isize;
        self.focus = Some(match self.focus {
            Some(i) => (i as isize + by).rem_euclid(n) as usize,
            None if by > 0 => 0,
            None => (n - 1) as usize,
        });
    }

    /// A key: the act it asks for, if any. Esc closes; the arrows and PgUp/PgDn scroll; Tab moves among the
    /// buttons and Enter or Space uses the one the keyboard is on; in the folder's field keys are typed.
    pub fn key(&mut self, key: &KeyEvent) -> Option<Act> {
        let page = self.shown.page.max(1) as isize;
        let editing = self.editing();
        match key.code {
            KeyCode::Esc => return Some(Act::Close),
            KeyCode::Up => self.scroll(-1),
            KeyCode::Down => self.scroll(1),
            KeyCode::PageUp => self.scroll(-page),
            KeyCode::PageDown => self.scroll(page),
            KeyCode::Home if !editing => self.top = 0,
            KeyCode::End if !editing => self.top = usize::MAX,
            KeyCode::Tab => self.move_focus(1),
            KeyCode::BackTab => self.move_focus(-1),
            KeyCode::Enter if editing => return Some(Act::Save),
            _ if editing => _ = self.folder.key(key),
            KeyCode::Left => self.move_focus(-1),
            KeyCode::Right => self.move_focus(1),
            KeyCode::Enter | KeyCode::Char(' ') if key.modifiers.difference(KeyModifiers::SHIFT).is_empty() => {
                return self.focused_act().filter(|a| *a != Act::Folder);
            }
            _ => {}
        }
        None
    }

    /// A click at `at`: the act of the button there, the keyboard moved to it.
    pub fn click(&mut self, at: (u16, u16)) -> Option<Act> {
        if self.shown.close.contains(at.into()) {
            return Some(Act::Close);
        }
        let mut index = 0;
        for ((x, y), line) in &self.shown.footer {
            for stop in &line.stops {
                let hit = at.1 == *y && at.0 >= x + stop.x && at.0 < x + stop.x + stop.width;
                if hit && stop.reachable() {
                    self.focus = Some(index);
                    return match &stop.act {
                        quickbar::Act::Sheet(Act::Folder) | quickbar::Act::Sheet(Act::Close) => None,
                        quickbar::Act::Sheet(a) => Some(a.clone()),
                        _ => None,
                    };
                }
                if stop.reachable() {
                    index += 1;
                }
            }
        }
        None
    }

    /// The wheel over the sheet scrolls it.
    pub fn wheel(&mut self, at: (u16, u16), by: isize) -> bool {
        let over = self.shown.area.contains(at.into());
        if over {
            self.scroll(by);
        }
        over
    }

    /// Draws the sheet in the middle of `area`: a frame with its title and a close button, the body scrolled
    /// (▲ ▼ on the border where there is more), the footer, and a line for the last message or the keys. Returns
    /// where the cursor goes while the keyboard is in the folder's field.
    pub fn render(&mut self, buf: &mut Buffer, area: Rect, s: &Strings) -> Option<(u16, u16)> {
        let width = self.width(s, area.width);
        let inner_width = width.saturating_sub(2 + 2 * MARGIN);
        if inner_width == 0 || area.height < 4 {
            self.shown = Shown::default();
            return None;
        }
        let footer = self.footer(s, inner_width);
        // The rows the body can have in view: the frame, the footer and the bottom line take the rest.
        let rows = usize::from(area.height).saturating_sub(3 + footer.len());
        let body = self.body(s, inner_width, rows);
        let height = (body.len() + footer.len() + 3).min(usize::from(area.height)) as u16;
        let frame = Rect {
            x: area.x + (area.width - width) / 2,
            y: area.y + (area.height - height) / 2,
            width,
            height,
        };
        let style = quickbar::popup_style();
        for y in frame.top()..frame.bottom() {
            for x in frame.left()..frame.right() {
                buf[(x, y)].reset();
                buf[(x, y)].set_char(' ').set_style(style);
            }
        }
        let edge = plain(SECONDARY, POPUP_GROUND);
        for x in frame.left()..frame.right() {
            buf[(x, frame.top())].set_char('─').set_style(edge);
            buf[(x, frame.bottom() - 1)].set_char('─').set_style(edge);
        }
        for y in frame.top()..frame.bottom() {
            buf[(frame.left(), y)].set_char('│').set_style(edge);
            buf[(frame.right() - 1, y)].set_char('│').set_style(edge);
        }
        buf[(frame.left(), frame.top())].set_char('╭');
        buf[(frame.right() - 1, frame.top())].set_char('╮');
        buf[(frame.left(), frame.bottom() - 1)].set_char('╰');
        buf[(frame.right() - 1, frame.bottom() - 1)].set_char('╯');
        let title = crate::app::shorten(self.title(s), usize::from(width.saturating_sub(8)));
        buf.set_string(
            frame.x + 2,
            frame.y,
            format!(" {title} "),
            style.add_modifier(Modifier::BOLD),
        );
        let close = Rect {
            x: frame.right().saturating_sub(5),
            y: frame.y,
            width: 3,
            height: 1,
        };
        buf.set_string(close.x, close.y, " ✕ ", style);

        let x = frame.x + 1 + MARGIN;
        let inner_height = height - 2;
        let footer_height = (footer.len() as u16).min(inner_height.saturating_sub(2));
        let page = usize::from(inner_height - footer_height - 1);
        self.top = self.top.min(body.len().saturating_sub(page));
        for (i, line) in body.iter().skip(self.top).take(page).enumerate() {
            line.render(buf, x, frame.y + 1 + i as u16, inner_width, None);
        }
        if self.top > 0 {
            buf[(frame.right() - 1, frame.y + 1)].set_char('▲');
        }
        if self.top + page < body.len() {
            buf[(frame.right() - 1, frame.y + page as u16)].set_char('▼');
        }

        let stops = Self::stops(&footer);
        self.focus = self.focus.filter(|&i| i < stops.len());
        let focus = self.focus.and_then(|i| stops.get(i).copied());
        let footer_top = frame.y + 1 + page as u16;
        let mut placed = Vec::new();
        let mut cursor = None;
        for (l, line) in footer.into_iter().take(usize::from(footer_height)).enumerate() {
            let y = footer_top + l as u16;
            let stop = focus.filter(|(fl, _)| *fl == l).map(|(_, i)| i);
            let editing = stop.is_some_and(|i| line.stops[i].act == act(Act::Folder));
            if editing {
                let field = &line.stops[stop.unwrap_or(0)];
                let shown = tail_cells(&self.folder.text, field.width.saturating_sub(2));
                cursor = Some((x + field.x + 1 + width_of(&shown), y));
                line.render(buf, x, y, inner_width, None);
            } else {
                line.render(buf, x, y, inner_width, stop);
            }
            placed.push(((x, y), line));
        }

        let hint_y = frame.bottom() - 2;
        let (text, style) = match &self.notice {
            Some((text, true)) => (text.clone(), plain((0xff, 0x45, 0x3a), POPUP_GROUND)),
            Some((text, false)) => (text.clone(), ground()),
            None if matches!(self.kind, Kind::Share(_)) => (s.sheet.button_keys.to_owned(), secondary()),
            None => (s.sheet.keys.to_owned(), secondary()),
        };
        let text = if self.notice.is_some() {
            crate::app::shorten_start(&text, usize::from(inner_width))
        } else {
            crate::app::shorten(&text, usize::from(inner_width))
        };
        buf.set_stringn(x, hint_y, text, usize::from(inner_width), style);

        self.shown = Shown {
            area: frame,
            close,
            footer: placed,
            page,
        };
        cursor
    }
}

/// Writes `bytes` to a new file at `path`; a file already there is kept, as a save dialog would ask first. A file
/// it made and could not fill is removed, so the save can be tried again.
pub fn write_new(path: &std::path::Path, bytes: &[u8]) -> std::io::Result<()> {
    let mut file = std::fs::OpenOptions::new().write(true).create_new(true).open(path)?;
    file.write_all(bytes).inspect_err(|_| {
        _ = std::fs::remove_file(path);
    })
}

/// A file name for the pattern: its name without what a path or a terminal would take as something else.
pub fn file_name(name: &str) -> String {
    let name: String = name
        .chars()
        .map(|c| if c.is_control() || "/\\:".contains(c) { '_' } else { c })
        .collect();
    let name = name.trim().trim_start_matches('.');
    let name: String = name.chars().take(60).collect();
    if name.is_empty() {
        "pattern".into()
    } else {
        name
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::strings::{EN, NB};

    fn throw(value: &str, pass: bool, to: &str, mark: &str, word: &str) -> Throw {
        Throw {
            value: value.into(),
            pass,
            to: to.into(),
            mark: mark.into(),
            word: word.into(),
        }
    }

    fn passing() -> PatternSheet {
        let json = r#"{"jugglers":2,"objects":6,"period":2,"rows":[
            {"start":[2,1],"first":1,"beats":[[[{"v":"3","p":1,"to":"","m":"X","w":"single"}]],[[{"v":"3","p":0,"to":"","m":"","w":"self"}]]]},
            {"start":[1,2],"first":1,"beats":[[[{"v":"3","p":1,"to":"","m":"X","w":"single"}]],[[]]]}]}"#;
        PatternSheet::of(json).expect("a sheet")
    }

    #[test]
    fn a_sheet_reads_the_engines_json() {
        let sheet = passing();
        assert_eq!((sheet.jugglers, sheet.objects, sheet.period), (2, 6, 2));
        assert_eq!(sheet.rows[0].beats[0][0][0], throw("3", true, "", "X", "single"));
        assert_eq!(sheet.used_marks(), ["X"]);
        assert_eq!(sheet.used_words(), ["self", "single"], "in the legend's order");
        assert!(PatternSheet::of("{}").is_none());
        assert_eq!(facts(&sheet, &EN.sheet), "6 objects · 2 jugglers · period 2");
        assert_eq!(start_text(&sheet, &EN.sheet), "A and B start with the right hand");
        assert_eq!(start_text(&sheet, &NB.sheet), "A og B starter med høyre hånd");
    }

    #[test]
    fn beats_read_as_the_apps_write_them() {
        let multiplex: Beat = vec![vec![throw("3", false, "", "", ""), throw("3", true, "B", "X", "")]];
        assert_eq!(beat_text(&multiplex, |t| t.value.clone()), "[3/3]");
        let pieces = beat_pieces(&multiplex);
        assert_eq!(
            pieces,
            [
                ("[", false),
                ("3", false),
                ("/", false),
                ("3p", false),
                ("BX", true),
                ("]", false)
            ]
            .map(|(t, l)| (t.to_owned(), l))
        );
        let sync: Beat = vec![vec![throw("4", false, "", "", "")], vec![]];
        assert_eq!(beat_text(&sync, |t| t.value.clone()), "(4,0)");
    }

    #[test]
    fn solo_sheets_say_which_hand_starts() {
        let sheet =
            PatternSheet::of(r#"{"jugglers":1,"objects":1,"period":1,"rows":[{"start":[0,1],"first":2,"beats":[]}]}"#)
                .expect("a sheet");
        assert_eq!(start_text(&sheet, &EN.sheet), "Start with the left hand");
        assert_eq!(facts(&sheet, &EN.sheet), "1 object · period 1");
    }

    #[test]
    fn numbers_and_file_names() {
        assert_eq!(number(0.2, "."), "0.2");
        assert_eq!(number(0.17, ","), "0,17");
        assert_eq!(number(1.0, "."), "1");
        assert_eq!(number(0.12345, "."), "0.123");
        assert_eq!(file_name("3 ball cascade"), "3 ball cascade");
        assert_eq!(file_name("../a/b"), "_a_b");
        assert_eq!(file_name("  "), "pattern");
        assert_eq!(chop("abcdef\ngh", 4), ["abcd", "ef", "gh"]);
        assert_eq!(tail_cells("~/日本語", 4), "本語");
    }

    /// The half-block lines as pixels, a module a pixel: a cell's top half is its foreground, its bottom half
    /// its background.
    fn pixels(lines: &[Line]) -> (usize, usize, Vec<u8>) {
        let width = usize::from(lines[0].width);
        let height = lines.len() * 2;
        let mut out = vec![0; width * height];
        let shade = |c: Option<ratatui::style::Color>| match c {
            Some(ratatui::style::Color::Rgb(0, 0, 0)) => 0,
            Some(ratatui::style::Color::Rgb(255, 255, 255)) => 255,
            other => panic!("not black or white: {other:?}"),
        };
        for (row, line) in lines.iter().enumerate() {
            for (col, (text, style)) in line.spans.iter().enumerate() {
                assert_eq!(text, "▀");
                out[row * 2 * width + col] = shade(style.fg);
                out[(row * 2 + 1) * width + col] = shade(style.bg);
            }
        }
        (width, height, out)
    }

    #[test]
    fn the_qr_code_scans_as_the_link() {
        let link = "https://jugglemaster.net/?pattern=%3C3p%7C3p%3E%3C3%7C3%3E&name=4+count&categoryId=passing";
        let qr = Qr::new(link).expect("a QR code");
        let lines = qr.lines();
        assert_eq!(usize::from(lines[0].width), qr.size + 2 * QUIET);
        assert_eq!(lines.len(), (qr.size + 2 * QUIET).div_ceil(2));
        // Scaled up, as a camera sees it.
        let (w, h, px) = pixels(&lines);
        let scale = 6;
        let image =
            rqrr::PreparedImage::prepare_from_greyscale(w * scale, h * scale, |x, y| px[(y / scale) * w + x / scale]);
        let mut image = image;
        let grids = image.detect_grids();
        assert_eq!(grids.len(), 1);
        let (_, content) = grids[0].decode().expect("it decodes");
        assert_eq!(content, link);
    }

    #[test]
    fn the_saved_qr_code_is_a_png_of_the_link() {
        let link = "https://jugglemaster.net/?pattern=531";
        let png = Qr::new(link).unwrap().png().unwrap();
        let decoder = png::Decoder::new(std::io::Cursor::new(png));
        let mut reader = decoder.read_info().unwrap();
        let mut buf = vec![0; reader.output_buffer_size()];
        let info = reader.next_frame(&mut buf).unwrap();
        let (w, h) = (info.width as usize, info.height as usize);
        let mut image = rqrr::PreparedImage::prepare_from_greyscale(w, h, |x, y| buf[y * w + x]);
        let grids = image.detect_grids();
        assert_eq!(grids[0].decode().unwrap().1, link);
    }

    #[test]
    fn notation_keeps_the_examples_together_at_narrow_widths() {
        for s in [&EN, &NB] {
            for width in [26, 68] {
                let lines = notation_lines(s, width);
                assert!(lines.iter().all(|line| line.width <= width));
                for example in ["J2:966", "J3:8", "3r!", "<3p 3 3|3p 3 3>"] {
                    assert!(lines.iter().any(|line| line.spans.iter().any(|(t, _)| t == example)));
                }
            }
        }
    }

    #[test]
    fn the_help_lists_every_key_with_its_title() {
        let lines = help_lines(&EN, help_width(&EN));
        let text: Vec<String> = lines
            .iter()
            .map(|l| l.spans.iter().map(|(t, _)| t.as_str()).collect())
            .collect();
        assert!(text
            .iter()
            .any(|l| l.starts_with("  Pause or play") && l.ends_with(" Space ")));
        assert!(text.contains(&"Patterns".to_owned()));
        assert!(lines.iter().all(|l| l.width <= help_width(&EN)));
        let narrow = help_lines(&EN, 24);
        assert!(
            narrow.iter().all(|l| l.width <= 24),
            "keys on lines of their own when narrow"
        );
        let text: Vec<String> = narrow
            .iter()
            .map(|l| l.spans.iter().map(|(t, _)| t.as_str()).collect())
            .collect();
        assert!(text.iter().any(|l| l.ends_with(" Tab Shift-Tab ")));
    }

    #[test]
    fn keys_scroll_and_move_among_the_buttons() {
        let mut sheet = Sheet::new(Kind::Help, ".");
        let area = Rect::new(0, 0, 80, 12);
        let mut buf = Buffer::empty(area);
        sheet.render(&mut buf, area, &EN);
        let key = |code| KeyEvent::new(code, KeyModifiers::NONE);
        assert_eq!(sheet.key(&key(KeyCode::Down)), None);
        sheet.render(&mut buf, area, &EN);
        assert_eq!(sheet.top, 1);
        sheet.key(&key(KeyCode::End));
        sheet.render(&mut buf, area, &EN);
        assert!(sheet.top > 1, "kept within the lines");
        assert_eq!(sheet.key(&key(KeyCode::Char('q'))), None, "command keys do nothing");
        assert_eq!(sheet.key(&key(KeyCode::Esc)), Some(Act::Close));
        let close = sheet.shown.close;
        assert_eq!(sheet.click((close.x + 1, close.y)), Some(Act::Close));
    }
}
