//! Renders frames offscreen. jmlib allows one engine per process, so every check shares one test.

use jmtui::diagram::{self, Coloring, Look, Mode, Side};
use jmtui::generator::Generator;
use jmtui::library::Catalog;
use jmtui::player::{state_of_link, Player, Refused};
use jmtui::retro::{self, JUGGLER, OBJECT};
use jmtui::sheet::{self, Item};
use jmtui::strings::EN;
use jmtui::{core, ffi, CameraPreset, Engine, EngineType, Frame};

/// The share of pixels that differ from the top-left one (the background).
fn drawn_share(frame: &Frame) -> f64 {
    let pixels = frame.rgba.as_chunks::<4>().0;
    let background = &pixels[0][..3];
    let drawn = pixels.iter().filter(|p| &p[..3] != background).count();
    drawn as f64 / pixels.len() as f64
}

fn load(player: &mut Player, engine: &Engine, link: &str) -> bool {
    player.load(engine, state_of_link(link)).is_ok()
}

fn text<'a>(player: &'a Player, key: &str) -> &'a str {
    player.state.get(key).and_then(|v| v.as_str()).unwrap_or("")
}

#[test]
fn frames_show_the_juggler() {
    let mut engine = Engine::new(320, 240).expect("an offscreen GL engine");
    assert!(Engine::new(16, 16).is_err(), "a second engine");
    engine.set_fixed_frame_rate(60.0);
    let library = Catalog::leak_embedded().expect("the library");
    let mut player = Player::new(&engine, Some(library));

    assert!(load(
        &mut player,
        &engine,
        "https://jugglemaster.net/?pattern=531&mode=2d"
    ));
    assert_eq!(engine.pattern_name(), "531");
    engine.step(30);
    let frame = engine.read().expect("a frame");
    assert_eq!((frame.width, frame.height, frame.rgba.len()), (320, 240, 320 * 240 * 4));
    let share = drawn_share(&frame);
    // Apple's software renderer draws thinner lines than a GPU
    assert!(share > 0.002 && share < 0.9, "2D: {share} of the pixels drawn");

    engine.resize(200, 150).expect("resize");
    assert!(load(&mut player, &engine, "pattern=<3p|3p>&mode=3d"));
    engine.step(30);
    let frame = engine.read().expect("a frame");
    assert_eq!((frame.width, frame.height), (200, 150));
    let share = drawn_share(&frame);
    assert!(share > 0.005 && share < 0.9, "3D: {share} of the pixels drawn");

    let before = frame.rgba.clone();
    engine.step(7);
    assert_ne!(engine.read().unwrap().rgba, before, "frames move on");

    assert!(!load(&mut player, &engine, "pattern=(4,4"));
    assert!(!load(&mut player, &engine, "pattern=&mode=3d"));

    assert!(load(&mut player, &engine, "pattern=531&engine=js"));
    assert_eq!(engine.engine_type(), EngineType::JuggleSaver);
    assert!(load(&mut player, &engine, "pattern=531&engine=jm"));
    assert_eq!(engine.engine_type(), EngineType::JuggleMaster);

    engine.resize(64, 48).expect("resize");
    let fresh = engine.read().expect("a frame before drawing");
    assert!(
        fresh.rgba.as_chunks::<4>().0.iter().all(|p| p == &[0, 0, 0, 255]),
        "a new target is black"
    );
    assert!(engine.resize(1 << 20, 48).is_err(), "too wide");
    assert_eq!(engine.size(), (64, 48));
    assert!(engine.read().is_ok(), "the target survives a failed resize");

    retro_draws_its_own_way(&mut player, &mut engine);
    library_patterns_play(&mut player, &engine);
    stepping_stops_at_throws(&mut player, &engine);
}

