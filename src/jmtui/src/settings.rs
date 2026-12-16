//! The settings remembered between runs (`jm_state_remembered`), kept like the web app's in a JSON object of
//! link parameters, `{"speed":"2","stage":"park",...}`, in the XDG config dir: `$XDG_CONFIG_HOME/jmtui` or
//! `~/.config/jmtui`. Beside them, what the app keeps for itself as the Mac app keeps it in its defaults: the
//! quick bar's pins, whether the help hint was shown, the recent siteswaps and patterns, and the generator's
//! choices.

use std::collections::BTreeMap;
use std::io;
use std::path::{Path, PathBuf};

use crate::core;
use crate::recent::{RecentPattern, RecentSiteswap};
use crate::retro::{self, Screen};

const FILE: &str = "settings.json";
const APP_FILE: &str = "app.json";

/// jmtui's config dir; None when neither `XDG_CONFIG_HOME` (absolute) nor `HOME` is set.
pub fn config_dir(env: impl Fn(&str) -> Option<String>) -> Option<PathBuf> {
    let xdg = env("XDG_CONFIG_HOME").map(PathBuf::from).filter(|p| p.is_absolute());
    let base = xdg.or_else(|| {
        env("HOME")
            .filter(|h| !h.is_empty())
            .map(|h| Path::new(&h).join(".config"))
    })?;
    Some(base.join("jmtui"))
}

pub struct Remembered {
    path: Option<PathBuf>,
    saved: BTreeMap<String, String>,
}

impl Remembered {
    /// What is saved in `dir`; nothing when it is None or the file does not read.
    pub fn load(dir: Option<PathBuf>) -> Self {
        let path = dir.map(|d| d.join(FILE));
        let saved = path
            .as_ref()
            .and_then(|p| std::fs::read_to_string(p).ok())
            .and_then(|text| serde_json::from_str(&text).ok())
            .unwrap_or_default();
        Self { path, saved }
    }

    /// A link's query with the remembered settings it leaves out put back.
    pub fn merge(&self, query: &str) -> String {
        core::state_merge_remembered(query, &self.saved)
    }

    /// Saves the remembered settings of a query string, when they changed.
    pub fn save(&mut self, query: &str) -> io::Result<()> {
        let remembered = core::state_remembered(query);
        if remembered == self.saved {
            return Ok(());
        }
        if let Some(path) = &self.path {
            let text = serde_json::to_string_pretty(&remembered).map_err(io::Error::other)?;
            write_whole(path, &(text + "\n"))?;
        }
        self.saved = remembered;
        Ok(())
    }
}

/// The JSON in `path`; null when it does not read.
fn read_json(path: &Path) -> serde_json::Value {
    std::fs::read_to_string(path)
        .ok()
        .and_then(|text| serde_json::from_str(&text).ok())
        .unwrap_or_default()
}

/// app.json's `jmtui_renderer` by terminal; empty for anything else, such as the single string saved for every
/// terminal before.
fn renderers_of(saved: &serde_json::Value) -> BTreeMap<String, String> {
    let Some(map) = saved.get("jmtui_renderer").and_then(|v| v.as_object()) else {
        return BTreeMap::new();
    };
    map.iter()
        .filter_map(|(terminal, id)| Some((terminal.clone(), id.as_str()?.to_owned())))
        .collect()
}

/// app.json's `jmtui_path_bar`: on unless saved off.
fn path_bar_of(saved: &serde_json::Value) -> bool {
    saved.get("jmtui_path_bar").and_then(|v| v.as_bool()) != Some(false)
}

/// app.json's `jmtui_retro`, `{"screen": "green", "dither": true, "style": "color"}`: each part as saved, else
/// as at first.
fn retro_of(saved: &serde_json::Value) -> retro::Options {
    let saved = saved.get("jmtui_retro");
    let part = |key: &str| saved.and_then(|r| r.get(key));
    retro::Options {
        screen: part("screen")
            .and_then(|v| v.as_str())
            .and_then(Screen::of)
            .unwrap_or_default(),
        dither: part("dither").and_then(|v| v.as_bool()) == Some(true),
        color: part("style").and_then(|v| v.as_str()) == Some("color"),
    }
}

