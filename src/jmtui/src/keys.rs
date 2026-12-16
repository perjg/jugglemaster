//! The keys on the juggler: the shared core's command table (`jm_commands`) with the app's titles, and the few
//! keys a terminal adds. The key handling, the help and the usage text all read it.

use std::sync::OnceLock;

use crate::core::{self, CommandTable};
use crate::strings::Strings;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Group {
    Patterns,
    Playback,
    View,
    Panels,
}

impl Group {
    fn of(id: &str) -> Option<Self> {
        Some(match id {
            "patterns" => Self::Patterns,
            "playback" => Self::Playback,
            "view" => Self::View,
            "panels" => Self::Panels,
            _ => return None,
        })
    }

    pub fn title(self, s: &Strings) -> &'static str {
        match self {
            Group::Patterns => s.help_patterns,
            Group::Playback => s.help_playback,
            Group::View => s.help_view,
            Group::Panels => s.help_panels,
        }
    }
}

/// What a key on the juggler does: the command table's ids this app has.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Command {
    PatternBrowser,
    SiteswapEntry,
    PreviousPattern,
    NextPattern,
    PreviousCategory,
    NextCategory,
    Randomize,
    Pause,
    NextThrow,
    NextFrame,
    Slower,
    Faster,
    BaseSpeed,
    NextObject,
    Camera1,
    Camera2,
    Camera3,
    Camera4,
    Camera5,
    Camera6,
    ZoomIn,
    ZoomOut,
    ZoomReset,
    AutoRotate,
    CameraMotion,
    Follow,
    Info,
    Share,
    NextDiagram,
    SiteswapOverlay,
    Help,
}

impl Command {
    /// The command for a table id; None for those this app does not have (the passing editor).
    pub fn of(id: &str) -> Option<Self> {
        Some(match id {
            "patternBrowser" => Self::PatternBrowser,
            "siteswapEntry" => Self::SiteswapEntry,
            "previousPattern" => Self::PreviousPattern,
            "nextPattern" => Self::NextPattern,
            "previousCategory" => Self::PreviousCategory,
            "nextCategory" => Self::NextCategory,
            "randomize" => Self::Randomize,
            "pause" => Self::Pause,
            "nextThrow" => Self::NextThrow,
            "nextFrame" => Self::NextFrame,
            "slower" => Self::Slower,
            "faster" => Self::Faster,
            "baseSpeed" => Self::BaseSpeed,
            "nextObject" => Self::NextObject,
            "camera1" => Self::Camera1,
            "camera2" => Self::Camera2,
            "camera3" => Self::Camera3,
            "camera4" => Self::Camera4,
            "camera5" => Self::Camera5,
            "camera6" => Self::Camera6,
            "zoomIn" => Self::ZoomIn,
            "zoomOut" => Self::ZoomOut,
            "zoomReset" => Self::ZoomReset,
            "autoRotate" => Self::AutoRotate,
            "cameraMotion" => Self::CameraMotion,
            "follow" => Self::Follow,
            "info" => Self::Info,
            "share" => Self::Share,
            "nextDiagram" => Self::NextDiagram,
            "siteswapOverlay" => Self::SiteswapOverlay,
            "help" => Self::Help,
            _ => return None,
        })
    }

    pub fn id(self) -> &'static str {
        match self {
            Self::PatternBrowser => "patternBrowser",
            Self::SiteswapEntry => "siteswapEntry",
            Self::PreviousPattern => "previousPattern",
            Self::NextPattern => "nextPattern",
            Self::PreviousCategory => "previousCategory",
            Self::NextCategory => "nextCategory",
            Self::Randomize => "randomize",
            Self::Pause => "pause",
            Self::NextThrow => "nextThrow",
            Self::NextFrame => "nextFrame",
            Self::Slower => "slower",
            Self::Faster => "faster",
            Self::BaseSpeed => "baseSpeed",
            Self::NextObject => "nextObject",
            Self::Camera1 => "camera1",
            Self::Camera2 => "camera2",
            Self::Camera3 => "camera3",
            Self::Camera4 => "camera4",
            Self::Camera5 => "camera5",
            Self::Camera6 => "camera6",
            Self::ZoomIn => "zoomIn",
            Self::ZoomOut => "zoomOut",
            Self::ZoomReset => "zoomReset",
            Self::AutoRotate => "autoRotate",
            Self::CameraMotion => "cameraMotion",
            Self::Follow => "follow",
            Self::Info => "info",
            Self::Share => "share",
            Self::NextDiagram => "nextDiagram",
            Self::SiteswapOverlay => "siteswapOverlay",
            Self::Help => "help",
        }
    }

    pub fn title(self, s: &Strings) -> &'static str {
        s.command(self.id())
    }

    /// The camera preset's place in the apps' order (0 for `camera1`), for the camera commands.
    pub fn camera_index(self) -> Option<usize> {
        [
            Self::Camera1,
            Self::Camera2,
            Self::Camera3,
            Self::Camera4,
            Self::Camera5,
            Self::Camera6,
        ]
        .iter()
        .position(|&c| c == self)
    }
}

