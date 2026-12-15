//! Terminal image protocols: finding which one the terminal speaks, and encoding frames for it.
//!
//! Kitty graphics (Kitty, Ghostty, WezTerm) replaces one image id in place each frame; iTerm2 inline images and
//! Sixel draw over the same cells each frame. Every encoder writes the image at a cell position without moving
//! the cursor there for good, so callers wrap a frame in a synchronized update and never see it scroll.
//!
//! A terminal on this machine can take Kitty graphics frames through shared memory or a temporary file instead of
//! inline base64 ([`Transfer`]); the probe asks which, and the terminal deletes each one once it has read it.

use std::ffi::CString;
use std::io::Write;
use std::path::PathBuf;
use std::sync::atomic::{AtomicU32, Ordering};
use std::sync::Mutex;
use std::time::{Duration, Instant};

use flate2::write::ZlibEncoder;
use flate2::Compression;

use crate::engine::Frame;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Protocol {
    Kitty,
    Iterm2,
    Sixel,
}

impl Protocol {
    pub fn name(self) -> &'static str {
        match self {
            Protocol::Kitty => "kitty",
            Protocol::Iterm2 => "iTerm2",
            Protocol::Sixel => "sixel",
        }
    }

    /// Whether the terminal scales the image to the cells it is given; Sixel is drawn pixel for pixel.
    pub fn scales(self) -> bool {
        self != Protocol::Sixel
    }
}

/// The protocol the environment names, or None. Inside tmux or screen the variables belong to the outer
/// terminal, whose images the multiplexer does not pass through, so only a probe can tell there.
pub fn protocol_from_env(var: impl Fn(&str) -> Option<String>) -> Option<Protocol> {
    let is = |name: &str, value: &str| var(name).is_some_and(|v| v == value);
    if var("TMUX").is_some() || var("STY").is_some() || var("TERM").is_some_and(|t| t.starts_with("screen")) {
        return None;
    }
    if var("KITTY_WINDOW_ID").is_some()
        || is("TERM", "xterm-kitty")
        || is("TERM", "xterm-ghostty")
        || is("TERM_PROGRAM", "ghostty")
        || is("TERM_PROGRAM", "WezTerm")
    {
        return Some(Protocol::Kitty);
    }
    if is("TERM_PROGRAM", "iTerm.app") || is("LC_TERMINAL", "iTerm2") {
        return Some(Protocol::Iterm2);
    }
    None
}

/// How Kitty graphics frames reach the terminal: inline base64, or the name of a temporary file or a POSIX shared
/// memory object that the terminal reads and then deletes. Only a terminal on this machine can do the last two.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub enum Transfer {
    #[default]
    Inline,
    File,
    Shm,
}

impl Transfer {
    pub fn name(self) -> &'static str {
        match self {
            Transfer::Inline => "inline",
            Transfer::File => "file",
            Transfer::Shm => "shm",
        }
    }

    /// The protocol's `t` key.
    fn key(self) -> char {
        match self {
            Transfer::Inline => 'd',
            Transfer::File => 't',
            Transfer::Shm => 's',
        }
    }
}

/// What the terminal said to [`probe_query`].
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct Probe {
    pub kitty: bool,
    /// Kitty graphics loaded the probe's shared memory object.
    pub shm: bool,
    /// Kitty graphics loaded the probe's temporary file.
    pub file: bool,
    pub sixel: bool,
    /// A cell's width and height in pixels.
    pub cell: Option<(u16, u16)>,
}

impl Probe {
    pub fn protocol(&self) -> Option<Protocol> {
        if self.kitty {
            Some(Protocol::Kitty)
        } else if self.sixel {
            Some(Protocol::Sixel)
        } else {
            None
        }
    }

    /// The fastest way the terminal took a Kitty graphics image: shared memory, then a file, then inline.
    pub fn transfer(&self) -> Transfer {
        if self.shm {
            Transfer::Shm
        } else if self.file {
            Transfer::File
        } else {
            Transfer::Inline
        }
    }
}

/// The probe's Kitty graphics image ids: inline, shared memory, temporary file.
const PROBE_IDS: [u32; 3] = [31, 32, 33];

/// One black pixel, the probe's image through shared memory or a file.
const PROBE_PIXEL: [u8; 3] = [0; 3];

/// A one-pixel Kitty graphics query inline, and through the shared memory object and file named, then the cell
/// size (XTWINOPS 16) and the primary device attributes, whose answer every terminal sends, last.
pub fn probe_query(shm: Option<&str>, file: Option<&str>) -> Vec<u8> {
    let mut out = format!("\x1b_Gi={},s=1,v=1,a=q,t=d,f=24;AAAA\x1b\\", PROBE_IDS[0]).into_bytes();
    for (id, transfer, name) in [(PROBE_IDS[1], Transfer::Shm, shm), (PROBE_IDS[2], Transfer::File, file)] {
        if let Some(name) = name {
            write!(
                out,
                "\x1b_Gi={id},s=1,v=1,a=q,t={},f=24,S={};",
                transfer.key(),
                PROBE_PIXEL.len()
            )
            .unwrap();
            base64(name.as_bytes(), &mut out);
            out.extend_from_slice(b"\x1b\\");
        }
    }
    out.extend_from_slice(b"\x1b[16t\x1b[c");
    out
}