/// Next throw plays on, paused, to the pattern's next throw and stops just after it; next frame moves on one frame.
fn stepping_stops_at_throws(player: &mut Player, engine: &Engine) {
    assert!(load(player, engine, "pattern=4.5p%203%203"));
    engine.set_paused(false);
    engine.step(10);
    engine.play_to_next_throw();
    assert!(engine.is_paused() && engine.is_stepping());
    let mut frames = 0;
    while engine.is_stepping() && frames < 600 {
        engine.frame();
        frames += 1;
    }
    assert!(
        !engine.is_stepping() && engine.is_paused(),
        "stopped after {frames} frames"
    );
    let at = engine.diagram_time();
    engine.frame();
    assert_eq!(engine.diagram_time(), at, "it stays paused");
    engine.next_frame();
    let frame = engine.diagram_time() - at;
    assert!(frame > 0.0 && engine.is_paused(), "a frame on: {frame}");
    // 4.5p throws every half beat: it stopped within a frame after one
    let past = at - (at * 2.0).floor() / 2.0;
    assert!(past <= frame + 1e-4, "{past} beats past a throw at {at}");
    engine.set_paused(false);
}

/// The frame in retro's greys, and how many pixels have each.
fn greys(frame: &Frame) -> [usize; 3] {
    let mut counts = [0; 3];
    for p in frame.rgba.as_chunks::<4>().0 {
        match retro::grey([p[0], p[1], p[2]]) {
            0 => counts[0] += 1,
            JUGGLER => counts[1] += 1,
            OBJECT => counts[2] += 1,
            other => panic!("grey {other}"),
        }
    }
    counts
}

/// Retro draws the flat view, a dim juggler and bright objects on black whatever the link's look, for both engines
/// and passing; the link stays as it was, and its look comes back after.
fn retro_draws_its_own_way(player: &mut Player, engine: &mut Engine) {
    let looks = || unsafe { (ffi::jm_get_trails(), ffi::jm_get_object_coloring()) };
    engine.resize(160, 96).expect("resize");
    assert!(load(
        player,
        engine,
        "pattern=531&mode=3d&trails=full&ocolor=throw&stage=park"
    ));
    let query = player.query();
    engine.set_multisample(false).expect("single samples");
    player.set_retro(engine, true, true);
    assert_eq!(looks(), (0, 1), "colour retro: no trails, the link's object colours");
    player.set_retro(engine, true, false);
    assert_eq!(looks(), (0, 0), "no trails, each object its own colour");
    for link in [
        "pattern=531&mode=3d&trails=full&ocolor=throw&stage=park",
        "pattern=531&engine=js&mode=3d&trails=full&ocolor=throw&stage=park",
        "pattern=<3p|3p><3|3>&mode=3d&trails=air",
    ] {
        assert!(load(player, engine, link), "{link}");
        assert_eq!(looks(), (0, 0), "{link}");
        engine.step(20);
        let [ground, juggler, objects] = greys(&engine.read().unwrap());
        assert!(
            juggler > 0 && objects > 0,
            "{link}: {juggler} juggler, {objects} object pixels"
        );
        assert!(ground > 10 * (juggler + objects), "{link}: mostly black");
        let frame = engine.read().unwrap();
        let dim_white = frame
            .rgba
            .as_chunks::<4>()
            .0
            .iter()
            .filter(|p| retro::grey([p[0], p[1], p[2]]) == JUGGLER && p[0].min(p[1]).min(p[2]) < retro::WHITE);
        assert_eq!(dim_white.count(), 0, "{link}: the juggler is white, whole pixels");
    }
    assert!(load(
        player,
        engine,
        "pattern=531&mode=3d&trails=full&ocolor=throw&stage=park"
    ));
    assert_eq!(player.query(), query, "the link stays as it was");
    player.change(engine, "trails", "air".into()).unwrap();
    assert_eq!(looks(), (0, 0), "a setting changed in retro waits");
    assert_eq!(text(player, "trails"), "air");

    player.set_retro(engine, false, false);
    engine.set_multisample(true).expect("multisampled");
    assert_eq!(looks(), (1, 1), "the link's look again");
    engine.step(1);
    let frame = engine.read().unwrap();
    assert_ne!(&frame.rgba[..3], &[0, 0, 0], "the park's 3D stage again");
}

