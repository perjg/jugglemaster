//! The pattern library built into the binary (data/library), read through the core (`jm_library_*`).

use std::collections::{BTreeMap, HashMap};

use serde::Deserialize;
use serde_json::Value;

use crate::core::{CategoryGroup, Current, Library};

mod embedded {
    include!(concat!(env!("OUT_DIR"), "/library.rs"));
}

/// "jm" or "js": a pattern's JuggleMaster or JuggleSaver version.
pub type EngineId = String;

/// What a version plays: its site and style, and its height and dwell ratios.
#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct Play {
    pub site: String,
    #[serde(default = "normal")]
    pub style: String,
    #[serde(default = "default_hr")]
    pub hr: f64,
    #[serde(default = "default_dr")]
    pub dr: f64,
}

fn normal() -> String {
    "Normal".into()
}

fn default_hr() -> f64 {
    0.17
}

fn default_dr() -> f64 {
    0.5
}

/// The version a pattern opens in: by the fixed engine ("" for none, "jm", "js").
#[derive(Debug, Clone, PartialEq, Deserialize)]
pub struct Open {
    #[serde(rename = "")]
    pub none: EngineId,
    pub jm: EngineId,
    pub js: EngineId,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Plays {
    #[serde(default)]
    pub jm: Option<Play>,
    #[serde(default)]
    pub js: Option<Play>,
    /// JuggleSaver's sites for one kind of object.
    #[serde(default)]
    pub js_objects: Option<BTreeMap<String, Play>>,
}

/// What the apps read off a pattern (`jm_pattern_derive`).
#[derive(Debug, Clone, PartialEq, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Derived {
    pub sites: Vec<String>,
    pub open: Open,
    pub plays: Plays,
    #[serde(default)]
    pub toy: bool,
    #[serde(default)]
    pub shown_site: String,
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Pattern {
    pub id: String,
    pub name: String,
    #[serde(default)]
    pub categories: Vec<String>,
    /// Who made or wrote down the pattern.
    #[serde(default)]
    pub credits: Vec<String>,
    /// The engine it is never played outside of.
    #[serde(default)]
    pub only: Option<EngineId>,
    /// The look it gives its objects while no look is chosen ("beanbag", "fish", ...).
    #[serde(default)]
    pub object_style: Option<String>,
    #[serde(default)]
    pub jm: Option<Value>,
    #[serde(default)]
    pub js: Option<Value>,
    pub derived: Derived,
}

impl Pattern {
    pub fn has_version(&self, version: &str) -> bool {
        match version {
            "jm" => self.jm.is_some(),
            _ => self.js.is_some(),
        }
    }

    /// The version it opens in with the fixed engine (None for each pattern's own).
    pub fn open_version(&self, fixed: Option<&str>) -> &str {
        match fixed {
            Some("jm") => &self.derived.open.jm,
            Some("js") => &self.derived.open.js,
            _ => &self.derived.open.none,
        }
    }

    /// What a version plays: JuggleSaver's site for `object` when it has one.
    pub fn play(&self, version: &str, object: Option<&str>) -> Option<&Play> {
        let plays = &self.derived.plays;
        if version == "js" {
            if let Some(play) = object.and_then(|o| plays.js_objects.as_ref()?.get(o)) {
                return Some(play);
            }
        }
        if version == "jm" {
            plays.jm.as_ref()
        } else {
            plays.js.as_ref()
        }
    }

    /// The site shown after its name; None when it is long, places its throws or is the name.
    pub fn shown_site(&self) -> Option<&str> {
        Some(self.derived.shown_site.as_str()).filter(|s| !s.is_empty())
    }
}

#[derive(Debug, Clone, PartialEq, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Category {
    pub id: String,
    pub name: String,
    #[serde(default)]
    pub label: String,
    /// The names from the top category down to this one.
    #[serde(default)]
    pub path: Vec<String>,
}

#[derive(Deserialize)]
struct LibraryJson {
    patterns: Vec<Pattern>,
    categories: Vec<Category>,
    #[serde(default)]
    styles: BTreeMap<String, Vec<i64>>,
}