/// Reads the answers to [`probe_query`] from `bytes`.
pub fn parse_probe(bytes: &[u8]) -> Probe {
    let ok = |id: u32| find(bytes, format!("\x1b_Gi={id};OK").as_bytes()).is_some();
    let mut probe = Probe {
        kitty: ok(PROBE_IDS[0]),
        shm: ok(PROBE_IDS[1]),
        file: ok(PROBE_IDS[2]),
        ..Probe::default()
    };
    let mut rest = bytes;
    while let Some(at) = find(rest, b"\x1b[") {
        rest = &rest[at + 2..];
        let end = rest.iter().position(|b| b.is_ascii_alphabetic() || *b == 0x1b);
        let Some(end) = end else { break };
        let (params, kind) = (&rest[..end], rest[end]);
        let text = String::from_utf8_lossy(params);
        match kind {
            b'c' if text.starts_with('?') => probe.sixel = text[1..].split(';').any(|p| p == "4"),
            b't' => {
                let mut parts = text.split(';').map(|p| p.parse::<u16>().ok());
                if let (Some(Some(6)), Some(Some(h)), Some(Some(w))) = (parts.next(), parts.next(), parts.next()) {
                    probe.cell = (w > 0 && h > 0).then_some((w, h));
                }
            }
            _ => {}
        }
        rest = &rest[end..];
    }
    probe
}

/// Whether `bytes` hold the device attributes answer, the last one [`probe_query`] asks for.
fn probe_done(bytes: &[u8]) -> bool {
    let mut rest = bytes;
    while let Some(at) = find(rest, b"\x1b[?") {
        rest = &rest[at + 3..];
        match rest.iter().position(|b| !(b.is_ascii_digit() || *b == b';')) {
            Some(end) if rest[end] == b'c' => return true,
            Some(end) => rest = &rest[end..],
            None => return false,
        }
    }
    false
}

fn find(haystack: &[u8], needle: &[u8]) -> Option<usize> {
    haystack.windows(needle.len()).position(|w| w == needle)
}

/// Asks the terminal on /dev/tty what it can show. The terminal must be in raw mode, and nothing else may read
/// its input meanwhile.
#[cfg(unix)]
pub fn probe(timeout: Duration) -> Probe {
    use std::io::{ErrorKind, Read};
    use std::os::fd::AsRawFd;
    use std::os::unix::fs::OpenOptionsExt;
    use std::time::Instant;

    let tty = std::fs::OpenOptions::new()
        .read(true)
        .write(true)
        .custom_flags(libc::O_NONBLOCK)
        .open("/dev/tty");
    let Ok(mut tty) = tty else {
        return Probe::default();
    };
    if tty.as_raw_fd() >= libc::FD_SETSIZE as i32 {
        return Probe::default();
    }
    // The terminal deletes what it reads; whatever it leaves goes when these do.
    let shm = Local::create(Transfer::Shm, "p", &PROBE_PIXEL).ok();
    let file = Local::create(Transfer::File, "p", &PROBE_PIXEL).ok();
    let query = probe_query(
        shm.as_ref().map(|l| l.name.as_str()),
        file.as_ref().map(|l| l.name.as_str()),
    );
    if tty.write_all(&query).and_then(|()| tty.flush()).is_err() {
        return Probe::default();
    }
    let fd = tty.as_raw_fd();
    let deadline = Instant::now() + timeout;
    let mut answer = Vec::new();
    let mut chunk = [0u8; 256];
    while !probe_done(&answer) {
        let left = deadline.saturating_duration_since(Instant::now());
        if left.is_zero() {
            break;
        }
        // select, not poll: macOS's poll does not work on terminals.
        let mut wait = libc::timeval {
            tv_sec: left.as_secs() as libc::time_t,
            tv_usec: left.subsec_micros() as libc::suseconds_t,
        };
        let ready = unsafe {
            let mut set: libc::fd_set = std::mem::zeroed();
            libc::FD_ZERO(&mut set);
            libc::FD_SET(fd, &mut set);
            libc::select(fd + 1, &mut set, std::ptr::null_mut(), std::ptr::null_mut(), &mut wait)
        };
        if ready < 0 {
            break;
        }
        match tty.read(&mut chunk) {
            Ok(0) => break,
            Ok(n) => answer.extend_from_slice(&chunk[..n]),
            Err(e) if matches!(e.kind(), ErrorKind::WouldBlock | ErrorKind::Interrupted) => {}
            Err(_) => break,
        }
    }
    parse_probe(&answer)
}

#[cfg(not(unix))]
pub fn probe(_timeout: Duration) -> Probe {
    Probe::default()
}

/// The shared memory objects and files made for the terminal and not yet known to be gone, for
/// [`remove_local_objects`].
static LIVE: Mutex<Vec<(Transfer, String)>> = Mutex::new(Vec::new());

/// Tells this program's shared memory objects and files apart.
static SEQUENCE: AtomicU32 = AtomicU32::new(0);

/// Unlinks the shared memory object or deletes the file `name`.
fn unlink(transfer: Transfer, name: &str) {
    match transfer {
        Transfer::Shm => {
            if let Ok(c) = CString::new(name) {
                unsafe { libc::shm_unlink(c.as_ptr()) };
            }
        }
        Transfer::File => _ = std::fs::remove_file(name),
        Transfer::Inline => {}
    }
}

/// Removes every shared memory object and file the terminal has not read yet; for exits that skip destructors.
/// Does nothing if another thread is making or removing one right now.
pub fn remove_local_objects() {
    if let Ok(mut live) = LIVE.try_lock() {
        for (transfer, name) in live.drain(..) {
            unlink(transfer, &name);
        }
    }
}

/// Opens shared memory object `name` with `flags`, read-write for this user only when it is made.
fn shm_open(name: &str, flags: libc::c_int) -> std::io::Result<std::fs::File> {
    use std::os::fd::FromRawFd;
    let c = CString::new(name).map_err(std::io::Error::other)?;
    #[cfg(target_vendor = "apple")]
    let fd = unsafe { libc::shm_open(c.as_ptr(), flags, 0o600 as libc::c_uint) };
    #[cfg(not(target_vendor = "apple"))]
    let fd = unsafe { libc::shm_open(c.as_ptr(), flags, 0o600) };
    if fd < 0 {
        Err(std::io::Error::last_os_error())
    } else {
        Ok(unsafe { std::fs::File::from_raw_fd(fd) })
    }
}