/// Links, the library's patterns, steps, typed siteswaps and Randomize, as the player plays them.
fn library_patterns_play(player: &mut Player, engine: &Engine) {
    let library = player.library().unwrap();

    // A library style is defined before the link's pattern asks for it.
    let apples = library.pattern("eating-apples").expect("Eating Apples");
    assert!(player.play_pattern(engine, apples, None).is_some());
    assert_eq!(engine.style(), "Eating Apples");
    let link = player.query();
    assert!(link.contains("lib=1") && link.contains("cat=toys"), "{link}");
    assert!(load(player, engine, "pattern=3"));
    assert!(load(player, engine, &link), "{link}");
    assert_eq!(engine.style(), "Eating Apples");
    assert_eq!(player.current_pattern().map(|p| p.id.as_str()), Some("eating-apples"));

    // A pattern only JuggleMaster plays stays there whatever the link asks for.
    assert!(load(player, engine, &format!("{link}&engine=js")));
    assert_eq!(engine.engine_type(), EngineType::JuggleMaster);

    // Stepping keeps to the category and wraps.
    let arches = library.pattern("arches").expect("Arches");
    assert!(player.play_pattern(engine, arches, Some("tricks-3")).is_some());
    assert_eq!(text(player, "categoryId"), "tricks-3");
    assert!(player.step_pattern(engine, 1));
    assert_ne!(text(player, "name"), "Arches");
    assert!(player.step_pattern(engine, -1));
    assert_eq!(text(player, "name"), "Arches");
    let in_category = library.patterns_in("tricks-3");
    assert!(player.play_pattern(engine, in_category[0], Some("tricks-3")).is_some());
    assert!(player.step_pattern(engine, -1));
    assert_eq!(text(player, "name"), in_category.last().unwrap().name, "wraps");

    // The engine stays as chosen while stepping.
    assert!(player.play_pattern(engine, arches, Some("tricks-3")).is_some());
    player.set_engine(engine, EngineType::JuggleSaver);
    assert_eq!(engine.engine_type(), EngineType::JuggleSaver);
    assert!(player.step_pattern(engine, 1));
    assert_eq!(
        engine.engine_type(),
        EngineType::JuggleSaver,
        "{}",
        text(player, "name")
    );

    // A typed siteswap is not from the library, so it does not step; categories do.
    assert!(player.play_siteswap(engine, " 97531 ", None).is_some());
    assert_eq!(text(player, "pattern"), "97531");
    assert!(player.current_pattern().is_none());
    assert!(!player.step_pattern(engine, 1));
    assert!(player.play_siteswap(engine, "(4,4", None).is_none());
    assert_eq!(text(player, "pattern"), "97531", "an invalid siteswap changes nothing");
    assert!(player.step_category(engine, 1));
    assert!(player.current_pattern().is_some());

    // Objects and the stage come from the link.
    assert!(load(player, engine, "pattern=3&object=club&stage=park"));
    assert_eq!(engine.object_type(), 2);
    assert_eq!(text(player, "object"), "club");

    // Randomize plays library patterns.
    let mut seed = 1u32;
    for _ in 0..12 {
        assert!(player.randomize(engine, || {
            seed = seed.wrapping_mul(1_103_515_245).wrapping_add(12_345);
            seed
        }));
        assert!(player.current_pattern().is_some(), "{}", player.query());
        let again = player.query();
        assert!(load(player, engine, &again), "{again}");
    }

    // The share link holds the speed.
    player.set_speed(engine, 4.5);
    assert!(player.share_link(engine).starts_with("https://jugglemaster.net/?"));
    assert!(player.query().contains("speed=4.5"), "{}", player.query());

    links_hold_what_is_juggled(player, engine);
}