fn retro_json(options: retro::Options) -> serde_json::Value {
    serde_json::json!({
        "screen": options.screen.id(),
        "dither": options.dither,
        "style": if options.color { "color" } else { "mono" },
    })
}

/// A flag of app.json that, once set, stays set.
fn flag_of(saved: &serde_json::Value, key: &str) -> bool {
    saved.get(key).and_then(|v| v.as_bool()) == Some(true)
}

/// Writes `text` to `path` through a file beside it, so a crash leaves the old file whole.
fn write_whole(path: &Path, text: &str) -> io::Result<()> {
    if let Some(dir) = path.parent() {
        std::fs::create_dir_all(dir)?;
    }
    let partial = path.with_extension(format!("json.{}.partial", std::process::id()));
    std::fs::write(&partial, text)?;
    std::fs::rename(&partial, path)
}

/// The app's own settings, under the Mac's names: `jm_quickbar` (the pinned quick controls' ids,
/// comma-separated), `jm_quickbar_known` (the controls there were when they were saved, the same way),
/// `jm_help_hint` (the hint was shown), `jm_recent_siteswaps` and `jm_recent_patterns` (the web's lists),
/// `jm_generator` (the generator's choices) and `jm_generator_open` (the generator is unfolded); and the terminal's
/// own `jmtui_renderer` (the renderer chosen in each terminal: `image`, `halfblock`, `sextant`, `octant`
/// or `retro` by [`crate::app::terminal_id`]), `jmtui_retro` (retro's options, for every terminal),
/// `jmtui_path_bar` (the pattern's path shows above the siteswap; on when absent), `jmtui_look_hint` (the hint for
/// `g` was shown) and `jmtui_look_added` (Look was put in pins saved before it existed, once).
#[derive(Debug, Clone, PartialEq)]
pub struct AppSettings {
    path: Option<PathBuf>,
    /// None until the pins are changed.
    pub quickbar: Option<String>,
    pub quickbar_known: Option<String>,
    pub help_hint: bool,
    pub recent_siteswaps: Vec<RecentSiteswap>,
    pub recent_patterns: Vec<RecentPattern>,
    /// None until the choices are changed.
    pub generator: Option<serde_json::Value>,
    pub generator_open: bool,
    /// Whether the line with where the pattern sits in the library shows.
    pub path_bar: bool,
    /// `path_bar` as loaded, to tell this run's change from another run's when saving.
    loaded_path_bar: bool,
    /// The renderer chosen in each terminal, by terminal.
    pub renderers: BTreeMap<String, String>,
    /// `renderers` as loaded, to tell this run's choices from other runs' when saving.
    loaded_renderers: BTreeMap<String, String>,
    pub retro: retro::Options,
    /// `retro` as loaded, to tell this run's change from another run's when saving.
    loaded_retro: retro::Options,
    pub look_hint: bool,
    pub look_added: bool,
}

