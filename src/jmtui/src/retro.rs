//! Frames as ASCII art in the manner of aajm, the aalib port of JuggleMaster (`legacy/aajm`): the flat 2D view in
//! grey, the juggler dim and the objects bright, each cell showing 2x2 pixels as the printable character whose
//! four quarters match them best (aalib's way): in the terminal's own colours or a phosphor screen's, optionally
//! dithered as aalib dithers, and optionally each character in the picture's colour as libcaca draws.

use std::sync::OnceLock;

use ratatui::buffer::Buffer;
use ratatui::layout::Rect;
use ratatui::style::{Color, Style};
use ratatui::widgets::Widget;

use crate::engine::Frame;

/// The juggler's grey and the objects', as aajm draws them.
pub const JUGGLER: u8 = 64;
pub const OBJECT: u8 = 255;

/// The least of a pixel's channels where it is the juggler's white, in colour; drawn without multisampling, the
/// flat view's juggler is white to the pixel.
pub const WHITE: u8 = 0xf0;

/// A cell's height over its width when the terminal does not say.
const CELL_ASPECT: f64 = 2.0;

/// The characters to choose from: printable ASCII.
const FIRST: u8 = b' ';
const LAST: u8 = b'~';

/// Levels per quarter in the lookup table.
const LEVELS: usize = 16;

/// What the characters are drawn on.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Screen {
    /// The terminal's own colours.
    #[default]
    Terminal,
    /// A green phosphor monitor's (P1).
    Green,
    /// An amber phosphor monitor's (P3).
    Amber,
}

impl Screen {
    pub const ALL: [Self; 3] = [Self::Terminal, Self::Green, Self::Amber];

    /// Its name in app.json.
    pub fn id(self) -> &'static str {
        match self {
            Self::Terminal => "terminal",
            Self::Green => "green",
            Self::Amber => "amber",
        }
    }

    pub fn of(id: &str) -> Option<Self> {
        Self::ALL.into_iter().find(|s| s.id() == id)
    }

    /// The phosphor's full glow, its dim glow (aajm's juggler grey) and the glass between the characters; None
    /// for the terminal's colours.
    pub fn phosphor(self) -> Option<([u8; 3], [u8; 3], [u8; 3])> {
        match self {
            Self::Terminal => None,
            Self::Green => Some(([0x33, 0xff, 0x33], [0x1a, 0x99, 0x1a], [0x05, 0x12, 0x05])),
            Self::Amber => Some(([0xff, 0xb0, 0x00], [0x99, 0x66, 0x00], [0x12, 0x0b, 0x02])),
        }
    }

    /// Plain text on the screen, such as aajm's top line.
    pub fn text_style(self) -> Style {
        match self.phosphor() {
            Some((full, _, glass)) => Style::reset().fg(rgb(full)).bg(rgb(glass)),
            None => Style::reset(),
        }
    }
}

/// How retro draws.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Options {
    pub screen: Screen,
    /// Floyd–Steinberg dithering, as aalib's, before the characters are chosen.
    pub dither: bool,
    /// Each character in the picture's colour (libcaca's colour ASCII) rather than one colour (aajm's).
    pub color: bool,
}

fn rgb(c: [u8; 3]) -> Color {
    Color::Rgb(c[0], c[1], c[2])
}

/// The frame size for `cols` x `rows` cells: two pixels across a cell and, so that the figure keeps its shape, as
/// many down as make square pixels, which the quarters then take two rows of.
pub fn frame_size(cols: u16, rows: u16, cell: Option<(u16, u16)>) -> (u32, u32) {
    let aspect = cell.map_or(CELL_ASPECT, |(w, h)| f64::from(h) / f64::from(w));
    let width = u32::from(cols) * 2;
    let height = (f64::from(rows) * aspect).round() as u32 * 2;
    (width.max(1), height.max(1))
}

/// A pixel of the flat view in aajm's grey: the juggler's white lines dim, a coloured object bright, the rest
/// black.
pub fn grey([r, g, b]: [u8; 3]) -> u8 {
    let (lo, hi) = (r.min(g).min(b), r.max(g).max(b));
    if hi < 64 {
        0
    } else if u16::from(lo) * 2 >= u16::from(hi) {
        JUGGLER
    } else {
        OBJECT
    }
}