/// A copied link opens what is juggled: its engine, its view and its objects.
fn links_hold_what_is_juggled(player: &mut Player, engine: &Engine) {
    let reload = |player: &mut Player| {
        let link = player.share_query(engine);
        assert!(load(player, engine, &link), "{link}");
        link
    };

    // A pattern no engine juggles: the default pattern with the link's other settings, not its ratios.
    player
        .load_or_default(engine, state_of_link("pattern=54&hr=0.4&stage=park"))
        .expect("the default pattern");
    let defaults = jmtui::core::state_from_query("");
    assert_eq!(text(player, "pattern"), defaults["pattern"].as_str().unwrap());
    assert_eq!(text(player, "stage"), "park");
    assert!(player.state.get("hr").is_none_or(|hr| Some(hr) == defaults.get("hr")));

    assert!(load(player, engine, "pattern=531&style=JuggleSaver"));
    assert_eq!(engine.engine_type(), EngineType::JuggleSaver);
    let link = reload(player);
    assert_eq!(engine.engine_type(), EngineType::JuggleSaver, "{link}");

    let siteswaps = player
        .library()
        .unwrap()
        .pattern("531")
        .map(|p| p.categories[0].clone());
    assert!(load(player, engine, "pattern=531&smooth=1&engine=jm"));
    assert_eq!(engine.engine_type(), EngineType::JuggleMaster);
    if let Some(category) = siteswaps {
        let current = player.library().unwrap().pattern("531").unwrap();
        assert!(player.play_pattern(engine, current, Some(&category)).is_some());
        player.set_engine(engine, EngineType::JuggleMaster);
    }
    let engine_before = engine.engine_type();
    let link = reload(player);
    assert_eq!(engine.engine_type(), engine_before, "{link}");

    // Randomize's 2D views go into the link, not into the settings remembered.
    assert!(load(player, engine, "pattern=3"));
    let mut seed = 7u32;
    let mut two_d = false;
    for _ in 0..200 {
        assert!(player.randomize(engine, || {
            seed = seed.wrapping_mul(1_103_515_245).wrapping_add(12_345);
            seed >> 8
        }));
        let link = player.share_query(engine);
        assert!(!player.query().contains("mode=2d"));
        if link.contains("mode=2d") {
            two_d = true;
            break;
        }
    }
    assert!(two_d, "2D picks");

    // A link no engine juggles changes nothing.
    assert!(load(player, engine, "pattern=3&object=club"));
    assert!(!load(player, engine, "pattern=(4,4&object=ring"));
    assert_eq!(engine.object_type(), 2);

    settings_change_what_is_juggled(player, engine);
}

/// The camera's motion goes round the motions, auto-rotate switches it between Still and Rotate, and a preset or
/// turning the camera stops it; whom the camera follows goes through the pattern's jugglers.
fn camera_motions_and_follows(player: &mut Player, engine: &Engine) {
    let shown = |player: &Player, key: &str| text(player, key).to_owned();

    player.change(engine, "camera", "glide".into()).unwrap();
    assert_eq!(engine.camera_motion(), ffi::JM_MOTION_GLIDE);
    assert!(engine.on_tour());
    let remembered = core::state_remembered(&player.query());
    assert_eq!(
        remembered.get("camera").map(String::as_str),
        Some("glide"),
        "remembered"
    );
    // a camera change eases in from the camera drawn last
    engine.frame();
    player.set_camera_preset(engine, CameraPreset::Front);
    assert_eq!(
        (engine.camera_motion(), shown(player, "camera")),
        (ffi::JM_MOTION_STILL, "still".into())
    );
    assert!(engine.is_camera_moving(), "the preset eases in");

    for motion in ["rotate", "glide", "sweep", "zoom", "random", "still", "rotate"] {
        player.cycle_camera_motion(engine);
        assert_eq!(shown(player, "camera"), motion);
    }
    player.orbit(engine, 0.1, 0.0);
    assert_eq!(shown(player, "camera"), "still", "turning the camera stops it");
    player.toggle_rotate(engine);
    assert_eq!(
        (engine.camera_motion(), shown(player, "camera")),
        (ffi::JM_MOTION_ROTATE, "rotate".into())
    );
    player.toggle_rotate(engine);
    assert_eq!(shown(player, "camera"), "still");
    player.change(engine, "camera", "sweep".into()).unwrap();
    player.toggle_rotate(engine);
    assert_eq!(shown(player, "camera"), "still", "auto-rotate stops a tour");

    player.cycle_follow(engine);
    assert_eq!(shown(player, "follow"), "off", "nobody to follow in a solo");
    assert!(load(player, engine, "pattern=<3p|3p>&mode=3d&follow=b"));
    assert_eq!(engine.follow(), ffi::JM_FOLLOW_JUGGLER + 1);
    assert!(player.share_query(engine).contains("follow=b"));
    assert!(
        !core::state_remembered(&player.query()).contains_key("follow"),
        "not remembered"
    );
    for follow in ["off", "all", "a", "b", "off"] {
        player.cycle_follow(engine);
        assert_eq!(shown(player, "follow"), follow);
    }
    assert_eq!(engine.follow(), ffi::JM_FOLLOW_OFF);
    assert!(load(player, engine, "pattern=3"));
}