/// A shared memory object or temporary file holding one image for the terminal, which deletes it once read;
/// dropping it deletes it too, if the terminal has not.
#[derive(Debug)]
pub struct Local {
    transfer: Transfer,
    /// The object's name or the file's path, as the terminal is told it.
    pub name: String,
}

impl Local {
    /// A new, uniquely named object or file holding `len` bytes, which `fill` writes.
    fn make(transfer: Transfer, tag: &str, len: usize, fill: impl FnOnce(&mut [u8])) -> std::io::Result<Self> {
        let n = SEQUENCE.fetch_add(1, Ordering::Relaxed);
        let pid = std::process::id();
        let name = match transfer {
            // macOS allows 31 bytes.
            Transfer::Shm => format!("/jmtui-{pid}-{tag}{n}"),
            // The protocol only lets the terminal delete files in a temporary directory whose path says this.
            Transfer::File => {
                let path: PathBuf = std::env::temp_dir().join(format!("tty-graphics-protocol-jmtui-{pid}-{tag}{n}"));
                path.to_str()
                    .ok_or_else(|| std::io::Error::other("temporary path"))?
                    .to_owned()
            }
            Transfer::Inline => return Err(std::io::Error::other("inline")),
        };
        let file = match transfer {
            Transfer::Shm => shm_open(&name, libc::O_CREAT | libc::O_EXCL | libc::O_RDWR)?,
            _ => {
                use std::os::unix::fs::OpenOptionsExt;
                std::fs::OpenOptions::new()
                    .read(true)
                    .write(true)
                    .create_new(true)
                    .mode(0o600)
                    .open(&name)?
            }
        };
        LIVE.lock()
            .unwrap_or_else(|e| e.into_inner())
            .push((transfer, name.clone()));
        let local = Self { transfer, name };
        if transfer == Transfer::File {
            // Plain writes report a full disk; writes through a map of a sparse file would raise SIGBUS.
            let mut data = vec![0; len];
            fill(&mut data);
            (&file).write_all(&data)?;
            return Ok(local);
        }
        file.set_len(len as u64)?;
        // A full /dev/shm fails here rather than with SIGBUS when the map is written.
        #[cfg(target_os = "linux")]
        {
            use std::os::fd::AsRawFd;
            let error = unsafe { libc::posix_fallocate(file.as_raw_fd(), 0, len as libc::off_t) };
            if error != 0 {
                return Err(std::io::Error::from_raw_os_error(error));
            }
        }
        if len > 0 {
            use std::os::fd::AsRawFd;
            let map = unsafe {
                libc::mmap(
                    std::ptr::null_mut(),
                    len,
                    libc::PROT_READ | libc::PROT_WRITE,
                    libc::MAP_SHARED,
                    file.as_raw_fd(),
                    0,
                )
            };
            if map == libc::MAP_FAILED {
                return Err(std::io::Error::last_os_error());
            }
            fill(unsafe { std::slice::from_raw_parts_mut(map.cast::<u8>(), len) });
            unsafe { libc::munmap(map, len) };
        }
        Ok(local)
    }

    /// A new object or file holding `data`.
    pub fn create(transfer: Transfer, tag: &str, data: &[u8]) -> std::io::Result<Self> {
        Self::make(transfer, tag, data.len(), |out| out.copy_from_slice(data))
    }

    /// Whether the object or file is still there, unread.
    pub fn exists(&self) -> bool {
        match self.transfer {
            Transfer::Shm => shm_open(&self.name, libc::O_RDONLY).is_ok(),
            _ => std::path::Path::new(&self.name).exists(),
        }
    }
}

impl Drop for Local {
    fn drop(&mut self) {
        unlink(self.transfer, &self.name);
        let mut live = LIVE.lock().unwrap_or_else(|e| e.into_inner());
        live.retain(|(t, n)| (*t, n.as_str()) != (self.transfer, self.name.as_str()));
    }
}

const BASE64: &[u8; 64] = b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// Appends standard, padded base64 of `data` to `out`.
pub fn base64(data: &[u8], out: &mut Vec<u8>) {
    out.reserve(data.len().div_ceil(3) * 4);
    let (chunks, tail) = data.as_chunks::<3>();
    for &[a, b, c] in chunks {
        let n = u32::from_be_bytes([0, a, b, c]);
        out.extend([18, 12, 6, 0].map(|s| BASE64[(n >> s) as usize & 63]));
    }
    match *tail {
        [a] => {
            let n = u32::from(a) << 16;
            out.extend([
                BASE64[(n >> 18) as usize & 63],
                BASE64[(n >> 12) as usize & 63],
                b'=',
                b'=',
            ]);
        }
        [a, b] => {
            let n = (u32::from(a) << 16) | (u32::from(b) << 8);
            out.extend([18, 12, 6].map(|s| BASE64[(n >> s) as usize & 63]));
            out.push(b'=');
        }
        _ => {}
    }
}

/// Where an image goes, in cells, 0-based.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Placement {
    pub col: u16,
    pub row: u16,
    pub cols: u16,
    pub rows: u16,
}

/// The Kitty image id this program uses; frames replace it in place.
pub const KITTY_ID: u32 = 0x4a4d;

/// How long the terminal has to read a frame's shared memory or file before the frame counts as missed.
const READ_TIMEOUT: Duration = Duration::from_secs(1);

/// Frames missed in a row, or objects that could not be made, after which frames go inline.
const MISSES: u32 = 3;

/// Appends what removes `protocol`'s image; only Kitty's outlives the cells it was drawn on.
pub fn clear(protocol: Protocol, out: &mut Vec<u8>) {
    if protocol == Protocol::Kitty {
        write!(out, "\x1b_Ga=d,d=I,i={KITTY_ID},q=2\x1b\\").unwrap();
    }
}

