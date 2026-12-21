//! What is juggled: a link's settings applied to the engine, and the patterns played from the library, typed or
//! picked at random, kept as the link's state. The rules follow the Apple app's JugglerModel (and the web app's
//! engine.ts): which engine and version a pattern plays in, its style and its objects.

use std::collections::BTreeMap;

use serde_json::Value;

use crate::core::{self, Current, Shuffler, State};
use crate::engine::{CameraPreset, Engine, EngineType, Error, RenderMode};
use crate::ffi;
use crate::library::{Catalog, Pattern, Play};
use crate::recent::RecentPattern;
use crate::strings::strings;

/// The style older links and saved patterns use for "juggle this with JuggleSaver".
pub const JUGGLESAVER_STYLE: &str = "JuggleSaver";
const NORMAL_STYLE: &str = "Normal";

/// The styles the style picker offers (the Apple app's `JugglerModel.styles`).
pub const STYLES: [&str; 6] = ["Normal", "Reverse", "Shower", "Mills Mess", "Center", "Windmill"];

/// How the camera moves on its own, in the order the camera motion command goes through them: still, turning
/// round (auto-rotate), one of the tours, or the tours in a random order.
pub const MOTIONS: [&str; 6] = ["still", "rotate", "glide", "sweep", "zoom", "random"];

/// Whom the camera can follow: nobody, the middle of all the jugglers, or juggler A to H (`AppState.Follow`).
const FOLLOWS: [&str; 10] = ["off", "all", "a", "b", "c", "d", "e", "f", "g", "h"];

/// The follows a pattern with that many jugglers offers, in order: nobody alone for a solo.
pub fn follow_choices(jugglers: usize) -> &'static [&'static str] {
    if jugglers > 1 {
        &FOLLOWS[..2 + jugglers.min(8)]
    } else {
        &FOLLOWS[..1]
    }
}

/// The base of share links, as the web and Apple apps write them.
pub const WEB_URL: &str = "https://jugglemaster.net/";

fn engine_of(id: &str) -> EngineType {
    if id == "js" {
        EngineType::JuggleSaver
    } else {
        EngineType::JuggleMaster
    }
}

fn id_of(engine: EngineType) -> &'static str {
    match engine {
        EngineType::JuggleMaster => "jm",
        EngineType::JuggleSaver => "js",
    }
}

fn text<'a>(state: &'a State, key: &str) -> &'a str {
    state.get(key).and_then(Value::as_str).unwrap_or("")
}

fn number(state: &State, key: &str) -> f64 {
    state
        .get(key)
        .and_then(Value::as_f64)
        .or_else(|| core::schema().defaults.get(key).and_then(Value::as_f64))
        .unwrap_or(0.0)
}

fn flag(state: &State, key: &str) -> bool {
    state.get(key).and_then(Value::as_bool).unwrap_or(false)
}

/// The engine's value for a setting in the state, else for its default.
fn engine_value(state: &State, key: &str) -> i32 {
    state
        .get(key)
        .and_then(|v| core::engine_value(key, v))
        .or_else(|| core::engine_value(key, core::schema().defaults.get(key)?))
        .unwrap_or(0)
}

/// The engine's value for one of a setting's values.
fn engine_value_of(key: &str, value: &str) -> i32 {
    core::engine_value(key, &Value::from(value)).unwrap_or(0)
}

/// The link's `object` for an engine object type: "" for the site's own, "ball", "club" or "ring" (fish are
/// clubs).
fn object_value(object_type: i32) -> &'static str {
    match object_type {
        ffi::JM_OBJECT_BALL => "ball",
        ffi::JM_OBJECT_CLUB | ffi::JM_OBJECT_FISH => "club",
        ffi::JM_OBJECT_RING => "ring",
        _ => "",
    }
}

/// The name JuggleSaver's library sites are kept under for an engine object type.
fn object_name(object_type: i32) -> Option<&'static str> {
    match object_type {
        ffi::JM_OBJECT_FISH => Some("fish"),
        t => Some(object_value(t)).filter(|s| !s.is_empty()),
    }
}

fn object_type_of(name: &str) -> i32 {
    match name {
        "ball" => ffi::JM_OBJECT_BALL,
        "club" => ffi::JM_OBJECT_CLUB,
        "ring" => ffi::JM_OBJECT_RING,
        "fish" => ffi::JM_OBJECT_FISH,
        _ => ffi::JM_OBJECT_DEFAULT,
    }
}

/// The settings the engine has a setter for, which take effect alone, in the order a link's are applied.
const ENGINE_SETTINGS: [&str; 13] = [
    "ballStyle",
    "clubStyle",
    "ringStyle",
    "decoration",
    "colorJugglers",
    "hands",
    "smooth",
    "floor",
    "shadows",
    "body",
    "objectColoring",
    "stage",
    "trails",
];

/// Whose drawing settings the engine gets.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
enum Drawing {
    /// The state's.
    #[default]
    State,
    /// The retro renderer's: the flat 2D view and no trails, each object in its own colour unless `state_colors`
    /// keeps the state's object colouring.
    Retro { state_colors: bool },
}