/// A pixel of the flat view in colour, where the objects keep the link's colours (some of them greys): only the
/// juggler's white is the juggler.
pub fn grey_in_color([r, g, b]: [u8; 3]) -> u8 {
    let (lo, hi) = (r.min(g).min(b), r.max(g).max(b));
    if hi < 64 {
        0
    } else if lo >= WHITE {
        JUGGLER
    } else {
        OBJECT
    }
}

/// Each cell's quarters (top left, top right, bottom left, bottom right) of `cols` x `rows` cells, row by row:
/// the brightest grey in each, so that a line a pixel wide keeps its brightness. With `colors`, each cell's colour
/// too: the mean of its pixels of the brightest grey, so an object shows in its own colour over the juggler (and
/// the pixels' greys by [`grey_in_color`]).
pub fn quarters(
    frame: &Frame,
    cols: usize,
    rows: usize,
    out: &mut Vec<[u8; 4]>,
    mut colors: Option<&mut Vec<[u8; 3]>>,
) {
    out.clear();
    if let Some(colors) = colors.as_deref_mut() {
        colors.clear();
    }
    let (fw, fh) = (frame.width as usize, frame.height as usize);
    if fw == 0 || fh == 0 {
        out.resize(cols * rows, [0; 4]);
        if let Some(colors) = colors {
            colors.resize(cols * rows, [0; 3]);
        }
        return;
    }
    let grey = if colors.is_some() { grey_in_color } else { grey };
    let span = |i: usize, n: usize, of: usize| {
        let start = i * of / n;
        let end = ((i + 1) * of / n).max(start + 1).min(of);
        start.min(of - 1)..end
    };
    let pixels = frame.rgba.as_chunks::<4>().0;
    let brightest = |x: usize, y: usize| {
        let mut most = 0;
        for row in span(y, rows * 2, fh) {
            for p in &pixels[row * fw..][span(x, cols * 2, fw)] {
                most = most.max(grey([p[0], p[1], p[2]]));
            }
        }
        most
    };
    let color = |cx: usize, cy: usize, grey_of: u8| {
        let (mut sum, mut n) = ([0u32; 3], 0);
        for row in span(cy, rows, fh) {
            for p in &pixels[row * fw..][span(cx, cols, fw)] {
                if grey([p[0], p[1], p[2]]) == grey_of {
                    (0..3).for_each(|i| sum[i] += u32::from(p[i]));
                    n += 1;
                }
            }
        }
        sum.map(|s| (s + n / 2).checked_div(n).unwrap_or(0) as u8)
    };
    for cy in 0..rows {
        for cx in 0..cols {
            let (x, y) = (cx * 2, cy * 2);
            let q = [
                brightest(x, y),
                brightest(x + 1, y),
                brightest(x, y + 1),
                brightest(x + 1, y + 1),
            ];
            out.push(q);
            if let Some(colors) = colors.as_deref_mut() {
                let most = q.into_iter().max().unwrap_or(0);
                colors.push(if most == 0 { [0; 3] } else { color(cx, cy, most) });
            }
        }
    }
}

/// How bright each quarter of each character is, the brightest quarter of any being 255. The font's characters
/// take its first seven columns and rows, so the quarters meet in the middle of those, a pixel on the middle
/// column or row counting half to each side.
fn glyph_quarters() -> Vec<(char, [f32; 4])> {
    let share = |i: usize, second: bool| match (i.cmp(&3), second) {
        (std::cmp::Ordering::Equal, _) => 0.5,
        (std::cmp::Ordering::Less, false) | (std::cmp::Ordering::Greater, true) => 1.0,
        _ => 0.0,
    };
    let lit = |c: u8, q: usize| {
        let rows = font8x8::legacy::BASIC_LEGACY[usize::from(c)];
        let (right, bottom) = (q % 2 == 1, q >= 2);
        let mut ink = 0.0;
        for (y, row) in rows.iter().enumerate() {
            for x in 0..8 {
                if row & (1 << x) != 0 {
                    ink += share(x, right) * share(y, bottom);
                }
            }
        }
        ink
    };
    let inks: Vec<(char, [f32; 4])> = (FIRST..=LAST)
        .map(|c| (char::from(c), [0, 1, 2, 3].map(|q| lit(c, q))))
        .collect();
    let most = inks.iter().flat_map(|(_, q)| q.iter().copied()).fold(1.0, f32::max);
    inks.into_iter()
        .map(|(c, q)| (c, q.map(|ink| ink * 255.0 / most)))
        .collect()
}

