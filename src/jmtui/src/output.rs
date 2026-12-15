//! Writing to the terminal on a thread of its own, so that a slow terminal costs image frames rather than
//! holding up the animation and the keys.
//!
//! The screen's text goes out in full and in order; an image frame waits in a one-frame slot, where a newer
//! frame, or text drawn without one, replaces it. Frames are encoded on the writer thread, only when they are
//! sent. For terminals that scale images the image size follows how many frames get through ([`next_budget`]).

use std::io::{self, Write};
use std::mem;
use std::sync::atomic::{AtomicU64, Ordering};
use std::sync::{Arc, Condvar, Mutex, MutexGuard};
use std::thread::JoinHandle;
use std::time::{Duration, Instant};

use crate::engine::Frame;
use crate::graphics::{Encoder, Placement};
use crate::stats::{Stage, Stats};

/// The most pixels an image frame has, for terminals that scale images: more only add detail on a Retina display.
pub const MAX_IMAGE_PIXELS: u64 = 1600 * 1000;

/// The fewest pixels the frame size goes down to when frames do not get through.
pub const MIN_IMAGE_PIXELS: u64 = 640 * 400;

/// How long the frame size stays before it is looked at again.
const BUDGET_WINDOW: Duration = Duration::from_secs(1);

/// The pixel budget after `drawn` frames of which `dropped` were not sent, the writer busy for `busy` of the time:
/// smaller when a sixth or more were dropped, larger when none were and the writer was mostly idle.
pub fn next_budget(budget: u64, drawn: u64, dropped: u64, busy: f64) -> u64 {
    // While paused only a few frames are drawn, which say little.
    if drawn < 5 {
        return budget;
    }
    let budget = if dropped * 6 >= drawn {
        budget * 7 / 10
    } else if dropped == 0 && busy < 0.4 {
        budget * 5 / 4
    } else {
        budget
    };
    budget.clamp(MIN_IMAGE_PIXELS, MAX_IMAGE_PIXELS)
}

const BEGIN_SYNC: &[u8] = b"\x1b[?2026h";
const END_SYNC: &[u8] = b"\x1b[?2026l";

/// An image frame and where it goes.
struct Image {
    frame: Frame,
    at: Placement,
}

#[derive(Default)]
struct Slot {
    text: Vec<u8>,
    image: Option<Image>,
    /// The last [`Output::send`] set `image` (to a frame or to none) since the writer looked.
    replaced: bool,
    /// Frame buffers to draw into again.
    spare: Vec<Frame>,
    done: bool,
    /// The write that failed; the next send returns it.
    error: Option<io::Error>,
}

struct Shared {
    /// What has been written since the last send.
    text: Mutex<Vec<u8>>,
    slot: Mutex<Slot>,
    wake: Condvar,
    budget: AtomicU64,
    drawn: AtomicU64,
    dropped: AtomicU64,
    stats: Stats,
}

impl Shared {
    fn slot(&self) -> MutexGuard<'_, Slot> {
        self.slot.lock().unwrap_or_else(|e| e.into_inner())
    }

    fn drop_frame(&self) {
        self.dropped.fetch_add(1, Ordering::Relaxed);
        self.stats.dropped();
    }
}

/// The terminal's output: what is written to its [`Sink`]s waits until [`Output::send`] hands it, with the frame
/// that goes with it, to the writer thread.
pub struct Output {
    shared: Arc<Shared>,
    thread: Option<JoinHandle<()>>,
}

/// Where ratatui and the app write the screen's text.
pub struct Sink(Arc<Shared>);

impl Write for Sink {
    fn write(&mut self, bytes: &[u8]) -> io::Result<usize> {
        self.0
            .text
            .lock()
            .unwrap_or_else(|e| e.into_inner())
            .extend_from_slice(bytes);
        Ok(bytes.len())
    }

    /// Nothing: what is written waits for [`Output::send`], which sends it with its frame.
    fn flush(&mut self) -> io::Result<()> {
        Ok(())
    }
}

impl Output {
    /// Output to stdout; image frames are encoded with `encoder`.
    pub fn new(encoder: Option<Encoder>, stats: Stats) -> Self {
        Self::to(io::stdout(), encoder, stats)
    }

    fn to(out: impl Write + Send + 'static, encoder: Option<Encoder>, stats: Stats) -> Self {
        let shared = Arc::new(Shared {
            text: Mutex::new(Vec::new()),
            slot: Mutex::new(Slot::default()),
            wake: Condvar::new(),
            budget: AtomicU64::new(MAX_IMAGE_PIXELS),
            drawn: AtomicU64::new(0),
            dropped: AtomicU64::new(0),
            stats,
        });
        let thread = {
            let shared = shared.clone();
            std::thread::spawn(move || write_frames(&shared, out, encoder))
        };
        Self {
            shared,
            thread: Some(thread),
        }
    }

