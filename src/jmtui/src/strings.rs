//! What jmtui says to the user, in English and Norwegian (bokmål), picked from the locale. The Norwegian follows
//! the Apple and web apps' wording where they say the same thing.

use std::sync::OnceLock;

/// The menu panel's words: the Mac and web apps' (`menu.*`, `generator.*`, `about.*`, `history.*`), and the few a
/// terminal adds (the renderer, the folder the library files are saved in).
pub struct MenuStrings {
    pub tab_siteswap: &'static str,
    pub tab_pattern: &'static str,
    pub tab_settings: &'static str,
    pub tab_about: &'static str,

    pub enter_siteswap: &'static str,
    pub siteswap_placeholder: &'static str,
    pub badge_jm: &'static str,
    pub badge_js: &'static str,
    pub style: &'static str,
    pub style_as_written: &'static str,
    pub recent: &'static str,
    pub favorite: &'static str,
    pub unfavorite: &'static str,
    pub remove: &'static str,

    pub generator: &'static str,
    pub generator_kind: &'static str,
    pub generator_async: &'static str,
    pub generator_sync: &'static str,
    pub generator_passing: &'static str,
    pub generator_multiplex: &'static str,
    pub generator_off: &'static str,
    pub generator_multiplex_two: &'static str,
    pub generator_bounce: &'static str,
    pub generator_lift: &'static str,
    pub generator_force: &'static str,
    pub generator_bounce_hint: &'static str,
    pub generator_objects: &'static str,
    pub generator_period: &'static str,
    pub generator_max_throw: &'static str,
    pub generator_prime: &'static str,
    pub generator_prime_hint: &'static str,
    pub generator_ground: &'static str,
    pub generator_ground_hint: &'static str,
    pub generator_no0: &'static str,
    pub generator_no2: &'static str,
    /// "{} patterns"
    pub generator_count: &'static str,
    pub generator_count_one: &'static str,
    /// "The first {} patterns", when the list stops short.
    pub generator_first: &'static str,
    pub generator_none: &'static str,
    pub generator_timed_out: &'static str,
    pub generator_excited: &'static str,
    pub generator_excited_hint: &'static str,

    pub search_placeholder: &'static str,
    pub search_no_results: &'static str,
    /// "Showing first {} of {} matches."
    pub search_truncated: &'static str,
    pub category: &'static str,
    pub pattern: &'static str,
    pub select_category: &'static str,
    pub select_pattern: &'static str,
    pub no_category: &'static str,

    pub experimental: &'static str,
    pub body_auto_hint: &'static str,
    pub shadows_auto_hint: &'static str,
    pub scene_auto_hint: &'static str,
    /// The stages' hints by value; plain has studio's.
    pub stage_hints: &'static [(&'static str, &'static str)],
    pub trails_air_hint: &'static str,
    pub trails_full_hint: &'static str,
    pub object_color_throw_hint: &'static str,
    pub object_color_thrower_hint: &'static str,
    pub randomize_interval_hint: &'static str,
    pub smooth_hint: &'static str,
    pub renderer: &'static str,
    pub show_path: &'static str,

    pub tagline: &'static str,
    pub details: &'static str,
    pub project_page: &'static str,
    pub web_version: &'static str,
    pub history: [&'static str; 12],
    pub enhancements_title: &'static str,
    pub enhancements: [&'static str; 8],
    pub authors: &'static str,
    /// jmlib, JuggleMaster, JuggleSaver and JMDlx's authors' roles.
    pub roles: [&'static str; 4],
    pub contributors: &'static str,
    pub contributors_note: &'static str,
    pub patterns: &'static str,
    pub jm_library: &'static str,
    pub js_library: &'static str,
    pub passing_patterns: &'static str,
    pub passing_sources: &'static str,
    pub passing_sources_note: &'static str,
    pub copyright: &'static str,
    pub copyright_apps: &'static str,
    pub copyright_patterns: &'static str,
    pub license: &'static str,
    pub library_files: &'static str,
    pub library_files_note: &'static str,
    pub export_jm: &'static str,
    pub export_js: &'static str,
    pub original_jm: &'static str,
    pub original_js: &'static str,
    pub save_in: &'static str,
    /// The decimal separator.
    pub decimal: &'static str,
    /// "Saved to {}"
    pub saved_to: &'static str,
    /// "{} not saved: {}"
    pub file_not_saved: &'static str,
}

/// The sheets' words: the Mac and web apps' (`info.*`, `sheet.*`, `share.*`), and the few a terminal adds (saving the
/// sheet in place of printing it, the keys).
pub struct SheetStrings {
    pub info_title: &'static str,
    pub info_category: &'static str,
    pub info_credits: &'static str,
    pub info_engine: &'static str,
    pub info_objects: &'static str,
    pub info_jugglers: &'static str,
    pub info_ratios: &'static str,
    pub info_site: &'static str,
    pub info_shown_site: &'static str,
    pub info_juggled_site: &'static str,
    pub info_style: &'static str,
    pub info_style_data: &'static str,

    pub title: &'static str,
    /// "{} objects"
    pub objects: &'static str,
    pub objects_one: &'static str,
    /// "{} jugglers"
    pub jugglers: &'static str,
    /// "period {}"
    pub period: &'static str,
    pub start: &'static str,
    pub throws: &'static str,
    pub words: &'static str,
    pub right_hand: &'static str,
    pub left_hand: &'static str,
    pub both_hands: &'static str,
    /// "Start with {}": the hand.
    pub start_solo: &'static str,
    /// "{} starts with {}": a juggler's letter, the hand.
    pub starts_one: &'static str,
    /// "{} start with {}": the jugglers' letters, the hand.
    pub starts_many: &'static str,
    /// "{} and {}": the list, the last.
    pub and: &'static str,
    pub crossing: &'static str,
    pub straight: &'static str,
    /// The passers' words' meanings, in `sheet::WORDS`' order.
    pub word_meanings: [&'static str; 9],

    pub copy_link: &'static str,
    pub copied: &'static str,
    pub scan_hint: &'static str,
    /// Saves the sheet as text and its QR code as an image, in place of printing.
    pub save: &'static str,
    /// In place of a QR code taller or wider than the terminal shows.
    pub qr_too_big: &'static str,
    /// The keys of a sheet that only scrolls.
    pub keys: &'static str,
    /// The keys of a sheet with buttons.
    pub button_keys: &'static str,
}

pub struct Strings {
    /// The usage text before the keys, which `keys::usage` lists from the key table.
    pub usage: &'static str,
    /// The usage text after the keys.
    pub usage_end: &'static str,
    pub usage_keys: &'static str,
    pub image: &'static str,
    pub half_blocks: &'static str,
    pub sextants: &'static str,
    pub octants: &'static str,
    pub retro: &'static str,
    /// Retro's options: the screen (the terminal's colours, green and amber phosphor), dithering, and the style
    /// (monochrome, colour).
    pub retro_screen: &'static str,
    pub retro_screens: [&'static str; 3],
    pub retro_dither: &'static str,
    pub retro_style: &'static str,
    pub retro_styles: [&'static str; 2],
    /// Retro's top line, as aajm's: the site, the style and the objects.
    pub retro_status: &'static str,
    /// Retro's paused text, as aajm's.
    pub retro_paused: &'static str,
    /// The menu button (the Mac's accessible title), in the bar and as `m`.
    pub menu_button: &'static str,
    pub nothing_to_pick: &'static str,
    pub not_saved: &'static str,

    pub quick_category: &'static str,
    pub quick_pattern: &'static str,
    pub quick_speed: &'static str,
    pub quick_objects: &'static str,
    pub quick_scene: &'static str,
    pub quick_view: &'static str,
    pub quick_look: &'static str,
    pub quick_more: &'static str,
    pub quick_edit: &'static str,
    pub quick_edit_hint: &'static str,
    pub quick_done: &'static str,
    /// The strip above the bar while paused: what it says, and its button that plays on.
    pub quick_paused: &'static str,
    pub quick_play: &'static str,
    /// Where the shortcuts are, said once; and then, on the next start, how to change the look.
    pub help_hint: &'static str,
    pub look_hint: &'static str,
    /// The camera presets in the apps' order.
    pub camera_titles: [&'static str; 6],

    pub engine_fixed: &'static str,
    /// Setting labels by state key.
    pub setting_labels: &'static [(&'static str, &'static str)],
    /// Value labels by state key and value ("" for none); key "*" holds those several settings share.
    pub value_labels: &'static [(&'static str, &'static str, &'static str)],

    pub notation_title: &'static str,
    /// A heading has an empty example.
    pub notation: &'static [(&'static str, &'static str)],
    pub help: &'static str,
    pub help_patterns: &'static str,
    pub help_playback: &'static str,
    pub help_view: &'static str,
    pub help_panels: &'static str,
    /// The help's section with the keys a terminal adds.
    pub help_terminal: &'static str,
    pub key_space: &'static str,
    pub key_drag: &'static str,
    pub key_scroll: &'static str,
    pub key_right_drag: &'static str,
    pub key_double_click: &'static str,
    pub key_click_diagram: &'static str,
    pub key_click_names: &'static str,
    pub do_step_pattern: &'static str,
    pub do_speed: &'static str,
    pub do_turn: &'static str,
    pub do_zoom: &'static str,
    pub do_pan: &'static str,
    pub do_quick_bar: &'static str,
    pub do_menu_tabs: &'static str,
    pub do_menu_move: &'static str,
    pub do_menu_use: &'static str,
    pub do_renderer: &'static str,
    pub do_choose: &'static str,
    pub do_close: &'static str,
    pub do_quit: &'static str,
    /// The command table's titles by command id.
    pub command_titles: &'static [(&'static str, &'static str)],
    pub menu: MenuStrings,
    pub sheet: SheetStrings,

    pub err_needs_value: &'static str,
    pub err_unknown_option: &'static str,
    pub err_one_link: &'static str,
    pub err_renderer: &'static str,
    pub err_size: &'static str,
    pub err_frames: &'static str,
    pub err_needs_terminal: &'static str,
    pub err_no_images: &'static str,
    pub err_library: &'static str,
    pub err_no_engine: &'static str,
}

impl Strings {
    /// A command's title; its id when it has none.
    pub fn command<'a>(&self, id: &'a str) -> &'a str {
        self.command_titles
            .iter()
            .find(|(k, _)| *k == id)
            .map_or(id, |(_, title)| *title)
    }

    /// A setting's label; the key itself when it has none.
    pub fn setting<'a>(&self, key: &'a str) -> &'a str {
        self.setting_labels
            .iter()
            .find(|(k, _)| *k == key)
            .map_or(key, |(_, label)| *label)
    }

    /// A setting's value as shown, "" standing for none; None when it has no label.
    pub fn value(&self, key: &str, value: &str) -> Option<&'static str> {
        let find = |k: &str| {
            self.value_labels
                .iter()
                .find(|(lk, lv, _)| *lk == k && *lv == value)
                .map(|(_, _, label)| *label)
        };
        find(key).or_else(|| find("*"))
    }