impl AppSettings {
    /// What is saved in `dir`; nothing when it is None or the file does not read.
    pub fn load(dir: Option<PathBuf>) -> Self {
        let path = dir.map(|d| d.join(APP_FILE));
        let saved = path.as_deref().map(read_json).unwrap_or_default();
        let renderers = renderers_of(&saved);
        let list = |key: &str| saved.get(key).cloned().unwrap_or_default();
        Self {
            path,
            quickbar: saved.get("jm_quickbar").and_then(|v| v.as_str()).map(str::to_owned),
            quickbar_known: saved
                .get("jm_quickbar_known")
                .and_then(|v| v.as_str())
                .map(str::to_owned),
            help_hint: saved.get("jm_help_hint").and_then(|v| v.as_bool()) == Some(true),
            recent_siteswaps: serde_json::from_value(list("jm_recent_siteswaps")).unwrap_or_default(),
            recent_patterns: serde_json::from_value(list("jm_recent_patterns")).unwrap_or_default(),
            generator: saved.get("jm_generator").cloned(),
            generator_open: saved.get("jm_generator_open").and_then(|v| v.as_bool()) == Some(true),
            path_bar: path_bar_of(&saved),
            loaded_path_bar: path_bar_of(&saved),
            loaded_renderers: renderers.clone(),
            renderers,
            retro: retro_of(&saved),
            loaded_retro: retro_of(&saved),
            look_hint: flag_of(&saved, "jmtui_look_hint"),
            look_added: flag_of(&saved, "jmtui_look_added"),
        }
    }

    /// Saves, keeping what another run saved meanwhile of what this run did not change since its last save.
    pub fn save(&mut self) -> io::Result<()> {
        let Some(path) = &self.path else {
            return Ok(());
        };
        let mut saved = serde_json::Map::new();
        if let Some(pins) = &self.quickbar {
            saved.insert("jm_quickbar".into(), pins.clone().into());
        }
        if let Some(known) = &self.quickbar_known {
            saved.insert("jm_quickbar_known".into(), known.clone().into());
        }
        saved.insert("jm_help_hint".into(), self.help_hint.into());
        let siteswaps = serde_json::to_value(&self.recent_siteswaps).map_err(io::Error::other)?;
        let patterns = serde_json::to_value(&self.recent_patterns).map_err(io::Error::other)?;
        saved.insert("jm_recent_siteswaps".into(), siteswaps);
        saved.insert("jm_recent_patterns".into(), patterns);
        if let Some(generator) = &self.generator {
            saved.insert("jm_generator".into(), generator.clone());
        }
        saved.insert("jm_generator_open".into(), self.generator_open.into());
        // Another run, in another terminal, may have saved its own choices since this one loaded.
        let on_disk = read_json(path);
        let path_bar = if self.path_bar == self.loaded_path_bar {
            path_bar_of(&on_disk)
        } else {
            self.path_bar
        };
        saved.insert("jmtui_path_bar".into(), path_bar.into());
        let retro = if self.retro == self.loaded_retro {
            retro_of(&on_disk)
        } else {
            self.retro
        };
        saved.insert("jmtui_retro".into(), retro_json(retro));
        for (key, set) in [
            ("jmtui_look_hint", self.look_hint),
            ("jmtui_look_added", self.look_added),
        ] {
            saved.insert(key.into(), (set || flag_of(&on_disk, key)).into());
        }
        let mut renderers = renderers_of(&on_disk);
        for (terminal, id) in &self.renderers {
            if self.loaded_renderers.get(terminal) != Some(id) {
                renderers.insert(terminal.clone(), id.clone());
            }
        }
        if !renderers.is_empty() {
            let renderers = serde_json::to_value(&renderers).map_err(io::Error::other)?;
            saved.insert("jmtui_renderer".into(), renderers);
        }
        let text = serde_json::to_string_pretty(&saved).map_err(io::Error::other)?;
        write_whole(path, &(text + "\n"))?;
        // A change from here on, back to what this run loaded too, is this run's.
        self.loaded_path_bar = self.path_bar;
        self.loaded_retro = self.retro;
        self.loaded_renderers = self.renderers.clone();
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::core::{state_from_query, State};
    use serde_json::Value;

    fn temp_dir(name: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!("jmtui-test-{}-{name}", std::process::id()));
        _ = std::fs::remove_dir_all(&dir);
        dir
    }

