//! Safe face of `jm_core.h`: links, the pattern library, Randomize, the generator's choices and the diagrams'
//! layout. No GL; values cross as JSON and come back typed (or as `serde_json::Value` where the shape is open).

use std::collections::BTreeMap;
use std::ffi::{c_char, CStr, CString};
use std::marker::PhantomData;
use std::ptr;

use serde::de::DeserializeOwned;
use serde::{Deserialize, Serialize};
use serde_json::{Map, Value};

use crate::ffi;

/// A C string for the libraries; interior NULs, which no link, site or JSON text holds, are dropped.
pub(crate) fn c(s: &str) -> CString {
    CString::new(s).unwrap_or_else(|_| CString::new(s.replace('\0', "")).expect("NULs removed"))
}

/// Copies a string the library owns; None for a null pointer.
///
/// # Safety
/// `p` is null or a NUL-terminated string valid for the duration of the call.
pub(crate) unsafe fn owned(p: *const c_char) -> Option<String> {
    if p.is_null() {
        None
    } else {
        Some(CStr::from_ptr(p).to_string_lossy().into_owned())
    }
}

/// Parses JSON the core returned. A null pointer, and JSON `null`, read as `T`'s null (None for an Option).
///
/// # Safety
/// As for [`owned`].
unsafe fn json<T: DeserializeOwned>(p: *const c_char) -> T {
    let text = owned(p).unwrap_or_else(|| "null".to_owned());
    parse(&text)
}

/// The core's JSON as `T`. The core and these types are versioned together, so a mismatch is a bug.
fn parse<T: DeserializeOwned>(text: &str) -> T {
    serde_json::from_str(text).unwrap_or_else(|e| panic!("jm_core JSON does not match jmtui's types: {e}: {text}"))
}

fn to_json<T: Serialize + ?Sized>(value: &T) -> CString {
    c(&serde_json::to_string(value).expect("serializable"))
}

// Links

/// A link's settings, `{"pattern":"3","name":"3 Cascade","mode":"3d",...}`; `state_schema` lists every field.
pub type State = Map<String, Value>;

/// The query part of a link: for a URL (or `?query`), what follows its first `?`, without any `#fragment`; a
/// query string as it is, `?` and `#` in its values included.
pub fn query_of(link: &str) -> &str {
    match link.split_once('?') {
        Some((before, query)) if !before.contains(['=', '&']) => query.split_once('#').map_or(query, |(q, _)| q),
        _ => link,
    }
}

/// The settings in a query string (with or without the `?`); what is missing or not valid takes the default.
pub fn state_from_query(query: &str) -> State {
    let query = c(query);
    unsafe { json(ffi::jm_state_from_query(query.as_ptr())) }
}

/// The query string for settings, without the `?`: only what differs from the defaults.
pub fn state_to_query(state: &State) -> String {
    let state = to_json(state);
    unsafe { owned(ffi::jm_state_to_query(state.as_ptr())) }.unwrap_or_default()
}

/// The settings remembered between runs, from a query string.
pub fn state_remembered(query: &str) -> BTreeMap<String, String> {
    let query = c(query);
    unsafe { json(ffi::jm_state_remembered(query.as_ptr())) }
}

/// A query string with the remembered settings it leaves out put back.
pub fn state_merge_remembered(query: &str, remembered: &BTreeMap<String, String>) -> String {
    let query = c(query);
    let remembered = to_json(remembered);
    unsafe { owned(ffi::jm_state_merge_remembered(query.as_ptr(), remembered.as_ptr())) }.unwrap_or_default()
}

#[derive(Debug, Clone, Copy, PartialEq, Deserialize, Serialize)]
pub struct Range {
    pub min: f64,
    pub max: f64,
    /// What a picker steps by, where the apps share one.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub step: Option<f64>,
}

/// One value of a setting with a few, and the engine's value for it where the engine has a setter.
#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct Choice {
    pub value: Value,
    #[serde(default)]
    pub engine: Option<i64>,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct StateSchema {
    pub defaults: State,
    #[serde(default)]
    pub ranges: BTreeMap<String, Range>,
    #[serde(default)]
    pub choices: BTreeMap<String, Vec<Choice>>,
}

/// Every setting's default, the numbers' ranges and the choices of the settings with a few.
pub fn state_schema() -> StateSchema {
    unsafe { json(ffi::jm_state_schema()) }
}

/// The schema, read once.
pub fn schema() -> &'static StateSchema {
    static SCHEMA: std::sync::OnceLock<StateSchema> = std::sync::OnceLock::new();
    SCHEMA.get_or_init(state_schema)
}