/// Gives the engine one of `ENGINE_SETTINGS`, or the feed width, from the state, over which retro's `drawing`
/// wins.
fn apply_setting(engine: &Engine, state: &State, key: &str, drawing: Drawing) {
    let value = || engine_value(state, key);
    match key {
        "objectColoring" if drawing == (Drawing::Retro { state_colors: false }) => {
            engine.set_object_coloring(engine_value_of(key, "object"))
        }
        "trails" if drawing != Drawing::State => engine.set_trails(engine_value_of(key, "off")),
        "ballStyle" => engine.set_object_style(ffi::JM_OBJECT_BALL, value()),
        "clubStyle" => engine.set_object_style(ffi::JM_OBJECT_CLUB, value()),
        "ringStyle" => engine.set_object_style(ffi::JM_OBJECT_RING, value()),
        "decoration" => engine.set_club_decoration(value()),
        "hands" => engine.set_hands(flag(state, key)),
        "colorJugglers" => engine.set_juggler_colors(flag(state, key)),
        "smooth" => engine.set_smooth_changes(flag(state, key)),
        "floor" => engine.set_floor(value()),
        "shadows" => engine.set_shadows(value()),
        "body" => engine.set_legs(value()),
        "objectColoring" => engine.set_object_coloring(value()),
        "stage" => engine.set_stage(value()),
        "trails" => engine.set_trails(value()),
        "feedWidth" => engine.set_feed_width(number(state, key) as i32),
        _ => {}
    }
}

fn no_engine(site: &str) -> Error {
    Error(format!("{site}: {}", strings().err_no_engine))
}

/// Why a setting did not change.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Refused {
    /// The pattern plays in one engine only.
    EngineFixed,
}

/// The state of what is juggled, and the library it is played from.
pub struct Player {
    library: Option<&'static Catalog>,
    /// The link's settings for what is juggled now.
    pub state: State,
    shuffler: Option<Shuffler<'static>>,
    /// The library's same-throws keys, made on the first search by throws.
    keys: Option<BTreeMap<String, String>>,
    /// Randomize picked 2D for the pattern juggled, whatever the view chosen.
    two_d_pick: bool,
    /// The style the pattern juggled came with, which the style picker keeps offering.
    pattern_style: String,
    /// The pattern juggled was chosen from the generator's list.
    pub playing_generated: bool,
    /// The retro renderer's drawing (`set_retro`) in place of the state's.
    drawing: Drawing,
}

/// What a library pattern was played as: the version, what it plays and the category it is browsed in.
#[derive(Debug, Clone, PartialEq)]
pub struct Played {
    pub version: String,
    pub play: Play,
    pub category_id: String,
}

impl Player {
    /// Defines the library's styles, which `set_style` then finds by name.
    pub fn new(engine: &Engine, library: Option<&'static Catalog>) -> Self {
        for (name, rows) in library.iter().flat_map(|l| &l.styles) {
            engine.define_style(name, rows);
        }
        Self {
            library,
            state: core::schema().defaults.clone(),
            shuffler: None,
            keys: None,
            two_d_pick: false,
            pattern_style: NORMAL_STYLE.into(),
            playing_generated: false,
            drawing: Drawing::State,
        }
    }