/// The character closest to four quarters' greys: the smallest sum of the quarters' squared differences, the
/// difference in the whole cell's brightness counting as well; the first such in ASCII order. A space only for
/// nothing at all, so that the faintest line still shows.
fn closest(glyphs: &[(char, [f32; 4])], want: [f32; 4]) -> char {
    if want == [0.0; 4] {
        return ' ';
    }
    let distance = |q: &[f32; 4]| {
        let d: [f32; 4] = std::array::from_fn(|i| q[i] - want[i]);
        let total: f32 = d.iter().sum();
        d.iter().map(|x| x * x).sum::<f32>() + total * total / 2.0
    };
    let mut best = ('.', f32::MAX);
    for (c, q) in glyphs.iter().filter(|(c, _)| *c != ' ') {
        let dist = distance(q);
        if dist < best.1 {
            best = (*c, dist);
        }
    }
    best.0
}

/// The character for every four quarters, each quarter in `LEVELS` steps.
fn table() -> &'static [u8] {
    static TABLE: OnceLock<Vec<u8>> = OnceLock::new();
    TABLE.get_or_init(|| {
        let glyphs = glyph_quarters();
        let level = |i: usize| (i * 255 / (LEVELS - 1)) as f32;
        (0..LEVELS.pow(4))
            .map(|i| {
                let want = [0, 1, 2, 3].map(|q| level(i / LEVELS.pow(q) % LEVELS));
                closest(&glyphs, want) as u8
            })
            .collect()
    })
}

/// The character for a cell's four quarters.
pub fn glyph(quarters: [u8; 4]) -> char {
    let step = |v: u8| (usize::from(v) * (LEVELS - 1) + 127) / 255;
    let index: usize = (0..4).map(|q| step(quarters[q]) * LEVELS.pow(q as u32)).sum();
    char::from(table()[index])
}

/// How bright a character's quarters are together (four times its mean), by character from the space on.
fn inks() -> &'static [f32] {
    static INKS: OnceLock<Vec<f32>> = OnceLock::new();
    INKS.get_or_init(|| glyph_quarters().iter().map(|(_, q)| q.iter().sum()).collect())
}

/// The characters for cells of quarters, `cols` to a row. Dithered, the difference between what a cell wants
/// and what its character shows is spread over the cells after it as aalib's Floyd–Steinberg does (7/16 right,
/// 3/16 down left, 5/16 down, 1/16 down right), to the cells with anything in them, so the empty ones stay
/// empty.
pub fn glyphs(quarters: &[[u8; 4]], cols: usize, dither: bool, out: &mut Vec<u8>) {
    out.clear();
    if !dither {
        out.extend(quarters.iter().map(|&q| glyph(q) as u8));
        return;
    }
    let rows = quarters.len() / cols.max(1);
    // Two rows of carried error, this one and the next, a cell either side to spare.
    let mut error = vec![[0f32; 2]; cols + 2];
    let inks = inks();
    for y in 0..rows {
        for e in &mut error {
            *e = [e[1], 0.0];
        }
        for x in 0..cols {
            let q = quarters[y * cols + x];
            if q == [0; 4] {
                out.push(b' ');
                continue;
            }
            let carried = error[x + 1][0] / 4.0;
            let want = q.map(|v| (f32::from(v) + carried).clamp(0.0, 255.0) as u8);
            let c = glyph(want);
            out.push(c as u8);
            let wanted: f32 = want.iter().map(|&v| f32::from(v)).sum();
            let e = wanted - inks[usize::from(c as u8 - FIRST)];
            error[x + 2][0] += e * 7.0 / 16.0;
            error[x][1] += e * 3.0 / 16.0;
            error[x + 1][1] += e * 5.0 / 16.0;
            error[x + 2][1] += e / 16.0;
        }
    }
}

