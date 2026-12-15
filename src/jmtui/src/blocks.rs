//! Frames as sextants (2x3 sub-pixels a cell, Unicode 13's Symbols for Legacy Computing) or octants (2x4, Unicode
//! 16's): each cell shows its sub-pixels in two colours, the character's ink in one and its ground in the other.
//! Ghostty draws these characters itself; elsewhere they come from the font.

use std::sync::OnceLock;

use ratatui::buffer::Buffer;
use ratatui::layout::Rect;
use ratatui::style::Color;
use ratatui::widgets::Widget;

use crate::halfblock;

/// Frame pixels across a cell; the frame is averaged down to the sub-pixels, which smooths edges.
const SUPERSAMPLE: u32 = 4;

/// Sub-pixels whose colours are this close (squared RGB distance) are one colour.
const SAME: i32 = 3 * 8 * 8;

/// How a cell is split.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Kind {
    Sextants,
    Octants,
}

impl Kind {
    /// Sub-pixel rows in a cell (always two across).
    pub fn rows(self) -> usize {
        match self {
            Self::Sextants => 3,
            Self::Octants => 4,
        }
    }

    /// The character whose ink is a pattern of sub-pixels: bit `i` is the `i`-th sub-pixel in reading order (the
    /// standard's sextant or octant `i + 1`).
    pub fn symbol(self, pattern: u8) -> char {
        match self {
            Self::Sextants => sextants()[usize::from(pattern & 0x3f)],
            Self::Octants => octants()[usize::from(pattern)],
        }
    }
}

/// The patterns the sextant block leaves to older characters.
const SEXTANT_OTHERS: [(u8, char); 4] = [(0, ' '), (0b01_0101, '▌'), (0b10_1010, '▐'), (0b11_1111, '█')];

/// The patterns the octant block leaves to older characters: the space, block elements, quadrants and the Legacy
/// Computing blocks of a quarter cell.
const OCTANT_OTHERS: [(u8, char); 26] = [
    (0x00, ' '),
    (0x01, '\u{1CEA8}'), // LEFT HALF UPPER ONE QUARTER BLOCK
    (0x02, '\u{1CEAB}'), // RIGHT HALF UPPER ONE QUARTER BLOCK
    (0x03, '\u{1FB82}'), // UPPER ONE QUARTER BLOCK
    (0x05, '▘'),
    (0x0a, '▝'),
    (0x0f, '▀'),
    (0x14, '\u{1FBE6}'), // MIDDLE LEFT ONE QUARTER BLOCK
    (0x28, '\u{1FBE7}'), // MIDDLE RIGHT ONE QUARTER BLOCK
    (0x3f, '\u{1FB85}'), // UPPER THREE QUARTERS BLOCK
    (0x40, '\u{1CEA3}'), // LEFT HALF LOWER ONE QUARTER BLOCK
    (0x50, '▖'),
    (0x55, '▌'),
    (0x5a, '▞'),
    (0x5f, '▛'),
    (0x80, '\u{1CEA0}'), // RIGHT HALF LOWER ONE QUARTER BLOCK
    (0xa0, '▗'),
    (0xa5, '▚'),
    (0xaa, '▐'),
    (0xaf, '▜'),
    (0xc0, '▂'),
    (0xf0, '▄'),
    (0xf5, '▙'),
    (0xfa, '▟'),
    (0xfc, '▆'),
    (0xff, '█'),
];

/// A block's characters by pattern: those `others` name, and the rest in order from `first`, as the standard
/// numbers them.
fn table<const N: usize>(others: &[(u8, char)], first: u32) -> [char; N] {
    let mut next = first;
    std::array::from_fn(|p| match others.iter().find(|(o, _)| usize::from(*o) == p) {
        Some((_, c)) => *c,
        None => {
            next += 1;
            char::from_u32(next - 1).unwrap_or(' ')
        }
    })
}

fn sextants() -> &'static [char; 64] {
    static TABLE: OnceLock<[char; 64]> = OnceLock::new();
    TABLE.get_or_init(|| table(&SEXTANT_OTHERS, 0x1FB00))
}