    pub fn library(&self) -> Option<&'static Catalog> {
        self.library
    }

    /// Juggles a link's settings: every setting the engine has, then the pattern in the engine the link asks
    /// for. Errs, keeping the pattern juggled before, when no engine juggles its pattern.
    pub fn load(&mut self, engine: &Engine, state: State) -> Result<(), Error> {
        let s = &state;
        if !engine.is_valid_pattern(text(s, "pattern")) {
            return Err(no_engine(text(s, "pattern")));
        }
        engine.set_object_type(engine_value(s, "object"));
        for key in ENGINE_SETTINGS {
            apply_setting(engine, s, key, self.drawing);
        }
        apply_setting(engine, s, "feedWidth", self.drawing);

        let linked = Some(text(s, "engine")).filter(|e| !e.is_empty()).map(engine_of);
        let before = std::mem::replace(&mut self.state, state);
        let [name, site, style] = ["name", "pattern", "style"].map(|key| text(&self.state, key).to_owned());
        let (hr, dr) = (number(&self.state, "hr"), number(&self.state, "dr"));
        let shown = self.set_engine_pattern(engine, &name, &site, &style, None, hr, dr, linked);
        let Some(shown) = shown else {
            self.state = before;
            return Err(no_engine(&site));
        };
        // A link's "JuggleSaver" style stays, as it is what opens the pattern in JuggleSaver again.
        if style != JUGGLESAVER_STYLE {
            self.state.insert("style".into(), shown.clone().into());
        }
        self.pattern_style = shown;
        self.two_d_pick = false;
        self.playing_generated = false;
        self.apply_object_style(engine);
        engine.set_render_mode(self.render_mode());
        engine.set_camera_motion(engine_value(&self.state, "camera"));
        engine.set_follow(engine_value(&self.state, "follow"));
        engine.set_speed(number(&self.state, "speed") as f32);
        self.keep_only_pattern_in_its_engine(engine);
        Ok(())
    }

    /// Juggles a link's settings as `load` does; when no engine juggles its pattern, the default pattern plays with
    /// the link's other settings (as the Mac app's `applyToEngine`).
    pub fn load_or_default(&mut self, engine: &Engine, mut state: State) -> Result<(), Error> {
        if self.load(engine, state.clone()).is_ok() {
            return Ok(());
        }
        let defaults = core::state_from_query("");
        for key in [
            "pattern",
            "name",
            "style",
            "engine",
            "fromLibrary",
            "categoryId",
            "hr",
            "dr",
        ] {
            match defaults.get(key) {
                Some(value) => state.insert(key.into(), value.clone()),
                None => state.remove(key),
            };
        }
        self.load(engine, state)
    }

    /// The pattern juggled, as the library finds it.
    pub fn current(&self) -> Current {
        Current {
            name: text(&self.state, "name").to_owned(),
            site: text(&self.state, "pattern").to_owned(),
            category_id: text(&self.state, "categoryId").to_owned(),
            style: text(&self.state, "style").to_owned(),
            from_library: flag(&self.state, "fromLibrary"),
        }
    }

    /// The library pattern juggled, or None for a typed siteswap.
    pub fn current_pattern(&self) -> Option<&'static Pattern> {
        self.library?.find_current(&self.current())
    }

    /// The category the current pattern is browsed in.
    pub fn current_category(&self) -> Option<String> {
        let pattern = self.current_pattern()?;
        self.library?.current_category(pattern, &self.current())
    }

    /// The style shown for typed siteswaps: the current pattern's.
    pub fn selected_style(&self) -> String {
        match text(&self.state, "style") {
            "" | JUGGLESAVER_STYLE => NORMAL_STYLE.into(),
            style => style.into(),
        }
    }

    fn fixed_engine(&self) -> Option<&'static str> {
        match text(&self.state, "fixedEngine") {
            "jm" => Some("jm"),
            "js" => Some("js"),
            _ => None,
        }
    }

    fn render_mode(&self) -> RenderMode {
        if self.drawing != Drawing::State || text(&self.state, "mode") == "2d" {
            RenderMode::TwoD
        } else {
            RenderMode::ThreeD
        }
    }

    /// Sets a pattern, its style and its engine: the one `linked` (a link's) asks for, else the fixed engine,
    /// else JuggleSaver for smooth changes, else `wanted` (a library version's own), else the one the engine
    /// picks for the site. Returns the style shown, or None (nothing changes) when no engine juggles the site.
    #[allow(clippy::too_many_arguments)]
    fn set_engine_pattern(
        &self,
        engine: &Engine,
        name: &str,
        site: &str,
        style: &str,
        wanted: Option<EngineType>,
        hr: f64,
        dr: f64,
        linked: Option<EngineType>,
    ) -> Option<String> {
        if !engine.set_pattern(name, site, hr as f32, dr as f32) {
            return None;
        }
        let old_juggle_saver = style == JUGGLESAVER_STYLE;
        let shown = if old_juggle_saver { NORMAL_STYLE } else { style };
        engine.set_style(shown);
        let smooth = flag(&self.state, "smooth").then_some(EngineType::JuggleSaver);
        let target = if old_juggle_saver {
            Some(EngineType::JuggleSaver)
        } else {
            linked.or(self.fixed_engine().map(engine_of)).or(smooth).or(wanted)
        };
        if let Some(target) = target {
            engine.set_engine_type(target);
        }
        Some(shown.to_owned())
    }

    /// The link's engine: left out when the link opens in it anyway: it is the fixed engine, else JuggleSaver
    /// for smooth changes, else the one picked for the site.
    fn engine_param(&self, engine: &Engine) -> &'static str {
        let current = engine.engine_type();
        let smooth = flag(&self.state, "smooth").then_some(EngineType::JuggleSaver);
        let opens = self
            .fixed_engine()
            .map(engine_of)
            .or(smooth)
            .unwrap_or_else(|| engine.pattern_engine_type());
        if current == opens {
            ""
        } else {
            id_of(current)
        }
    }

    fn pattern_did_change(
        &mut self,
        engine: &Engine,
        name: &str,
        site: &str,
        style: &str,
        from_library: bool,
        category_id: &str,
    ) {
        // JuggleSaver sites carry their own objects.
        if engine.engine_type() == EngineType::JuggleSaver {
            engine.set_object_type(ffi::JM_OBJECT_DEFAULT);
            self.state.insert("object".into(), "".into());
        }
        let defaults = &core::schema().defaults;
        let engine_param = self.engine_param(engine);
        let s = &mut self.state;
        s.insert("name".into(), name.into());
        s.insert("pattern".into(), site.into());
        s.insert("style".into(), style.into());
        s.insert("engine".into(), engine_param.into());
        for key in ["hr", "dr"] {
            if let Some(v) = defaults.get(key) {
                s.insert(key.into(), v.clone());
            }
        }
        s.insert("fromLibrary".into(), from_library.into());
        s.insert("categoryId".into(), category_id.into());
        self.two_d_pick = false;
        self.pattern_style = style.to_owned();
        self.playing_generated = false;
        engine.set_render_mode(self.render_mode());
        self.apply_object_style(engine);
    }

    /// Gives the pattern juggled its library pattern's own object style.
    fn apply_object_style(&self, engine: &Engine) {
        engine.set_pattern_object_style(self.current_pattern().and_then(|p| p.object_style.as_deref()));
    }

    /// Plays `version` of a library pattern (by default the one it opens in), with JuggleSaver's site for
    /// `object` when it has one, browsed in `category_id` (by default its home). False, and nothing changes,
    /// when no engine juggles it.
    fn juggle(
        &mut self,
        engine: &Engine,
        pattern: &Pattern,
        version: Option<&str>,
        object: Option<&str>,
        category_id: Option<&str>,
    ) -> Option<Played> {
        let chosen = version
            .unwrap_or_else(|| pattern.open_version(self.fixed_engine()))
            .to_owned();
        let play = pattern
            .play(&chosen, object)
            .or_else(|| pattern.play(pattern.open_version(None), object))?;
        let category = category_id
            .or(pattern.categories.first().map(String::as_str))
            .unwrap_or("")
            .to_owned();
        // A version asked for plays in its own engine, whatever the fixed engine.
        let linked = pattern.only.as_deref().or(version).map(engine_of);
        let shown = self.set_engine_pattern(
            engine,
            &pattern.name,
            &play.site,
            &play.style,
            Some(engine_of(&chosen)),
            play.hr,
            play.dr,
            linked,
        )?;
        self.pattern_did_change(engine, &pattern.name, &play.site, &shown, true, &category);
        self.state.insert("hr".into(), play.hr.into());
        self.state.insert("dr".into(), play.dr.into());
        Some(Played {
            version: chosen,
            play: play.clone(),
            category_id: category,
        })
    }

    /// Juggles a library pattern chosen from the menu, browsed in `category_id` (its home by default); returns
    /// its entry for the recent patterns, None when no engine juggles it.
    pub fn play_pattern(
        &mut self,
        engine: &Engine,
        pattern: &Pattern,
        category_id: Option<&str>,
    ) -> Option<RecentPattern> {
        let played = self.juggle(engine, pattern, None, None, category_id)?;
        let category = self.library.and_then(|l| l.category(&played.category_id));
        Some(RecentPattern::new(pattern, &played.play, &played.version, category))
    }

    /// Juggles a typed siteswap in `style` (by default the current one); returns the style shown, None (and
    /// nothing changes) when no engine juggles it.
    pub fn play_siteswap(&mut self, engine: &Engine, site: &str, style: Option<&str>) -> Option<String> {
        let site = site.trim();
        let style = style.map_or_else(|| self.selected_style(), str::to_owned);
        if site.is_empty() {
            return None;
        }
        let shown = self.set_engine_pattern(engine, site, site, &style, None, 0.17, 0.5, None)?;
        self.pattern_did_change(engine, site, site, &shown, false, "");
        Some(shown)
    }

    /// Juggles one of the generator's patterns in the current style, as a typed siteswap is.
    pub fn play_generated(&mut self, engine: &Engine, site: &str) -> bool {
        let played = self.play_siteswap(engine, site, None).is_some();
        self.playing_generated |= played;
        played
    }

    /// Juggles a recent library pattern: the library's version of it when it finds it (in the category it was
    /// saved with, else its home), with the objects a favourite was saved with. Returns its entry as pushed again,
    /// None when no engine juggles it.
    pub fn play_recent_pattern(&mut self, engine: &Engine, item: &RecentPattern) -> Option<RecentPattern> {
        let library = self.library;
        let pattern = library.and_then(|l| {
            let id = l.core.find(&item.data, &item.name, &item.category_id, "")?;
            l.pattern(&id)
        });
        let category = pattern.and_then(|p| {
            let id = if p.categories.contains(&item.category_id) {
                &item.category_id
            } else {
                p.categories.first()?
            };
            library?.category(id)
        });
        let object = item
            .object
            .as_deref()
            .filter(|o| ["", "ball", "club", "ring"].contains(o));
        // A JuggleSaver favourite comes back with the site its version has for the objects.
        let object_site = object
            .filter(|_| item.is_juggle_saver())
            .and_then(|o| pattern?.derived.plays.js_objects.as_ref()?.get(o))
            .map(|play| play.site.clone());
        let data = object_site.as_deref().unwrap_or(&item.data);
        let wanted = item.is_juggle_saver().then_some(EngineType::JuggleSaver);
        let linked = pattern.and_then(|p| p.only.as_deref()).map(engine_of);
        let category_id = category.map_or(item.category_id.as_str(), |c| c.id.as_str());
        let (hr, dr) = (item.hr.unwrap_or(0.17), item.dr.unwrap_or(0.5));
        let shown = self.set_engine_pattern(engine, &item.name, data, &item.style, wanted, hr, dr, linked)?;
        self.pattern_did_change(engine, &item.name, data, &shown, true, category_id);
        self.state.insert("hr".into(), hr.into());
        self.state.insert("dr".into(), dr.into());
        if let Some(object) = object {
            self.set_object_type(engine, object_type_of(object));
        }
        let mut pushed = item.clone();
        if let Some(category) = category {
            pushed.category_id = category.id.clone();
            pushed.category_name = category.label.clone();
        }
        Some(pushed)
    }

    /// Whether a recent pattern is the one juggled.
    pub fn is_current(&self, item: &RecentPattern) -> bool {
        if item.data == text(&self.state, "pattern") {
            return true;
        }
        let (Some(library), Some(current)) = (self.library, self.current_pattern()) else {
            return false;
        };
        library
            .core
            .find(&item.data, &item.name, &item.category_id, "")
            .is_some_and(|id| id == current.id)
    }

    /// The library's category label for a recent pattern, else the one it was saved with.
    pub fn category_label(&self, item: &RecentPattern) -> String {
        let label = self.library.and_then(|library| {
            let id = library.core.find(&item.data, &item.name, &item.category_id, "")?;
            let pattern = library.pattern(&id)?;
            let category = if pattern.categories.contains(&item.category_id) {
                &item.category_id
            } else {
                pattern.categories.first()?
            };
            Some(library.category(category)?.label.clone())
        });
        label.unwrap_or_else(|| item.category_name.clone())
    }

    /// The style picker's choices: the built-in styles, after the pattern's own.
    pub fn style_choices(&self) -> Vec<String> {
        let mut choices: Vec<String> = STYLES.iter().map(|&s| s.to_owned()).collect();
        if !STYLES.contains(&self.pattern_style.as_str()) {
            choices.insert(0, self.pattern_style.clone());
        }
        choices
    }

    /// Juggles the pattern in another style.
    pub fn set_style(&mut self, engine: &Engine, style: &str) {
        engine.set_style(style);
        // An older link's "JuggleSaver" style was what kept it in JuggleSaver; the engine says so now.
        if text(&self.state, "style") == JUGGLESAVER_STYLE {
            let param = self.engine_param(engine);
            self.state.insert("engine".into(), param.into());
        }
        self.state.insert("style".into(), style.into());
    }

    /// Whether the engine switch can be used: not for a pattern that plays in one engine only, else when both
    /// engines juggle the site or the library pattern has both versions.
    pub fn can_switch_engine(&self, engine: &Engine) -> bool {
        let pattern = self.current_pattern();
        let both = pattern.is_some_and(|p| p.has_version("jm") && p.has_version("js"));
        pattern.is_none_or(|p| p.only.is_none()) && (engine.can_switch_engine() || both)
    }

    /// Juggles the pattern `step` places on in the current one's category, wrapping, in the engine used now
    /// where it juggles it. False when the current pattern is not from the library.
    pub fn step_pattern(&mut self, engine: &Engine, step: i32) -> bool {
        let (Some(library), Some(category)) = (self.library, self.current_category()) else {
            return false;
        };
        match library.adjacent_pattern(&self.current(), step) {
            Some(next) => self.play_stepped(engine, next, &category),
            None => false,
        }
    }

    /// Juggles the first pattern of the category `step` places on, in the menus' order; from a typed siteswap
    /// the first or last category.
    pub fn step_category(&mut self, engine: &Engine, step: i32) -> bool {
        let Some(library) = self.library else {
            return false;
        };
        match library.adjacent_category(&self.current(), step) {
            Some((next, category)) => self.play_stepped(engine, next, &category),
            None => false,
        }
    }

    /// Steps keep the engine and the objects chosen.
    fn play_stepped(&mut self, engine: &Engine, next: &Pattern, category_id: &str) -> bool {
        let engine_before = engine.engine_type();
        let before_id = id_of(engine_before);
        let version = (next.has_version(before_id) && next.only.is_none()).then_some(before_id);
        let object_type = engine.object_type();
        if self
            .juggle(engine, next, version, object_name(object_type), Some(category_id))
            .is_none()
        {
            return false;
        }
        self.set_object_type(engine, object_type);
        if engine.engine_type() != engine_before && next.only.is_none() && engine.can_switch_engine() {
            self.set_engine(engine, engine_before);
        }
        true
    }

    /// Plays `version` of a library pattern, keeping the objects.
    fn play_version(&mut self, engine: &Engine, pattern: &Pattern, version: &str, object_type: i32) {
        let category = self.current_category();
        if self
            .juggle(
                engine,
                pattern,
                Some(version),
                object_name(object_type),
                category.as_deref(),
            )
            .is_some()
        {
            self.set_object_type(engine, object_type);
        }
    }

    /// A pattern that plays in one engine only plays its own version there, whatever the link asked for.
    fn keep_only_pattern_in_its_engine(&mut self, engine: &Engine) {
        let Some(pattern) = self.current_pattern() else {
            return;
        };
        if let Some(only) = pattern.only.as_deref() {
            if engine.engine_type() != engine_of(only) {
                self.play_version(engine, pattern, only, engine.object_type());
            }
        }
    }

    pub fn set_object_type(&mut self, engine: &Engine, object_type: i32) {
        engine.set_object_type(object_type);
        self.state.insert("object".into(), object_value(object_type).into());
    }

    /// Juggles the current pattern with `target`: its library version for that engine when it has one, else the
    /// same site in the other engine when both juggle it.
    pub fn set_engine(&mut self, engine: &Engine, target: EngineType) {
        let id = id_of(target);
        if let Some(pattern) = self.current_pattern() {
            if pattern.only.as_deref().is_some_and(|only| only != id) {
                return;
            }
            if pattern.has_version(id)
                && pattern.only.as_deref().is_none_or(|only| only == id)
                && engine.engine_type() != target
            {
                self.play_version(engine, pattern, id, engine.object_type());
                return;
            }
        }
        engine.set_engine_type(target);
        let param = self.engine_param(engine);
        self.state.insert("engine".into(), param.into());
    }

    /// Juggles a library pattern picked at random (`jm_shuffler_next`), its random choices made from `seed`.
    /// False when the library has nothing to offer.
    pub fn randomize(&mut self, engine: &Engine, mut seed: impl FnMut() -> u32) -> bool {
        let Some(library) = self.library else {
            return false;
        };
        let fixed = self.fixed_engine();
        for _ in 0..5 {
            let shuffler = self.shuffler.get_or_insert_with(|| Shuffler::new(&library.core));
            let Some(pick) = shuffler.next_pick(seed()) else {
                return false;
            };
            let Some(pattern) = library.pattern(&pick.pattern) else {
                continue;
            };
            let version = fixed.map_or(pick.version.as_str(), |f| pattern.open_version(Some(f)));
            if self
                .juggle(engine, pattern, Some(version), pick.object.as_deref(), None)
                .is_none()
            {
                continue;
            }
            if fixed.is_none() && pick.switch_engine && engine.can_switch_engine() {
                let other = if version == "js" {
                    EngineType::JuggleMaster
                } else {
                    EngineType::JuggleSaver
                };
                engine.set_engine_type(other);
                let param = self.engine_param(engine);
                self.state.insert("engine".into(), param.into());
            }
            self.set_object_type(
                engine,
                pick.object.as_deref().map_or(ffi::JM_OBJECT_DEFAULT, object_type_of),
            );
            if pick.two_d && engine.engine_type() == EngineType::JuggleMaster {
                engine.set_render_mode(RenderMode::TwoD);
                self.two_d_pick = true;
            }
            return true;
        }
        false
    }

    /// Library patterns whose name or a site holds `text`; a site also finds the same throws written in
    /// another notation.
    pub fn search(&mut self, engine: &Engine, text: &str) -> Vec<&'static Pattern> {
        match self.library {
            Some(library) => library.search(text, &mut self.keys, |site| engine.pattern_key(site)),
            None => Vec::new(),
        }
    }

    /// Opens every pattern in `fixed` where it can (None: each pattern's own), starting with this one.
    pub fn set_fixed_engine(&mut self, engine: &Engine, fixed: Option<EngineType>) {
        self.state.insert("fixedEngine".into(), fixed.map_or("", id_of).into());
        if let (Some(fixed), Some(pattern)) = (fixed, self.current_pattern()) {
            if pattern.only.is_none() && pattern.has_version(id_of(fixed)) {
                self.play_version(engine, pattern, id_of(fixed), engine.object_type());
                return;
            }
        }
        // A pattern that plays in one engine only stays there; the choice holds for the patterns after it.
        let only = self.current_pattern().and_then(|p| p.only.as_deref());
        if let Some(fixed) = fixed {
            if engine.can_switch_engine() && only.is_none_or(|only| only == id_of(fixed)) {
                engine.set_engine_type(fixed);
            }
        }
        let param = self.engine_param(engine);
        self.state.insert("engine".into(), param.into());
    }

    /// Whether the pattern has objects of its own (a JuggleSaver site), which "mixed" shows.
    pub fn has_own_objects(&self, engine: &Engine) -> bool {
        engine.engine_type() == EngineType::JuggleSaver || engine.pattern_engine_type() == EngineType::JuggleSaver
    }

    /// The link's `object` as shown: a JuggleMaster site has no objects of its own, so none shows as balls.
    pub fn shown_object(&self, engine: &Engine) -> &str {
        match text(&self.state, "object") {
            "" if !self.has_own_objects(engine) => "ball",
            object => object,
        }
    }

    /// Sets the object type; a JuggleSaver site made for that object (or back from one to the pattern's own
    /// JuggleSaver site) is played too. Without such a site the one juggled stays.
    pub fn choose_object_type(&mut self, engine: &Engine, object_type: i32) {
        if let Some(pattern) = self.current_pattern() {
            if engine.engine_type() == EngineType::JuggleSaver {
                let variants = pattern.derived.plays.js_objects.as_ref();
                let playing = text(&self.state, "pattern");
                let variant = object_name(object_type).and_then(|o| variants?.get(o));
                let on_variant = variants.is_some_and(|v| v.values().any(|p| p.site == playing));
                let replay = match variant {
                    Some(play) => play.site != playing,
                    None => on_variant,
                };
                if replay {
                    self.play_version(engine, pattern, "js", object_type);
                    return;
                }
            }
        }
        self.set_object_type(engine, object_type);
    }

    /// Changes one of the link's settings (`jm_state_schema`'s keys) and juggles with it, as the apps' settings
    /// do. Settings only the app reads (the diagram, Randomize) are kept in the state.
    pub fn change(&mut self, engine: &Engine, key: &str, value: Value) -> Result<(), Refused> {
        match key {
            "engine" => {
                let target = engine_of(value.as_str().unwrap_or(""));
                if engine.engine_type() != target {
                    self.set_engine(engine, target);
                }
                if engine.engine_type() != target {
                    return Err(Refused::EngineFixed);
                }
            }
            "fixedEngine" => {
                let fixed = value.as_str().filter(|v| !v.is_empty()).map(engine_of);
                self.set_fixed_engine(engine, fixed);
            }
            "object" => self.choose_object_type(engine, object_type_of(value.as_str().unwrap_or(""))),
            "mode" => {
                self.state.insert(key.into(), value);
                self.two_d_pick = false;
                engine.set_render_mode(self.render_mode());
            }
            "camera" => self.set_camera_motion(engine, value.as_str().unwrap_or("still")),
            "follow" => self.set_follow(engine, value.as_str().unwrap_or("off")),
            "randomize" if value.as_bool() != Some(true) => self.stop_randomizing(engine),
            "speed" => self.set_speed(engine, value.as_f64().unwrap_or(0.0)),
            _ => {
                self.state.insert(key.into(), value);
                apply_setting(engine, &self.state, key, self.drawing);
            }
        }
        Ok(())
    }

    /// Sets how the camera moves on its own (one of `MOTIONS`).
    pub fn set_camera_motion(&mut self, engine: &Engine, motion: &str) {
        engine.set_camera_motion(engine_value_of("camera", motion));
        self.sync_camera_motion(engine);
    }

    /// The next camera motion after the one going on, after Zoom Still (`cycleCameraMotion`).
    pub fn cycle_camera_motion(&mut self, engine: &Engine) {
        let at = MOTIONS
            .iter()
            .position(|&m| m == text(&self.state, "camera"))
            .unwrap_or(0);
        self.set_camera_motion(engine, MOTIONS[(at + 1) % MOTIONS.len()]);
    }

    /// Auto-rotate: Rotate from Still, else Still, whatever the motion.
    pub fn toggle_rotate(&mut self, engine: &Engine) {
        let still = text(&self.state, "camera") == "still";
        self.set_camera_motion(engine, if still { "rotate" } else { "still" });
    }

    /// Turns the camera by a drag across `dx` of the view's width and `dy` of its height; it stops the camera's
    /// motion.
    pub fn orbit(&mut self, engine: &Engine, dx: f32, dy: f32) {
        engine.orbit(dx, dy);
        self.sync_camera_motion(engine);
    }

    /// Moves the camera to a preset, which stops the camera's motion.
    pub fn set_camera_preset(&mut self, engine: &Engine, preset: CameraPreset) {
        engine.set_camera_preset(preset);
        self.sync_camera_motion(engine);
    }

    /// The camera's motion as the engine has it, which a preset or turning the camera stops.
    fn sync_camera_motion(&mut self, engine: &Engine) {
        let now = engine.camera_motion();
        let motion = MOTIONS.iter().find(|&&m| engine_value_of("camera", m) == now);
        self.state.insert("camera".into(), (*motion.unwrap_or(&"still")).into());
    }

    /// Follows a juggler (one of the follows `follow_choices` offers); a pattern without that juggler is framed as
    /// with nobody followed.
    pub fn set_follow(&mut self, engine: &Engine, follow: &str) {
        engine.set_follow(engine_value_of("follow", follow));
        self.state.insert("follow".into(), follow.into());
    }

    /// Follows the next juggler in the pattern, after nobody and all of them; nothing for a solo (`cycleFollow`).
    pub fn cycle_follow(&mut self, engine: &Engine) {
        let choices = follow_choices(engine.juggler_count());
        if choices.len() < 2 {
            return;
        }
        let at = choices.iter().position(|&f| f == text(&self.state, "follow"));
        let next = at.map_or(0, |i| (i + 1) % choices.len());
        self.set_follow(engine, choices[next]);
    }

    /// Draws as the retro renderer wants (the flat 2D view, no trails, each object in its own colour unless
    /// `state_colors` keeps the state's object colouring), or again as the state says; the state, and so what is
    /// saved and shared, stays as it is.
    pub fn set_retro(&mut self, engine: &Engine, on: bool, state_colors: bool) {
        let drawing = if on {
            Drawing::Retro { state_colors }
        } else {
            Drawing::State
        };
        if self.drawing == drawing {
            return;
        }
        self.drawing = drawing;
        for key in ["objectColoring", "trails"] {
            apply_setting(engine, &self.state, key, drawing);
        }
        let mode = if self.two_d_pick {
            RenderMode::TwoD
        } else {
            self.render_mode()
        };
        engine.set_render_mode(mode);
    }

    /// Whether a Randomize run is on (the link's `random`).
    pub fn randomizing(&self) -> bool {
        flag(&self.state, "randomize")
    }

    /// Stops a Randomize run, going back to the view chosen if a pick showed 2D.
    pub fn stop_randomizing(&mut self, engine: &Engine) {
        if self.randomizing() {
            self.state.insert("randomize".into(), false.into());
            self.two_d_pick = false;
            engine.set_render_mode(self.render_mode());
        }
    }

    pub fn set_speed(&mut self, engine: &Engine, speed: f64) {
        engine.set_speed(speed as f32);
        self.state.insert("speed".into(), speed.into());
    }

    /// The query string of the settings: the view and the clubs' style chosen, which the next pattern keeps
    /// (what is remembered comes from this).
    pub fn query(&self) -> String {
        let mut state = self.state.clone();
        state.insert("randomize".into(), false.into());
        core::state_to_query(&state)
    }

    /// The query string of a link to what is juggled now: with a Randomize pick's 2D view and fish.
    pub fn share_query(&self, engine: &Engine) -> String {
        let mut state = self.state.clone();
        state.insert("randomize".into(), false.into());
        if self.two_d_pick {
            state.insert("mode".into(), "2d".into());
        }
        if engine.object_type() == ffi::JM_OBJECT_FISH {
            state.insert("clubStyle".into(), "fish".into());
        }
        core::state_to_query(&state)
    }

    /// A link to the web app with what is juggled now.
    pub fn share_link(&self, engine: &Engine) -> String {
        share_link(&self.share_query(engine))
    }
}

