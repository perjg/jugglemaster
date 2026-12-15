//! Frames as truecolor half-blocks: each cell shows two pixels, the upper as the `▀`'s colour and the lower as
//! the cell's background.

use ratatui::buffer::Buffer;
use ratatui::layout::Rect;
use ratatui::style::Color;
use ratatui::widgets::Widget;

use crate::engine::Frame;

/// Frame pixels per half-block pixel across; the frame is averaged down, which smooths edges.
const SUPERSAMPLE: u32 = 3;

/// A cell's height over its width when the terminal does not say.
const CELL_ASPECT: f64 = 2.0;

/// The frame size that `cols` x `rows` cells of half-blocks show undistorted, given a cell's width and height in
/// pixels when known.
pub fn frame_size(cols: u16, rows: u16, cell: Option<(u16, u16)>) -> (u32, u32) {
    frame_size_across(cols, rows, cell, SUPERSAMPLE)
}

/// The frame size that `cols` x `rows` cells show undistorted with `across` frame pixels to a cell's width.
pub fn frame_size_across(cols: u16, rows: u16, cell: Option<(u16, u16)>, across: u32) -> (u32, u32) {
    let aspect = cell.map_or(CELL_ASPECT, |(w, h)| f64::from(h) / f64::from(w));
    let width = u32::from(cols) * across;
    let height = (f64::from(rows) * aspect * f64::from(across)).round() as u32;
    (width.max(1), height.max(1))
}

/// The frame averaged down to `width` x `height` RGB pixels, row by row.
pub fn downsample(frame: &Frame, width: usize, height: usize, out: &mut Vec<[u8; 3]>) {
    out.clear();
    let (fw, fh) = (frame.width as usize, frame.height as usize);
    if fw == 0 || fh == 0 {
        out.resize(width * height, [0; 3]);
        return;
    }
    let span = |i: usize, n: usize, of: usize| {
        let start = i * of / n;
        let end = ((i + 1) * of / n).max(start + 1).min(of);
        start.min(of - 1)..end
    };
    let pixels = frame.rgba.as_chunks::<4>().0;
    for y in 0..height {
        let rows = span(y, height, fh);
        for x in 0..width {
            let cols = span(x, width, fw);
            let mut sum = [0u32; 3];
            for row in rows.clone() {
                for p in &pixels[row * fw + cols.start..row * fw + cols.end] {
                    sum[0] += u32::from(p[0]);
                    sum[1] += u32::from(p[1]);
                    sum[2] += u32::from(p[2]);
                }
            }
            let n = (rows.len() * cols.len()) as u32;
            out.push(sum.map(|s| ((s + n / 2) / n) as u8));
        }
    }
}

/// `width` x 2·rows pixels drawn as half-blocks into the area they are rendered to.
pub struct HalfBlocks<'a> {
    pub pixels: &'a [[u8; 3]],
    pub width: usize,
}

impl Widget for HalfBlocks<'_> {
    fn render(self, area: Rect, buf: &mut Buffer) {
        let rgb = |p: [u8; 3]| Color::Rgb(p[0], p[1], p[2]);
        let rows = self.pixels.len() / self.width.max(1) / 2;
        for y in 0..(area.height as usize).min(rows) {
            for x in 0..(area.width as usize).min(self.width) {
                let top = self.pixels[2 * y * self.width + x];
                let bottom = self.pixels[(2 * y + 1) * self.width + x];
                buf[(area.x + x as u16, area.y + y as u16)]
                    .set_symbol("▀")
                    .set_fg(rgb(top))
                    .set_bg(rgb(bottom));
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
    fn frame_sizes_keep_the_aspect() {
        assert_eq!(frame_size(120, 39, None), (360, 234));
        assert_eq!(frame_size(120, 39, Some((10, 20))), (360, 234));
        // Wider cells: each half-block pixel is wider than tall, so the frame is less tall.
        assert_eq!(frame_size(100, 30, Some((10, 15))), (300, 135));
        assert_eq!(frame_size(0, 0, None), (1, 1));
    }

    #[test]
    fn downsampling_averages_blocks() {
        // 4x4 quadrants of black, white, red, blue, averaged to 2x2.
        let f = frame(8, 8, |x, y| match (x < 4, y < 4) {
            (true, true) => [0, 0, 0],
            (false, true) => [255, 255, 255],
            (true, false) => [255, 0, 0],
            (false, false) => [0, 0, 255],
        });
        let mut out = Vec::new();
        downsample(&f, 2, 2, &mut out);
        assert_eq!(out, vec![[0, 0, 0], [255, 255, 255], [255, 0, 0], [0, 0, 255]]);

        let stripes = frame(4, 1, |x, _| if x % 2 == 0 { [0; 3] } else { [200; 3] });
        downsample(&stripes, 1, 1, &mut out);
        assert_eq!(out, vec![[100; 3]]);

        // Upsampling repeats pixels.
        let tiny = frame(1, 2, |_, y| [y as u8 * 10; 3]);
        downsample(&tiny, 3, 4, &mut out);
        assert_eq!(out.len(), 12);
        assert_eq!(out[0], [0; 3]);
        assert_eq!(out[11], [10; 3]);
    }

    #[test]
    fn cells_hold_two_pixels() {
        let pixels = [[1, 2, 3], [4, 5, 6], [7, 8, 9], [10, 11, 12]];
        let area = Rect::new(1, 1, 2, 1);
        let mut buf = Buffer::empty(Rect::new(0, 0, 4, 3));
        HalfBlocks {
            pixels: &pixels,
            width: 2,
        }
        .render(area, &mut buf);
        let cell = &buf[(1, 1)];
        assert_eq!(cell.symbol(), "▀");
        assert_eq!((cell.fg, cell.bg), (Color::Rgb(1, 2, 3), Color::Rgb(7, 8, 9)));
        let cell = &buf[(2, 1)];
        assert_eq!((cell.fg, cell.bg), (Color::Rgb(4, 5, 6), Color::Rgb(10, 11, 12)));
        assert_eq!(buf[(0, 0)].symbol(), " ");
        assert_eq!(buf[(1, 2)].symbol(), " ");
    }
}