/// A command as the table has it here.
#[derive(Debug, Clone)]
pub struct Entry {
    pub command: Command,
    pub group: Group,
    /// The characters that run it; the first is the one shown.
    pub keys: Vec<char>,
}

impl Entry {
    /// The key shown for it: Space for " ", letters in capitals.
    pub fn label(&self, s: &Strings) -> String {
        match self.keys.first() {
            Some(' ') => s.key_space.to_owned(),
            Some(key) => key.to_uppercase().collect(),
            None => String::new(),
        }
    }
}

pub struct Table {
    pub groups: Vec<Group>,
    /// The commands this app has, in the order they are shown.
    pub entries: Vec<Entry>,
}

impl Table {
    /// The table's commands that a terminal has: none that needs something of the platform (a full-screen
    /// window), and none this app leaves out.
    pub fn of(table: &CommandTable) -> Self {
        let groups = table.groups.iter().filter_map(|g| Group::of(g)).collect();
        let entries = table
            .commands
            .iter()
            .filter(|c| c.needs.is_none())
            .filter_map(|c| {
                Some(Entry {
                    command: Command::of(&c.id)?,
                    group: Group::of(&c.group)?,
                    keys: c.keys.iter().filter_map(|k| single_char(k)).collect(),
                })
            })
            .filter(|e| !e.keys.is_empty())
            .collect();
        Self { groups, entries }
    }

    /// The command a key runs; letters in either case.
    pub fn for_key(&self, key: char) -> Option<Command> {
        let find = |k: char| self.entries.iter().find(|e| e.keys.contains(&k)).map(|e| e.command);
        key.to_lowercase().next().and_then(find).or_else(|| find(key))
    }

    pub fn entry(&self, command: Command) -> Option<&Entry> {
        self.entries.iter().find(|e| e.command == command)
    }
}

fn single_char(text: &str) -> Option<char> {
    let mut chars = text.chars();
    let c = chars.next()?;
    chars.next().is_none().then_some(c)
}

/// The command table, read once.
pub fn table() -> &'static Table {
    static TABLE: OnceLock<Table> = OnceLock::new();
    TABLE.get_or_init(|| Table::of(&core::commands()))
}

/// A key the terminal adds to the command table's.
pub struct Extra {
    /// The keys as shown.
    pub keys: fn(&Strings) -> &'static str,
    /// What they do.
    pub what: fn(&Strings) -> &'static str,
}

const fn extra(keys: fn(&Strings) -> &'static str, what: fn(&Strings) -> &'static str) -> Extra {
    Extra { keys, what }
}

/// The terminal's own keys and mouse actions.
pub const EXTRAS: &[Extra] = &[
    extra(|_| "← →", |s| s.do_step_pattern),
    extra(|_| "↑ ↓", |s| s.do_speed),
    extra(|_| "M", |s| s.menu_button),
    extra(|_| "G", |s| s.do_renderer),
    extra(|_| "Tab", |s| s.do_quick_bar),
    extra(|_| "Tab Shift-Tab", |s| s.do_menu_tabs),
    extra(|_| "↑ ↓ ← →", |s| s.do_menu_move),
    extra(|_| "Enter Space", |s| s.do_menu_use),
    extra(|s| s.key_drag, |s| s.do_turn),
    extra(|s| s.key_right_drag, |s| s.do_pan),
    extra(|s| s.key_scroll, |s| s.do_zoom),
    extra(|s| s.key_double_click, |s| s.command("autoRotate")),
    extra(|s| s.key_click_diagram, |s| s.command("pause")),
    extra(|s| s.key_click_names, |s| s.do_choose),
    extra(|_| "Esc", |s| s.do_close),
    extra(|_| "Q", |s| s.do_quit),
];

/// The keys as listed: each group's title, then each command's key and title; the terminal's own keys last.
pub fn sections(s: &Strings) -> Vec<(&'static str, Vec<(String, String)>)> {
    let table = table();
    let mut sections: Vec<_> = table
        .groups
        .iter()
        .map(|&group| {
            let keys = table
                .entries
                .iter()
                .filter(|e| e.group == group)
                .map(|e| (e.label(s), e.command.title(s).to_owned()))
                .collect();
            (group.title(s), keys)
        })
        .collect();
    let extras = EXTRAS.iter().map(|e| ((e.keys)(s).to_owned(), (e.what)(s).to_owned()));
    sections.push((s.help_terminal, extras.collect()));
    sections
}

/// Every key and what it does, in the order listed.
pub fn listed(s: &Strings) -> Vec<(String, String)> {
    sections(s).into_iter().flat_map(|(_, keys)| keys).collect()
}

