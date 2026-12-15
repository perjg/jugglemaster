//! What the web and Apple apps lay over the juggler: the siteswap and the pattern title at the top, centred, and
//! the paused badge top-left; above the siteswap, the terminal's line with where the pattern sits in the library. Each sits on the overlays' dark ground (black at 45%); the current throw is red
//! (#ff4444) and, in a routine, the part being juggled is on a faint red ground (the red at 22%).

use std::ops::Range;

use ratatui::buffer::Buffer;
use ratatui::layout::Rect;
use ratatui::style::{Color, Modifier, Style};

use crate::app::{shorten, shorten_start};

pub type Rgb = (u8, u8, u8);

/// The throw being made.
pub const THROW: Rgb = (0xff, 0x44, 0x44);
const WHITE: Rgb = (0xff, 0xff, 0xff);
/// How much of what is under an overlay shows through its ground.
const GROUND_SHOWS: f32 = 0.55;
/// How much of the red the part's ground has.
const PART_RED: f32 = 0.22;
/// Under an overlay where nothing is drawn below it.
const NOTHING_UNDER: Rgb = (0x20, 0x20, 0x20);
/// The paused badge (the apps' pause symbol).
const PAUSED: &str = "❚❚";

/// Between the levels of a pattern's path.
pub const PATH_SEPARATOR: &str = " › ";

/// A pattern's path (its categories from the top, then its name) in `width` characters: cut from the start where
/// it is too long, so the name stays whole while it fits.
pub fn path_text(path: &[String], width: usize) -> String {
    let whole = path.join(PATH_SEPARATOR);
    let name = path.last().map_or(0, |n| n.chars().count());
    if whole.chars().count() > width && name >= width {
        return shorten(path.last().map_or("", String::as_str), width);
    }
    shorten_start(&whole, width)
}

/// `top` at `alpha` over `under`.
pub fn blend(top: Rgb, under: Rgb, alpha: f32) -> Rgb {
    let mix = |t: u8, u: u8| (f32::from(t) * alpha + f32::from(u) * (1.0 - alpha)).round() as u8;
    (mix(top.0, under.0), mix(top.1, under.1), mix(top.2, under.2))
}

/// The overlays' ground over `under`.
pub fn ground(under: Rgb) -> Rgb {
    blend((0, 0, 0), under, 1.0 - GROUND_SHOWS)
}

/// The part's ground over `under`.
pub fn part_ground(under: Rgb) -> Rgb {
    blend(THROW, ground(under), PART_RED)
}

fn rgb((r, g, b): Rgb) -> Color {
    Color::Rgb(r, g, b)
}

/// One line of the siteswap: the site as shown, the throws being made and, in a routine, the part being
/// juggled, as character ranges; for passing patterns written per juggler, the juggler and its body colour.
#[derive(Debug, Clone, PartialEq)]
pub struct Row {
    pub site: String,
    pub throws: Vec<Range<usize>>,
    pub part: Option<Range<usize>>,
    pub juggler: Option<(usize, u32)>,
}

impl Row {
    /// A row from byte ranges of `site`.
    pub fn from_bytes(site: String, throws: &[Range<usize>], part: Option<Range<usize>>) -> Self {
        let char_at = |byte: usize| site.char_indices().take_while(|&(b, _)| b < byte).count();
        let chars = |r: &Range<usize>| char_at(r.start)..char_at(r.end).max(char_at(r.start));
        let throws = throws.iter().map(chars).collect();
        let part = part.as_ref().map(chars);
        Self {
            site,
            throws,
            part,
            juggler: None,
        }
    }

    /// The label before a juggler's row: "A ", "B ", ...
    fn label(&self) -> Option<String> {
        let (juggler, _) = self.juggler?;
        let letter = char::from_u32(65 + juggler as u32)?;
        Some(format!("{letter} "))
    }

    /// Its width in cells.
    pub fn width(&self) -> usize {
        self.label().map_or(0, |l| l.chars().count()) + self.site.chars().count()
    }

    /// The row cut to `width` cells around its first throw (or the part), an ellipsis marking each cut end.
    pub fn fit(&self, width: usize) -> Row {
        let label = self.width() - self.site.chars().count();
        let room = width.saturating_sub(label).max(1);
        let chars: Vec<char> = self.site.chars().collect();
        let n = chars.len();
        if n <= room {
            return self.clone();
        }
        let focus = self.throws.first().or(self.part.as_ref()).cloned().unwrap_or(0..0);
        let lead = room.saturating_sub(focus.len()) / 2;
        let to = (focus.start.saturating_sub(lead) + room).min(n);
        let from = to.saturating_sub(room);
        let site = (from..to)
            .map(|i| {
                if (i == from && from > 0) || (i + 1 == to && to < n) {
                    '…'
                } else {
                    chars[i]
                }
            })
            .collect();
        let shift = |r: &Range<usize>| r.start.clamp(from, to) - from..r.end.clamp(from, to) - from;
        Row {
            site,
            throws: self.throws.iter().map(shift).filter(|r| !r.is_empty()).collect(),
            part: self.part.as_ref().map(shift).filter(|r| !r.is_empty()),
            juggler: self.juggler,
        }
    }