/// Encodes frames for one protocol, keeping its buffers between frames.
pub struct Encoder {
    protocol: Protocol,
    transfer: Transfer,
    pixels: Vec<u8>,
    data: Vec<u8>,
    /// The last frame's shared memory or file, until the terminal has read it, and when it was sent.
    unread: Option<(Local, Instant)>,
    misses: u32,
    /// Frames the terminal did not read in time since [`Encoder::take_missed`] was last asked.
    missed: u32,
}

impl Encoder {
    /// An encoder for `protocol`; Kitty frames go by `transfer`.
    pub fn new(protocol: Protocol, transfer: Transfer) -> Self {
        Self {
            protocol,
            transfer: if protocol == Protocol::Kitty {
                transfer
            } else {
                Transfer::Inline
            },
            pixels: Vec::new(),
            data: Vec::new(),
            unread: None,
            misses: 0,
            missed: 0,
        }
    }

    pub fn protocol(&self) -> Protocol {
        self.protocol
    }

    /// How frames are sent now, for the stats.
    pub fn how(&self) -> &'static str {
        match (self.protocol, self.transfer) {
            (Protocol::Kitty, Transfer::Inline) => "kitty inline",
            (Protocol::Kitty, Transfer::File) => "kitty file",
            (Protocol::Kitty, Transfer::Shm) => "kitty shm",
            (p, _) => p.name(),
        }
    }

    /// Whether the terminal has read the last frame's shared memory or file, so that the next may go. One it has
    /// not read in [`READ_TIMEOUT`] is deleted and missed; after [`MISSES`] in a row frames go inline.
    pub fn ready(&mut self) -> bool {
        let Some((local, sent)) = &self.unread else {
            return true;
        };
        if !local.exists() {
            self.unread = None;
            self.misses = 0;
            return true;
        }
        if sent.elapsed() < READ_TIMEOUT {
            return false;
        }
        self.unread = None;
        self.missed += 1;
        self.miss();
        true
    }

    /// How many sent frames the terminal did not read in time since the last call.
    pub fn take_missed(&mut self) -> u32 {
        std::mem::take(&mut self.missed)
    }

    fn miss(&mut self) {
        self.misses += 1;
        if self.misses >= MISSES {
            self.transfer = Transfer::Inline;
        }
    }

    /// Appends the escape sequences that show `frame` at `at` to `out`.
    pub fn encode(&mut self, frame: &Frame, at: Placement, out: &mut Vec<u8>) {
        if frame.width == 0 || frame.height == 0 || at.cols == 0 || at.rows == 0 {
            return;
        }
        // Save the cursor, move to the image's corner, draw, restore.
        write!(out, "\x1b7\x1b[{};{}H", at.row + 1, at.col + 1).unwrap();
        match self.protocol {
            Protocol::Kitty => self.kitty(frame, at, out),
            Protocol::Iterm2 => self.iterm2(frame, at, out),
            Protocol::Sixel => sixel(frame, &mut self.pixels, out),
        }
        out.extend_from_slice(b"\x1b8");
    }

    fn kitty(&mut self, frame: &Frame, at: Placement, out: &mut Vec<u8>) {
        if self.transfer != Transfer::Inline {
            let len = frame.width as usize * frame.height as usize * 3;
            match Local::make(self.transfer, "", len, |pixels| rgb_into(frame, pixels)) {
                Ok(local) => {
                    write!(
                        out,
                        "\x1b_Ga=T,f=24,t={},s={},v={},S={len},i={KITTY_ID},p=1,c={},r={},C=1,q=2;",
                        self.transfer.key(),
                        frame.width,
                        frame.height,
                        at.cols,
                        at.rows
                    )
                    .unwrap();
                    base64(local.name.as_bytes(), out);
                    out.extend_from_slice(b"\x1b\\");
                    self.unread = Some((local, Instant::now()));
                    return;
                }
                Err(_) => self.miss(),
            }
        }
        rgb(frame, &mut self.pixels);
        self.data.clear();
        let mut zlib = ZlibEncoder::new(&mut self.data, Compression::fast());
        zlib.write_all(&self.pixels).and_then(|()| zlib.finish()).unwrap();
        self.pixels.clear();
        base64(&self.data, &mut self.pixels);

        const CHUNK: usize = 4096;
        let chunks = self.pixels.len().div_ceil(CHUNK);
        for (n, chunk) in self.pixels.chunks(CHUNK).enumerate() {
            let more = u8::from(n + 1 < chunks);
            if n == 0 {
                write!(
                    out,
                    "\x1b_Ga=T,f=24,o=z,s={},v={},i={KITTY_ID},p=1,c={},r={},C=1,q=2,m={more};",
                    frame.width, frame.height, at.cols, at.rows
                )
                .unwrap();
            } else {
                write!(out, "\x1b_Gm={more},q=2;").unwrap();
            }
            out.extend_from_slice(chunk);
            out.extend_from_slice(b"\x1b\\");
        }
    }

    fn iterm2(&mut self, frame: &Frame, at: Placement, out: &mut Vec<u8>) {
        rgb(frame, &mut self.pixels);
        self.data.clear();
        let mut encoder = png::Encoder::new(&mut self.data, frame.width, frame.height);
        encoder.set_color(png::ColorType::Rgb);
        encoder.set_depth(png::BitDepth::Eight);
        encoder.set_compression(png::Compression::Fast);
        let written = encoder
            .write_header()
            .and_then(|mut w| w.write_image_data(&self.pixels).and_then(|()| w.finish()));
        if written.is_err() {
            return;
        }
        write!(
            out,
            "\x1b]1337;File=inline=1;size={};width={};height={};preserveAspectRatio=0;doNotMoveCursor=1:",
            self.data.len(),
            at.cols,
            at.rows
        )
        .unwrap();
        base64(&self.data, out);
        out.push(0x07);
    }
}