/// The help's lines: each group's title, then its keys and what they do, keys padded to one width.
pub fn help_lines(s: &Strings) -> Vec<(Option<String>, String)> {
    let sections = sections(s);
    let width = sections
        .iter()
        .flat_map(|(_, keys)| keys.iter().map(|(k, _)| k.chars().count()))
        .max()
        .unwrap_or(0);
    let mut lines = Vec::new();
    for (title, keys) in sections {
        if !lines.is_empty() {
            lines.push((None, String::new()));
        }
        lines.push((None, title.to_owned()));
        for (key, what) in keys {
            let pad = width - key.chars().count();
            lines.push((Some(format!("{key}{}", " ".repeat(pad))), what));
        }
    }
    lines
}

/// The command line usage, with the keys.
pub fn usage(s: &Strings) -> String {
    let mut out = format!("{}\n{}\n", s.usage, s.usage_keys);
    for (key, what) in listed(s) {
        out += &format!("  {key:<19}{what}\n");
    }
    out + s.usage_end
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::strings::{EN, NB};

    #[test]
    fn the_core_table_gives_the_shared_keys() {
        let table = table();
        let key = |c| table.for_key(c);
        assert_eq!(key('p'), Some(Command::PatternBrowser));
        assert_eq!(key('P'), Some(Command::PatternBrowser), "either case");
        assert_eq!(key('s'), Some(Command::SiteswapEntry));
        assert_eq!(key('['), Some(Command::PreviousPattern));
        assert_eq!(key(']'), Some(Command::NextPattern));
        assert_eq!(key('{'), Some(Command::PreviousCategory));
        assert_eq!(key('}'), Some(Command::NextCategory));
        assert_eq!(key('r'), Some(Command::Randomize));
        assert_eq!(key(' '), Some(Command::Pause));
        assert_eq!(key('n'), Some(Command::NextThrow));
        assert_eq!(key(';'), Some(Command::NextFrame));
        assert_eq!(key(','), Some(Command::Slower));
        assert_eq!(key('.'), Some(Command::Faster));
        assert_eq!(key('/'), Some(Command::BaseSpeed));
        assert_eq!(key('o'), Some(Command::NextObject));
        assert_eq!(key('1'), Some(Command::Camera1));
        assert_eq!(key('6'), Some(Command::Camera6));
        assert_eq!(key('+'), Some(Command::ZoomIn));
        assert_eq!(key('='), Some(Command::ZoomIn));
        assert_eq!(key('-'), Some(Command::ZoomOut));
        assert_eq!(key('0'), Some(Command::ZoomReset));
        assert_eq!(key('a'), Some(Command::AutoRotate));
        assert_eq!(key('v'), Some(Command::CameraMotion));
        assert_eq!(key('j'), Some(Command::Follow));
        assert_eq!(key('i'), Some(Command::Info));
        assert_eq!(key('l'), Some(Command::Share));
        assert_eq!(key('d'), Some(Command::NextDiagram));
        assert_eq!(key('t'), Some(Command::SiteswapOverlay));
        assert_eq!(key('?'), Some(Command::Help));
        assert_eq!(key('f'), None, "no full-screen window");
        assert_eq!(key('e'), None, "no passing editor");
        for extra in ['q', 'g', 'm', 'c', 'y', ':'] {
            assert_eq!(key(extra), None, "{extra}");
        }
        let core = core::commands();
        let known = core
            .commands
            .iter()
            .filter(|c| c.needs.is_none() && Command::of(&c.id).is_some());
        assert_eq!(known.count(), table.entries.len());
        assert_eq!(table.groups.len(), 4);
    }

    #[test]
    fn every_command_has_a_title() {
        for s in [&EN, &NB] {
            for entry in &table().entries {
                assert_ne!(entry.command.title(s), entry.command.id(), "{}", entry.command.id());
            }
        }
        assert_eq!(EN.command("help"), "Shortcuts and controls");
        let space = table().entry(Command::Pause).unwrap();
        assert_eq!(space.label(&EN), "Space");
        assert_eq!(table().entry(Command::PatternBrowser).unwrap().label(&EN), "P");
    }

    #[test]
    fn help_and_usage_list_every_key() {
        for s in [&EN, &NB] {
            let lines = help_lines(s);
            let usage = usage(s);
            let listed = listed(s);
            for (_, what) in &listed {
                assert!(lines.iter().any(|(_, w)| w == what), "{what}");
                assert!(usage.contains(what.as_str()), "{what}");
            }
            assert_eq!(lines.iter().filter(|(k, _)| k.is_some()).count(), listed.len());
            assert_eq!(listed.len(), table().entries.len() + EXTRAS.len());
        }
        assert!(usage(&NB).contains("Taster:"));
    }
}
