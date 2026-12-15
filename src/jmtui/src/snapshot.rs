//! Writing frames as PNG files.

use std::fs::File;
use std::io::BufWriter;
use std::path::Path;

use crate::engine::{Error, Frame};

/// Writes a frame as an opaque RGB PNG.
pub fn write_png(frame: &Frame, path: &Path) -> Result<(), Error> {
    let io = |e: std::io::Error| Error(format!("{}: {e}", path.display()));
    let file = File::create(path).map_err(io)?;
    let mut encoder = png::Encoder::new(BufWriter::new(file), frame.width, frame.height);
    encoder.set_color(png::ColorType::Rgb);
    encoder.set_depth(png::BitDepth::Eight);
    let rgb: Vec<u8> = frame
        .rgba
        .as_chunks::<4>()
        .0
        .iter()
        .flat_map(|p| [p[0], p[1], p[2]])
        .collect();
    let png = |e: png::EncodingError| Error(format!("{}: {e}", path.display()));
    let mut writer = encoder.write_header().map_err(png)?;
    writer.write_image_data(&rgb).map_err(png)?;
    writer.finish().map_err(png)
}
