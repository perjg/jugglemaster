//! The ladder and causal diagrams as a strip of cells, from `jm_layout_diagram`'s layout: throws as braille
//! curves, rails, rows and the "now" line as box-drawing lines, the throws' values as text (the Apple and web
//! apps' DiagramStrip, drawn in a terminal).
//!
//! A layout runs time along its x and the rows along its y, in points; here a point is one braille dot, two
//! across and four down a cell. A strip down a side draws the layout with its axes swapped.

use ratatui::buffer::Buffer;
use ratatui::layout::Rect;
use ratatui::style::{Color, Modifier, Style};
use ratatui::widgets::Widget;
use serde_json::Value;

use crate::core;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Mode {
    Ladder,
    Causal,
}

impl Mode {
    /// The link's `diagram`: None for none.
    pub fn of(value: &Value) -> Option<Self> {
        match value.as_str()? {
            "ladder" => Some(Self::Ladder),
            "causal" => Some(Self::Causal),
            _ => None,
        }
    }

    pub fn name(self) -> &'static str {
        match self {
            Self::Ladder => "ladder",
            Self::Causal => "causal",
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Side {
    Bottom,
    Left,
    Right,
}

impl Side {
    /// The link's `diagramSide`.
    pub fn of(value: &Value) -> Self {
        match value.as_str() {
            Some("left") => Self::Left,
            Some("right") => Self::Right,
            _ => Self::Bottom,
        }
    }
}

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Coloring {
    Plain,
    Throw,
    Object,
}

impl Coloring {
    /// The link's `diagramColoring`.
    pub fn of(value: &Value) -> Self {
        match value.as_str() {
            Some("throw") => Self::Throw,
            Some("object") => Self::Object,
            _ => Self::Plain,
        }
    }
}

const RAIL: Color = Color::Rgb(115, 115, 115);
const RUNG: Color = Color::Rgb(60, 60, 60);
const THROW: Color = Color::Rgb(190, 190, 190);
const PASS: Color = rgb(0x7DD3FC);
const NOW: Color = rgb(0xFF4444);
const NOW_BACKGROUND: Color = Color::Rgb(60, 16, 16);
const WHITE: Color = Color::Rgb(255, 255, 255);

const fn rgb(c: u32) -> Color {
    Color::Rgb((c >> 16) as u8, (c >> 8) as u8, c as u8)
}

/// Points a strip needs per row of cells across it; the layout's sizes are made for about this.
const POINTS_PER_ROW: f64 = 14.0;

/// The cells a strip takes across: rows for one along the bottom, columns (twice as many, cells being about
/// twice as tall as wide) for one down a side. 0 when there is no diagram.
pub fn thickness(mode: Mode, diagram: &str, side: Side) -> u16 {
    let points = core::layout_strip_height(mode.name(), diagram);
    if points.is_nan() || points <= 0.0 {
        return 0;
    }
    let rows = (points / POINTS_PER_ROW).round().clamp(3.0, 12.0) as u16;
    if side == Side::Bottom {
        rows
    } else {
        rows * 2
    }
}

/// The layout's width (along time) and height (across) in points for a strip of `cols` x `rows` cells.
pub fn layout_size(cols: u16, rows: u16, side: Side) -> (f64, f64) {
    let (dots_across, dots_down) = (f64::from(cols) * 2.0, f64::from(rows) * 4.0);
    if side == Side::Bottom {
        (dots_across, dots_down)
    } else {
        (dots_down, dots_across)
    }
}

/// How a strip is drawn.
pub struct Look {
    pub coloring: Coloring,
    pub side: Side,
    /// Jugglers passing the pattern.
    pub jugglers: usize,
    /// Each juggler's colour for its letter, when several pass.
    pub juggler_colors: Vec<Option<u32>>,
    /// The time of the throw the animation pauses at, on the diagram's clock; its nodes are ringed.
    pub pause_at: Option<f64>,
    /// Drawn still, as the pattern sheet has it: no now line and no throw marked as being made.
    pub still: bool,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Cell {
    pub ch: char,
    pub fg: Color,
    pub bg: Option<Color>,
    pub bold: bool,
}

impl Default for Cell {
    fn default() -> Self {
        Self {
            ch: ' ',
            fg: Color::Reset,
            bg: None,
            bold: false,
        }
    }
}

/// A strip's cells, row by row.
#[derive(Debug, Clone, PartialEq)]
pub struct Grid {
    pub cols: usize,
    pub rows: usize,
    pub cells: Vec<Cell>,
}

impl Grid {
    pub fn cell(&self, col: usize, row: usize) -> Cell {
        self.cells[row * self.cols + col]
    }

    /// One row as text.
    pub fn line(&self, row: usize) -> String {
        (0..self.cols).map(|c| self.cell(c, row).ch).collect()
    }
}

impl Widget for &Grid {
    fn render(self, area: Rect, buf: &mut Buffer) {
        for row in 0..self.rows.min(area.height as usize) {
            for col in 0..self.cols.min(area.width as usize) {
                let cell = self.cell(col, row);
                let mut style = Style::new().fg(cell.fg);
                if let Some(bg) = cell.bg {
                    style = style.bg(bg);
                }
                if cell.bold {
                    style = style.add_modifier(Modifier::BOLD);
                }
                buf[(area.x + col as u16, area.y + row as u16)]
                    .set_char(cell.ch)
                    .set_style(style);
            }
        }
    }
}

/// A point in a layout: x along time, y across.
#[derive(Debug, Clone, Copy, PartialEq)]
struct Point {
    x: f64,
    y: f64,
}

fn point(v: &Value) -> Option<Point> {
    Some(Point {
        x: v.get("x")?.as_f64()?,
        y: v.get("y")?.as_f64()?,
    })
}

fn number(v: &Value, key: &str) -> f64 {
    v.get(key).and_then(Value::as_f64).unwrap_or(0.0)
}

fn items<'a>(layout: &'a Value, key: &str) -> &'a [Value] {
    layout.get(key).and_then(Value::as_array).map_or(&[], Vec::as_slice)
}

/// The cells being drawn: braille dots under text and symbols, lines under the dots.
struct Canvas {
    cols: usize,
    rows: usize,
    vertical: bool,
    dots: Vec<u8>,
    dot_color: Vec<Color>,
    lines: Vec<Option<(char, Color)>>,
    symbols: Vec<Option<(char, Color, bool)>>,
    backgrounds: Vec<Option<Color>>,
}

/// The braille bit for the dot at column `x` (0, 1) and row `y` (0 to 3) of a cell.
fn braille_bit(x: usize, y: usize) -> u8 {
    const BITS: [[u8; 4]; 2] = [[0x01, 0x02, 0x04, 0x40], [0x08, 0x10, 0x20, 0x80]];
    BITS[x][y]
}

impl Canvas {
    fn new(cols: usize, rows: usize, vertical: bool) -> Self {
        let n = cols * rows;
        Self {
            cols,
            rows,
            vertical,
            dots: vec![0; n],
            dot_color: vec![Color::Reset; n],
            lines: vec![None; n],
            symbols: vec![None; n],
            backgrounds: vec![None; n],
        }
    }