    /// `template` with each `{}` replaced by the next of `args`.
    pub fn fill(template: &str, args: &[&str]) -> String {
        let mut out = String::new();
        let mut args = args.iter();
        let mut rest = template;
        while let Some(at) = rest.find("{}") {
            out.push_str(&rest[..at]);
            out.push_str(args.next().copied().unwrap_or(""));
            rest = &rest[at + 2..];
        }
        out + rest
    }
}

const EN_COMMANDS: &[(&str, &str)] = &[
    ("patternBrowser", "Pattern browser"),
    ("siteswapEntry", "Enter a siteswap"),
    ("previousPattern", "Previous pattern"),
    ("nextPattern", "Next pattern"),
    ("previousCategory", "Previous category"),
    ("nextCategory", "Next category"),
    ("randomize", "Random pattern"),
    ("pause", "Pause or play"),
    ("nextThrow", "Next throw"),
    ("nextFrame", "Next frame"),
    ("slower", "Slower"),
    ("faster", "Faster"),
    ("baseSpeed", "Base speed (1×)"),
    ("nextObject", "Next object type"),
    ("camera1", "Camera: left"),
    ("camera2", "Camera: front"),
    ("camera3", "Camera: right"),
    ("camera4", "Camera: high"),
    ("camera5", "Camera: back"),
    ("camera6", "Camera: top"),
    ("zoomIn", "Zoom in"),
    ("zoomOut", "Zoom out"),
    ("zoomReset", "Reset zoom"),
    ("autoRotate", "Auto-rotate"),
    ("cameraMotion", "Camera: next motion"),
    ("follow", "Camera: follow the next juggler"),
    ("info", "Pattern info"),
    ("share", "Share"),
    ("nextDiagram", "Next diagram"),
    ("siteswapOverlay", "Siteswap on screen"),
    ("help", "Shortcuts and controls"),
];

const NB_COMMANDS: &[(&str, &str)] = &[
    ("patternBrowser", "Mønsterbibliotek"),
    ("siteswapEntry", "Skriv inn en siteswap"),
    ("previousPattern", "Forrige mønster"),
    ("nextPattern", "Neste mønster"),
    ("previousCategory", "Forrige kategori"),
    ("nextCategory", "Neste kategori"),
    ("randomize", "Tilfeldig mønster"),
    ("pause", "Pause eller spill"),
    ("nextThrow", "Neste kast"),
    ("nextFrame", "Neste bilde"),
    ("slower", "Saktere"),
    ("faster", "Raskere"),
    ("baseSpeed", "Grunnfart (1×)"),
    ("nextObject", "Neste objekttype"),
    ("camera1", "Kamera: venstre"),
    ("camera2", "Kamera: foran"),
    ("camera3", "Kamera: høyre"),
    ("camera4", "Kamera: høyt"),
    ("camera5", "Kamera: bak"),
    ("camera6", "Kamera: ovenfra"),
    ("zoomIn", "Zoom inn"),
    ("zoomOut", "Zoom ut"),
    ("zoomReset", "Tilbakestill zoom"),
    ("autoRotate", "Roter automatisk"),
    ("cameraMotion", "Kamera: neste bevegelse"),
    ("follow", "Kamera: følg neste sjonglør"),
    ("info", "Mønsterinfo"),
    ("share", "Del"),
    ("nextDiagram", "Neste diagram"),
    ("siteswapOverlay", "Siteswap på skjermen"),
    ("help", "Snarveier og kontroller"),
];