/// The menu's settings, as the player applies them to the engine and the link.
fn settings_change_what_is_juggled(player: &mut Player, engine: &Engine) {
    let set = |player: &mut Player, key: &str, value: serde_json::Value| player.change(engine, key, value);
    let shown = |player: &Player, key: &str| text(player, key).to_owned();

    assert!(load(player, engine, "pattern=3"));
    assert_eq!(shown(player, "stage"), "plain");
    set(player, "stage", "studio".into()).unwrap();
    assert_eq!(unsafe { ffi::jm_get_stage() }, 1);
    assert!(player.query().contains("stage=studio"), "{}", player.query());

    set(player, "floor", "on".into()).unwrap();
    assert_eq!(unsafe { ffi::jm_get_floor() }, 1);
    set(player, "speed", 3.75.into()).unwrap();
    assert!((engine.speed() - 3.75).abs() < 1e-4);
    set(player, "smooth", true.into()).unwrap();
    assert_eq!(unsafe { ffi::jm_get_smooth_changes() }, 1);
    set(player, "smooth", false.into()).unwrap();

    // A JuggleMaster site has no objects of its own: none shows as balls.
    assert_eq!(player.shown_object(engine), "ball");
    set(player, "object", "club".into()).unwrap();
    assert_eq!(engine.object_type(), 2);
    set(player, "ballStyle", "beanbag".into()).unwrap();
    assert!(player.query().contains("balls=beanbag"), "{}", player.query());

    set(player, "engine", "js".into()).unwrap();
    assert_eq!(engine.engine_type(), EngineType::JuggleSaver);
    set(player, "engine", "jm".into()).unwrap();
    assert_eq!(engine.engine_type(), EngineType::JuggleMaster);
    set(player, "fixedEngine", "js".into()).unwrap();
    assert_eq!(engine.engine_type(), EngineType::JuggleSaver, "forced to JuggleSaver");
    assert!(player.query().contains("fixengine=js"), "{}", player.query());
    set(player, "fixedEngine", "".into()).unwrap();

    // A pattern that plays in JuggleMaster only stays there.
    let apples = player.library().unwrap().pattern("eating-apples").unwrap();
    assert!(player.play_pattern(engine, apples, None).is_some());
    assert!(!player.can_switch_engine(engine));
    assert_eq!(set(player, "engine", "js".into()), Err(Refused::EngineFixed));
    set(player, "fixedEngine", "js".into()).unwrap();
    assert_eq!(engine.engine_type(), EngineType::JuggleMaster);
    assert!(player.query().contains("fixengine=js"), "the choice is kept");
    set(player, "fixedEngine", "".into()).unwrap();
    // Its own style stays offered after another is picked.
    assert_eq!(player.style_choices()[0], "Eating Apples");
    player.set_style(engine, "Normal");
    assert_eq!(player.style_choices()[0], "Eating Apples");
    assert_eq!(player.selected_style(), "Normal");
    assert!(load(player, engine, "pattern=3"));
    assert_eq!(player.style_choices().len(), 6);

    // A site with no variant for the objects stays when they change.
    assert!(load(player, engine, "pattern=531&engine=js"));
    let site = player.state["pattern"].clone();
    set(player, "object", "club".into()).unwrap();
    assert_eq!(player.state["pattern"], site);
    assert!(load(player, engine, "pattern=3"));

    set(player, "mode", "2d".into()).unwrap();
    assert!(player.query().contains("mode=2d"));
    set(player, "mode", "3d".into()).unwrap();

    set(player, "camera", "rotate".into()).unwrap();
    assert_eq!(engine.camera_motion(), ffi::JM_MOTION_ROTATE);
    player.orbit(engine, 0.1, 0.0);
    assert_eq!(
        engine.camera_motion(),
        ffi::JM_MOTION_STILL,
        "turning the camera stops auto-rotation"
    );
    assert_eq!(text(player, "camera"), "still");
    player.set_camera_preset(engine, CameraPreset::High);
    camera_motions_and_follows(player, engine);

    menu_plays_patterns(player, engine);
    sheets_read_what_is_juggled(player, engine);

    // The diagram strip draws the engine's diagram, animated.
    set(player, "diagram", "ladder".into()).unwrap();
    assert_eq!(shown(player, "diagram"), "ladder");
    let (json, now) = (engine.diagram(), engine.diagram_time());
    assert!(diagram::thickness(Mode::Ladder, &json, Side::Bottom) >= 3);
    let (w, h) = diagram::layout_size(60, 6, Side::Bottom);
    let layout = core::layout_diagram("ladder", &json, None, f64::from(now), w, h).expect("a layout");
    let look = Look {
        coloring: Coloring::Plain,
        side: Side::Bottom,
        jugglers: engine.juggler_count(),
        juggler_colors: Vec::new(),
        pause_at: None,
        still: false,
    };
    let grid = diagram::draw(Mode::Ladder, &layout, 60, 6, &look);
    let text: String = (0..6).map(|r| grid.line(r)).collect();
    assert!(
        text.contains('─') && text.chars().any(|c| ('\u{2801}'..='\u{28FF}').contains(&c)),
        "{text}"
    );
    engine.step(20);
    let later = engine.diagram_time();
    let moved = core::layout_diagram("ladder", &json, None, f64::from(later), w, h).unwrap();
    assert_ne!(
        diagram::draw(Mode::Ladder, &moved, 60, 6, &look),
        grid,
        "the strip moves with time"
    );
    set(player, "diagram", serde_json::Value::Null).unwrap();
    assert_eq!(player.state.get("diagram"), Some(&serde_json::Value::Null), "off again");
}