    /// The dot a layout point falls on, on screen: (across, down).
    fn dot(&self, p: Point) -> Option<(usize, usize)> {
        let (x, y) = if self.vertical { (p.y, p.x) } else { (p.x, p.y) };
        let (x, y) = (x.floor(), y.floor());
        let fits = x >= 0.0 && y >= 0.0 && x < (self.cols * 2) as f64 && y < (self.rows * 4) as f64;
        fits.then_some((x as usize, y as usize))
    }

    /// The cell's (column, row) a layout point falls in, even outside the strip.
    fn cell_at(&self, p: Point) -> (i64, i64) {
        let (x, y) = if self.vertical { (p.y, p.x) } else { (p.x, p.y) };
        ((x / 2.0).floor() as i64, (y / 4.0).floor() as i64)
    }

    fn index(&self, col: i64, row: i64) -> Option<usize> {
        (col >= 0 && row >= 0 && (col as usize) < self.cols && (row as usize) < self.rows)
            .then(|| row as usize * self.cols + col as usize)
    }

    fn plot(&mut self, p: Point, color: Color) {
        if let Some((x, y)) = self.dot(p) {
            let i = (y / 4) * self.cols + x / 2;
            self.dots[i] |= braille_bit(x % 2, y % 4);
            self.dot_color[i] = color;
        }
    }