const EN_SETTINGS: &[(&str, &str)] = &[
    ("engine", "Engine"),
    ("fixedEngine", "Juggling Engine"),
    ("speed", "Speed"),
    ("feedWidth", "Feed width"),
    ("smooth", "Pattern transitions"),
    ("randomize", "Randomize"),
    ("randomizeInterval", "Randomize every"),
    ("object", "Objects"),
    ("ballStyle", "Ball style"),
    ("clubStyle", "Club style"),
    ("ringStyle", "Ring style"),
    ("decoration", "Decoration"),
    ("objectColoring", "Object colors"),
    ("hands", "Hands"),
    ("colorJugglers", "Color-coded jugglers"),
    ("stage", "Stage"),
    ("floor", "Floor"),
    ("shadows", "Shadows"),
    ("body", "Juggler"),
    ("trails", "Trails"),
    ("mode", "Mode"),
    ("camera", "Camera motion"),
    ("follow", "Follow"),
    ("showSiteswap", "Show Siteswap"),
    ("diagram", "Diagram"),
    ("diagramColoring", "Diagram colors"),
    ("diagramSide", "Diagram position"),
];

const NB_SETTINGS: &[(&str, &str)] = &[
    ("engine", "Motor"),
    ("fixedEngine", "Sjongleringsmotor"),
    ("speed", "Hastighet"),
    ("feedWidth", "Bredde på feed"),
    ("smooth", "Mønsteroverganger"),
    ("randomize", "Tilfeldig"),
    ("randomizeInterval", "Tilfeldig hvert"),
    ("object", "Objekter"),
    ("ballStyle", "Balltype"),
    ("clubStyle", "Kjegletype"),
    ("ringStyle", "Ringtype"),
    ("decoration", "Dekor"),
    ("objectColoring", "Objektfarger"),
    ("hands", "Hender"),
    ("colorJugglers", "Fargekodede sjonglører"),
    ("stage", "Scene"),
    ("floor", "Gulv"),
    ("shadows", "Skygger"),
    ("body", "Sjonglør"),
    ("trails", "Spor"),
    ("mode", "Modus"),
    ("camera", "Kamerabevegelse"),
    ("follow", "Følg"),
    ("showSiteswap", "Vis siteswap"),
    ("diagram", "Diagram"),
    ("diagramColoring", "Diagramfarger"),
    ("diagramSide", "Diagramplassering"),
];

const EN_VALUES: &[(&str, &str, &str)] = &[
    ("*", "random", "Random"),
    ("*", "standard", "Standard"),
    ("*", "auto", "Auto"),
    ("*", "on", "On"),
    ("*", "off", "Off"),
    ("engine", "", "The pattern's own"),
    ("engine", "jm", "JuggleMaster"),
    ("engine", "js", "JuggleSaver"),
    ("fixedEngine", "", "Pattern's set engine"),
    ("fixedEngine", "jm", "Force to JuggleMaster"),
    ("fixedEngine", "js", "Force to JuggleSaver"),
    ("object", "", "Mixed"),
    ("object", "ball", "Balls"),
    ("object", "club", "Clubs"),
    ("object", "ring", "Rings"),
    ("ballStyle", "solid", "Solid"),
    ("ballStyle", "beanbag", "Beanbag"),
    ("ballStyle", "stage", "Stage"),
    ("ballStyle", "silicone", "Silicone"),
    ("clubStyle", "slim", "Slim"),
    ("clubStyle", "fish", "Fish"),
    ("ringStyle", "two-tone", "Two-tone"),
    ("decoration", "white-handle", "White handle"),
    ("decoration", "stripes", "Stripes"),
    ("decoration", "bands", "Bands"),
    ("decoration", "single", "Single colour"),
    ("decoration", "spiral", "Spiral"),
    ("decoration", "glitter", "Glitter"),
    ("objectColoring", "object", "Per object"),
    ("objectColoring", "throw", "By throw"),
    ("objectColoring", "thrower", "Origin"),
    ("stage", "plain", "Plain"),
    ("stage", "studio", "Studio"),
    ("stage", "night", "Night"),
    ("stage", "hall", "Hall"),
    ("stage", "theatre", "Theatre"),
    ("stage", "park", "Park"),
    ("body", "torso", "Torso"),
    ("body", "full", "Full body"),
    ("trails", "air", "In the air"),
    ("trails", "full", "Full path"),
    ("mode", "3d", "3D"),
    ("mode", "2d", "2D"),
    ("camera", "still", "Still"),
    ("camera", "rotate", "Rotate"),
    ("camera", "glide", "Glide"),
    ("camera", "sweep", "Sweep"),
    ("camera", "zoom", "Zoom"),
    ("camera", "random", "Random"),
    ("follow", "all", "All"),
    ("follow", "a", "A"),
    ("follow", "b", "B"),
    ("follow", "c", "C"),
    ("follow", "d", "D"),
    ("follow", "e", "E"),
    ("follow", "f", "F"),
    ("follow", "g", "G"),
    ("follow", "h", "H"),
    ("diagram", "", "Off"),
    ("diagram", "ladder", "Ladder"),
    ("diagram", "causal", "Causal"),
    ("diagramColoring", "plain", "Plain"),
    ("diagramColoring", "throw", "By throw"),
    ("diagramColoring", "object", "By object"),
    ("diagramSide", "bottom", "Bottom"),
    ("diagramSide", "left", "Left"),
    ("diagramSide", "right", "Right"),
];