/// The web app's link for a query string.
pub fn share_link(query: &str) -> String {
    if query.is_empty() {
        WEB_URL.to_owned()
    } else {
        format!("{WEB_URL}?{query}")
    }
}

/// The settings a link or query string holds.
pub fn state_of_link(link: &str) -> State {
    core::state_from_query(core::query_of(link))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn object_names() {
        assert_eq!(object_value(ffi::JM_OBJECT_FISH), "club");
        assert_eq!(object_name(ffi::JM_OBJECT_FISH), Some("fish"));
        assert_eq!(object_name(ffi::JM_OBJECT_DEFAULT), None);
        assert_eq!(object_type_of("ring"), ffi::JM_OBJECT_RING);
        assert_eq!(object_type_of(""), ffi::JM_OBJECT_DEFAULT);
    }

    #[test]
    fn follows_go_to_the_jugglers_in_the_pattern() {
        assert_eq!(follow_choices(1), ["off"]);
        assert_eq!(follow_choices(2), ["off", "all", "a", "b"]);
        assert_eq!(follow_choices(12).len(), FOLLOWS.len(), "up to H");
        let schema = core::schema();
        for (key, values) in [("camera", &MOTIONS[..]), ("follow", &FOLLOWS[..])] {
            let link: Vec<_> = schema.choices[key]
                .iter()
                .map(|c| c.value.as_str().unwrap_or(""))
                .collect();
            assert_eq!(link, values, "{key}");
        }
        assert_eq!(engine_value_of("camera", "rotate"), ffi::JM_MOTION_ROTATE);
        assert_eq!(engine_value_of("camera", "zoom"), ffi::JM_MOTION_ZOOM);
        assert_eq!(engine_value_of("camera", "random"), ffi::JM_MOTION_RANDOM);
        assert_eq!(engine_value_of("follow", "all"), ffi::JM_FOLLOW_ALL);
        assert_eq!(engine_value_of("follow", "b"), ffi::JM_FOLLOW_JUGGLER + 1);
    }

    #[test]
    fn share_links() {
        assert_eq!(share_link(""), "https://jugglemaster.net/");
        assert_eq!(share_link("pattern=531"), "https://jugglemaster.net/?pattern=531");
    }

    #[test]
    fn links_read_into_state() {
        let state = state_of_link("https://jugglemaster.net/?pattern=531&object=club&stage=park&engine=js");
        assert_eq!(text(&state, "pattern"), "531");
        assert_eq!(engine_value(&state, "object"), ffi::JM_OBJECT_CLUB);
        assert_eq!(engine_value(&state, "stage"), 5);
        assert_eq!(text(&state, "engine"), "js");
        let defaults = state_of_link("");
        assert_eq!(engine_value(&defaults, "floor"), 2, "floor auto");
        assert_eq!(engine_value(&defaults, "object"), ffi::JM_OBJECT_DEFAULT);
        let old = state_of_link("pattern=3&object=fish");
        assert_eq!(text(&old, "object"), "club");
        assert_eq!(text(&old, "clubStyle"), "fish");
        let camera = state_of_link("pattern=531&camera=sweep&follow=b");
        assert_eq!(text(&camera, "camera"), "sweep");
        assert_eq!(engine_value(&camera, "follow"), ffi::JM_FOLLOW_JUGGLER + 1);
        assert_eq!(text(&defaults, "camera"), "still");
        assert_eq!(text(&defaults, "follow"), "off");
        assert_eq!(core::state_to_query(&camera), "pattern=531&camera=sweep&follow=b");
        assert_eq!(
            text(&state_of_link("pattern=3&autorotate=1"), "camera"),
            "rotate",
            "an older link"
        );
    }
}