/// Cells drawn as their characters, `width` to a row, on the options' screen: on a phosphor screen the objects
/// glow fully and the juggler dimly; in colour, each character takes its cell's colour (on a phosphor screen, its
/// brightness).
pub struct Retro<'a> {
    pub quarters: &'a [[u8; 4]],
    /// The characters, from [`glyphs`].
    pub glyphs: &'a [u8],
    /// Each cell's colour, for colour.
    pub colors: &'a [[u8; 3]],
    pub width: usize,
    pub options: Options,
}

impl Retro<'_> {
    fn style(&self, i: usize) -> Style {
        let o = self.options;
        let quarters = self.quarters.get(i).copied().unwrap_or_default();
        let bright = quarters.contains(&OBJECT);
        let color = self.colors.get(i).copied().filter(|_| o.color && quarters != [0; 4]);
        match (o.screen.phosphor(), color) {
            (None, None) => Style::reset(),
            // The juggler in the terminal's own colour, which shows on any ground.
            (None, Some(_)) if !bright => Style::reset(),
            (None, Some(c)) => Style::reset().fg(rgb(c)),
            (Some((full, dim, glass)), None) => Style::reset().fg(rgb(if bright { full } else { dim })).bg(rgb(glass)),
            (Some((full, dim, glass)), Some(c)) => {
                // A monochrome monitor shows a colour by its brightness, no dimmer than the dim glow.
                let luma = (2 * u32::from(c[0]) + 5 * u32::from(c[1]) + u32::from(c[2])) as f32 / (8.0 * 255.0);
                let lo = f32::from(dim[1]) / f32::from(full[1].max(1));
                let k = luma.max(lo);
                Style::reset()
                    .fg(rgb(full.map(|v| (f32::from(v) * k).round() as u8)))
                    .bg(rgb(glass))
            }
        }
    }
}