    fn get<'a>(state: &'a State, key: &str) -> Option<&'a Value> {
        state.get(key)
    }

    #[test]
    fn the_config_dir_follows_xdg() {
        let env = |pairs: &'static [(&str, &str)]| {
            move |k: &str| pairs.iter().find(|(key, _)| *key == k).map(|(_, v)| v.to_string())
        };
        assert_eq!(
            config_dir(env(&[("XDG_CONFIG_HOME", "/x/cfg"), ("HOME", "/home/a")])),
            Some(PathBuf::from("/x/cfg/jmtui"))
        );
        assert_eq!(
            config_dir(env(&[("XDG_CONFIG_HOME", "relative"), ("HOME", "/home/a")])),
            Some(PathBuf::from("/home/a/.config/jmtui"))
        );
        assert_eq!(config_dir(env(&[])), None);
    }

    #[test]
    fn remembered_settings_merge_under_a_link() {
        let dir = temp_dir("merge");
        let mut remembered = Remembered::load(Some(dir.clone()));
        assert_eq!(remembered.merge("pattern=531"), "pattern=531");

        remembered.save("pattern=531&speed=2&stage=park&mode=2d").unwrap();
        let text = std::fs::read_to_string(dir.join(FILE)).unwrap();
        assert!(text.contains("\"stage\"") && !text.contains("pattern"), "{text}");

        let again = Remembered::load(Some(dir.clone()));
        let state = state_from_query(&again.merge("pattern=97531&stage=night"));
        assert_eq!(
            get(&state, "pattern"),
            Some(&Value::from("97531")),
            "the link's pattern"
        );
        assert_eq!(get(&state, "stage"), Some(&Value::from("night")), "the link wins");
        assert_eq!(get(&state, "speed").and_then(Value::as_f64), Some(2.0), "remembered");
        assert_eq!(get(&state, "mode"), Some(&Value::from("2d")), "remembered");

        let state = state_from_query(&again.merge(""));
        assert_eq!(
            get(&state, "pattern"),
            Some(&Value::from("3")),
            "patterns are not remembered"
        );
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn a_missing_or_broken_file_remembers_nothing() {
        let dir = temp_dir("broken");
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join(FILE), "{ broken").unwrap();
        assert_eq!(Remembered::load(Some(dir.clone())).merge("pattern=3"), "pattern=3");
        assert_eq!(Remembered::load(None).merge("speed=2"), "speed=2");
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn a_renderer_saved_for_every_terminal_is_ignored() {
        let dir = temp_dir("old-renderer");
        std::fs::create_dir_all(&dir).unwrap();
        let text = r#"{"jm_help_hint": true, "jmtui_renderer": "retro"}"#;
        std::fs::write(dir.join(APP_FILE), text).unwrap();
        let mut settings = AppSettings::load(Some(dir.clone()));
        assert!(settings.help_hint);
        assert!(settings.renderers.is_empty());
        settings.renderers.insert("ghostty".into(), "image".into());
        settings.save().unwrap();
        assert_eq!(AppSettings::load(Some(dir.clone())).renderers, settings.renderers);
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn each_run_saves_only_its_own_terminals_renderer() {
        let dir = temp_dir("two-runs");
        let mut ghostty = AppSettings::load(Some(dir.clone()));
        let mut apple = AppSettings::load(Some(dir.clone()));
        ghostty.renderers.insert("ghostty".into(), "image".into());
        ghostty.save().unwrap();
        apple.renderers.insert("Apple_Terminal".into(), "retro".into());
        apple.save().unwrap();
        apple.path_bar = false;
        apple.save().unwrap();
        ghostty.help_hint = true;
        ghostty.save().unwrap();
        let again = AppSettings::load(Some(dir.clone()));
        assert_eq!(again.renderers.get("ghostty").map(String::as_str), Some("image"));
        assert_eq!(again.renderers.get("Apple_Terminal").map(String::as_str), Some("retro"));
        assert!(!again.path_bar, "turned off by the other run");
        std::fs::remove_dir_all(&dir).unwrap();

        // Retro's options and the flags the same way.
        let dir = temp_dir("two-runs-retro");
        let mut one = AppSettings::load(Some(dir.clone()));
        let mut two = AppSettings::load(Some(dir.clone()));
        one.retro.screen = Screen::Amber;
        one.look_hint = true;
        one.save().unwrap();
        two.look_added = true;
        two.save().unwrap();
        let again = AppSettings::load(Some(dir.clone()));
        assert_eq!(again.retro.screen, Screen::Amber, "kept from the other run");
        assert!(again.look_hint && again.look_added);
        // Changed and changed back: back is saved.
        one.retro.screen = Screen::Terminal;
        one.save().unwrap();
        assert_eq!(AppSettings::load(Some(dir.clone())).retro.screen, Screen::Terminal);
        one.path_bar = false;
        one.save().unwrap();
        one.path_bar = true;
        one.save().unwrap();
        assert!(AppSettings::load(Some(dir.clone())).path_bar);
        std::fs::remove_dir_all(&dir).unwrap();
    }

    #[test]
    fn the_apps_own_settings_keep_the_pins_and_the_hint() {
        let dir = temp_dir("app");
        let fresh = AppSettings::load(Some(dir.clone()));
        assert_eq!((fresh.quickbar.as_deref(), fresh.help_hint), (None, false));
        assert!(fresh.renderers.is_empty());
        assert!(fresh.path_bar, "the path bar is on at first");
        assert_eq!(fresh.retro, retro::Options::default());
        assert!(!fresh.look_hint && !fresh.look_added);
        let mut settings = fresh;
        settings.quickbar = Some("speed,view".into());
        settings.quickbar_known = Some("speed,scene,view".into());
        settings.help_hint = true;
        settings.recent_siteswaps.push(RecentSiteswap {
            site: "531".into(),
            style: "Normal".into(),
            favorite: true,
        });
        settings.generator = Some(serde_json::json!({"objects": 4}));
        settings.generator_open = true;
        settings.path_bar = false;
        settings.renderers.insert("Apple_Terminal".into(), "retro".into());
        settings.renderers.insert("ghostty".into(), "image".into());
        settings.retro = retro::Options {
            screen: Screen::Green,
            dither: true,
            color: true,
        };
        settings.look_hint = true;
        settings.look_added = true;
        settings.save().unwrap();
        let again = AppSettings::load(Some(dir.clone()));
        assert_eq!(again.quickbar.as_deref(), Some("speed,view"));
        assert_eq!(again.quickbar_known.as_deref(), Some("speed,scene,view"));
        assert!(again.help_hint);
        assert_eq!(again.recent_siteswaps, settings.recent_siteswaps);
        assert!(again.recent_patterns.is_empty());
        assert_eq!(again.generator, settings.generator);
        assert!(again.generator_open);
        assert!(!again.path_bar, "turned off and saved");
        assert_eq!(again.renderers, settings.renderers);
        assert_eq!(again.retro, settings.retro);
        assert!(again.look_hint && again.look_added);
        let text = std::fs::read_to_string(dir.join(APP_FILE)).unwrap();
        let saved: Value = serde_json::from_str(&text).unwrap();
        assert_eq!(
            saved["jmtui_renderer"],
            serde_json::json!({"Apple_Terminal": "retro", "ghostty": "image"}),
            "{text}"
        );
        assert_eq!(saved["jmtui_path_bar"], Value::Bool(false), "{text}");
        assert_eq!(
            saved["jmtui_retro"],
            serde_json::json!({"screen": "green", "dither": true, "style": "color"}),
            "{text}"
        );
        assert!(
            Remembered::load(Some(dir.clone())).merge("pattern=3") == "pattern=3",
            "apart from the link's"
        );
        assert_eq!(AppSettings::load(None).save().ok(), Some(()));
        std::fs::remove_dir_all(&dir).unwrap();
    }
}