/// The menu's ways of playing: typed and generated siteswaps, recent patterns with their objects, and the
/// generator's list.
fn menu_plays_patterns(player: &mut Player, engine: &Engine) {
    // An older link's JuggleSaver style, changed, still opens in JuggleSaver.
    assert!(load(player, engine, "pattern=531&style=JuggleSaver"));
    player.set_style(engine, "Reverse");
    assert!(
        player.share_query(engine).contains("engine=js"),
        "{}",
        player.share_query(engine)
    );

    assert!(load(player, engine, "pattern=3"));
    assert_eq!(player.play_siteswap(engine, " 531 ", None).as_deref(), Some("Normal"));
    assert_eq!(text(player, "pattern"), "531");
    assert_eq!(player.play_siteswap(engine, "(4,4", None), None, "no engine juggles it");
    assert_eq!(
        player.play_siteswap(engine, "441", Some("Reverse")).as_deref(),
        Some("Reverse")
    );

    let mut generator = Generator::new(None);
    let listed = generator.result(engine).clone();
    assert!(!listed.patterns.is_empty());
    assert!(generator.listed().is_some());
    let site = listed.patterns[1].site.clone();
    assert!(player.play_generated(engine, &site));
    assert!(player.playing_generated);
    assert!(player.play_siteswap(engine, "3", None).is_some());
    assert!(!player.playing_generated, "a typed siteswap is not generated");
    generator.set("objects", 4.into());
    assert!(generator.listed().is_none(), "listed again for new choices");

    let library = player.library().unwrap();
    let mills = library.pattern("mills-mess-box").expect("Mills Mess Box");
    let mut item = player.play_pattern(engine, mills, None).expect("plays");
    assert_eq!(item.name, mills.name);
    assert!(player.is_current(&item));
    assert_eq!(
        player.category_label(&item),
        library.category(&mills.categories[0]).unwrap().label
    );
    item.object = Some("ring".into());
    assert!(load(player, engine, "pattern=3"));
    assert!(!player.is_current(&item));
    let pushed = player.play_recent_pattern(engine, &item).expect("plays again");
    assert_eq!(text(player, "name"), mills.name);
    assert!(player.state["fromLibrary"].as_bool().unwrap());
    assert_eq!(
        engine.object_type(),
        ffi::JM_OBJECT_RING,
        "with the favourite's objects"
    );
    assert_eq!(pushed.category_id, mills.categories[0]);
    assert!(load(player, engine, "pattern=3"));
}

