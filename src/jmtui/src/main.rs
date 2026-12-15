use std::path::PathBuf;
use std::process::ExitCode;

use std::io::IsTerminal;

use jmtui::app::{self, RendererChoice};
use jmtui::keys;
use jmtui::library::Catalog;
use jmtui::player::{state_of_link, Player};
use jmtui::snapshot::write_png;
use jmtui::strings::{strings, Strings};
use jmtui::{Engine, Error};

struct Args {
    renderer: RendererChoice,
    snapshot: Option<PathBuf>,
    size: (u32, u32),
    frames: u32,
    link: Option<String>,
}

fn parse_size(text: &str) -> Option<(u32, u32)> {
    let (w, h) = text.split_once(['x', 'X'])?;
    let (w, h) = (w.parse().ok()?, h.parse().ok()?);
    (w > 0 && h > 0 && w <= 8192 && h <= 8192).then_some((w, h))
}

enum Parsed {
    Run(Args),
    Exit(ExitCode),
}

fn parse_args(mut args: impl Iterator<Item = String>) -> Result<Parsed, String> {
    let mut parsed = Args {
        renderer: RendererChoice::Auto,
        snapshot: None,
        size: (800, 600),
        frames: 60,
        link: None,
    };
    while let Some(arg) = args.next() {
        let s = strings();
        let mut value = |name: &str| args.next().ok_or_else(|| Strings::fill(s.err_needs_value, &[name]));
        match arg.as_str() {
            "-h" | "--help" => {
                print!("{}", keys::usage(s));
                return Ok(Parsed::Exit(ExitCode::SUCCESS));
            }
            "-V" | "--version" => {
                println!("jmtui {}", env!("CARGO_PKG_VERSION"));
                return Ok(Parsed::Exit(ExitCode::SUCCESS));
            }
            "--renderer" => {
                let text = value("--renderer")?;
                parsed.renderer =
                    RendererChoice::parse(&text).ok_or_else(|| Strings::fill(s.err_renderer, &[&text]))?;
            }
            "--snapshot" => parsed.snapshot = Some(PathBuf::from(value("--snapshot")?)),
            "--size" => {
                let text = value("--size")?;
                parsed.size = parse_size(&text).ok_or_else(|| Strings::fill(s.err_size, &[&text]))?;
            }
            "--frames" => {
                let text = value("--frames")?;
                parsed.frames = text.parse().map_err(|_| Strings::fill(s.err_frames, &[&text]))?;
            }
            "--" => {
                if let Some(link) = args.next() {
                    set_link(&mut parsed, link)?;
                }
            }
            o if o.starts_with('-') && o.len() > 1 => return Err(Strings::fill(s.err_unknown_option, &[o])),
            _ => set_link(&mut parsed, arg)?,
        }
    }
    Ok(Parsed::Run(parsed))
}

fn set_link(args: &mut Args, link: String) -> Result<(), String> {
    if args.link.is_some() {
        return Err(strings().err_one_link.into());
    }
    args.link = Some(link);
    Ok(())
}

fn snapshot(args: &Args, path: &std::path::Path) -> Result<(), Error> {
    let (width, height) = args.size;
    let engine = Engine::new(width, height)?;
    engine.set_fixed_frame_rate(60.0);
    let library = Catalog::leak_embedded().map_err(|e| Error(format!("{}: {e}", strings().err_library)))?;
    let mut player = Player::new(&engine, Some(library));
    player.load_or_default(&engine, state_of_link(args.link.as_deref().unwrap_or("")))?;
    if args.frames == 0 {
        engine.draw();
    } else {
        engine.step(args.frames);
    }
    let frame = engine.read()?;
    write_png(&frame, path)
}

fn main() -> ExitCode {
    let args = match parse_args(std::env::args().skip(1)) {
        Ok(Parsed::Run(args)) => args,
        Ok(Parsed::Exit(code)) => return code,
        Err(e) => {
            eprintln!("jmtui: {e}\n\n{}", keys::usage(strings()));
            return ExitCode::from(2);
        }
    };
    let result = match &args.snapshot {
        Some(path) => snapshot(&args, path),
        None if !std::io::stdout().is_terminal() || !std::io::stdin().is_terminal() => {
            eprintln!("jmtui: {}\n\n{}", strings().err_needs_terminal, keys::usage(strings()));
            return ExitCode::from(2);
        }
        None => app::run(args.link.as_deref(), args.renderer),
    };
    match result {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("jmtui: {e}");
            ExitCode::FAILURE
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn parse(args: &[&str]) -> Result<Args, String> {
        match parse_args(args.iter().map(|s| s.to_string()))? {
            Parsed::Run(args) => Ok(args),
            Parsed::Exit(_) => Err("exit".into()),
        }
    }

    #[test]
    fn sizes_are_w_x_h() {
        assert_eq!(parse_size("640x480"), Some((640, 480)));
        assert_eq!(parse_size("0x480"), None);
        assert_eq!(parse_size("640"), None);
        assert_eq!(parse_size("99999x10"), None);
    }

    #[test]
    fn options_and_a_link() {
        let args = parse(&["--snapshot", "a.png", "--size", "320x200", "pattern=531"]).unwrap();
        assert_eq!(args.snapshot, Some(PathBuf::from("a.png")));
        assert_eq!(args.size, (320, 200));
        assert_eq!(args.link.as_deref(), Some("pattern=531"));
        assert!(parse(&["--size"]).is_err());
        assert!(parse(&["--bogus"]).is_err());
        assert!(parse(&["a", "b"]).is_err());
        assert_eq!(parse(&["--", "-x"]).unwrap().link.as_deref(), Some("-x"));
        assert_eq!(
            parse(&["--renderer", "halfblock"]).unwrap().renderer,
            RendererChoice::HalfBlock
        );
        assert_eq!(parse(&["--renderer", "retro"]).unwrap().renderer, RendererChoice::Retro);
        assert_eq!(
            parse(&["--renderer", "sextant"]).unwrap().renderer,
            RendererChoice::Sextant
        );
        assert_eq!(
            parse(&["--renderer", "octant"]).unwrap().renderer,
            RendererChoice::Octant
        );
        assert!(parse(&["--renderer", "ascii"]).is_err());
    }
}