    /// A quadratic curve in dots; `dashed` leaves every other three dots out.
    fn curve(&mut self, from: Point, control: Point, to: Point, color: Color, dashed: bool) {
        let length = (control.x - from.x).hypot(control.y - from.y) + (to.x - control.x).hypot(to.y - control.y);
        let steps = (length * 2.0).ceil().clamp(1.0, 4000.0) as usize;
        for i in 0..=steps {
            if dashed && (i / 6) % 2 == 1 {
                continue;
            }
            let t = i as f64 / steps as f64;
            let u = 1.0 - t;
            let p = Point {
                x: u * u * from.x + 2.0 * u * t * control.x + t * t * to.x,
                y: u * u * from.y + 2.0 * u * t * control.y + t * t * to.y,
            };
            self.plot(p, color);
        }
    }

    fn symbol(&mut self, col: i64, row: i64, ch: char, color: Color, bold: bool) {
        if let Some(i) = self.index(col, row) {
            self.symbols[i] = Some((ch, color, bold));
        }
    }

    /// A row (`across` at y) or, down a side strip, a column of line characters along time, from `start` cells on.
    fn rail(&mut self, y: f64, start: usize, color: Color) {
        let (ch, across) = if self.vertical {
            ('│', (y / 2.0).floor())
        } else {
            ('─', (y / 4.0).floor())
        };
        let along = if self.vertical { self.rows } else { self.cols };
        for a in start..along {
            let (col, row) = if self.vertical {
                (across as i64, a as i64)
            } else {
                (a as i64, across as i64)
            };
            if let Some(i) = self.index(col, row) {
                self.lines[i] = Some((ch, color));
            }
        }
    }

    /// A rung at time `x`, between two rails (across at `y0` and `y1`), in the cells between them.
    fn rung(&mut self, x: f64, y0: f64, y1: f64) {
        let (a, b) = (self.cell_at(Point { x, y: y0 }), self.cell_at(Point { x, y: y1 }));
        let ch = if self.vertical { '┄' } else { '┆' };
        if self.vertical {
            for col in a.0.min(b.0) + 1..a.0.max(b.0) {
                if let Some(i) = self.index(col, a.1) {
                    self.lines[i] = Some((ch, RUNG));
                }
            }
        } else {
            for row in a.1.min(b.1) + 1..a.1.max(b.1) {
                if let Some(i) = self.index(a.0, row) {
                    self.lines[i] = Some((ch, RUNG));
                }
            }
        }
    }

    /// The now line across the strip at time `x`: a tinted band, a line where nothing else is drawn.
    fn now_line(&mut self, x: f64) {
        let (col, row) = self.cell_at(Point { x, y: 0.0 });
        let (along, across, ch) = if self.vertical {
            (row, self.cols, '─')
        } else {
            (col, self.rows, '│')
        };
        for a in 0..across as i64 {
            let (col, row) = if self.vertical { (a, along) } else { (along, a) };
            if let Some(i) = self.index(col, row) {
                self.backgrounds[i] = Some(NOW_BACKGROUND);
                self.lines[i] = Some((if self.lines[i].is_some() { '┼' } else { ch }, NOW));
            }
        }
    }

    /// `text` centred on a cell, or starting at it down a side strip.
    fn text(&mut self, col: i64, row: i64, text: &str, color: Color, bold: bool) {
        let n = text.chars().count() as i64;
        let start = if self.vertical { col } else { col - (n - 1) / 2 };
        for (i, ch) in text.chars().enumerate() {
            self.symbol(start + i as i64, row, ch, color, bold);
        }
    }

    /// Whether `text` centred on a cell would cover a symbol or text drawn already.
    fn has_text(&self, col: i64, row: i64, text: &str) -> bool {
        let n = text.chars().count() as i64;
        let start = col - (n - 1) / 2;
        (start..start + n).any(|c| self.index(c, row).is_some_and(|i| self.symbols[i].is_some()))
    }