/// The engine's value for a setting's value (`jm_set_floor`, `jm_set_stage`, ...); None when the setting has no
/// such value. A null value is the setting's first choice.
pub fn engine_value(key: &str, value: &Value) -> Option<i32> {
    let value = if value.is_null() {
        &Value::String(String::new())
    } else {
        value
    };
    schema()
        .choices
        .get(key)?
        .iter()
        .find(|c| &c.value == value || (c.value.is_null() && value.as_str() == Some("")))?
        .engine
        .and_then(|e| i32::try_from(e).ok())
}

// The pattern library

/// The pattern playing, as a link records it.
#[derive(Debug, Clone, Default, PartialEq, Deserialize, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Current {
    pub name: String,
    pub site: String,
    pub category_id: String,
    pub style: String,
    pub from_library: bool,
}

/// Categories grouped under their parent's path, as the menus list them.
#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct CategoryGroup {
    pub title: String,
    pub categories: Vec<String>,
}

#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct AdjacentCategory {
    pub category_id: String,
    pub pattern: String,
}

fn non_empty(s: Option<String>) -> Option<String> {
    s.filter(|s| !s.is_empty())
}

/// A pattern library (data/library). Files are added while it is built; after that it is only queried.
pub struct Library {
    raw: ptr::NonNull<ffi::JmLibrary>,
}

impl Library {
    /// A library from the text of index.json; None if it does not read.
    pub fn new(index: &str) -> Option<Self> {
        let index = c(index);
        ptr::NonNull::new(unsafe { ffi::jm_library_new(index.as_ptr()) }).map(|raw| Self { raw })
    }

    fn ptr(&self) -> *mut ffi::JmLibrary {
        self.raw.as_ptr()
    }

    /// Adds the text of a file `files` lists, in order; false if it does not read.
    pub fn add_file(&mut self, file: &str) -> bool {
        let file = c(file);
        unsafe { ffi::jm_library_add_file(self.ptr(), file.as_ptr()) == 1 }
    }

    /// The files index.json lists, to add in this order.
    pub fn files(&self) -> Vec<String> {
        unsafe { json(ffi::jm_library_files(self.ptr())) }
    }

    /// The whole library with every default filled in.
    pub fn json(&self) -> Value {
        unsafe { json(ffi::jm_library_json(self.ptr())) }
    }

    /// What did not read: `["tricks.json: line 12: unexpected character",...]`.
    pub fn errors(&self) -> Vec<String> {
        unsafe { json(ffi::jm_library_errors(self.ptr())) }
    }

    /// The id of a pattern written with the site (see `jm_library_find`).
    pub fn find(&self, site: &str, name: &str, category_id: &str, style: &str) -> Option<String> {
        let (site, name, category_id, style) = (c(site), c(name), c(category_id), c(style));
        non_empty(unsafe {
            owned(ffi::jm_library_find(
                self.ptr(),
                site.as_ptr(),
                name.as_ptr(),
                category_id.as_ptr(),
                style.as_ptr(),
            ))
        })
    }

    /// The current pattern's id when it comes from the library.
    pub fn find_current(&self, current: &Current) -> Option<String> {
        let current = to_json(current);
        non_empty(unsafe { owned(ffi::jm_library_find_current(self.ptr(), current.as_ptr())) })
    }

    /// The category a pattern is browsed in.
    pub fn current_category(&self, pattern_id: &str, current: &Current) -> Option<String> {
        let (pattern_id, current) = (c(pattern_id), to_json(current));
        non_empty(unsafe {
            owned(ffi::jm_library_current_category(
                self.ptr(),
                pattern_id.as_ptr(),
                current.as_ptr(),
            ))
        })
    }

    /// The ids of the patterns in a category, in the library's order.
    pub fn patterns_in(&self, category_id: &str) -> Vec<String> {
        let category_id = c(category_id);
        unsafe { json(ffi::jm_library_patterns_in(self.ptr(), category_id.as_ptr())) }
    }

    pub fn category_groups(&self) -> Vec<CategoryGroup> {
        unsafe { json(ffi::jm_library_category_groups(self.ptr())) }
    }

    /// The pattern `step` places on in the current one's category, wrapping; None when it is not from the library.
    pub fn adjacent_pattern(&self, current: &Current, step: i32) -> Option<String> {
        let current = to_json(current);
        non_empty(unsafe { owned(ffi::jm_library_adjacent_pattern(self.ptr(), current.as_ptr(), step)) })
    }

    /// The category `step` places on in the menus' order and its first pattern; None for an empty library.
    pub fn adjacent_category(&self, current: &Current, step: i32) -> Option<AdjacentCategory> {
        let current = to_json(current);
        unsafe { json(ffi::jm_library_adjacent_category(self.ptr(), current.as_ptr(), step)) }
    }