const NB_VALUES: &[(&str, &str, &str)] = &[
    ("*", "random", "Tilfeldig"),
    ("*", "standard", "Standard"),
    ("*", "auto", "Auto"),
    ("*", "on", "På"),
    ("*", "off", "Av"),
    ("engine", "", "Mønsterets egen"),
    ("engine", "jm", "JuggleMaster"),
    ("engine", "js", "JuggleSaver"),
    ("fixedEngine", "", "Mønsterets valgte motor"),
    ("fixedEngine", "jm", "Tving til JuggleMaster"),
    ("fixedEngine", "js", "Tving til JuggleSaver"),
    ("object", "", "Blandet"),
    ("object", "ball", "Baller"),
    ("object", "club", "Kjegler"),
    ("object", "ring", "Ringer"),
    ("ballStyle", "solid", "Ensfarget"),
    ("ballStyle", "beanbag", "Bønnepose"),
    ("ballStyle", "stage", "Scene"),
    ("ballStyle", "silicone", "Silikon"),
    ("clubStyle", "slim", "Slank"),
    ("clubStyle", "fish", "Fisk"),
    ("ringStyle", "two-tone", "Tofarget"),
    ("decoration", "white-handle", "Hvitt håndtak"),
    ("decoration", "stripes", "Striper"),
    ("decoration", "bands", "Felt"),
    ("decoration", "single", "Ensfarget"),
    ("decoration", "spiral", "Spiral"),
    ("decoration", "glitter", "Glitter"),
    ("objectColoring", "object", "Per objekt"),
    ("objectColoring", "throw", "Etter kast"),
    ("objectColoring", "thrower", "Opphav"),
    ("stage", "plain", "Enkel"),
    ("stage", "studio", "Studio"),
    ("stage", "night", "Natt"),
    ("stage", "hall", "Hall"),
    ("stage", "theatre", "Teater"),
    ("stage", "park", "Park"),
    ("body", "torso", "Overkropp"),
    ("body", "full", "Hele kroppen"),
    ("trails", "air", "I lufta"),
    ("trails", "full", "Hele banen"),
    ("mode", "3d", "3D"),
    ("mode", "2d", "2D"),
    ("camera", "still", "Stille"),
    ("camera", "rotate", "Roter"),
    ("camera", "glide", "Gli"),
    ("camera", "sweep", "Over"),
    ("camera", "zoom", "Zoom"),
    ("camera", "random", "Tilfeldig"),
    ("follow", "all", "Alle"),
    ("follow", "a", "A"),
    ("follow", "b", "B"),
    ("follow", "c", "C"),
    ("follow", "d", "D"),
    ("follow", "e", "E"),
    ("follow", "f", "F"),
    ("follow", "g", "G"),
    ("follow", "h", "H"),
    ("diagram", "", "Av"),
    ("diagram", "ladder", "Stige"),
    ("diagram", "causal", "Kausal"),
    ("diagramColoring", "plain", "Ensfarget"),
    ("diagramColoring", "throw", "Etter kast"),
    ("diagramColoring", "object", "Etter objekt"),
    ("diagramSide", "bottom", "Nederst"),
    ("diagramSide", "left", "Venstre"),
    ("diagramSide", "right", "Høyre"),
];