/// The frame's RGB bytes, dropping alpha.
fn rgb(frame: &Frame, out: &mut Vec<u8>) {
    out.clear();
    out.resize(frame.rgba.len() / 4 * 3, 0);
    rgb_into(frame, out);
}

/// The frame's RGB bytes into `out`, which has room for them.
fn rgb_into(frame: &Frame, out: &mut [u8]) {
    for (to, from) in out.as_chunks_mut::<3>().0.iter_mut().zip(frame.rgba.as_chunks::<4>().0) {
        *to = [from[0], from[1], from[2]];
    }
}

/// Sixel palette: a 6x6x6 colour cube, then 40 greys.
const CUBE: usize = 216;
const GREYS: usize = 40;

/// The palette register for a colour.
pub fn sixel_register(r: u8, g: u8, b: u8) -> u8 {
    let (max, min) = (r.max(g).max(b), r.min(g).min(b));
    if max - min < 16 {
        let level = (u32::from(r) + u32::from(g) + u32::from(b)) / 3;
        (CUBE as u32 + (level * (GREYS as u32 - 1) + 127) / 255) as u8
    } else {
        let q = |v: u8| (u32::from(v) * 5 + 127) / 255;
        (q(r) * 36 + q(g) * 6 + q(b)) as u8
    }
}

/// A register's colour as Sixel's 0-100 percentages.
fn sixel_colour(register: usize) -> [u32; 3] {
    if register < CUBE {
        [register / 36, register / 6 % 6, register % 6].map(|v| v as u32 * 20)
    } else {
        let level = ((register - CUBE) * 100 / (GREYS - 1)) as u32;
        [level; 3]
    }
}

/// Appends `frame` as a Sixel image to `out`; `registers` is scratch space.
pub fn sixel(frame: &Frame, registers: &mut Vec<u8>, out: &mut Vec<u8>) {
    let (w, h) = (frame.width as usize, frame.height as usize);
    registers.clear();
    registers.extend(
        frame
            .rgba
            .as_chunks::<4>()
            .0
            .iter()
            .map(|p| sixel_register(p[0], p[1], p[2])),
    );

    write!(out, "\x1bP0;1;0q\"1;1;{w};{h}").unwrap();
    for register in 0..CUBE + GREYS {
        let [r, g, b] = sixel_colour(register);
        write!(out, "#{register};2;{r};{g};{b}").unwrap();
    }

    let mut masks = vec![0u8; (CUBE + GREYS) * w];
    let mut used = Vec::with_capacity(CUBE + GREYS);
    for band in (0..h).step_by(6) {
        used.clear();
        for dy in 0..6.min(h - band) {
            let row = &registers[(band + dy) * w..][..w];
            for (x, &reg) in row.iter().enumerate() {
                let mask = &mut masks[reg as usize * w + x];
                if *mask == 0 && !used.contains(&reg) {
                    used.push(reg);
                }
                *mask |= 1 << dy;
            }
        }
        for (n, &reg) in used.iter().enumerate() {
            if n > 0 {
                out.push(b'$');
            }
            write!(out, "#{reg}").unwrap();
            let row = &mut masks[reg as usize * w..][..w];
            let len = row.iter().rposition(|&m| m != 0).map_or(0, |i| i + 1);
            let mut x = 0;
            while x < len {
                let m = row[x];
                let run = row[x..len].iter().take_while(|&&v| v == m).count();
                let ch = 63 + m;
                if run > 3 {
                    write!(out, "!{run}").unwrap();
                    out.push(ch);
                } else {
                    out.extend(std::iter::repeat_n(ch, run));
                }
                x += run;
            }
            row.fill(0);
        }
        if band + 6 < h {
            out.push(b'-');
        }
    }
    out.extend_from_slice(b"\x1b\\");
}

/// Held by tests that make shared memory objects or files, as one of them removes every one.
#[cfg(test)]
pub(crate) static LOCAL_TESTS: Mutex<()> = Mutex::new(());

/// Whether this system lets tests make shared memory objects (sandboxes may not).
#[cfg(test)]
pub(crate) fn shm_available() -> bool {
    Local::create(Transfer::Shm, "a", b"x").is_ok()
}