    /// The site cut where a throw or the part starts or stops: each piece's text, whether it is thrown, and
    /// whether it is in the part.
    pub fn pieces(&self) -> Vec<(String, bool, bool)> {
        let chars: Vec<char> = self.site.chars().collect();
        let n = chars.len();
        let mut cuts = vec![0, n];
        for span in self.throws.iter().chain(self.part.iter()) {
            cuts.push(span.start.min(n));
            cuts.push(span.end.min(n));
        }
        cuts.sort_unstable();
        cuts.dedup();
        let inside = |i: usize, span: &Range<usize>| span.start <= i && i < span.end;
        cuts.windows(2)
            .map(|w| {
                let text = chars[w[0]..w[1]].iter().collect();
                let thrown = self.throws.iter().any(|t| inside(w[0], t));
                let in_part = self.part.as_ref().is_some_and(|p| inside(w[0], p));
                (text, thrown, in_part)
            })
            .collect()
    }
}

/// The overlays on the juggler's area.
pub struct Overlays<'a> {
    /// Where the pattern sits in the library, from the top category to its name; empty when it is not shown.
    pub path: &'a [String],
    /// The siteswap's rows; empty when it is not shown.
    pub rows: &'a [Row],
    /// The name of the pattern just switched to.
    pub title: Option<&'a str>,
    pub paused: bool,
}