    fn finish(self) -> Grid {
        let cells = (0..self.cols * self.rows)
            .map(|i| {
                let (ch, fg, bold) = if let Some(symbol) = self.symbols[i] {
                    symbol
                } else if self.dots[i] != 0 {
                    let ch = char::from_u32(0x2800 + u32::from(self.dots[i])).unwrap_or(' ');
                    (ch, self.dot_color[i], false)
                } else if let Some((ch, color)) = self.lines[i] {
                    (ch, color, false)
                } else {
                    (' ', Color::Reset, false)
                };
                Cell {
                    ch,
                    fg,
                    bg: self.backgrounds[i],
                    bold,
                }
            })
            .collect();
        Grid {
            cols: self.cols,
            rows: self.rows,
            cells,
        }
    }
}

/// The arrow pointing along (dx, dy) on screen (y down).
fn arrow(dx: f64, dy: f64) -> char {
    const ARROWS: [char; 8] = ['→', '↘', '↓', '↙', '←', '↖', '↑', '↗'];
    let octant = (dy.atan2(dx) / std::f64::consts::FRAC_PI_4).round().rem_euclid(8.0) as usize;
    ARROWS[octant % 8]
}

/// The diagram's points per point of a layout drawn here: a row of cells holds `POINTS_PER_ROW` of the apps'
/// points and four braille dots.
const APP_POINTS_PER_DOT: f64 = POINTS_PER_ROW / 4.0;
/// How far from a throw a click still finds it, in the apps' points (`Diagram.node(in:at:reach:)`).
const REACH: f64 = 16.0;

/// The time of the throw nearest the cell `(col, row)` of a strip drawn from `layout`, within the apps' reach.
pub fn throw_at(layout: &Value, side: Side, (col, row): (u16, u16)) -> Option<f64> {
    // The cell's middle dot; a strip down a side has the layout's axes swapped.
    let (dot_x, dot_y) = (f64::from(col) * 2.0 + 1.0, f64::from(row) * 4.0 + 2.0);
    let at = if side == Side::Bottom {
        Point { x: dot_x, y: dot_y }
    } else {
        Point { x: dot_y, y: dot_x }
    };
    let reach = REACH / APP_POINTS_PER_DOT;
    let nodes = items(layout, "nodes");
    // A throw drawn in the cell itself is the one clicked, the last drawn where several share it.
    let cell_of = |p: Point| {
        let (x, y) = if side == Side::Bottom { (p.x, p.y) } else { (p.y, p.x) };
        ((x / 2.0).floor() as i64, (y / 4.0).floor() as i64)
    };
    let drawn = nodes.iter().rev().find_map(|node| {
        let p = node.get("at").and_then(point)?;
        (cell_of(p) == (i64::from(col), i64::from(row))).then(|| node.get("time")?.as_f64())?
    });
    if drawn.is_some() {
        return drawn;
    }
    nodes
        .iter()
        .filter_map(|node| {
            let p = node.get("at").and_then(point)?;
            let time = node.get("time")?.as_f64()?;
            Some(((p.x - at.x).hypot(p.y - at.y), time))
        })
        .filter(|(distance, _)| *distance <= reach)
        .min_by(|a, b| a.0.total_cmp(&b.0))
        .map(|(_, time)| time)
}

/// Draws a layout from `jm_layout_diagram` into a strip of `cols` x `rows` cells.
pub fn draw(mode: Mode, layout: &Value, cols: usize, rows: usize, look: &Look) -> Grid {
    let vertical = look.side != Side::Bottom;
    let mut canvas = Canvas::new(cols, rows, vertical);
    // Room for the rows' labels before the rows start: columns at the left, or a row on top of a side strip.
    let several = look.jugglers > 1;
    let gutter = if vertical {
        1
    } else if several {
        4
    } else {
        2
    };
    let throw_color = |beats: f64, pass: bool, object: Option<u32>| match (look.coloring, object) {
        (Coloring::Throw, _) => rgb(core::layout_value_color(beats)),
        (Coloring::Object, Some(c)) => rgb(c),
        _ if pass => PASS,
        _ => THROW,
    };
    let object_color = |v: &Value| v.get("objectColor").and_then(Value::as_u64).map(|c| c as u32);

    let mut row_labels = Vec::new();
    match mode {
        Mode::Ladder => {
            let rails = items(layout, "rails");
            for pair in rails.chunks(2) {
                if let [right, left] = pair {
                    for x in items(layout, "rungs").iter().filter_map(Value::as_f64) {
                        canvas.rung(x, number(right, "y"), number(left, "y"));
                    }
                }
            }
            for rail in rails {
                canvas.rail(number(rail, "y"), gutter, RAIL);
                row_labels.push(rail);
            }
            for curve in items(layout, "curves") {
                let (Some(from), Some(control), Some(to)) = (
                    curve.get("from").and_then(point),
                    curve.get("control").and_then(point),
                    curve.get("to").and_then(point),
                ) else {
                    continue;
                };
                let kind = curve.get("kind").and_then(Value::as_str).unwrap_or("");
                let color = throw_color(number(curve, "beats"), kind == "pass", object_color(curve));
                canvas.curve(from, control, to, color, kind == "hold");
            }
            for curve in items(layout, "curves") {
                if let Some(at) = curve.get("object").and_then(point) {
                    let color = if look.coloring == Coloring::Plain {
                        WHITE
                    } else {
                        throw_color(number(curve, "beats"), false, object_color(curve))
                    };
                    let (col, row) = canvas.cell_at(at);
                    canvas.symbol(col, row, '●', color, false);
                }
            }
        }
        Mode::Causal => {
            for row in items(layout, "rows") {
                canvas.rail(number(row, "y"), gutter, RUNG);
                row_labels.push(row);
            }
            for arrow_item in items(layout, "arrows") {
                let (Some(from), Some(control), Some(to)) = (
                    arrow_item.get("from").and_then(point),
                    arrow_item.get("control").and_then(point),
                    arrow_item.get("to").and_then(point),
                ) else {
                    continue;
                };
                let current = !look.still && arrow_item.get("current").and_then(Value::as_bool).unwrap_or(false);
                let pass = arrow_item.get("pass").and_then(Value::as_bool).unwrap_or(false);
                let color = if current {
                    NOW
                } else {
                    throw_color(number(arrow_item, "beats"), pass, object_color(arrow_item))
                };
                canvas.curve(from, control, to, color, false);
                // The head just before the node it points at, along the curve's last direction.
                let (dx, dy) = (to.x - control.x, to.y - control.y);
                let length = dx.hypot(dy).max(f64::EPSILON);
                let tip = Point {
                    x: to.x - 5.0 * dx / length,
                    y: to.y - 5.0 * dy / length,
                };
                let (sx, sy) = if vertical { (dy, dx) } else { (dx, dy) };
                let (col, row) = canvas.cell_at(tip);
                if canvas.cell_at(tip) != canvas.cell_at(to) {
                    canvas.symbol(col, row, arrow(sx, sy), color, false);
                }
            }
        }
    }

    for node in items(layout, "nodes") {
        let Some(at) = node.get("at").and_then(point) else {
            continue;
        };
        let current = !look.still && node.get("current").and_then(Value::as_bool).unwrap_or(false);
        let color = if current { NOW } else { WHITE };
        let (col, row) = canvas.cell_at(at);
        let time = node.get("time").and_then(Value::as_f64);
        let ringed = matches!((time, look.pause_at), (Some(t), Some(p)) if (t - p).abs() < 1e-3);
        let (mark, color) = match (ringed, current) {
            (true, _) => ('◉', NOW),
            (false, true) => ('●', color),
            (false, false) => ('•', color),
        };
        canvas.symbol(col, row, mark, color, current || ringed);
        let label = node.get("label").and_then(Value::as_str).unwrap_or("");
        if vertical {
            canvas.text(col + 1, row, label, color, current);
        } else {
            // On its side of the rail, or on the other when another throw's label is there already.
            let side = if number(node, "labelSide") < 0.0 { -1 } else { 1 };
            let row = [row + side, row - side]
                .into_iter()
                .find(|&r| !canvas.has_text(col, r, label))
                .unwrap_or(row + side);
            canvas.text(col, row, label, color, current);
        }
    }
    if let Some(x) = layout.get("nowX").and_then(Value::as_f64).filter(|_| !look.still) {
        canvas.now_line(x);
    }

    // The gutter holds the rows' labels only: the juggler's letter when several pass, then the hand.
    for i in 0..cols * rows {
        let (col, row) = (i % cols, i / cols);
        let in_gutter = if vertical { row < gutter } else { col < gutter };
        if in_gutter {
            canvas.symbols[i] = Some((' ', Color::Reset, false));
            canvas.backgrounds[i] = None;
        }
    }
    for item in row_labels {
        let juggler = item.get("juggler").and_then(Value::as_u64).unwrap_or(0) as usize;
        let hand = match item.get("hand").and_then(Value::as_u64) {
            Some(0) => "R",
            Some(_) => "L",
            None => "",
        };
        let (col, row) = canvas.cell_at(Point {
            x: 0.0,
            y: number(item, "y"),
        });
        let (col, row) = if vertical { (col, 0) } else { (0, row) };
        let mut at = col;
        if several {
            let letter = char::from(b'A' + (juggler % 26) as u8);
            let color = look.juggler_colors.get(juggler).copied().flatten().map_or(WHITE, rgb);
            canvas.symbol(at, row, letter, color, true);
            at += if vertical { 1 } else { 2 };
        }
        for (i, ch) in hand.chars().enumerate() {
            canvas.symbol(at + i as i64, row, ch, RAIL, false);
        }
    }
    canvas.finish()
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn look(side: Side) -> Look {
        Look {
            coloring: Coloring::Plain,
            side,
            jugglers: 1,
            juggler_colors: Vec::new(),
            pause_at: None,
            still: false,
        }
    }

    /// One juggler's rails at rows 1 and 4 of a 20 x 6 strip, a rung at column 10, a throw from the current
    /// node there to column 20 and now at column 15.
    fn ladder() -> Value {
        json!({
            "rails": [{"juggler": 0, "hand": 0, "y": 6}, {"juggler": 0, "hand": 1, "y": 18}],
            "rungs": [20],
            "curves": [{"kind": "cross", "beats": 3, "from": {"x": 20, "y": 6}, "control": {"x": 30, "y": 12},
                        "to": {"x": 40, "y": 18}}],
            "nodes": [{"at": {"x": 20, "y": 6}, "time": 0, "label": "3", "current": true, "labelSide": 1}],
            "nowX": 30
        })
    }

    #[test]
    fn a_ladder_draws_its_rails_throws_and_now() {
        let grid = draw(Mode::Ladder, &ladder(), 20, 6, &look(Side::Bottom));
        assert_eq!(grid.line(0), "               │    ");
        assert_eq!(grid.cell(0, 1).ch, 'R');
        assert_eq!(grid.cell(0, 4).ch, 'L');
        assert_eq!(grid.cell(1, 1).ch, ' ', "the gutter");
        assert_eq!(grid.cell(2, 1).ch, '─');
        assert_eq!(grid.cell(10, 1).ch, '●', "the current node");
        assert_eq!(grid.cell(10, 1).fg, NOW);
        assert_eq!(grid.cell(10, 2).ch, '3', "its label, on its side");
        assert_eq!(grid.cell(10, 3).ch, '┆', "the rung");
        let mid = grid.cell(15, 3);
        assert!(
            ('\u{2801}'..='\u{28FF}').contains(&mid.ch),
            "the throw in braille: {:?}",
            mid.ch
        );
        assert_eq!(mid.fg, THROW);
        assert_eq!(mid.bg, Some(NOW_BACKGROUND), "under the now line");
        assert_eq!(grid.cell(15, 0).fg, NOW);
        assert_eq!(grid.cell(15, 1).ch, '┼', "now crossing a rail");
        assert_eq!(grid.cell(5, 4).ch, '─');
    }

    #[test]
    fn a_click_finds_the_throw_near_it_and_rings_it() {
        // The node at x 20, y 6 is in cell (10, 1) of a strip along the bottom.
        assert_eq!(throw_at(&ladder(), Side::Bottom, (10, 1)), Some(0.0));
        assert_eq!(throw_at(&ladder(), Side::Bottom, (11, 1)), Some(0.0), "the next cell");
        assert_eq!(throw_at(&ladder(), Side::Bottom, (18, 5)), None, "too far");
        // Down a side the axes swap: time runs down the rows.
        assert_eq!(throw_at(&ladder(), Side::Left, (3, 5)), Some(0.0));
        let shared = json!({"nodes": [{"at": {"x": 20, "y": 6}, "time": 1}, {"at": {"x": 21.5, "y": 6}, "time": 2}]});
        assert_eq!(
            throw_at(&shared, Side::Bottom, (10, 1)),
            Some(2.0),
            "the one drawn there"
        );
        let ringed = Look {
            pause_at: Some(0.0),
            ..look(Side::Bottom)
        };
        let grid = draw(Mode::Ladder, &ladder(), 20, 6, &ringed);
        assert_eq!(grid.cell(10, 1).ch, '◉');
    }

    #[test]
    fn a_causal_diagram_points_its_arrows() {
        let layout = json!({
            "rows": [{"juggler": 0, "hand": null, "y": 10}],
            "arrows": [{"beats": 3, "from": {"x": 10, "y": 10}, "control": {"x": 20, "y": 2}, "to": {"x": 30, "y": 10},
                        "pass": false, "current": false}],
            "nodes": [{"at": {"x": 30, "y": 10}, "time": 1, "label": "3", "current": false, "labelSide": 1}],
            "nowX": 5
        });
        let grid = draw(Mode::Causal, &layout, 20, 4, &look(Side::Bottom));
        assert_eq!(grid.cell(15, 2).ch, '•');
        assert_eq!(grid.cell(15, 3).ch, '3');
        assert_eq!(grid.cell(13, 1).ch, '↘', "the head before the node");
        assert_eq!(grid.cell(3, 2).ch, '─', "the row");
        assert_eq!(grid.cell(0, 2).ch, ' ', "no hand for a row of both");
    }

    #[test]
    fn a_side_strip_swaps_the_axes() {
        let grid = draw(Mode::Ladder, &ladder(), 12, 20, &look(Side::Left));
        assert_eq!(grid.cell(3, 0).ch, 'R', "labels on top");
        assert_eq!(grid.cell(9, 0).ch, 'L');
        assert_eq!(grid.cell(3, 5).ch, '●', "the node at time 20, across 6");
        assert_eq!(grid.cell(4, 5).ch, '3', "its label beside it");
        assert_eq!(grid.cell(3, 7).ch, '┼', "now crossing the rail");
        assert_eq!(grid.cell(0, 7).ch, '─');
    }

    #[test]
    fn labels_of_throws_made_together_do_not_cover_each_other() {
        let layout = json!({
            "rails": [{"juggler": 0, "hand": 0, "y": 6}, {"juggler": 0, "hand": 1, "y": 14}],
            "rungs": [], "curves": [],
            "nodes": [{"at": {"x": 20, "y": 6}, "label": "6xp", "labelSide": 1},
                      {"at": {"x": 20, "y": 14}, "label": "4x", "labelSide": -1}]
        });
        let grid = draw(Mode::Ladder, &layout, 20, 6, &look(Side::Bottom));
        let at = |row: usize, col: usize, n: usize| grid.line(row).chars().skip(col).take(n).collect::<String>();
        assert_eq!(at(2, 9, 3), "6xp");
        assert_eq!(at(4, 10, 2), "4x", "below its rail instead");
    }

    #[test]
    fn several_jugglers_get_letters() {
        let layout = json!({
            "rails": [{"juggler": 1, "hand": 0, "y": 6}],
            "rungs": [], "curves": [], "nodes": [], "nowX": 30
        });
        let look = Look {
            coloring: Coloring::Plain,
            side: Side::Bottom,
            jugglers: 2,
            juggler_colors: vec![None, Some(0x00FF00)],
            pause_at: None,
            still: false,
        };
        let grid = draw(Mode::Ladder, &layout, 20, 3, &look);
        assert_eq!(grid.line(1), "B R ───────────┼────");
        assert_eq!(grid.cell(0, 1).fg, Color::Rgb(0, 255, 0));
    }

    #[test]
    fn modes_sides_and_colorings_read_from_links() {
        assert_eq!(Mode::of(&json!("causal")), Some(Mode::Causal));
        assert_eq!(Mode::of(&Value::Null), None);
        assert_eq!(Side::of(&json!("right")), Side::Right);
        assert_eq!(Coloring::of(&json!("throw")), Coloring::Throw);
        assert_eq!(layout_size(40, 6, Side::Bottom), (80.0, 24.0));
        assert_eq!(layout_size(12, 20, Side::Left), (80.0, 24.0));
        assert_eq!(arrow(1.0, 0.0), '→');
        assert_eq!(arrow(0.0, -1.0), '↑');
    }
}