/// Decodes standard base64, for tests.
#[cfg(test)]
pub(crate) fn unbase64(text: &[u8]) -> Vec<u8> {
    let value = |c: u8| BASE64.iter().position(|&b| b == c).unwrap() as u32;
    let mut out = Vec::new();
    for quad in text.chunks(4) {
        let digits: Vec<u32> = quad.iter().filter(|&&c| c != b'=').map(|&c| value(c)).collect();
        let n = digits.iter().enumerate().fold(0, |n, (i, d)| n | d << (18 - 6 * i));
        out.extend(&n.to_be_bytes()[1..digits.len()]);
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::collections::HashMap;
    use std::io::Read;

    fn env(pairs: &[(&str, &str)]) -> impl Fn(&str) -> Option<String> {
        let map: HashMap<String, String> = pairs.iter().map(|(k, v)| (k.to_string(), v.to_string())).collect();
        move |k| map.get(k).cloned()
    }

    /// A test card: a gradient with a few flat blocks, so both runs and changes get encoded.
    fn card(width: u32, height: u32) -> Frame {
        let mut rgba = Vec::new();
        for y in 0..height {
            for x in 0..width {
                let p = if x < width / 3 {
                    [20, 20, 20]
                } else if y < height / 2 {
                    [(x * 255 / width) as u8, (y * 255 / height) as u8, 128]
                } else {
                    [230, 40, 40]
                };
                rgba.extend([p[0], p[1], p[2], 255]);
            }
        }
        Frame { width, height, rgba }
    }

    fn rgb_of(frame: &Frame) -> Vec<u8> {
        let mut out = Vec::new();
        rgb(frame, &mut out);
        out
    }

    const AT: Placement = Placement {
        col: 2,
        row: 1,
        cols: 30,
        rows: 10,
    };

    #[test]
    fn base64_matches_rfc_4648() {
        for (data, text) in [
            ("", ""),
            ("f", "Zg=="),
            ("fo", "Zm8="),
            ("foo", "Zm9v"),
            ("foob", "Zm9vYg=="),
            ("fooba", "Zm9vYmE="),
            ("foobar", "Zm9vYmFy"),
        ] {
            let mut out = Vec::new();
            base64(data.as_bytes(), &mut out);
            assert_eq!(out, text.as_bytes(), "{data}");
            assert_eq!(unbase64(&out), data.as_bytes());
        }
        let mut out = Vec::new();
        base64(&[0xfb, 0xff, 0xfe], &mut out);
        assert_eq!(out, b"+//+");
    }

    #[test]
    fn the_environment_names_kitty_and_iterm2_outside_multiplexers() {
        assert_eq!(
            protocol_from_env(env(&[("TERM", "xterm-kitty")])),
            Some(Protocol::Kitty)
        );
        assert_eq!(
            protocol_from_env(env(&[("TERM_PROGRAM", "ghostty")])),
            Some(Protocol::Kitty)
        );
        assert_eq!(
            protocol_from_env(env(&[("TERM_PROGRAM", "WezTerm")])),
            Some(Protocol::Kitty)
        );
        assert_eq!(
            protocol_from_env(env(&[("TERM_PROGRAM", "iTerm.app")])),
            Some(Protocol::Iterm2)
        );
        assert_eq!(
            protocol_from_env(env(&[("LC_TERMINAL", "iTerm2")])),
            Some(Protocol::Iterm2)
        );
        assert_eq!(protocol_from_env(env(&[("TERM_PROGRAM", "Apple_Terminal")])), None);
        let tmux = [("TMUX", "/tmp/tmux-501/default,1,0"), ("KITTY_WINDOW_ID", "1")];
        assert_eq!(protocol_from_env(env(&tmux)), None);
        assert_eq!(
            protocol_from_env(env(&[("TERM", "screen-256color"), ("LC_TERMINAL", "iTerm2")])),
            None
        );
    }

    #[test]
    fn probe_answers() {
        let kitty = b"\x1b_Gi=31;OK\x1b\\\x1b[6;20;10t\x1b[?62;22;52c";
        assert!(probe_done(kitty));
        assert_eq!(
            parse_probe(kitty),
            Probe {
                kitty: true,
                cell: Some((10, 20)),
                ..Probe::default()
            }
        );
        assert_eq!(parse_probe(kitty).protocol(), Some(Protocol::Kitty));
        assert_eq!(parse_probe(kitty).transfer(), Transfer::Inline);

        let sixel = b"\x1b[6;16;8t\x1b[?62;4;9;22c";
        assert_eq!(parse_probe(sixel).protocol(), Some(Protocol::Sixel));
        assert_eq!(parse_probe(sixel).cell, Some((8, 16)));

        let plain = b"\x1b[?1;2c";
        assert_eq!(parse_probe(plain), Probe::default());
        assert!(!probe_done(b"\x1b[6;16;8t"));
        assert!(!probe_done(b"\x1b[?62;4"));
        assert!(!parse_probe(b"\x1b_Gi=31;ENOTSUPPORTED\x1b\\\x1b[?62;4c").kitty);
        assert!(!parse_probe(b"\x1b[?62;44c").sixel);
    }

    #[test]
    fn the_probe_asks_for_shared_memory_and_files() {
        let query = String::from_utf8(probe_query(Some("/jmtui-1-p0"), Some("/tmp/tty-graphics-protocol-x"))).unwrap();
        let b64 = |text: &str| {
            let mut out = Vec::new();
            base64(text.as_bytes(), &mut out);
            String::from_utf8(out).unwrap()
        };
        let expected = format!(
            "\x1b_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\x1b\\\
             \x1b_Gi=32,s=1,v=1,a=q,t=s,f=24,S=3;{}\x1b\\\
             \x1b_Gi=33,s=1,v=1,a=q,t=t,f=24,S=3;{}\x1b\\\
             \x1b[16t\x1b[c",
            b64("/jmtui-1-p0"),
            b64("/tmp/tty-graphics-protocol-x")
        );
        assert_eq!(query, expected);
        let plain = String::from_utf8(probe_query(None, None)).unwrap();
        assert_eq!(plain, "\x1b_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\x1b\\\x1b[16t\x1b[c");

        // Ghostty on this machine: both; over ssh the names do not exist there.
        let local = b"\x1b_Gi=31;OK\x1b\\\x1b_Gi=32;OK\x1b\\\x1b_Gi=33;OK\x1b\\\x1b[?62;22c";
        assert_eq!(parse_probe(local).transfer(), Transfer::Shm);
        let file = b"\x1b_Gi=31;OK\x1b\\\x1b_Gi=32;EBADF:x\x1b\\\x1b_Gi=33;OK\x1b\\\x1b[?62;22c";
        assert_eq!(parse_probe(file).transfer(), Transfer::File);
        let remote = b"\x1b_Gi=31;OK\x1b\\\x1b_Gi=32;ENOENT:x\x1b\\\x1b_Gi=33;ENOENT:x\x1b\\\x1b[?62;22c";
        let remote = parse_probe(remote);
        assert!(remote.kitty);
        assert_eq!(remote.transfer(), Transfer::Inline);
    }

    /// Reads the shared memory object or file a Kitty command names, as the terminal does, and deletes it.
    fn load_local(keys: &str, payload: &str) -> Vec<u8> {
        let name = String::from_utf8(unbase64(payload.as_bytes())).unwrap();
        let size: usize = keys
            .split(',')
            .find_map(|k| k.strip_prefix("S="))
            .unwrap()
            .parse()
            .unwrap();
        let mut data = vec![0; size];
        if keys.contains("t=s") {
            assert!(name.starts_with("/jmtui-") && name.len() <= 31, "{name}");
            let file = shm_open(&name, libc::O_RDONLY).unwrap();
            let map = unsafe {
                use std::os::fd::AsRawFd;
                libc::mmap(
                    std::ptr::null_mut(),
                    size,
                    libc::PROT_READ,
                    libc::MAP_SHARED,
                    file.as_raw_fd(),
                    0,
                )
            };
            assert_ne!(map, libc::MAP_FAILED);
            data.copy_from_slice(unsafe { std::slice::from_raw_parts(map.cast::<u8>(), size) });
            unsafe { libc::munmap(map, size) };
            unlink(Transfer::Shm, &name);
        } else {
            let path = std::path::Path::new(&name);
            assert!(path.starts_with(std::env::temp_dir()));
            assert!(name.contains("tty-graphics-protocol"));
            std::fs::File::open(path).unwrap().read_exact(&mut data).unwrap();
            std::fs::remove_file(path).unwrap();
        }
        data
    }

    #[test]
    fn kitty_sends_frames_through_shared_memory_and_files() {
        let _local = LOCAL_TESTS.lock().unwrap_or_else(|e| e.into_inner());
        let transfers = if shm_available() {
            vec![Transfer::Shm, Transfer::File]
        } else {
            vec![Transfer::File]
        };
        for transfer in transfers {
            let frame = card(13, 7);
            let mut encoder = Encoder::new(Protocol::Kitty, transfer);
            assert!(encoder.ready());
            let mut out = Vec::new();
            encoder.encode(&frame, AT, &mut out);
            let text = String::from_utf8(out).unwrap();
            let command = text
                .strip_prefix("\x1b7\x1b[2;3H\x1b_G")
                .unwrap()
                .strip_suffix("\x1b\\\x1b8")
                .unwrap();
            let (keys, payload) = command.split_once(';').unwrap();
            assert_eq!(
                keys,
                format!(
                    "a=T,f=24,t={},s=13,v=7,S={},i={KITTY_ID},p=1,c=30,r=10,C=1,q=2",
                    transfer.key(),
                    13 * 7 * 3
                )
            );
            assert!(!encoder.ready(), "{transfer:?}: the terminal has not read it yet");
            assert_eq!(load_local(keys, payload), rgb_of(&frame));
            assert!(encoder.ready(), "{transfer:?}: read and deleted");
            assert_eq!(encoder.how(), format!("kitty {}", transfer.name()));
        }
    }

    #[test]
    fn unread_frames_are_deleted_and_after_three_frames_go_inline() {
        let _local = LOCAL_TESTS.lock().unwrap_or_else(|e| e.into_inner());
        let frame = card(4, 4);
        let mut encoder = Encoder::new(Protocol::Kitty, Transfer::File);
        for n in 0..MISSES {
            let mut out = Vec::new();
            encoder.encode(&frame, AT, &mut out);
            assert!(String::from_utf8_lossy(&out).contains("t=t"), "frame {n}");
            let (local, sent) = encoder.unread.as_mut().unwrap();
            let name = local.name.clone();
            *sent -= READ_TIMEOUT;
            assert!(encoder.ready(), "given up on after the timeout");
            assert!(!std::path::Path::new(&name).exists(), "and deleted");
        }
        assert_eq!(encoder.take_missed(), MISSES);
        assert_eq!(encoder.take_missed(), 0);
        assert_eq!(encoder.how(), "kitty inline");
        let mut out = Vec::new();
        encoder.encode(&frame, AT, &mut out);
        assert!(String::from_utf8_lossy(&out).contains("o=z"));
    }

    #[test]
    fn local_objects_go_on_drop_and_on_remove() {
        let _local = LOCAL_TESTS.lock().unwrap_or_else(|e| e.into_inner());
        if shm_available() {
            let shm = Local::create(Transfer::Shm, "t", b"abc").unwrap();
            assert!(shm.exists());
            let name = shm.name.clone();
            drop(shm);
            assert!(shm_open(&name, libc::O_RDONLY).is_err());
        }
        let file = Local::create(Transfer::File, "t", b"abc").unwrap();
        assert_eq!(std::fs::read(&file.name).unwrap(), b"abc");
        let name = file.name.clone();
        remove_local_objects();
        assert!(!std::path::Path::new(&name).exists());
        drop(file);
    }

    #[test]
    fn kitty_replaces_one_image_in_chunks() {
        let frame = card(97, 61);
        let mut encoder = Encoder::new(Protocol::Kitty, Transfer::Inline);
        let mut out = Vec::new();
        encoder.encode(&frame, AT, &mut out);
        let text = String::from_utf8(out).unwrap();
        let body = text
            .strip_prefix("\x1b7\x1b[2;3H")
            .unwrap()
            .strip_suffix("\x1b8")
            .unwrap();

        let mut data = Vec::new();
        let commands: Vec<&str> = body.split_terminator("\x1b\\").collect();
        assert!(commands.len() > 1, "a frame this size takes several chunks");
        for (n, command) in commands.iter().enumerate() {
            let (keys, payload) = command.strip_prefix("\x1b_G").unwrap().split_once(';').unwrap();
            assert!(payload.len() <= 4096);
            let more = if n + 1 < commands.len() { "m=1" } else { "m=0" };
            if n == 0 {
                assert_eq!(
                    keys,
                    format!("a=T,f=24,o=z,s=97,v=61,i={KITTY_ID},p=1,c=30,r=10,C=1,q=2,{more}")
                );
            } else {
                assert_eq!(keys, format!("{more},q=2"));
            }
            data.extend_from_slice(payload.as_bytes());
        }
        let mut pixels = Vec::new();
        flate2::read::ZlibDecoder::new(&unbase64(&data)[..])
            .read_to_end(&mut pixels)
            .unwrap();
        assert_eq!(pixels, rgb_of(&frame));

        let mut again = Vec::new();
        encoder.encode(&frame, AT, &mut again);
        assert_eq!(again, text.as_bytes(), "the next frame reuses the id and placement");

        assert!(encoder.ready(), "inline frames wait for nothing");

        let mut clear_kitty = Vec::new();
        clear(Protocol::Kitty, &mut clear_kitty);
        assert_eq!(clear_kitty, format!("\x1b_Ga=d,d=I,i={KITTY_ID},q=2\x1b\\").as_bytes());
    }

    #[test]
    fn iterm2_sends_a_png_sized_in_cells() {
        let frame = card(40, 25);
        let mut encoder = Encoder::new(Protocol::Iterm2, Transfer::Shm);
        let mut out = Vec::new();
        encoder.encode(&frame, AT, &mut out);
        let text = String::from_utf8(out).unwrap();
        let body = text
            .strip_prefix("\x1b7\x1b[2;3H")
            .unwrap()
            .strip_suffix("\x07\x1b8")
            .unwrap();
        let (keys, data) = body.strip_prefix("\x1b]1337;File=").unwrap().split_once(':').unwrap();
        let png_bytes = unbase64(data.as_bytes());
        assert_eq!(
            keys,
            format!(
                "inline=1;size={};width=30;height=10;preserveAspectRatio=0;doNotMoveCursor=1",
                png_bytes.len()
            )
        );
        let mut reader = png::Decoder::new(std::io::Cursor::new(png_bytes)).read_info().unwrap();
        let mut pixels = vec![0; reader.output_buffer_size()];
        let info = reader.next_frame(&mut pixels).unwrap();
        assert_eq!(
            (info.width, info.height, info.color_type),
            (40, 25, png::ColorType::Rgb)
        );
        assert_eq!(&pixels[..info.buffer_size()], rgb_of(&frame));
        assert_eq!(encoder.how(), "iTerm2", "only Kitty graphics take shared memory");
        let mut nothing = Vec::new();
        clear(Protocol::Iterm2, &mut nothing);
        assert!(nothing.is_empty());
    }

    #[test]
    fn sixel_registers() {
        assert_eq!(sixel_register(0, 0, 0), CUBE as u8);
        assert_eq!(sixel_register(255, 255, 255), (CUBE + GREYS - 1) as u8);
        assert_eq!(sixel_register(255, 0, 0), 180);
        assert_eq!(sixel_register(0, 0, 255), 5);
        assert_eq!(sixel_colour(180), [100, 0, 0]);
        assert_eq!(sixel_colour(CUBE + GREYS - 1), [100; 3]);
    }

    /// Decodes a Sixel image into palette registers per pixel (`None` where nothing was drawn).
    fn unsixel(data: &[u8]) -> (usize, usize, Vec<Option<u8>>) {
        let text = std::str::from_utf8(data).unwrap();
        let body = text
            .strip_prefix("\x1bP0;1;0q\"1;1;")
            .unwrap()
            .strip_suffix("\x1b\\")
            .unwrap();
        let (size, mut rest) = body.split_at(body.find('#').unwrap());
        let (w, h) = size.split_once(';').unwrap();
        let (w, h): (usize, usize) = (w.parse().unwrap(), h.parse().unwrap());
        let mut image = vec![None; w * h];
        let (mut x, mut band, mut reg) = (0, 0, 0u8);
        fn number(s: &str) -> (usize, &str) {
            let end = s.find(|c: char| !c.is_ascii_digit()).unwrap_or(s.len());
            (s[..end].parse().unwrap(), &s[end..])
        }
        let paint = |x: usize, band: usize, reg: u8, ch: char, image: &mut Vec<Option<u8>>| {
            let bits = ch as u8 - 63;
            for dy in 0..6 {
                if bits & (1 << dy) != 0 {
                    let y = band * 6 + dy;
                    assert!(x < w && y < h, "pixel {x},{y} outside the image");
                    assert!(image[y * w + x].is_none(), "pixel {x},{y} drawn twice");
                    image[y * w + x] = Some(reg);
                }
            }
        };
        while let Some(c) = rest.chars().next() {
            rest = &rest[1..];
            match c {
                '#' => {
                    let (n, after) = number(rest);
                    if let Some(def) = after.strip_prefix(";2;") {
                        let (_, after) = number(def);
                        let (_, after) = number(&after[1..]);
                        let (_, after) = number(&after[1..]);
                        rest = after;
                    } else {
                        reg = n as u8;
                        rest = after;
                    }
                }
                '!' => {
                    let (n, after) = number(rest);
                    let ch = after.chars().next().unwrap();
                    rest = &after[1..];
                    for _ in 0..n {
                        paint(x, band, reg, ch, &mut image);
                        x += 1;
                    }
                }
                '$' => x = 0,
                '-' => {
                    x = 0;
                    band += 1;
                }
                '?'..='~' => {
                    paint(x, band, reg, c, &mut image);
                    x += 1;
                }
                _ => panic!("unexpected {c:?}"),
            }
        }
        (w, h, image)
    }

    #[test]
    fn sixel_paints_every_pixel_once() {
        for (w, h) in [(37, 24), (50, 29), (1, 1)] {
            let frame = card(w, h);
            let mut out = Vec::new();
            let mut scratch = Vec::new();
            sixel(&frame, &mut scratch, &mut out);
            let (dw, dh, image) = unsixel(&out);
            assert_eq!((dw, dh), (w as usize, h as usize));
            let expected: Vec<Option<u8>> = frame
                .rgba
                .as_chunks::<4>()
                .0
                .iter()
                .map(|p| Some(sixel_register(p[0], p[1], p[2])))
                .collect();
            assert_eq!(image, expected, "{w}x{h}");
            assert!(
                !String::from_utf8_lossy(&out).ends_with("-\x1b\\"),
                "no band after the last"
            );
        }
    }
}