pub static EN: Strings = Strings {
    usage: "\
Usage: jmtui [options] [link]

  link               a jugglemaster.net link or its query string (pattern=531&mode=3d)

Options:
  --renderer R       auto (default), image, halfblock, sextant, octant, retro, or an image protocol: kitty,
                     iterm2, sixel
  --snapshot FILE    write one frame as a PNG file and quit
  --size WxH         the snapshot's size in pixels (default 800x600)
  --frames N         frames juggled before the snapshot, at 60 a second (default 60)
  -h, --help         this help
  -V, --version      the version
",
    usage_keys: "Keys:",
    usage_end: "
Settings such as the speed and the stage are remembered in settings.json; the quick bar, the recent
siteswaps and patterns, the generator's choices and the look in app.json. Both are in
$XDG_CONFIG_HOME/jmtui (~/.config/jmtui).
",
    image: "image",
    half_blocks: "half-blocks",
    sextants: "sextants",
    octants: "octants",
    retro: "retro (aajm)",
    retro_screen: "Screen",
    retro_screens: ["Terminal", "Green phosphor", "Amber phosphor"],
    retro_dither: "Dithering",
    retro_style: "Style",
    retro_styles: ["Monochrome (aajm)", "Color (libcaca)"],
    retro_status: "Site: {}    Style: {}    Balls: {}",
    retro_paused: "Paused",
    menu_button: "Menu",
    nothing_to_pick: "Randomize has nothing to pick",
    not_saved: "settings not saved",

    quick_category: "Category",
    quick_pattern: "Pattern",
    quick_speed: "Speed",
    quick_objects: "Objects",
    quick_scene: "Scene",
    quick_view: "View",
    quick_look: "Look",
    quick_more: "More",
    quick_edit: "Edit quick bar",
    quick_edit_hint: "Unchecked go under More",
    quick_done: "Done",
    quick_paused: "Paused",
    quick_play: "Play",
    help_hint: "Press ? for shortcuts",
    look_hint: "Press g to change the look",
    camera_titles: ["Left", "Front", "Right", "High", "Back", "Top"],

    engine_fixed: "Can't switch for this pattern",
    setting_labels: EN_SETTINGS,
    value_labels: EN_VALUES,

    notation_title: "Siteswap notation",
    notation: &[
        ("", "Basics"),
        ("531", "Each number counts beats until the object lands."),
        ("0 · 2", "Empty hand · Hold an object"),
        ("[33]", "Throw two objects from one hand at once."),
        ("(4,4)", "Throw from both hands at once."),
        ("(4x,4x)", "An x sends the throw to the other hand."),
        ("", "Objects and throws"),
        ("3b · 3c · 3r", "Ball · Club · Ring"),
        ("5c*2", "A club with two spins."),
        ("3r!", "Pancake flip. Catch the ring flat."),
        ("4B · 4BB", "One bounce · Two bounces"),
        ("", "Passing"),
        ("J2:966", "Two jugglers share one siteswap."),
        ("J3:8", "Three jugglers share one siteswap."),
        ("3p 3", "Pass, then throw to yourself."),
        ("4.5p 3 3", "A 4½-beat pass, then two throws to yourself."),
        ("<3p 3 3|3p 3 3>", "Use | between jugglers’ sequences."),
    ],
    help: "Shortcuts and controls",
    help_patterns: "Patterns",
    help_playback: "Playback",
    help_view: "View",
    help_panels: "Panels",
    help_terminal: "Terminal",
    key_space: "Space",
    key_drag: "drag",
    key_scroll: "scroll",
    key_right_drag: "right-drag",
    key_double_click: "double-click",
    key_click_diagram: "click diagram",
    key_click_names: "click names",
    do_step_pattern: "Previous or next pattern",
    do_speed: "Faster or slower",
    do_turn: "Turn the camera",
    do_zoom: "Zoom in or out",
    do_pan: "Move the camera",
    do_quick_bar: "Quick bar",
    do_menu_tabs: "Menu: next or previous tab",
    do_menu_move: "Menu: move between its controls",
    do_menu_use: "Menu: use the control",
    do_renderer: "Look: image, half-blocks, sextants, octants or retro",
    do_choose: "Category, Pattern: choose from the list",
    do_close: "Close",
    do_quit: "Quit",
    command_titles: EN_COMMANDS,
    menu: MenuStrings {
        tab_siteswap: "Siteswap",
        tab_pattern: "Pattern",
        tab_settings: "Settings",
        tab_about: "About",

        enter_siteswap: "Enter Siteswap",
        siteswap_placeholder: "e.g., 3, 441, 534",
        badge_jm: "JM",
        badge_js: "JS",
        style: "Style",
        style_as_written: "As written",
        recent: "Recent",
        favorite: "Favorite",
        unfavorite: "Unfavorite",
        remove: "Remove",

        generator: "Generator",
        generator_kind: "Kind",
        generator_async: "Vanilla",
        generator_sync: "Sync",
        generator_passing: "Passing",
        generator_multiplex: "Multiplex",
        generator_off: "Off",
        generator_multiplex_two: "2 at once",
        generator_bounce: "Bounce",
        generator_lift: "Lift",
        generator_force: "Force",
        generator_bounce_hint: "Every throw of 3 or more bounces",
        generator_objects: "Objects",
        generator_period: "Period up to",
        generator_max_throw: "Highest throw",
        generator_prime: "Prime only",
        generator_prime_hint: "No repeated state",
        generator_ground: "Ground state only",
        generator_ground_hint: "Starts from a cascade",
        generator_no0: "No empty hands (0)",
        generator_no2: "No holds (2)",
        generator_count: "{} patterns",
        generator_count_one: "1 pattern",
        generator_first: "The first {} patterns",
        generator_none: "No patterns",
        generator_timed_out: "Nothing found in time",
        generator_excited: "excited",
        generator_excited_hint: "Needs a transition in",

        search_placeholder: "Search patterns…",
        search_no_results: "No patterns match.",
        search_truncated: "Showing first {} of {} matches.",
        category: "Category",
        pattern: "Pattern",
        select_category: "Select category",
        select_pattern: "Select pattern",
        no_category: "Select a category",

        experimental: "Experimental",
        body_auto_hint: "Auto shows the full body for bounces and in Hall, Theatre and Park",
        shadows_auto_hint: "Auto shows shadows for bounces and in Hall, Theatre and Park when the floor is visible. Night has no shadows.",
        scene_auto_hint: "Auto shows the floor for bounces and in Hall, Theatre and Park",
        stage_hints: &[
            ("plain", "Black background (3D)"),
            ("studio", "Backdrop and spotlight (3D)"),
            ("night", "Glowing objects (3D)"),
            ("hall", "Sports hall with a basketball court (3D)"),
            ("theatre", "Wooden stage and curtain (3D)"),
            ("park", "Grass, trees and drifting clouds (3D)"),
        ],
        trails_air_hint: "Dotted flight path",
        trails_full_hint: "Through the hands too",
        object_color_throw_hint: "Colored by next throw",
        object_color_thrower_hint: "Colored by hand or juggler",
        randomize_interval_hint: "Time per pattern in Randomize",
        smooth_hint: "Blend into the next pattern",
        renderer: "Renderer",
        show_path: "Show pattern name",

        tagline: "A 3D juggling simulator with full vanilla, sync and multiplex siteswap support as well as passing and bounce pattern support. Full support for Prechac notation for passing as well as ladder and causal diagrams for any pattern.",
        details: "Details",
        project_page: "Official Project Page",
        web_version: "Web version",
        history: [
            "JuggleMaster is a 3D siteswap simulator based on two separate juggling engines.",
            "The first is the original JuggleMaster engine, which started out as a DOS program and was created by Ken Matsuoka in the mid-90s. It is one of the earliest publicly available juggling simulators. It had support for vanilla, sync and multiplex siteswap from the start.",
            "This was the basis for the first version of jmlib, which is the portable C++ library everything here is built on top of.",
            "The JuggleMaster engine is based on integer math and is optimized to run quickly on the computers of its time.",
            "Later on, in the mid-2000s came JuggleSaver, which was a 3D juggling screensaver for Windows. The JuggleSaver engine is 3D, and it supported balls, clubs and rings with styling that let you control spin and orientation of the objects. A Linux screensaver version of this was also published as Juggler3D. JuggleSaver could only support vanilla siteswaps.",
            "The Juggler3D source code was added to jmlib as an additional engine. The same 3D engine was then used to render JuggleMaster patterns in 3D with balls, clubs or rings.",
            "A separate JavaScript port was also created (jmlib-js), but it stayed JuggleMaster and 2D only.",
            "Except for a few improvements to the JavaScript version, the project has been mostly idle for 20 years.",
            "In 2025, I started tinkering with it again, and ended up enhancing and adding many features.",
            "It now runs fully in browser via WebAssembly, and there are new native ports for Apple platforms (macOS, iPhone, iPad as well as tvOS for Apple TV. Note that I do not have the resources to actually publish these on the App Store at this time). There is also a Terminal UI version (inspired by the original aajm, created by Gary Briggs).",
            "The JuggleSaver 3D engine is still the base: It has been ported to OpenGL ES to allow it to run via WebAssembly as well as on the Apple platforms. Other native ports can be built on this.",
            "The JuggleSaver engine is the most flexible one as it is fully 3D, so new features will mostly be built on top of this engine, but JuggleMaster support will stay. The pattern library is now one combined library with the engine switching dynamically.",
        ],
        enhancements_title: "Major enhancements",
        enhancements: [
            "The JuggleSaver engine now fully supports sync and multiplex siteswap",
            "Support for passing patterns (including Prechac notation)",
            "Support for bouncing patterns",
            "Support for behind the back throws",
            "Support for ladder and causal diagrams",
            "Streamlined pattern library with search",
            "New object variants",
            "Siteswap generator for solo and passing patterns",
        ],
        authors: "Authors",
        roles: [
            "jmlib, the OpenGL ES rewrite with shaders, the expanded juggling engine, the web and Apple versions, JMPalm and JMPocket",
            "Original JuggleMaster (DOS, 1995–1996) and JuggleMaster Java",
            "JuggleSaver and Juggler3D, the 3D engine",
            "JMDlx (wxWidgets), AAJM and additions to jmlib",
        ],
        contributors: "Contributors",
        contributors_note: "Code, ideas and help for jmlib, JMDlx and the earlier versions",
        patterns: "Patterns",
        jm_library: "JuggleMaster library, started by Ken Matsuoka, with patterns by",
        js_library: "JuggleSaver library, compiled by Isaac Orr (1999), with patterns by",
        passing_patterns: "Passing and synchronous JuggleSaver patterns (2026) by",
        passing_sources: "Passing patterns from, or based on,",
        passing_sources_note: "They are written in our notation, and where the jugglers move, their places and moves are taken from the books' diagrams.",
        copyright: "Copyright",
        copyright_apps: "Web and Apple versions",
        copyright_patterns: "Patterns compiled by Isaac Orr",
        license: "The JuggleMaster library (jmlib) is distributed under the Modified BSD License.",
        library_files: "Pattern library files",
        library_files_note: "The library in the classic file formats, and the original files it was made from",
        export_jm: "Export as JuggleMaster",
        export_js: "Export as JuggleSaver",
        original_jm: "Original JuggleMaster library",
        original_js: "Original JuggleSaver library",
        save_in: "Save in",
        decimal: ".",
        saved_to: "Saved to {}",
        file_not_saved: "{} not saved: {}",
    },

    err_needs_value: "{} needs a value",
    err_unknown_option: "unknown option {}",
    err_one_link: "only one link can be given",
    err_renderer: "--renderer {}: expected auto, image, halfblock, sextant, octant, retro, kitty, iterm2 or sixel",
    err_size: "--size {}: expected WxH, e.g. 800x600",
    err_frames: "--frames {}: expected a whole number",
    err_needs_terminal: "the display needs a terminal; use --snapshot FILE to write a frame",
    err_no_images: "this terminal shows no images (Kitty graphics, iTerm2 or Sixel); try --renderer halfblock",
    err_library: "the pattern library",
    err_no_engine: "no engine juggles this pattern",
    sheet: SheetStrings {
        info_title: "Pattern info",
        info_category: "Category",
        info_credits: "Credits",
        info_engine: "Engine",
        info_objects: "Objects",
        info_jugglers: "Jugglers",
        info_ratios: "Height / dwell ratio",
        info_site: "Site",
        info_shown_site: "On screen",
        info_juggled_site: "Juggled as",
        info_style: "Style",
        info_style_data: "Style data",

        title: "Pattern sheet",
        objects: "{} objects",
        objects_one: "1 object",
        jugglers: "{} jugglers",
        period: "period {}",
        start: "Start (L|R)",
        throws: "Throws",
        words: "Words",
        right_hand: "the right hand",
        left_hand: "the left hand",
        both_hands: "both hands",
        start_solo: "Start with {}",
        starts_one: "{} starts with {}",
        starts_many: "{} start with {}",
        and: "{} and {}",
        crossing: "crossing pass",
        straight: "straight pass",
        word_meanings: [
            "hand it straight across to your other hand",
            "a low throw back to the same hand, or a hold",
            "a fast, low pass",
            "a normal throw to yourself",
            "a pass with one spin",
            "a high throw to the same hand, with two spins",
            "a pass with two spins",
            "a throw to yourself with three spins",
            "a pass with three spins",
        ],

        copy_link: "Copy link",
        copied: "Copied!",
        scan_hint: "Scan to open on another device",
        save: "Save",
        qr_too_big: "The QR code needs a larger terminal; Save saves it as an image.",
        keys: "↑↓ scroll · Esc close",
        button_keys: "↑↓ scroll · Tab move · Enter use · Esc close",
    },
};