/// The library and what the menus read off it.
pub struct Catalog {
    pub core: Library,
    pub patterns: Vec<Pattern>,
    pub categories: Vec<Category>,
    /// Each style's rows, flattened: catch x, catch y, throw x, throw y, ...
    pub styles: BTreeMap<String, Vec<i8>>,
    pub groups: Vec<CategoryGroup>,
    pattern_index: HashMap<String, usize>,
    category_index: HashMap<String, usize>,
}

impl Catalog {
    /// The library built into the binary. Errs with what did not read.
    pub fn embedded() -> Result<Self, String> {
        Self::read(embedded::LIBRARY_INDEX, |name| {
            embedded::LIBRARY_FILES
                .iter()
                .find(|(file, _)| *file == name)
                .map(|(_, text)| *text)
        })
    }

    /// The embedded library, kept for the rest of the process (as the engine is).
    pub fn leak_embedded() -> Result<&'static Self, String> {
        Self::embedded().map(|catalog| &*Box::leak(Box::new(catalog)))
    }

    /// A library from index.json's text and the text of each file it lists.
    pub fn read<'a>(index: &str, file: impl Fn(&str) -> Option<&'a str>) -> Result<Self, String> {
        let mut core = Library::new(index).ok_or("index.json does not read")?;
        for name in core.files() {
            let text = file(&name).ok_or_else(|| format!("{name}: not found"))?;
            if !core.add_file(text) {
                return Err(core.errors().join("; "));
            }
        }
        let errors = core.errors();
        if !errors.is_empty() {
            return Err(errors.join("; "));
        }
        let json: LibraryJson = serde_json::from_value(core.json()).map_err(|e| format!("the library's JSON: {e}"))?;
        let styles = json
            .styles
            .into_iter()
            .map(|(name, rows)| (name, rows.into_iter().map(|v| v.clamp(-128, 127) as i8).collect()))
            .collect();
        let groups = core.category_groups();
        let pattern_index = json
            .patterns
            .iter()
            .enumerate()
            .map(|(i, p)| (p.id.clone(), i))
            .collect();
        let category_index = json
            .categories
            .iter()
            .enumerate()
            .map(|(i, c)| (c.id.clone(), i))
            .collect();
        Ok(Self {
            core,
            patterns: json.patterns,
            categories: json.categories,
            styles,
            groups,
            pattern_index,
            category_index,
        })
    }

    pub fn pattern(&self, id: &str) -> Option<&Pattern> {
        self.pattern_index.get(id).map(|&i| &self.patterns[i])
    }

    pub fn category(&self, id: &str) -> Option<&Category> {
        self.category_index.get(id).map(|&i| &self.categories[i])
    }

    pub fn patterns_in(&self, category_id: &str) -> Vec<&Pattern> {
        self.ids(self.core.patterns_in(category_id))
    }

    /// The library pattern being juggled, or None for a typed siteswap.
    pub fn find_current(&self, current: &Current) -> Option<&Pattern> {
        self.core.find_current(current).and_then(|id| self.pattern(&id))
    }

    /// The category a pattern is browsed in: the link's when the pattern is in it, else its home.
    pub fn current_category(&self, pattern: &Pattern, current: &Current) -> Option<String> {
        self.core.current_category(&pattern.id, current)
    }

    /// Where a pattern sits in the library: the names of `category_id` and the categories above it, from the
    /// top, then the pattern's name; only the name when the category is not the library's.
    pub fn path(&self, pattern: &Pattern, category_id: Option<&str>) -> Vec<String> {
        let mut path = category_id
            .and_then(|id| self.category(id))
            .map(|c| c.path.clone())
            .unwrap_or_default();
        path.push(pattern.name.clone());
        path
    }

    pub fn adjacent_pattern(&self, current: &Current, step: i32) -> Option<&Pattern> {
        self.core
            .adjacent_pattern(current, step)
            .and_then(|id| self.pattern(&id))
    }

    /// The first pattern of the category `step` places on, and that category's id.
    pub fn adjacent_category(&self, current: &Current, step: i32) -> Option<(&Pattern, String)> {
        let next = self.core.adjacent_category(current, step)?;
        Some((self.pattern(&next.pattern)?, next.category_id))
    }

    /// Patterns whose name or a site holds `text`. `key_of` is the engine's same-throws key
    /// (`Engine::pattern_key`); with it, text with a digit also finds the same throws in another notation.
    pub fn search(
        &self,
        text: &str,
        keys: &mut Option<BTreeMap<String, String>>,
        key_of: impl Fn(&str) -> String,
    ) -> Vec<&Pattern> {
        // Words can read as sites (a, b and c are throws), so only text with a digit is searched by its throws.
        if !text.chars().any(|c| c.is_ascii_digit()) {
            return self.ids(self.core.search(text, None, None));
        }
        let keys = keys.get_or_insert_with(|| {
            self.patterns
                .iter()
                .map(|p| (p.id.clone(), key_of(p.derived.sites.first().map_or("", String::as_str))))
                .collect()
        });
        let key = key_of(text.trim());
        self.ids(self.core.search(text, Some(&key), Some(keys)))
    }

    fn ids(&self, ids: Vec<String>) -> Vec<&Pattern> {
        ids.iter().filter_map(|id| self.pattern(id)).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_embedded_file_loads() {
        let catalog = Catalog::embedded().expect("the embedded library reads");
        let listed = catalog.core.files();
        assert_eq!(
            listed.len(),
            embedded::LIBRARY_FILES.len(),
            "every listed file is embedded"
        );
        assert!(catalog.core.errors().is_empty());
        assert!(catalog.patterns.len() > 100, "{} patterns", catalog.patterns.len());
        assert!(!catalog.groups.is_empty());
        for group in &catalog.groups {
            for id in &group.categories {
                assert!(catalog.category(id).is_some(), "{id}");
                assert!(!catalog.patterns_in(id).is_empty(), "{id} has patterns");
            }
        }
        for pattern in &catalog.patterns {
            let version = pattern.open_version(None).to_owned();
            assert!(pattern.play(&version, None).is_some(), "{} plays", pattern.id);
        }
        assert!(catalog.styles.contains_key("Mills Mess"));
    }

    #[test]
    fn a_broken_file_is_an_error() {
        let index = embedded::LIBRARY_INDEX;
        let broken = Catalog::read(index, |name| {
            if name == "tricks.json" {
                Some("{ not json")
            } else {
                embedded::LIBRARY_FILES
                    .iter()
                    .find(|(f, _)| *f == name)
                    .map(|(_, t)| *t)
            }
        });
        assert!(broken.is_err());
        assert!(Catalog::read(index, |_| None).is_err());
    }

    #[test]
    fn a_path_goes_from_the_top_category_to_the_pattern() {
        let catalog = Catalog::embedded().unwrap();
        let pattern = catalog.patterns_in("passing-2-6")[0];
        let path = catalog.path(pattern, Some("passing-2-6"));
        assert_eq!(path[..3], ["Passing", "2 jugglers", "6 clubs"]);
        assert_eq!(path[3], pattern.name);
        let cascade = catalog.patterns_in("siteswaps-3")[0];
        assert_eq!(
            catalog.path(cascade, Some("siteswaps-3"))[..2],
            ["Siteswaps", "3 objects"]
        );
        assert_eq!(catalog.path(cascade, None), std::slice::from_ref(&cascade.name));
        assert_eq!(
            catalog.path(cascade, Some("nowhere")),
            std::slice::from_ref(&cascade.name)
        );
    }

    #[test]
    fn search_finds_names_and_throws() {
        let catalog = Catalog::embedded().unwrap();
        let mut keys = None;
        let by_name = catalog.search("mills", &mut keys, |s| s.to_owned());
        assert!(by_name.iter().any(|p| p.name.contains("Mills")), "{by_name:?}");
        assert!(keys.is_none(), "names need no keys");
        let by_site = catalog.search("531", &mut keys, |s| s.to_owned());
        assert!(!by_site.is_empty());
        assert!(keys.is_some());
    }
}
