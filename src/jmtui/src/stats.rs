//! Frame timings by stage, kept when `JMTUI_STATS` is set: a line a second to the file it names, and a summary
//! at exit (to that file, or to stderr when it is `1`).

use std::fmt::Write as _;
use std::fs::File;
use std::io::Write as _;
use std::sync::{Arc, Mutex};
use std::time::{Duration, Instant};

/// A frame's stages, in the order they run.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Stage {
    /// jmlib advancing and drawing (GL calls; the GPU may still be busy).
    Render,
    /// Reading the frame back from the GPU.
    Readback,
    /// Turning the pixels into what the protocol sends.
    Encode,
    /// Writing to the terminal, until the write returns.
    Write,
    /// Waiting for the terminal to take the previous frame's shared memory or file.
    Wait,
}

const STAGES: [Stage; 5] = [Stage::Render, Stage::Readback, Stage::Encode, Stage::Write, Stage::Wait];

impl Stage {
    fn name(self) -> &'static str {
        match self {
            Stage::Render => "render",
            Stage::Readback => "readback",
            Stage::Encode => "encode",
            Stage::Write => "write",
            Stage::Wait => "wait",
        }
    }
}

#[derive(Default)]
struct Counts {
    /// Milliseconds per stage, one entry per frame that went through it.
    times: [Vec<f32>; STAGES.len()],
    drawn: u64,
    shown: u64,
    dropped: u64,
    /// Frames sent through shared memory or a file that the terminal did not read in time.
    missed: u64,
    bytes: u64,
    /// The last image's size and how it was sent.
    image: Option<(u32, u32, &'static str)>,
}

impl Counts {
    fn line(&self, seconds: f64) -> String {
        let mut out = format!(
            "{seconds:6.1}s drawn {:4} shown {:4} dropped {:4}",
            self.drawn, self.shown, self.dropped
        );
        if self.missed > 0 {
            write!(out, " missed {}", self.missed).unwrap();
        }
        for stage in STAGES {
            let times = &self.times[stage as usize];
            if !times.is_empty() {
                let mean = times.iter().sum::<f32>() / times.len() as f32;
                write!(out, " {} {mean:.2}", stage.name()).unwrap();
            }
        }
        out.push_str(" ms");
        if let Some(per_frame) = self.bytes.checked_div(self.shown) {
            write!(out, " {} KB/frame", per_frame / 1024).unwrap();
        }
        if let Some((w, h, how)) = self.image {
            write!(out, " {w}x{h} {how}").unwrap();
        }
        out
    }
}

struct Inner {
    start: Instant,
    second: Instant,
    window: Counts,
    total: Counts,
    file: Option<File>,
}

/// Shared by the threads that draw and write frames; does nothing when `JMTUI_STATS` is not set.
#[derive(Clone, Default)]
pub struct Stats(Option<Arc<Mutex<Inner>>>);

impl Stats {
    /// Stats as `JMTUI_STATS` asks: none when unset, a summary on stderr for `1`, else to the file it names.
    pub fn from_env() -> Self {
        match std::env::var_os("JMTUI_STATS") {
            None => Self(None),
            Some(v) if v.is_empty() => Self(None),
            Some(v) if v == "1" => Self::new(None),
            Some(path) => Self::new(File::create(path).ok()),
        }
    }

    fn new(file: Option<File>) -> Self {
        let now = Instant::now();
        Self(Some(Arc::new(Mutex::new(Inner {
            start: now,
            second: now,
            window: Counts::default(),
            total: Counts::default(),
            file,
        }))))
    }

    pub fn enabled(&self) -> bool {
        self.0.is_some()
    }

    fn with(&self, body: impl FnOnce(&mut Inner)) {
        if let Some(inner) = &self.0 {
            let mut inner = inner.lock().unwrap_or_else(|e| e.into_inner());
            body(&mut inner);
            let now = Instant::now();
            if now - inner.second >= Duration::from_secs(1) {
                let line = inner.window.line((now - inner.start).as_secs_f64());
                if let Some(file) = &mut inner.file {
                    _ = writeln!(file, "{line}");
                }
                inner.window = Counts::default();
                inner.second = now;
            }
        }
    }

    /// Times `body` as `stage` of a frame.
    pub fn time<T>(&self, stage: Stage, body: impl FnOnce() -> T) -> T {
        if self.0.is_none() {
            return body();
        }
        let start = Instant::now();
        let value = body();
        self.add(stage, start.elapsed());
        value
    }

    pub fn add(&self, stage: Stage, time: Duration) {
        let ms = time.as_secs_f32() * 1000.0;
        self.with(|i| {
            i.window.times[stage as usize].push(ms);
            i.total.times[stage as usize].push(ms);
        });
    }

    /// A frame was drawn for the terminal.
    pub fn drawn(&self) {
        self.with(|i| {
            i.window.drawn += 1;
            i.total.drawn += 1;
        });
    }

    /// A frame was replaced by a newer one before it was sent.
    pub fn dropped(&self) {
        self.with(|i| {
            i.window.dropped += 1;
            i.total.dropped += 1;
        });
    }

    /// A frame sent through shared memory or a file was not read in time.
    pub fn missed(&self) {
        self.with(|i| {
            i.window.missed += 1;
            i.total.missed += 1;
        });
    }

    /// A `width` x `height` frame went to the terminal in `bytes` bytes, sent `how`.
    pub fn shown(&self, width: u32, height: u32, bytes: usize, how: &'static str) {
        self.with(|i| {
            for counts in [&mut i.window, &mut i.total] {
                counts.shown += 1;
                counts.bytes += bytes as u64;
                counts.image = Some((width, height, how));
            }
        });
    }

    /// Writes the summary of the whole run.
    pub fn finish(&self) {
        let Some(inner) = &self.0 else { return };
        let mut inner = inner.lock().unwrap_or_else(|e| e.into_inner());
        let seconds = inner.start.elapsed().as_secs_f64();
        let mut out = format!("total {}\n", inner.total.line(seconds));
        for stage in STAGES {
            let times = &mut inner.total.times[stage as usize];
            if times.is_empty() {
                continue;
            }
            times.sort_by(f32::total_cmp);
            let at = |q: f32| times[((times.len() - 1) as f32 * q).round() as usize];
            let mean = times.iter().sum::<f32>() / times.len() as f32;
            writeln!(
                out,
                "{:>8} ms: mean {mean:.2} p50 {:.2} p95 {:.2} max {:.2} ({} frames)",
                stage.name(),
                at(0.5),
                at(0.95),
                at(1.0),
                times.len()
            )
            .unwrap();
        }
        match &mut inner.file {
            Some(file) => _ = file.write_all(out.as_bytes()),
            None => eprint!("{out}"),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_line_has_the_means_of_the_stages_used() {
        let mut counts = Counts::default();
        counts.times[Stage::Render as usize] = vec![1.0, 3.0];
        counts.times[Stage::Write as usize] = vec![10.0];
        counts.drawn = 2;
        counts.shown = 1;
        counts.dropped = 1;
        counts.bytes = 4096;
        counts.image = Some((800, 500, "kitty shm"));
        assert_eq!(
            counts.line(2.0),
            "   2.0s drawn    2 shown    1 dropped    1 render 2.00 write 10.00 ms 4 KB/frame 800x500 kitty shm"
        );
    }

    #[test]
    fn disabled_stats_still_run_the_body() {
        let stats = Stats::default();
        assert!(!stats.enabled());
        assert_eq!(stats.time(Stage::Encode, || 7), 7);
        stats.finish();
    }
}