    /// The ids of the patterns whose name or a site holds the text. `key` is the engine's key of the text
    /// (`Engine::pattern_key`), `keys` each pattern's key of its first site.
    pub fn search(&self, text: &str, key: Option<&str>, keys: Option<&BTreeMap<String, String>>) -> Vec<String> {
        let text = c(text);
        let key = key.map(c);
        let keys = keys.map(to_json);
        let key_ptr = key.as_ref().map_or(ptr::null(), |k| k.as_ptr());
        let keys_ptr = keys.as_ref().map_or(ptr::null(), |k| k.as_ptr());
        unsafe { json(ffi::jm_library_search(self.ptr(), text.as_ptr(), key_ptr, keys_ptr)) }
    }

    /// The library as JuggleMaster's patterns.jm.
    pub fn export_jm(&self) -> String {
        unsafe { owned(ffi::jm_library_export_jm(self.ptr())) }.unwrap_or_default()
    }

    /// The library as JuggleSaver's pattern list (moresites.txt).
    pub fn export_js(&self) -> String {
        unsafe { owned(ffi::jm_library_export_js(self.ptr())) }.unwrap_or_default()
    }

    /// A style's rows as JSON, Normal's built in; None when there is none.
    pub fn style_rows(&self, name: &str) -> Option<Value> {
        let name = c(name);
        unsafe { json(ffi::jm_library_style_rows(self.ptr(), name.as_ptr())) }
    }
}

impl Drop for Library {
    fn drop(&mut self) {
        unsafe { ffi::jm_library_free(self.ptr()) }
    }
}

/// The lines a classic file writes for a style, from its rows' JSON.
pub fn style_block(name: &str, rows: &Value) -> Vec<String> {
    let (name, rows) = (c(name), to_json(rows));
    unsafe { json(ffi::jm_style_block(name.as_ptr(), rows.as_ptr())) }
}

/// The name to show next to a site; None when it only repeats the site.
pub fn pattern_title(name: &str, site: &str) -> Option<String> {
    let (name, site) = (c(name), c(site));
    unsafe { json(ffi::jm_pattern_title(name.as_ptr(), site.as_ptr())) }
}

// Commands

/// A command of the command table: its id, group and the characters that run it, the first the one shown.
#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct CommandEntry {
    pub id: String,
    pub group: String,
    pub keys: Vec<String>,
    /// What the platform must have for it ("fullScreenWindow"); None for every platform.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub needs: Option<String>,
}

/// A control the quick bar can show.
#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
pub struct QuickControlEntry {
    pub id: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub needs: Option<String>,
}

/// What the quick bar, the keyboard and the help can do, in the order they are shown (`jm_commands`).
#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct CommandTable {
    pub groups: Vec<String>,
    pub commands: Vec<CommandEntry>,
    pub quick_controls: Vec<QuickControlEntry>,
    pub default_pinned: Vec<String>,
}

pub fn commands() -> CommandTable {
    unsafe { json(ffi::jm_commands()) }
}

// Randomize

/// A Randomize pick.
#[derive(Debug, Clone, PartialEq, Deserialize, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct ShufflerPick {
    pub pattern: String,
    /// "jm" or "js"
    pub version: String,
    /// Plays the version's site in the other engine.
    pub switch_engine: bool,
    /// "ball", "club", "ring" or "fish"; None keeps the pattern's own objects.
    pub object: Option<String>,
    #[serde(rename = "twoD")]
    pub two_d: bool,
}

/// Library patterns picked at random. It borrows the library, which can take no more files while it lives.
pub struct Shuffler<'a> {
    raw: ptr::NonNull<ffi::JmShuffler>,
    _library: PhantomData<&'a Library>,
}

impl<'a> Shuffler<'a> {
    pub fn new(library: &'a Library) -> Self {
        let raw = ptr::NonNull::new(unsafe { ffi::jm_shuffler_new(library.ptr()) }).expect("jm_shuffler_new");
        Self {
            raw,
            _library: PhantomData,
        }
    }

    /// How many patterns it picks from.
    pub fn candidates(&self) -> usize {
        unsafe { ffi::jm_shuffler_candidates(self.raw.as_ptr()) }.max(0) as usize
    }

    /// The next pick, its random choices made from `seed`; None when the library has nothing to offer.
    pub fn next_pick(&mut self, seed: u32) -> Option<ShufflerPick> {
        unsafe { json(ffi::jm_shuffler_next(self.raw.as_ptr(), seed)) }
    }
}

impl Drop for Shuffler<'_> {
    fn drop(&mut self) {
        unsafe { ffi::jm_shuffler_free(self.raw.as_ptr()) }
    }
}

// The siteswap generator's choices

/// The choices from storage, made valid.
pub fn generator_options(options: &Value) -> Value {
    let options = to_json(options);
    unsafe { json(ffi::jm_generator_options(options.as_ptr())) }
}