impl Overlays<'_> {
    /// How many lines they take at the top.
    pub fn height(&self) -> u16 {
        (usize::from(!self.path.is_empty()) + self.rows.len() + usize::from(self.title.is_some())) as u16
    }

    /// The path, where it fits on a line beside the siteswap's rows: the siteswap goes first.
    fn shown_path(&self, area: Rect) -> &[String] {
        if usize::from(area.height) > self.rows.len() {
            self.path
        } else {
            &[]
        }
    }

    /// Draws them over `area`; `under` is the colour drawn in a cell of the buffer, None where the cell shows
    /// nothing (an image's cells, or lines kept free for the overlays).
    pub fn render(&self, buf: &mut Buffer, area: Rect, under: &dyn Fn(u16, u16) -> Option<Rgb>) {
        if area.width < 3 || area.height == 0 {
            return;
        }
        let under = |x: u16, y: u16| under(x, y).unwrap_or(NOTHING_UNDER);
        let put = |buf: &mut Buffer, x: u16, y: u16, text: &str, fg: Rgb, part: bool, bold: bool| {
            for (x, c) in (x..).zip(text.chars()) {
                if x >= area.right() || y >= area.bottom() {
                    return;
                }
                let below = under(x, y);
                let bg = if part { part_ground(below) } else { ground(below) };
                let mut style = Style::new().fg(rgb(fg)).bg(rgb(bg));
                if bold {
                    style = style.add_modifier(Modifier::BOLD);
                }
                // A tab or line break between a site's throws takes one cell, as the throws' places count it.
                let c = if c.is_control() { ' ' } else { c };
                buf[(x, y)].set_char(c).set_style(style);
            }
        };
        // The badge's cells at the left of the first line.
        let badge_end = area.x + PAUSED.chars().count() as u16 + 3;
        let fitted = |room: u16| -> Vec<Row> {
            let inner = usize::from(room.saturating_sub(2));
            if inner == 0 {
                return Vec::new();
            }
            self.rows.iter().map(|r| r.fit(inner)).collect()
        };
        let left_of = |width: usize| area.x + (area.width - (width as u16).min(area.width)) / 2;
        let mut rows = fitted(area.width);
        // A first line that would run under the badge is cut to stay clear of it on both sides, where there is
        // room for that.
        let narrowed = area.width.saturating_sub(2 * (badge_end - area.x));
        let clear = self.paused && narrowed >= 5;
        let path = self.shown_path(area);
        let overlaps = |rows: &[Row]| {
            rows.iter()
                .map(|r| r.width() + 2)
                .max()
                .is_some_and(|w| left_of(w) < badge_end)
        };
        if clear && path.is_empty() && overlaps(&rows) {
            rows = fitted(narrowed);
        }
        let inner = usize::from(area.width.saturating_sub(2));
        let mut y = area.y;
        if !path.is_empty() && inner > 0 {
            let mut text = path_text(path, inner);
            if clear && left_of(text.chars().count() + 2) < badge_end {
                text = path_text(path, usize::from(narrowed - 2));
            }
            let box_width = (text.chars().count() + 2) as u16;
            put(
                buf,
                left_of(usize::from(box_width)),
                y,
                &format!(" {text} "),
                WHITE,
                false,
                false,
            );
            y += 1;
        }
        if let Some(width) = rows.iter().map(Row::width).max() {
            // One box for every row, the rows from its left edge.
            let box_width = (width + 2).min(usize::from(area.width)) as u16;
            let left = left_of(usize::from(box_width));
            for row in &rows {
                if y >= area.bottom() {
                    break;
                }
                put(buf, left, y, &" ".repeat(usize::from(box_width)), WHITE, false, false);
                let mut x = left + 1;
                if let (Some(label), Some((_, color))) = (row.label(), row.juggler) {
                    let color = ((color >> 16) as u8, (color >> 8) as u8, color as u8);
                    put(buf, x, y, &label, color, false, true);
                    x += label.chars().count() as u16;
                }
                for (text, thrown, in_part) in row.pieces() {
                    put(buf, x, y, &text, if thrown { THROW } else { WHITE }, in_part, false);
                    x += text.chars().count() as u16;
                }
                y += 1;
            }
        }
        if let Some(title) = self.title.filter(|_| y < area.bottom() && inner > 0) {
            let text: String = title.chars().take(inner).collect();
            let box_width = (text.chars().count() + 2) as u16;
            let left = area.x + (area.width - box_width) / 2;
            put(buf, left, y, &format!(" {text} "), WHITE, false, false);
        }
        if self.paused {
            put(buf, area.x + 1, area.y, &format!(" {PAUSED} "), WHITE, false, false);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn row(site: &str, throw: Range<usize>, part: Option<Range<usize>>) -> Row {
        Row::from_bytes(site.to_owned(), std::slice::from_ref(&throw), part)
    }

    fn marked(row: &Row) -> String {
        row.pieces()
            .into_iter()
            .map(|(text, thrown, in_part)| match (thrown, in_part) {
                (true, true) => format!("<[{text}]>"),
                (true, false) => format!("[{text}]"),
                (false, true) => format!("<{text}>"),
                (false, false) => text,
            })
            .collect()
    }

    #[test]
    fn the_throw_and_the_part_are_cut_out() {
        assert_eq!(marked(&row("531", 1..2, None)), "5[3]1");
        assert_eq!(marked(&row("531", 0..0, None)), "531");
        assert_eq!(marked(&row("3 4 5 | 6 7", 2..3, Some(0..5))), "<3 ><[4]>< 5> | 6 7");
        assert_eq!(marked(&row("(4x,4x)", 0..7, None)), "[(4x,4x)]");
    }

    #[test]
    fn long_rows_are_cut_around_the_throw() {
        let long = row("0123456789", 5..6, None);
        assert_eq!(marked(&long.fit(5)), "…4[5]6…");
        assert_eq!(marked(&long.fit(20)), "01234[5]6789");
        assert_eq!(marked(&row("0123456789", 0..1, None).fit(5)), "[0]123…");
        assert_eq!(marked(&row("0123456789", 9..10, None).fit(5)), "…678[9]");
        let mut passing = row("4p 3 3 3", 0..2, None);
        passing.juggler = Some((1, 0xff0000));
        assert_eq!(passing.label().as_deref(), Some("B "));
        assert_eq!(passing.width(), 10);
        assert_eq!(passing.fit(6).site, "4p …");
    }

    #[test]
    fn byte_ranges_become_character_ranges() {
        let r = row("é531", 3..4, None);
        assert_eq!(r.throws, vec![2..3]);
        assert_eq!(marked(&r), "é5[3]1");
    }

    #[test]
    fn the_grounds_are_the_web_colours() {
        assert_eq!(ground((200, 100, 0)), (110, 55, 0));
        assert_eq!(part_ground((0, 0, 0)), (56, 15, 15));
        assert_eq!(blend(THROW, (0, 0, 0), 1.0), THROW);
    }

    #[test]
    fn overlays_draw_at_the_top() {
        let area = Rect::new(0, 0, 20, 4);
        let mut buf = Buffer::empty(area);
        let rows = [row("531", 1..2, None)];
        let overlays = Overlays {
            path: &[],
            rows: &rows,
            title: Some("Cascade"),
            paused: true,
        };
        assert_eq!(overlays.height(), 2);
        overlays.render(&mut buf, area, &|_, _| Some((0, 0, 0)));
        let line = |y: u16| (0..20).map(|x| buf[(x, y)].symbol().to_owned()).collect::<String>();
        assert_eq!(line(0), format!("  {PAUSED}    531         "));
        assert_eq!(line(1), "      Cascade       ");
        assert_eq!(buf[(9, 0)].fg, Color::Rgb(0xff, 0x44, 0x44), "the throw");
        assert_eq!(buf[(8, 0)].fg, Color::Rgb(0xff, 0xff, 0xff));
        assert_eq!(buf[(8, 0)].bg, Color::Rgb(0, 0, 0));
    }

    #[test]
    fn narrow_stages_and_odd_separators() {
        let mut passing = row("3p\t3", 0..2, None);
        passing.juggler = Some((0, 0xffffff));
        let rows = [passing];
        for width in 0..8 {
            for paused in [false, true] {
                let area = Rect::new(2, 0, width, 2);
                let mut buf = Buffer::empty(Rect::new(0, 0, 12, 2));
                let overlays = Overlays {
                    path: &[],
                    rows: &rows,
                    title: Some("Title"),
                    paused,
                };
                overlays.render(&mut buf, area, &|_, _| None);
            }
        }
        let area = Rect::new(0, 0, 12, 1);
        let mut buf = Buffer::empty(area);
        let overlays = Overlays {
            path: &[],
            rows: &rows,
            title: None,
            paused: false,
        };
        overlays.render(&mut buf, area, &|_, _| None);
        let line: String = (0..12).map(|x| buf[(x, 0)].symbol().to_owned()).collect();
        assert_eq!(line, "   A 3p 3   ", "a tab takes one cell");
    }

    #[test]
    fn the_paused_badge_keeps_clear_of_the_siteswap() {
        let area = Rect::new(0, 0, 24, 1);
        let rows = [row("01234567890123456789", 10..11, None)];
        let mut buf = Buffer::empty(area);
        let overlays = Overlays {
            path: &[],
            rows: &rows,
            title: None,
            paused: true,
        };
        overlays.render(&mut buf, area, &|_, _| None);
        let line: String = (0..24).map(|x| buf[(x, 0)].symbol().to_owned()).collect();
        assert_eq!(line, format!("  {PAUSED}  …6789012345…      "));
    }

    fn path(parts: &[&str]) -> Vec<String> {
        parts.iter().map(|p| p.to_string()).collect()
    }

    #[test]
    fn long_paths_lose_their_start_and_keep_the_name() {
        let p = path(&["Passing", "2 jugglers", "6 clubs", "Why not"]);
        assert_eq!(path_text(&p, 80), "Passing › 2 jugglers › 6 clubs › Why not");
        assert_eq!(path_text(&p, 20), "…› 6 clubs › Why not");
        assert_eq!(path_text(&p, 8), "…Why not");
        assert_eq!(path_text(&p, 7), "Why not", "only the name");
        assert_eq!(path_text(&p, 6), "Why n…", "the name cut at its end");
        assert_eq!(path_text(&p, 3), "Wh…");
        assert_eq!(path_text(&path(&["Cascade"]), 10), "Cascade");
    }

    #[test]
    fn the_path_goes_above_the_siteswap() {
        let area = Rect::new(0, 0, 30, 3);
        let mut buf = Buffer::empty(area);
        let rows = [row("531", 1..2, None)];
        let p = path(&["Siteswaps", "3 objects", "531"]);
        let overlays = Overlays {
            path: &p,
            rows: &rows,
            title: None,
            paused: false,
        };
        assert_eq!(overlays.height(), 2);
        overlays.render(&mut buf, area, &|_, _| Some((0, 0, 0)));
        let line = |y: u16| (0..30).map(|x| buf[(x, y)].symbol().to_owned()).collect::<String>();
        assert_eq!(line(0), " Siteswaps › 3 objects › 531  ");
        assert_eq!(line(1), "             531              ");
        assert_eq!(buf[(14, 1)].fg, Color::Rgb(0xff, 0x44, 0x44), "the throw");

        let short = Rect::new(0, 0, 30, 1);
        let mut buf = Buffer::empty(short);
        overlays.render(&mut buf, short, &|_, _| Some((0, 0, 0)));
        let line: String = (0..30).map(|x| buf[(x, 0)].symbol().to_owned()).collect();
        assert_eq!(line, "             531              ", "no room for both: the siteswap");
    }

    #[test]
    fn the_paused_badge_keeps_clear_of_the_path() {
        let area = Rect::new(0, 0, 30, 2);
        let mut buf = Buffer::empty(area);
        let rows = [row("01234567890123456789012", 10..11, None)];
        let p = path(&["Siteswaps", "3 objects", "Cascade"]);
        let overlays = Overlays {
            path: &p,
            rows: &rows,
            title: None,
            paused: true,
        };
        overlays.render(&mut buf, area, &|_, _| None);
        let line = |y: u16| (0..30).map(|x| buf[(x, y)].symbol().to_owned()).collect::<String>();
        assert_eq!(line(0), format!("  {PAUSED}  …objects › Cascade      "));
        assert!(
            line(1).contains("0123"),
            "the siteswap below, under the badge's line: {}",
            line(1)
        );
    }
}