fn octants() -> &'static [char; 256] {
    static TABLE: OnceLock<[char; 256]> = OnceLock::new();
    TABLE.get_or_init(|| table(&OCTANT_OTHERS, 0x1CD00))
}

/// The frame size for `cols` x `rows` cells, undistorted.
pub fn frame_size(cols: u16, rows: u16, cell: Option<(u16, u16)>) -> (u32, u32) {
    halfblock::frame_size_across(cols, rows, cell, SUPERSAMPLE)
}

/// A cell: its pattern of sub-pixels in `ink`, the rest in `ground`.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct Cell {
    pub pattern: u8,
    pub ink: [u8; 3],
    pub ground: [u8; 3],
}

impl Cell {
    /// The cell's mean colour, for what is drawn over it.
    pub fn mean(&self, kind: Kind) -> [u8; 3] {
        let n = (2 * kind.rows()) as u32;
        let inked = self.pattern.count_ones().min(n);
        std::array::from_fn(|i| {
            ((u32::from(self.ink[i]) * inked + u32::from(self.ground[i]) * (n - inked) + n / 2) / n) as u8
        })
    }
}

fn distance(a: [i32; 3], b: [i32; 3]) -> i32 {
    (0..3).map(|i| (a[i] - b[i]).pow(2)).sum()
}

fn luma(c: [i32; 3]) -> i32 {
    2 * c[0] + 5 * c[1] + c[2]
}

/// The two colours and the pattern that show a cell's sub-pixels best (in reading order): its two most different
/// sub-pixels start two groups, each sub-pixel joins the nearer group's mean, twice over (2-means); the brighter
/// group is the ink. A cell of about one colour is all ground.
pub fn fit(sub: &[[u8; 3]]) -> Cell {
    let mut all_px = [[0i32; 3]; 8];
    let n = sub.len().min(8);
    for (to, from) in all_px.iter_mut().zip(sub) {
        *to = from.map(i32::from);
    }
    let px = &all_px[..n];
    let mean_of = |mask: u32, ink: bool| {
        let mut sum = [0; 3];
        let mut n = 0;
        for (i, p) in px.iter().enumerate() {
            if (mask >> i & 1 == 1) == ink {
                (0..3).for_each(|c| sum[c] += p[c]);
                n += 1;
            }
        }
        (n > 0).then(|| sum.map(|s| (s + n / 2) / n))
    };
    let (mut far, mut a, mut b) = (-1, 0, 0);
    for i in 0..px.len() {
        for j in i + 1..px.len() {
            let d = distance(px[i], px[j]);
            if d > far {
                (far, a, b) = (d, i, j);
            }
        }
    }
    let all = mean_of(0, false).unwrap_or_default().map(|c| c as u8);
    if far < SAME {
        return Cell {
            pattern: 0,
            ink: all,
            ground: all,
        };
    }
    let (mut ground, mut ink) = (px[a], px[b]);
    let mut mask = 0u32;
    for _ in 0..2 {
        mask = px
            .iter()
            .enumerate()
            .filter(|(_, p)| distance(**p, ink) < distance(**p, ground))
            .fold(0, |m, (i, _)| m | 1 << i);
        match (mean_of(mask, false), mean_of(mask, true)) {
            (Some(g), Some(i)) => (ground, ink) = (g, i),
            _ => break,
        }
    }
    let full = (1u32 << px.len()) - 1;
    if mask == 0 || mask == full {
        return Cell {
            pattern: 0,
            ink: all,
            ground: all,
        };
    }
    if luma(ink) < luma(ground) {
        (ink, ground) = (ground, ink);
        mask ^= full;
    }
    Cell {
        pattern: mask as u8,
        ink: ink.map(|c| c as u8),
        ground: ground.map(|c| c as u8),
    }
}

/// Each cell of `cols` x `rows` fitted from `pixels`, which are 2·cols across and `kind.rows()`·rows down.
pub fn fit_all(pixels: &[[u8; 3]], cols: usize, rows: usize, kind: Kind, out: &mut Vec<Cell>) {
    out.clear();
    let k = kind.rows();
    let width = cols * 2;
    let mut sub = [[0u8; 3]; 8];
    for cy in 0..rows {
        for cx in 0..cols {
            for r in 0..k {
                let row = (cy * k + r) * width + cx * 2;
                sub[r * 2] = pixels.get(row).copied().unwrap_or_default();
                sub[r * 2 + 1] = pixels.get(row + 1).copied().unwrap_or_default();
            }
            out.push(fit(&sub[..2 * k]));
        }
    }
}