/// The pattern info and the pattern sheet read the engine and the library as the Mac's do.
fn sheets_read_what_is_juggled(player: &mut Player, engine: &Engine) {
    let library = player.library().unwrap();
    let label = |items: &[Item], label: &str| items.iter().find(|i| i.label == label).map(|i| i.text.clone());

    // A solo library pattern, which opens in JuggleSaver: category and credits, no ratios of its own.
    let pattern = library.pattern("441").expect("441");
    player.play_pattern(engine, pattern, None).expect("plays");
    let info = sheet::read_info(engine, player, &EN);
    let t = &EN.sheet;
    assert_eq!(info.name, "441");
    let labels: Vec<&str> = info.items.iter().map(|i| i.label).collect();
    assert_eq!(
        labels,
        [
            t.info_category,
            t.info_credits,
            t.info_engine,
            t.info_objects,
            t.info_jugglers,
            t.info_site,
            t.info_style
        ]
    );
    assert_eq!(label(&info.items, t.info_credits).as_deref(), Some("Isaac Orr"));
    assert_eq!(label(&info.items, t.info_engine).as_deref(), Some("JuggleSaver"));
    assert_eq!(label(&info.items, t.info_objects).as_deref(), Some("3"));
    assert!(info.items.iter().find(|i| i.label == t.info_site).unwrap().code);
    // In JuggleMaster: its version's ratios and the Normal style's rows.
    player.set_engine(engine, EngineType::JuggleMaster);
    let info = sheet::read_info(engine, player, &EN);
    assert_eq!(label(&info.items, t.info_engine).as_deref(), Some("JuggleMaster"));
    assert_eq!(label(&info.items, t.info_ratios).as_deref(), Some("0.13 / 0.5"));
    let style = label(&info.items, t.info_style_data).expect("style data");
    assert!(style.starts_with('{'), "{style}");

    let share = sheet::read_share(engine, player).expect("a sheet");
    assert_eq!(
        (share.sheet.jugglers, share.sheet.objects, share.sheet.period),
        (1, 3, 3)
    );
    assert_eq!(share.url, player.share_link(engine));
    let text = sheet::sheet_text(&share, t);
    assert!(text.starts_with("441\n3 objects · period 3\n"), "{text}");
    assert!(
        text.contains("Start (L|R)") && text.trim_end().ends_with(&share.url),
        "{text}"
    );
    assert!(
        text.chars().any(|c| ('\u{2801}'..='\u{28FF}').contains(&c)),
        "the diagram: {text}"
    );
    let png = share.qr.as_ref().expect("a QR code").png().unwrap();
    assert!(png.starts_with(b"\x89PNG"));

    // A passing pattern in JuggleSaver: jugglers, no ratios without its own, no style data, the words.
    let dropback = library.pattern("dropback-line").expect("Dropback line");
    player.play_pattern(engine, dropback, None).expect("plays");
    let info = sheet::read_info(engine, player, &EN);
    assert_eq!(label(&info.items, t.info_engine).as_deref(), Some("JuggleSaver"));
    assert_eq!(label(&info.items, t.info_jugglers).as_deref(), Some("3"));
    assert_eq!(label(&info.items, t.info_ratios), None);
    assert_eq!(label(&info.items, t.info_style_data), None);
    assert!(label(&info.items, t.info_shown_site).is_some(), "{:?}", info.items);
    let share = sheet::read_share(engine, player).expect("a sheet");
    assert_eq!(share.sheet.jugglers, 3);
    let text = sheet::sheet_text(&share, t);
    assert!(
        text.contains("Words") && text.contains("A, B and C start with"),
        "{text}"
    );

    // A typed siteswap: no category or credits.
    assert!(load(player, engine, "pattern=531"));
    let info = sheet::read_info(engine, player, &EN);
    assert_eq!(info.name, "531");
    assert_eq!(info.items[0].label, t.info_engine);
    assert!(load(player, engine, "pattern=3"));
}