pub static NB: Strings = Strings {
    usage: "\
Bruk: jmtui [valg] [lenke]

  lenke              en jugglemaster.net-lenke eller spørrestrengen dens (pattern=531&mode=3d)

Valg:
  --renderer R       auto (standard), image, halfblock, sextant, octant, retro eller en bildeprotokoll: kitty,
                     iterm2, sixel
  --snapshot FIL     skriv ett bilde som en PNG-fil og avslutt
  --size BxH         bildets størrelse i piksler (standard 800x600)
  --frames N         bilder sjonglert før bildet tas, 60 i sekundet (standard 60)
  -h, --help         denne hjelpen
  -V, --version      versjonen
",
    usage_keys: "Taster:",
    usage_end: "
Innstillinger som hastighet og scene huskes i settings.json; hurtiglinjen, de nylige siteswapene og
mønstrene, generatorens valg og utseendet i app.json. Begge ligger i $XDG_CONFIG_HOME/jmtui
(~/.config/jmtui).
",
    image: "bilde",
    half_blocks: "halvblokker",
    sextants: "sekstanter",
    octants: "oktanter",
    retro: "retro (aajm)",
    retro_screen: "Skjerm",
    retro_screens: ["Terminal", "Grønn fosfor", "Ravgul fosfor"],
    retro_dither: "Dithering",
    retro_style: "Stil",
    retro_styles: ["Monokrom (aajm)", "Farger (libcaca)"],
    retro_status: "Site: {}    Stil: {}    Baller: {}",
    retro_paused: "Pauset",
    menu_button: "Meny",
    nothing_to_pick: "Tilfeldig har ingenting å velge",
    not_saved: "innstillingene ble ikke lagret",

    quick_category: "Kategori",
    quick_pattern: "Mønster",
    quick_speed: "Fart",
    quick_objects: "Objekter",
    quick_scene: "Scene",
    quick_view: "Visning",
    quick_look: "Utseende",
    quick_more: "Mer",
    quick_edit: "Rediger hurtiglinjen",
    quick_edit_hint: "Uavkryssede havner under Mer",
    quick_done: "Ferdig",
    quick_paused: "Satt på pause",
    quick_play: "Spill",
    help_hint: "Trykk ? for snarveier",
    look_hint: "Trykk g for å endre utseendet",
    camera_titles: ["Venstre", "Foran", "Høyre", "Høy", "Bak", "Ovenfra"],

    engine_fixed: "Kan ikke byttes for dette mønsteret",
    setting_labels: NB_SETTINGS,
    value_labels: NB_VALUES,

    notation_title: "Siteswap-notasjon",
    notation: &[
        ("", "Grunnregler"),
        ("531", "Hvert tall angir antall takter til landing."),
        ("0 · 2", "Tom hånd · Hold en gjenstand"),
        ("[33]", "Kast to gjenstander samtidig fra én hånd."),
        ("(4,4)", "Kast med begge hender samtidig."),
        ("(4x,4x)", "En x sender kastet til motsatt hånd."),
        ("", "Gjenstander og kast"),
        ("3b · 3c · 3r", "Ball · Kjegle · Ring"),
        ("5c*2", "En kjegle med to rotasjoner."),
        ("3r!", "Pannekakekast. Ta imot ringen flatt."),
        ("4B · 4BB", "Én sprett · To sprett"),
        ("", "Pasninger"),
        ("J2:966", "To sjonglører deler én siteswap."),
        ("J3:8", "Tre sjonglører deler én siteswap."),
        ("3p 3", "Kast til en annen, så til deg selv."),
        ("4.5p 3 3", "En pasning på 4½ takter, så to kast til deg selv."),
        ("<3p 3 3|3p 3 3>", "Tegnet | skiller kastene til sjonglørene."),
    ],
    help: "Snarveier og kontroller",
    help_patterns: "Mønstre",
    help_playback: "Avspilling",
    help_view: "Visning",
    help_panels: "Paneler",
    help_terminal: "Terminal",
    key_space: "Mellomrom",
    key_drag: "dra",
    key_scroll: "rull",
    key_right_drag: "høyre-dra",
    key_double_click: "dobbeltklikk",
    key_click_diagram: "klikk diagrammet",
    key_click_names: "klikk navnene",
    do_step_pattern: "Forrige eller neste mønster",
    do_speed: "Raskere eller saktere",
    do_turn: "Snu kameraet",
    do_zoom: "Zoom inn eller ut",
    do_pan: "Flytt kameraet",
    do_quick_bar: "Hurtiglinjen",
    do_menu_tabs: "Meny: neste eller forrige fane",
    do_menu_move: "Meny: flytt mellom kontrollene",
    do_menu_use: "Meny: bruk kontrollen",
    do_renderer: "Utseende: bilde, halvblokker, sekstanter, oktanter eller retro",
    do_choose: "Kategori, Mønster: velg fra listen",
    do_close: "Lukk",
    do_quit: "Avslutt",
    command_titles: NB_COMMANDS,
    menu: MenuStrings {
        tab_siteswap: "Siteswap",
        tab_pattern: "Mønster",
        tab_settings: "Innstillinger",
        tab_about: "Om",

        enter_siteswap: "Skriv inn siteswap",
        siteswap_placeholder: "f.eks., 3, 441, 534",
        badge_jm: "JM",
        badge_js: "JS",
        style: "Stil",
        style_as_written: "Som skrevet",
        recent: "Nylige",
        favorite: "Favoritt",
        unfavorite: "Fjern favoritt",
        remove: "Fjern",

        generator: "Generator",
        generator_kind: "Type",
        generator_async: "Vanlig",
        generator_sync: "Synkron",
        generator_passing: "Pasning",
        generator_multiplex: "Multipleks",
        generator_off: "Av",
        generator_multiplex_two: "2 samtidig",
        generator_bounce: "Sprett",
        generator_lift: "Løft",
        generator_force: "Kraft",
        generator_bounce_hint: "Alle kast på 3 eller mer spretter",
        generator_objects: "Objekter",
        generator_period: "Periode opptil",
        generator_max_throw: "Høyeste kast",
        generator_prime: "Bare primære",
        generator_prime_hint: "Ingen tilstand gjentas",
        generator_ground: "Bare grunntilstand",
        generator_ground_hint: "Starter fra en kaskade",
        generator_no0: "Ingen tomme hender (0)",
        generator_no2: "Ingen hold (2)",
        generator_count: "{} mønstre",
        generator_count_one: "1 mønster",
        generator_first: "De første {} mønstrene",
        generator_none: "Ingen mønstre",
        generator_timed_out: "Fant ingenting i tide",
        generator_excited: "eksitert",
        generator_excited_hint: "Trenger en overgang inn",

        search_placeholder: "Søk i mønstre…",
        search_no_results: "Ingen mønstre funnet.",
        search_truncated: "Viser de første {} av {} treffene.",
        category: "Kategori",
        pattern: "Mønster",
        select_category: "Velg kategori",
        select_pattern: "Velg mønster",
        no_category: "Velg en kategori",

        experimental: "Eksperimentelt",
        body_auto_hint: "Auto viser hele kroppen ved sprett og i Hall, Teater og Park",
        shadows_auto_hint: "Auto viser skygger ved sprett og i Hall, Teater og Park når gulvet er synlig. Natt har ingen skygger.",
        scene_auto_hint: "Auto viser gulvet ved sprett og i Hall, Teater og Park",
        stage_hints: &[
            ("plain", "Svart bakgrunn (3D)"),
            ("studio", "Bakteppe og spotlys (3D)"),
            ("night", "Selvlysende objekter (3D)"),
            ("hall", "Idrettshall med basketballbane (3D)"),
            ("theatre", "Tregulv og sceneteppe (3D)"),
            ("park", "Gress, trær og drivende skyer (3D)"),
        ],
        trails_air_hint: "Prikket flukt",
        trails_full_hint: "Også gjennom hendene",
        object_color_throw_hint: "Farget etter neste kast",
        object_color_thrower_hint: "Farget etter hånd eller sjonglør",
        randomize_interval_hint: "Tid per mønster i Tilfeldig",
        smooth_hint: "Glid over i neste mønster",
        renderer: "Gjengivelse",
        show_path: "Vis mønsternavn",

        tagline: "En 3D-sjongleringssimulator med full støtte for vanlige, synkrone og multipleks-siteswaps, samt pasnings- og sprettmønstre. Full støtte for Prechac-notasjon for pasning, og stige- og kausaldiagrammer for alle mønstre.",
        details: "Detaljer",
        project_page: "Offisiell prosjektside",
        web_version: "Nettversjon",
        history: [
            "JuggleMaster er en 3D-siteswap-simulator som bygger på to separate sjongleringsmotorer.",
            "Den første er den opprinnelige JuggleMaster-motoren, som startet som et DOS-program og ble laget av Ken Matsuoka på midten av 90-tallet. Den er en av de tidligste offentlig tilgjengelige sjongleringssimulatorene. Den støttet vanlige, synkrone og multipleks-siteswaps fra starten av.",
            "Dette var grunnlaget for den første versjonen av jmlib, det portable C++-biblioteket som alt her er bygget på.",
            "JuggleMaster-motoren bygger på heltallsmatematikk og er optimalisert for å kjøre raskt på datidens datamaskiner.",
            "Senere, på midten av 2000-tallet, kom JuggleSaver, en 3D-skjermsparer med sjonglering for Windows. JuggleSaver-motoren er 3D, og den støttet baller, kjegler og ringer med stiler som lot deg styre objektenes spinn og retning. En skjermsparerversjon for Linux ble også utgitt som Juggler3D. JuggleSaver støttet bare vanlige siteswaps.",
            "Kildekoden til Juggler3D ble lagt til i jmlib som en ekstra motor. Den samme 3D-motoren ble så brukt til å vise JuggleMaster-mønstre i 3D med baller, kjegler eller ringer.",
            "En egen JavaScript-port ble også laget (jmlib-js), men den forble kun JuggleMaster og 2D.",
            "Bortsett fra noen forbedringer av JavaScript-versjonen har prosjektet stort sett ligget i dvale i 20 år.",
            "I 2025 begynte jeg å fikle med det igjen, og endte opp med å forbedre det og legge til mange nye funksjoner.",
            "Det kjører nå fullt ut i nettleseren via WebAssembly, og det finnes nye native versjoner for Apple-plattformene (macOS, iPhone, iPad samt tvOS for Apple TV. Merk at jeg foreløpig ikke har ressurser til å faktisk publisere disse i App Store). Det finnes også en versjon for terminalen (inspirert av den opprinnelige aajm, laget av Gary Briggs).",
            "JuggleSaver-motoren for 3D er fortsatt grunnlaget: Den er portet til OpenGL ES slik at den kan kjøre via WebAssembly og på Apple-plattformene. Andre native versjoner kan bygges på dette.",
            "JuggleSaver-motoren er den mest fleksible siden den er helt i 3D, så nye funksjoner vil stort sett bygges på denne motoren, men støtten for JuggleMaster blir værende. Mønsterbiblioteket er nå ett samlet bibliotek der motoren byttes automatisk.",
        ],
        enhancements_title: "Viktigste forbedringer",
        enhancements: [
            "JuggleSaver-motoren støtter nå synkrone og multipleks-siteswaps fullt ut",
            "Støtte for pasningsmønstre (inkludert Prechac-notasjon)",
            "Støtte for sprettmønstre",
            "Støtte for kast bak ryggen",
            "Støtte for stige- og kausaldiagrammer",
            "Strømlinjeformet mønsterbibliotek med søk",
            "Nye objektvarianter",
            "Siteswap-generator for solo- og pasningsmønstre",
        ],
        authors: "Forfattere",
        roles: [
            "jmlib, omskrivingen til OpenGL ES med shadere, den utvidede sjongleringsmotoren, nett- og Apple-versjonene, JMPalm og JMPocket",
            "Den opprinnelige JuggleMaster (DOS, 1995–1996) og JuggleMaster Java",
            "JuggleSaver og Juggler3D, 3D-motoren",
            "JMDlx (wxWidgets), AAJM og tillegg til jmlib",
        ],
        contributors: "Bidragsytere",
        contributors_note: "Kode, ideer og hjelp til jmlib, JMDlx og de tidligere versjonene",
        patterns: "Mønstre",
        jm_library: "JuggleMaster-biblioteket, startet av Ken Matsuoka, med mønstre av",
        js_library: "JuggleSaver-biblioteket, satt sammen av Isaac Orr (1999), med mønstre av",
        passing_patterns: "Pasningsmønstre og synkrone JuggleSaver-mønstre (2026) av",
        passing_sources: "Pasningsmønstre fra, eller bygget på,",
        passing_sources_note: "De er skrevet i vår notasjon, og der sjonglørene flytter seg, er plassene og bevegelsene hentet fra bøkenes diagrammer.",
        copyright: "Opphavsrett",
        copyright_apps: "Nett- og Apple-versjonene",
        copyright_patterns: "Mønstre samlet av Isaac Orr",
        license: "JuggleMaster-biblioteket (jmlib) er distribuert under Modified BSD License.",
        library_files: "Mønsterbibliotekets filer",
        library_files_note: "Biblioteket i de klassiske filformatene, og originalfilene det er laget fra",
        export_jm: "Eksporter som JuggleMaster",
        export_js: "Eksporter som JuggleSaver",
        original_jm: "Originalt JuggleMaster-bibliotek",
        original_js: "Originalt JuggleSaver-bibliotek",
        save_in: "Lagre i",
        decimal: ",",
        saved_to: "Lagret i {}",
        file_not_saved: "{} ble ikke lagret: {}",
    },

    err_needs_value: "{} trenger en verdi",
    err_unknown_option: "ukjent valg {}",
    err_one_link: "bare én lenke kan gis",
    err_renderer: "--renderer {}: ventet auto, image, halfblock, sextant, octant, retro, kitty, iterm2 eller sixel",
    err_size: "--size {}: ventet BxH, f.eks. 800x600",
    err_frames: "--frames {}: ventet et heltall",
    err_needs_terminal: "visningen trenger en terminal; bruk --snapshot FIL for å skrive ett bilde",
    err_no_images: "denne terminalen viser ikke bilder (Kitty-grafikk, iTerm2 eller Sixel); prøv --renderer halfblock",
    err_library: "mønsterbiblioteket",
    err_no_engine: "ingen motor sjonglerer dette mønsteret",
    sheet: SheetStrings {
        info_title: "Mønsterinfo",
        info_category: "Kategori",
        info_credits: "Kreditering",
        info_engine: "Motor",
        info_objects: "Objekter",
        info_jugglers: "Sjonglører",
        info_ratios: "Høyde- / holdeforhold",
        info_site: "Site",
        info_shown_site: "På skjermen",
        info_juggled_site: "Sjonglert som",
        info_style: "Stil",
        info_style_data: "Stildata",

        title: "Mønsterark",
        objects: "{} objekter",
        objects_one: "1 objekt",
        jugglers: "{} sjonglører",
        period: "periode {}",
        start: "Start (V|H)",
        throws: "Kast",
        words: "Ord",
        right_hand: "høyre hånd",
        left_hand: "venstre hånd",
        both_hands: "begge hender",
        start_solo: "Start med {}",
        starts_one: "{} starter med {}",
        starts_many: "{} starter med {}",
        and: "{} og {}",
        crossing: "kryssende pasning",
        straight: "rett pasning",
        word_meanings: [
            "rett over til den andre hånden",
            "et lavt kast tilbake til samme hånd, eller et hold",
            "en rask, lav pasning",
            "et vanlig kast til deg selv",
            "en pasning med én rotasjon",
            "et høyt kast til samme hånd, med to rotasjoner",
            "en pasning med to rotasjoner",
            "et kast til deg selv med tre rotasjoner",
            "en pasning med tre rotasjoner",
        ],

        copy_link: "Kopier lenke",
        copied: "Kopiert!",
        scan_hint: "Skann for å åpne på en annen enhet",
        save: "Lagre",
        qr_too_big: "QR-koden trenger en større terminal; Lagre lagrer den som bilde.",
        keys: "↑↓ rull · Esc lukk",
        button_keys: "↑↓ rull · Tab flytt · Enter bruk · Esc lukk",
    },
};