/// Cells drawn as their characters in their two colours, `width` to a row.
pub struct Blocks<'a> {
    pub cells: &'a [Cell],
    pub width: usize,
    pub kind: Kind,
}

impl Widget for Blocks<'_> {
    fn render(self, area: Rect, buf: &mut Buffer) {
        let rgb = |p: [u8; 3]| Color::Rgb(p[0], p[1], p[2]);
        let rows = self.cells.len() / self.width.max(1);
        let mut text = [0; 4];
        for y in 0..(area.height as usize).min(rows) {
            for x in 0..(area.width as usize).min(self.width) {
                let cell = self.cells[y * self.width + x];
                buf[(area.x + x as u16, area.y + y as u16)]
                    .set_symbol(self.kind.symbol(cell.pattern).encode_utf8(&mut text))
                    .set_fg(rgb(cell.ink))
                    .set_bg(rgb(cell.ground));
            }
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    // Each BLOCK SEXTANT-n and BLOCK OCTANT-n of UnicodeData 16 (pattern:code point), the pattern's bit i being
    // its sub-pixel i + 1.
    const SEXTANTS: &str = "\
1:1FB00 2:1FB01 3:1FB02 4:1FB03 5:1FB04 6:1FB05 7:1FB06 8:1FB07 9:1FB08 10:1FB09 11:1FB0A 12:1FB0B \
13:1FB0C 14:1FB0D 15:1FB0E 16:1FB0F 17:1FB10 18:1FB11 19:1FB12 20:1FB13 22:1FB14 23:1FB15 24:1FB16 \
25:1FB17 26:1FB18 27:1FB19 28:1FB1A 29:1FB1B 30:1FB1C 31:1FB1D 32:1FB1E 33:1FB1F 34:1FB20 35:1FB21 \
36:1FB22 37:1FB23 38:1FB24 39:1FB25 40:1FB26 41:1FB27 43:1FB28 44:1FB29 45:1FB2A 46:1FB2B 47:1FB2C \
48:1FB2D 49:1FB2E 50:1FB2F 51:1FB30 52:1FB31 53:1FB32 54:1FB33 55:1FB34 56:1FB35 57:1FB36 58:1FB37 \
59:1FB38 60:1FB39 61:1FB3A 62:1FB3B
    ";
    const OCTANTS: &str = "\
4:1CD00 6:1CD01 7:1CD02 8:1CD03 9:1CD04 11:1CD05 12:1CD06 13:1CD07 14:1CD08 16:1CD09 17:1CD0A \
18:1CD0B 19:1CD0C 21:1CD0D 22:1CD0E 23:1CD0F 24:1CD10 25:1CD11 26:1CD12 27:1CD13 28:1CD14 29:1CD15 \
30:1CD16 31:1CD17 32:1CD18 33:1CD19 34:1CD1A 35:1CD1B 36:1CD1C 37:1CD1D 38:1CD1E 39:1CD1F 41:1CD20 \
42:1CD21 43:1CD22 44:1CD23 45:1CD24 46:1CD25 47:1CD26 48:1CD27 49:1CD28 50:1CD29 51:1CD2A 52:1CD2B \
53:1CD2C 54:1CD2D 55:1CD2E 56:1CD2F 57:1CD30 58:1CD31 59:1CD32 60:1CD33 61:1CD34 62:1CD35 65:1CD36 \
66:1CD37 67:1CD38 68:1CD39 69:1CD3A 70:1CD3B 71:1CD3C 72:1CD3D 73:1CD3E 74:1CD3F 75:1CD40 76:1CD41 \
77:1CD42 78:1CD43 79:1CD44 81:1CD45 82:1CD46 83:1CD47 84:1CD48 86:1CD49 87:1CD4A 88:1CD4B 89:1CD4C \
91:1CD4D 92:1CD4E 93:1CD4F 94:1CD50 96:1CD51 97:1CD52 98:1CD53 99:1CD54 100:1CD55 101:1CD56 \
102:1CD57 103:1CD58 104:1CD59 105:1CD5A 106:1CD5B 107:1CD5C 108:1CD5D 109:1CD5E 110:1CD5F 111:1CD60 \
112:1CD61 113:1CD62 114:1CD63 115:1CD64 116:1CD65 117:1CD66 118:1CD67 119:1CD68 120:1CD69 121:1CD6A \
122:1CD6B 123:1CD6C 124:1CD6D 125:1CD6E 126:1CD6F 127:1CD70 129:1CD71 130:1CD72 131:1CD73 132:1CD74 \
133:1CD75 134:1CD76 135:1CD77 136:1CD78 137:1CD79 138:1CD7A 139:1CD7B 140:1CD7C 141:1CD7D 142:1CD7E \
143:1CD7F 144:1CD80 145:1CD81 146:1CD82 147:1CD83 148:1CD84 149:1CD85 150:1CD86 151:1CD87 152:1CD88 \
153:1CD89 154:1CD8A 155:1CD8B 156:1CD8C 157:1CD8D 158:1CD8E 159:1CD8F 161:1CD90 162:1CD91 163:1CD92 \
164:1CD93 166:1CD94 167:1CD95 168:1CD96 169:1CD97 171:1CD98 172:1CD99 173:1CD9A 174:1CD9B 176:1CD9C \
177:1CD9D 178:1CD9E 179:1CD9F 180:1CDA0 181:1CDA1 182:1CDA2 183:1CDA3 184:1CDA4 185:1CDA5 186:1CDA6 \
187:1CDA7 188:1CDA8 189:1CDA9 190:1CDAA 191:1CDAB 193:1CDAC 194:1CDAD 195:1CDAE 196:1CDAF 197:1CDB0 \
198:1CDB1 199:1CDB2 200:1CDB3 201:1CDB4 202:1CDB5 203:1CDB6 204:1CDB7 205:1CDB8 206:1CDB9 207:1CDBA \
208:1CDBB 209:1CDBC 210:1CDBD 211:1CDBE 212:1CDBF 213:1CDC0 214:1CDC1 215:1CDC2 216:1CDC3 217:1CDC4 \
218:1CDC5 219:1CDC6 220:1CDC7 221:1CDC8 222:1CDC9 223:1CDCA 224:1CDCB 225:1CDCC 226:1CDCD 227:1CDCE \
228:1CDCF 229:1CDD0 230:1CDD1 231:1CDD2 232:1CDD3 233:1CDD4 234:1CDD5 235:1CDD6 236:1CDD7 237:1CDD8 \
238:1CDD9 239:1CDDA 241:1CDDB 242:1CDDC 243:1CDDD 244:1CDDE 246:1CDDF 247:1CDE0 248:1CDE1 249:1CDE2 \
251:1CDE3 253:1CDE4 254:1CDE5
    ";

    fn named(list: &str) -> Vec<(u8, char)> {
        list.split_whitespace()
            .map(|pair| {
                let (p, c) = pair.split_once(':').unwrap();
                (
                    p.parse().unwrap(),
                    char::from_u32(u32::from_str_radix(c, 16).unwrap()).unwrap(),
                )
            })
            .collect()
    }

    #[test]
    fn sextants_follow_the_standard() {
        let s = |p: u8| Kind::Sextants.symbol(p);
        let named = named(SEXTANTS);
        assert_eq!(named.len(), 60);
        for (p, c) in named {
            assert_eq!(s(p), c, "{p:06b}");
        }
        assert_eq!((s(0), s(0b01_0101), s(0b10_1010), s(0b11_1111)), (' ', '▌', '▐', '█'));
        let all: std::collections::BTreeSet<char> = (0..64).map(s).collect();
        assert_eq!(all.len(), 64, "every pattern its own character");
    }

    #[test]
    fn octants_follow_the_standard() {
        let o = |p: u8| Kind::Octants.symbol(p);
        let named = named(OCTANTS);
        assert_eq!(named.len(), 230);
        for (p, c) in named {
            assert_eq!(o(p), c, "{p:08b}");
        }
        // The others by their shapes: a quarter cell, the top row, three rows, quadrants, halves.
        assert_eq!(o(0b0000_0001), '\u{1CEA8}', "LEFT HALF UPPER ONE QUARTER BLOCK");
        assert_eq!(o(0b1000_0000), '\u{1CEA0}', "RIGHT HALF LOWER ONE QUARTER BLOCK");
        assert_eq!(o(0b0001_0100), '\u{1FBE6}', "MIDDLE LEFT ONE QUARTER BLOCK");
        assert_eq!(o(0b0000_0011), '\u{1FB82}', "UPPER ONE QUARTER BLOCK");
        assert_eq!(o(0b0011_1111), '\u{1FB85}', "UPPER THREE QUARTERS BLOCK");
        assert_eq!(o(0b1100_0000), '▂');
        assert_eq!(o(0b0000_1111), '▀');
        assert_eq!(o(0b1010_0101), '▚');
        assert_eq!(o(0b0101_0101), '▌');
        let all: std::collections::BTreeSet<char> = (0..=255).map(o).collect();
        assert_eq!(all.len(), 256, "every pattern its own character");
    }

    #[test]
    fn cells_split_into_two_colours() {
        let (black, red, white) = ([0, 0, 0], [255, 0, 0], [255, 255, 255]);
        // A red top row over black.
        let cell = fit(&[red, red, black, black, black, black]);
        assert_eq!(
            cell,
            Cell {
                pattern: 0b11,
                ink: red,
                ground: black
            }
        );
        // The brighter colour is the ink, whichever corner it is in.
        let cell = fit(&[white, black, white, black, white, white, black, black]);
        assert_eq!((cell.pattern, cell.ink, cell.ground), (0b0011_0101, white, black));
        // Shades of two colours average within each.
        let cell = fit(&[[10, 10, 10], [0, 0, 0], [200, 0, 0], [220, 0, 0], [0, 0, 0], [0, 0, 0]]);
        assert_eq!((cell.pattern, cell.ink, cell.ground), (0b1100, [210, 0, 0], [3, 3, 3]));
        // One colour, give or take: all ground.
        let cell = fit(&[
            [100, 100, 100],
            [104, 100, 98],
            [100, 100, 100],
            [99, 99, 99],
            [100; 3],
            [100; 3],
        ]);
        assert_eq!((cell.pattern, cell.ground), (0, [101, 100, 100]));
        assert_eq!(cell.mean(Kind::Sextants), [101, 100, 100]);
        let half = Cell {
            pattern: 0x0f,
            ink: [200, 0, 0],
            ground: [0, 0, 100],
        };
        assert_eq!(half.mean(Kind::Octants), [100, 0, 50]);
    }

    #[test]
    fn frames_fit_cell_by_cell() {
        // Two octant cells: a white left column in the first, the second all blue.
        let (w, b, k) = ([255u8; 3], [0, 0, 255], [0u8; 3]);
        let mut pixels = Vec::new();
        for _ in 0..4 {
            pixels.extend([w, k, b, b]);
        }
        let mut cells = Vec::new();
        fit_all(&pixels, 2, 1, Kind::Octants, &mut cells);
        assert_eq!(
            cells[0],
            Cell {
                pattern: 0x55,
                ink: w,
                ground: k
            }
        );
        assert_eq!((cells[1].pattern, cells[1].ground), (0, b));
        let area = Rect::new(0, 0, 2, 1);
        let mut buf = Buffer::empty(area);
        Blocks {
            cells: &cells,
            width: 2,
            kind: Kind::Octants,
        }
        .render(area, &mut buf);
        assert_eq!(buf[(0, 0)].symbol(), "▌");
        assert_eq!(
            (buf[(0, 0)].fg, buf[(0, 0)].bg),
            (Color::Rgb(255, 255, 255), Color::Rgb(0, 0, 0))
        );
        assert_eq!((buf[(1, 0)].symbol(), buf[(1, 0)].bg), (" ", Color::Rgb(0, 0, 255)));
    }

    #[test]
    fn frame_sizes_keep_the_aspect() {
        assert_eq!(frame_size(100, 30, None), (400, 240));
        assert_eq!(frame_size(100, 30, Some((10, 15))), (400, 180));
    }
}