    /// A writer for the screen's text.
    pub fn sink(&self) -> Sink {
        Sink(self.shared.clone())
    }

    fn take_text(&self) -> Vec<u8> {
        mem::take(&mut *self.shared.text.lock().unwrap_or_else(|e| e.into_inner()))
    }

    /// Whether text sent earlier is still waiting for the terminal.
    pub fn backlogged(&self) -> bool {
        !self.shared.slot().text.is_empty()
    }

    /// The most pixels an image frame should have now.
    pub fn budget(&self) -> u64 {
        self.shared.budget.load(Ordering::Relaxed)
    }

    /// Sends what was written since the last send and, at `at`, `frame`, whose buffer is swapped for a spare
    /// one; without a frame, an image not yet sent is dropped, as the screen it was for has gone. Returns the
    /// error of a write that failed.
    pub fn send(&self, image: Option<(&mut Frame, Placement)>) -> io::Result<()> {
        let mut text = self.take_text();
        let mut slot = self.shared.slot();
        if let Some(error) = slot.error.take() {
            return Err(error);
        }
        slot.text.append(&mut text);
        if let Some(old) = slot.image.take() {
            self.shared.drop_frame();
            slot.spare.push(old.frame);
        }
        slot.image = image.map(|(frame, at)| {
            self.shared.drawn.fetch_add(1, Ordering::Relaxed);
            self.shared.stats.drawn();
            let spare = slot.spare.pop().unwrap_or_default();
            Image {
                frame: mem::replace(frame, spare),
                at,
            }
        });
        slot.replaced = true;
        drop(slot);
        self.shared.wake.notify_one();
        Ok(())
    }

    /// Sends what was written, waits for it to be written, and stops the writer; the image not yet sent is
    /// dropped. Later sends do nothing.
    pub fn finish(&mut self) {
        let Some(thread) = self.thread.take() else {
            return;
        };
        {
            let mut text = self.take_text();
            let mut slot = self.shared.slot();
            slot.text.append(&mut text);
            slot.image = None;
            slot.done = true;
        }
        self.shared.wake.notify_one();
        _ = thread.join();
    }
}

impl Drop for Output {
    fn drop(&mut self) {
        self.finish();
    }
}