pub fn generator_schema() -> Value {
    unsafe { json(ffi::jm_generator_schema()) }
}

/// `jm_generate`'s arguments for the choices.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Deserialize, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct GeneratorArgs {
    pub kind: i32,
    pub objects: i32,
    pub max_period: i32,
    pub max_throw: i32,
    pub multiplex: i32,
    pub bounce: i32,
    pub flags: i32,
    pub limit: i32,
}

pub fn generator_args(options: &Value) -> GeneratorArgs {
    let options = to_json(options);
    unsafe { json(ffi::jm_generator_args(options.as_ptr())) }
}

// The diagrams' layout

/// The layout of a ladder ("ladder") or causal ("causal") diagram in a strip; None when there is no diagram or
/// no size. `diagram` and `objects` are the engine's JSON (`Engine::diagram`, `Engine::diagram_objects`).
pub fn layout_diagram(
    mode: &str,
    diagram: &str,
    objects: Option<&str>,
    now: f64,
    width: f64,
    height: f64,
) -> Option<Value> {
    let (mode, diagram) = (c(mode), c(diagram));
    let objects = objects.map(c);
    let objects_ptr = objects.as_ref().map_or(ptr::null(), |o| o.as_ptr());
    unsafe {
        json(ffi::jm_layout_diagram(
            mode.as_ptr(),
            diagram.as_ptr(),
            objects_ptr,
            now,
            width,
            height,
        ))
    }
}

/// The points a strip needs across.
pub fn layout_strip_height(mode: &str, diagram: &str) -> f64 {
    let (mode, diagram) = (c(mode), c(diagram));
    unsafe { ffi::jm_layout_strip_height(mode.as_ptr(), diagram.as_ptr()) }
}

#[derive(Debug, Clone, Copy, PartialEq, Deserialize, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Timeline {
    pub now_x: f64,
    pub beat_width: f64,
    pub before: f64,
    pub after: f64,
}

/// Where a strip of this width shows now and the beats it shows around it.
pub fn layout_timeline(period: f64, width: f64) -> Timeline {
    unsafe { json(ffi::jm_layout_timeline(period, width)) }
}

/// The colour (0xRRGGBB) for a throw of this many beats.
pub fn layout_value_color(beats: f64) -> u32 {
    unsafe { ffi::jm_layout_value_color(beats) as u32 }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn query_of_takes_what_follows_the_question_mark() {
        assert_eq!(
            query_of("https://jugglemaster.net/?pattern=531&mode=3d#x"),
            "pattern=531&mode=3d"
        );
        assert_eq!(query_of("?pattern=531"), "pattern=531");
        assert_eq!(query_of("pattern=531"), "pattern=531");
        assert_eq!(query_of("pattern=531&name=What?#1"), "pattern=531&name=What?#1");
        assert_eq!(query_of("jugglemaster.net/?pattern=531"), "pattern=531");
    }

    #[test]
    fn titles_and_style_blocks_decode() {
        assert_eq!(pattern_title("3 Cascade", "3"), Some("3 Cascade".to_owned()));
        assert_eq!(pattern_title("5 3 1", "531"), None);
        let block = style_block("Test", &serde_json::json!([13, 0, 4, 0]));
        assert!(
            block.len() > 1 && block.iter().all(|line| !line.contains('"')),
            "{block:?}"
        );
    }

    #[test]
    fn a_query_reads_into_state_and_back() {
        let state = state_from_query("pattern=531&mode=3d");
        assert_eq!(state.get("pattern").and_then(Value::as_str), Some("531"));
        let query = state_to_query(&state);
        assert!(query.contains("pattern=531"), "{query}");
        assert_eq!(state_from_query(&query), state);
    }

    #[test]
    fn the_schema_has_defaults_for_every_state_field() {
        let schema = state_schema();
        let state = state_from_query("");
        for key in state.keys() {
            assert!(schema.defaults.contains_key(key), "{key}");
        }
    }

    #[test]
    fn the_library_reads_and_shuffles() {
        let dir = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../data/library");
        let read = |name: &str| std::fs::read_to_string(dir.join(name)).unwrap();
        let mut library = Library::new(&read("index.json")).expect("index.json reads");
        for file in library.files() {
            assert!(library.add_file(&read(&file)), "{file}: {:?}", library.errors());
        }
        assert!(!library.category_groups().is_empty());
        let mut shuffler = Shuffler::new(&library);
        assert!(shuffler.candidates() > 0);
        let pick = shuffler.next_pick(42).expect("a pick");
        assert!(!pick.pattern.is_empty());
        assert!(layout_timeline(3.0, 300.0).now_x > 0.0);
    }
}