impl Widget for Retro<'_> {
    fn render(self, area: Rect, buf: &mut Buffer) {
        let rows = self.glyphs.len() / self.width.max(1);
        let mut text = [0; 4];
        for y in 0..(area.height as usize).min(rows) {
            for x in 0..(area.width as usize).min(self.width) {
                let i = y * self.width + x;
                let c = char::from(self.glyphs[i]);
                buf[(area.x + x as u16, area.y + y as u16)]
                    .set_symbol(c.encode_utf8(&mut text))
                    .set_style(self.style(i));
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn frame(width: u32, height: u32, pixel: impl Fn(u32, u32) -> [u8; 3]) -> Frame {
        let rgba = (0..height)
            .flat_map(|y| (0..width).map(move |x| (x, y)))
            .flat_map(|(x, y)| {
                let [r, g, b] = pixel(x, y);
                [r, g, b, 255]
            })
            .collect();
        Frame { width, height, rgba }
    }

    #[test]
    fn frame_sizes_give_square_pixels() {
        assert_eq!(frame_size(80, 24, None), (160, 96));
        assert_eq!(frame_size(80, 24, Some((10, 20))), (160, 96));
        assert_eq!(frame_size(100, 30, Some((10, 15))), (200, 90));
        assert_eq!(frame_size(0, 0, None), (1, 1));
    }

    #[test]
    fn the_juggler_is_dim_and_the_objects_bright() {
        assert_eq!(grey([0, 0, 0]), 0);
        assert_eq!(grey([20, 30, 40]), 0, "faint");
        assert_eq!(grey([255, 255, 255]), JUGGLER);
        assert_eq!(grey([128, 128, 128]), JUGGLER, "a smoothed line");
        for object in [
            [255, 0, 0],
            [0, 255, 0],
            [255, 255, 0],
            [0, 0, 255],
            [255, 0, 255],
            [0, 255, 255],
        ] {
            assert_eq!(grey(object), OBJECT, "{object:?}");
        }
    }

    #[test]
    fn quarters_take_the_brightest_pixel() {
        // One cell of 2x4 pixels: a white pixel in the top left quarter's lower row, a red one at the bottom right.
        let f = frame(2, 4, |x, y| match (x, y) {
            (0, 1) => [255, 255, 255],
            (1, 3) => [255, 0, 0],
            _ => [0, 0, 0],
        });
        let mut out = Vec::new();
        quarters(&f, 1, 1, &mut out, None);
        assert_eq!(out, vec![[JUGGLER, 0, 0, OBJECT]]);
        quarters(&Frame::default(), 2, 1, &mut out, None);
        assert_eq!(out, vec![[0; 4]; 2]);
    }

    #[test]
    fn cells_take_the_colour_of_their_brightest_pixels() {
        // Two cells: white juggler with a red object over it, then the juggler alone; then an empty cell.
        let f = frame(6, 4, |x, y| match (x, y) {
            (0, 0) | (1, 1) | (2, 2) => [255, 255, 255],
            (1, 3) => [255, 0, 0],
            (0, 3) => [200, 0, 0],
            _ => [0, 0, 0],
        });
        let (mut out, mut colors) = (Vec::new(), Vec::new());
        quarters(&f, 3, 1, &mut out, Some(&mut colors));
        assert_eq!(out.len(), 3);
        assert_eq!(colors, vec![[228, 0, 0], [255, 255, 255], [0, 0, 0]]);
    }

    #[test]
    fn in_colour_only_white_is_the_juggler() {
        assert_eq!(grey_in_color([255, 255, 255]), JUGGLER);
        assert_eq!(grey_in_color([0xa3, 0xa3, 0xa3]), OBJECT, "a grey object");
        assert_eq!(grey_in_color([0xc0, 0x84, 0xfc]), OBJECT, "lavender");
        assert_eq!(grey_in_color([20, 20, 20]), 0);
        // A grey ball over the juggler's white: the ball's colour.
        let f = frame(2, 2, |x, _| if x == 0 { [255; 3] } else { [0xa3; 3] });
        let (mut out, mut colors) = (Vec::new(), Vec::new());
        quarters(&f, 1, 1, &mut out, Some(&mut colors));
        assert_eq!(
            (out, colors),
            (vec![[JUGGLER, OBJECT, JUGGLER, OBJECT]], vec![[0xa3; 3]])
        );
    }

    #[test]
    fn dithering_spreads_the_difference() {
        // A field of a grey between two characters' inks: plain, every cell takes the same character; dithered,
        // they mix, and the mean ink comes nearer the grey wanted.
        let (cols, rows) = (16, 8);
        let want = [110u8; 4];
        let field = vec![want; cols * rows];
        let (mut plain, mut dithered) = (Vec::new(), Vec::new());
        glyphs(&field, cols, false, &mut plain);
        glyphs(&field, cols, true, &mut dithered);
        assert!(plain.iter().all(|&c| c == plain[0]));
        let kinds: std::collections::BTreeSet<u8> = dithered.iter().copied().collect();
        assert!(kinds.len() > 1, "{:?}", String::from_utf8_lossy(&dithered));
        let mean = |cs: &[u8]| cs.iter().map(|&c| inks()[usize::from(c - FIRST)]).sum::<f32>() / cs.len() as f32;
        let wanted = 440.0;
        assert!(
            (mean(&dithered) - wanted).abs() < (mean(&plain) - wanted).abs(),
            "{} {}",
            mean(&dithered),
            mean(&plain)
        );
        // Empty cells stay empty, and an empty frame is all spaces.
        let mut sparse = vec![[0u8; 4]; cols * rows];
        sparse[0] = [JUGGLER; 4];
        glyphs(&sparse, cols, true, &mut dithered);
        assert!(dithered[1..].iter().all(|&c| c == b' '));
        assert_ne!(dithered[0], b' ');
    }

    #[test]
    fn phosphor_screens_glow() {
        let quarters = [[OBJECT, 0, 0, 0], [JUGGLER; 4], [0; 4]];
        let mut glyph_bytes = Vec::new();
        glyphs(&quarters, 3, false, &mut glyph_bytes);
        let colors = [[255, 0, 0], [255, 255, 255], [0, 0, 0]];
        let draw = |options: Options| {
            let area = Rect::new(0, 0, 3, 1);
            let mut buf = Buffer::empty(area);
            Retro {
                quarters: &quarters,
                glyphs: &glyph_bytes,
                colors: &colors,
                width: 3,
                options,
            }
            .render(area, &mut buf);
            buf
        };
        let (full, dim, glass) = Screen::Green.phosphor().unwrap();
        let green = draw(Options {
            screen: Screen::Green,
            ..Options::default()
        });
        assert_eq!(
            (green[(0, 0)].fg, green[(0, 0)].bg),
            (rgb(full), rgb(glass)),
            "an object"
        );
        assert_eq!(green[(1, 0)].fg, rgb(dim), "the juggler");
        assert_eq!(
            (green[(2, 0)].symbol(), green[(2, 0)].bg),
            (" ", rgb(glass)),
            "the glass"
        );
        let caca = draw(Options {
            color: true,
            ..Options::default()
        });
        assert_eq!(
            (caca[(0, 0)].fg, caca[(0, 0)].bg),
            (Color::Rgb(255, 0, 0), Color::Reset)
        );
        assert_eq!(caca[(1, 0)].fg, Color::Reset, "the juggler in the terminal's colour");
        assert_eq!(caca[(2, 0)].fg, Color::Reset, "nothing to colour");
        let amber_caca = draw(Options {
            screen: Screen::Amber,
            dither: false,
            color: true,
        });
        let (full, ..) = Screen::Amber.phosphor().unwrap();
        assert_eq!(amber_caca[(1, 0)].fg, rgb(full), "white glows fully");
        let Color::Rgb(r, ..) = amber_caca[(0, 0)].fg else {
            panic!("a colour");
        };
        assert!(r < full[0] && r > full[0] / 2, "red glows dimmer: {r}");
        for screen in Screen::ALL {
            assert_eq!(Screen::of(screen.id()), Some(screen));
        }
    }

    #[test]
    fn glyphs_match_the_quarters() {
        assert_eq!(glyph([0; 4]), ' ');
        // A filled object takes one of the densest characters.
        let full = glyph([OBJECT; 4]);
        assert!("@#MWBN&%8".contains(full), "{full:?}");
        // A dim line along the top, the bottom, or down one side.
        let top = glyph([JUGGLER, JUGGLER, 0, 0]);
        let bottom = glyph([0, 0, JUGGLER, JUGGLER]);
        let left = glyph([JUGGLER, 0, JUGGLER, 0]);
        assert!("\"'`^~-*".contains(top), "{top:?}");
        assert!("_.,-=".contains(bottom), "{bottom:?}");
        assert!("|!([{lI:;".contains(left), "{left:?}");
        // A dim cell is lighter than a bright one; a dim corner still shows.
        assert_ne!(glyph([JUGGLER, 0, 0, 0]), ' ');
        assert_ne!(glyph([0, 0, 0, JUGGLER]), ' ');
        let (dim, bright) = (glyph([JUGGLER; 4]), glyph([OBJECT; 4]));
        let ink = |c: char| {
            font8x8::legacy::BASIC_LEGACY[c as usize]
                .iter()
                .map(|r| r.count_ones())
                .sum::<u32>()
        };
        assert!(ink(dim) < ink(bright), "{dim:?} {bright:?}");
        // Only printable ASCII.
        for q in [[10, 200, 30, 90], [255, 0, 255, 0], [64, 255, 64, 0]] {
            let c = glyph(q);
            assert!(c.is_ascii_graphic() || c == ' ', "{c:?}");
        }
    }

    #[test]
    fn cells_show_their_glyphs_in_the_terminals_colours() {
        let quarters = [[0; 4], [OBJECT; 4]];
        let mut glyph_bytes = Vec::new();
        glyphs(&quarters, 2, false, &mut glyph_bytes);
        let area = Rect::new(1, 1, 2, 1);
        let mut buf = Buffer::empty(Rect::new(0, 0, 4, 2));
        Retro {
            quarters: &quarters,
            glyphs: &glyph_bytes,
            colors: &[],
            width: 2,
            options: Options::default(),
        }
        .render(area, &mut buf);
        assert_eq!(buf[(1, 1)].symbol(), " ");
        assert_eq!(buf[(2, 1)].symbol(), glyph([OBJECT; 4]).to_string());
        assert_eq!((buf[(2, 1)].fg, buf[(2, 1)].bg), (Color::Reset, Color::Reset));
        assert_eq!(buf[(0, 0)].symbol(), " ");
    }
}