/// The strings for a locale's environment: the first of `LC_ALL`, `LC_MESSAGES` and `LANG` that is set decides;
/// Norwegian (nb, no, nn) gets bokmål, anything else English.
pub fn for_locale(env: impl Fn(&str) -> Option<String>) -> &'static Strings {
    let locale = ["LC_ALL", "LC_MESSAGES", "LANG"]
        .into_iter()
        .filter_map(&env)
        .find(|v| !v.is_empty())
        .unwrap_or_default();
    let language = locale
        .split(['_', '.', '@', '-'])
        .next()
        .unwrap_or("")
        .to_ascii_lowercase();
    if matches!(language.as_str(), "nb" | "no" | "nn") {
        &NB
    } else {
        &EN
    }
}

/// The strings for the user's language.
pub fn strings() -> &'static Strings {
    static STRINGS: OnceLock<&'static Strings> = OnceLock::new();
    STRINGS.get_or_init(|| for_locale(|k| std::env::var(k).ok()))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn locale(vars: &[(&str, &str)]) -> &'static Strings {
        let vars: Vec<(String, String)> = vars.iter().map(|(k, v)| (k.to_string(), v.to_string())).collect();
        for_locale(move |k| vars.iter().find(|(n, _)| n == k).map(|(_, v)| v.clone()))
    }

    #[test]
    fn norwegian_locales_get_bokmal() {
        assert!(std::ptr::eq(locale(&[("LANG", "nb_NO.UTF-8")]), &NB));
        assert!(std::ptr::eq(locale(&[("LANG", "no_NO")]), &NB));
        assert!(std::ptr::eq(locale(&[("LANG", "nn_NO.UTF-8")]), &NB));
        assert!(std::ptr::eq(locale(&[("LANG", "en_US.UTF-8")]), &EN));
        assert!(std::ptr::eq(locale(&[]), &EN));
        assert!(std::ptr::eq(locale(&[("LANG", "C")]), &EN));
        assert!(
            std::ptr::eq(locale(&[("LC_ALL", "en_GB.UTF-8"), ("LANG", "nb_NO.UTF-8")]), &EN),
            "LC_ALL first"
        );
        assert!(
            std::ptr::eq(locale(&[("LC_MESSAGES", "nb_NO"), ("LANG", "en_US")]), &NB),
            "LC_MESSAGES before LANG"
        );
        assert!(
            std::ptr::eq(locale(&[("LC_ALL", ""), ("LANG", "nb_NO")]), &NB),
            "an empty one is skipped"
        );
    }

    #[test]
    fn both_languages_label_the_same_settings_and_values() {
        let keys = |s: &Strings| s.setting_labels.iter().map(|(k, _)| *k).collect::<Vec<_>>();
        assert_eq!(keys(&EN), keys(&NB));
        let values = |s: &Strings| s.value_labels.iter().map(|(k, v, _)| (*k, *v)).collect::<Vec<_>>();
        assert_eq!(values(&EN), values(&NB));
        let commands = |s: &Strings| s.command_titles.iter().map(|(k, _)| *k).collect::<Vec<_>>();
        assert_eq!(commands(&EN), commands(&NB));
    }

    #[test]
    fn templates_fill() {
        assert_eq!(Strings::fill("{} needs a value", &["--size"]), "--size needs a value");
        assert_eq!(Strings::fill("a {} b {}", &["1"]), "a 1 b ");
        assert_eq!(EN.value("floor", "auto"), Some("Auto"));
        assert_eq!(NB.value("stage", "park"), Some("Park"));
        assert_eq!(EN.value("stage", "moon"), None);
        assert_eq!(NB.value("camera", "glide"), Some("Gli"));
        assert_eq!(NB.value("follow", "all"), Some("Alle"));
        assert_eq!(EN.value("follow", "b"), Some("B"));
    }
}