/// The writer thread: sends text as it comes and the newest frame whenever the terminal has taken the last.
fn write_frames(shared: &Shared, mut out: impl Write, mut encoder: Option<Encoder>) {
    let mut held: Option<Image> = None;
    // When the held frame first had to wait for the terminal.
    let mut waiting: Option<Instant> = None;
    let mut bytes = Vec::new();
    let mut window = (Instant::now(), Duration::ZERO);
    loop {
        let (text, done) = {
            let mut slot = shared.slot();
            while !slot.done && slot.text.is_empty() && !slot.replaced {
                if held.is_none() {
                    slot = shared.wake.wait(slot).unwrap_or_else(|e| e.into_inner());
                } else {
                    let (s, timeout) = shared
                        .wake
                        .wait_timeout(slot, Duration::from_millis(1))
                        .unwrap_or_else(|e| e.into_inner());
                    slot = s;
                    if timeout.timed_out() {
                        break;
                    }
                }
            }
            if mem::take(&mut slot.replaced) {
                if let Some(old) = held.take() {
                    shared.drop_frame();
                    slot.spare.push(old.frame);
                }
                held = slot.image.take();
                if held.is_none() {
                    waiting = None;
                }
            }
            (mem::take(&mut slot.text), slot.done)
        };
        if done {
            _ = out.write_all(&text).and_then(|()| out.flush());
            return;
        }

        bytes.clear();
        let mut sent = None;
        if let Some(encoder) = &mut encoder {
            let start = Instant::now();
            let ready = held.is_some() && encoder.ready();
            for _ in 0..encoder.take_missed() {
                shared.stats.missed();
            }
            match held.take() {
                Some(image) if ready => {
                    let wait = waiting.take().map_or(Duration::ZERO, |w| start - w);
                    shared.stats.add(Stage::Wait, wait);
                    shared
                        .stats
                        .time(Stage::Encode, || encoder.encode(&image.frame, image.at, &mut bytes));
                    sent = Some((image, start, wait));
                }
                Some(image) => {
                    waiting.get_or_insert(start);
                    held = Some(image);
                }
                None => {}
            }
        }
        if text.is_empty() && sent.is_none() {
            continue;
        }
        let start = Instant::now();
        let written = [BEGIN_SYNC, &text, &bytes, END_SYNC]
            .iter()
            .try_for_each(|b| out.write_all(b))
            .and_then(|()| out.flush());
        if let Err(error) = written {
            shared.slot().error = Some(error);
            held = None;
            continue;
        }
        if let (Some((image, began, wait)), Some(encoder)) = (sent, &encoder) {
            shared.stats.add(Stage::Write, start.elapsed());
            shared
                .stats
                .shown(image.frame.width, image.frame.height, bytes.len(), encoder.how());
            shared.slot().spare.push(image.frame);
            window.1 += began.elapsed() + wait;
        }
        let elapsed = window.0.elapsed();
        if elapsed >= BUDGET_WINDOW {
            let drawn = shared.drawn.swap(0, Ordering::Relaxed);
            let dropped = shared.dropped.swap(0, Ordering::Relaxed);
            let busy = window.1.as_secs_f64() / elapsed.as_secs_f64();
            let budget = shared.budget.load(Ordering::Relaxed);
            shared
                .budget
                .store(next_budget(budget, drawn, dropped, busy), Ordering::Relaxed);
            window = (Instant::now(), Duration::ZERO);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::graphics::Protocol;
    use crate::graphics::Transfer;

    #[test]
    fn the_budget_follows_dropped_frames() {
        let max = MAX_IMAGE_PIXELS;
        assert_eq!(next_budget(max, 30, 10, 1.0), max * 7 / 10, "a third dropped");
        assert_eq!(next_budget(max, 30, 2, 0.9), max, "a few dropped: stays");
        assert_eq!(next_budget(max, 30, 0, 0.7), max, "busy: stays");
        assert_eq!(
            next_budget(MIN_IMAGE_PIXELS, 30, 0, 0.2),
            MIN_IMAGE_PIXELS * 5 / 4,
            "idle: grows"
        );
        assert_eq!(next_budget(max, 30, 0, 0.1), max, "never past the most");
        assert_eq!(
            next_budget(MIN_IMAGE_PIXELS, 30, 30, 1.0),
            MIN_IMAGE_PIXELS,
            "never under the fewest"
        );
        assert_eq!(
            next_budget(max / 2, 3, 3, 1.0),
            max / 2,
            "paused: too few frames to tell"
        );
    }

    /// A terminal that takes a while to read: each write waits.
    struct Slow(Arc<Mutex<Vec<u8>>>, Duration);

    impl Write for Slow {
        fn write(&mut self, bytes: &[u8]) -> io::Result<usize> {
            std::thread::sleep(self.1);
            self.0.lock().unwrap().extend_from_slice(bytes);
            Ok(bytes.len())
        }

        fn flush(&mut self) -> io::Result<()> {
            Ok(())
        }
    }

    fn frame(shade: u8) -> Frame {
        Frame {
            width: 2,
            height: 2,
            rgba: [shade, shade, shade, 255].repeat(4),
        }
    }

    const AT: Placement = Placement {
        col: 0,
        row: 0,
        cols: 1,
        rows: 1,
    };

    #[test]
    fn text_always_goes_and_frames_are_dropped_for_newer_ones() {
        let written = Arc::new(Mutex::new(Vec::new()));
        let terminal = Slow(written.clone(), Duration::from_millis(20));
        let encoder = Encoder::new(Protocol::Iterm2, Transfer::Inline);
        let mut output = Output::to(terminal, Some(encoder), Stats::default());
        let mut sink = output.sink();
        for n in 0..20u8 {
            write!(sink, "<{n}>").unwrap();
            let mut f = frame(n * 10);
            output.send(Some((&mut f, AT))).unwrap();
            std::thread::sleep(Duration::from_millis(5));
        }
        // Give the writer time to send the last frame before it stops.
        std::thread::sleep(Duration::from_millis(300));
        output.finish();
        let text = String::from_utf8_lossy(&written.lock().unwrap()).into_owned();
        let order: Vec<usize> = (0..20)
            .map(|n| text.find(&format!("<{n}>")).expect("every text"))
            .collect();
        assert!(order.windows(2).all(|w| w[0] < w[1]), "text in order");
        let images = text.matches("\x1b]1337;File=").count();
        assert!(images < 20, "frames dropped while the terminal was busy: {images} sent");
        assert!(images >= 1);
        assert!(text.ends_with("\x1b[?2026l"));
        assert!(output.send(None).is_ok(), "a send after finish does nothing");
    }

    #[test]
    fn a_send_without_a_frame_drops_the_one_waiting() {
        let written = Arc::new(Mutex::new(Vec::new()));
        let terminal = Slow(written.clone(), Duration::from_millis(50));
        let encoder = Encoder::new(Protocol::Iterm2, Transfer::Inline);
        let mut output = Output::to(terminal, Some(encoder), Stats::default());
        let mut sink = output.sink();
        write!(sink, "first").unwrap();
        output.send(Some((&mut frame(1), AT))).unwrap();
        // While the first is written, a frame comes and then text drawn without one.
        std::thread::sleep(Duration::from_millis(10));
        output.send(Some((&mut frame(2), AT))).unwrap();
        write!(sink, "text only").unwrap();
        output.send(None).unwrap();
        std::thread::sleep(Duration::from_millis(400));
        output.finish();
        let text = String::from_utf8_lossy(&written.lock().unwrap()).into_owned();
        let after = &text[text.find("text only").unwrap()..];
        assert!(
            !after.contains("\x1b]1337"),
            "no image after the text drawn without one"
        );
    }

    /// A terminal whose writes fail.
    struct Gone;

    impl Write for Gone {
        fn write(&mut self, _: &[u8]) -> io::Result<usize> {
            Err(io::Error::from_raw_os_error(libc::EIO))
        }

        fn flush(&mut self) -> io::Result<()> {
            Ok(())
        }
    }

    #[test]
    fn a_failed_write_comes_back_from_the_next_send() {
        let output = Output::to(Gone, None, Stats::default());
        let mut sink = output.sink();
        write!(sink, "x").unwrap();
        output.send(None).unwrap();
        let deadline = Instant::now() + Duration::from_secs(2);
        loop {
            std::thread::sleep(Duration::from_millis(5));
            match output.send(None) {
                Err(e) => break assert_eq!(e.raw_os_error(), Some(libc::EIO)),
                Ok(()) => assert!(Instant::now() < deadline, "the error never came back"),
            }
            write!(sink, "x").unwrap();
        }
    }

    /// A terminal on this machine that takes `delay` to read each temporary file frame, then deletes it.
    struct Reader(Arc<Mutex<Vec<u8>>>, Duration);

    impl Write for Reader {
        fn write(&mut self, bytes: &[u8]) -> io::Result<usize> {
            self.0.lock().unwrap().extend_from_slice(bytes);
            let text = String::from_utf8_lossy(bytes).into_owned();
            for command in text.split("\x1b_G").skip(1) {
                let Some((keys, rest)) = command.split_once(';') else {
                    continue;
                };
                if keys.contains("t=t") {
                    let name = crate::graphics::unbase64(rest.split('\x1b').next().unwrap().as_bytes());
                    let name = String::from_utf8(name).unwrap();
                    let delay = self.1;
                    std::thread::spawn(move || {
                        std::thread::sleep(delay);
                        _ = std::fs::remove_file(name);
                    });
                }
            }
            Ok(bytes.len())
        }

        fn flush(&mut self) -> io::Result<()> {
            Ok(())
        }
    }

    #[test]
    fn frames_wait_for_the_terminal_to_read_the_last_and_every_one_is_counted() {
        let _local = crate::graphics::LOCAL_TESTS.lock().unwrap_or_else(|e| e.into_inner());
        let written = Arc::new(Mutex::new(Vec::new()));
        let encoder = Encoder::new(Protocol::Kitty, Transfer::File);
        let output = Output::to(
            Reader(written.clone(), Duration::from_millis(60)),
            Some(encoder),
            Stats::default(),
        );
        let mut sink = output.sink();
        for n in 0..30 {
            write!(sink, "<{n}>").unwrap();
            output.send(Some((&mut frame(n), AT))).unwrap();
            std::thread::sleep(Duration::from_millis(10));
        }
        std::thread::sleep(Duration::from_millis(100));
        let (drawn, dropped) = (&output.shared.drawn, &output.shared.dropped);
        let (drawn, dropped) = (drawn.load(Ordering::Relaxed), dropped.load(Ordering::Relaxed));
        let text = String::from_utf8_lossy(&written.lock().unwrap()).into_owned();
        let sent = text.matches("t=t").count() as u64;
        assert!(text.contains("<29>"), "all the text");
        assert!(sent < 10, "one frame per read: {sent} sent");
        assert_eq!(drawn, 30);
        assert_eq!(sent + dropped, drawn, "each frame sent or dropped");
    }
}
