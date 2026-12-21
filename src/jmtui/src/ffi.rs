//! Raw bindings: jm_capi.h (the engine), jm_core.h (the shared core) and the GL context shim (csrc/glctx.c).
//!
//! Engine functions must run on the thread that owns the GL context, with it current (see `engine`).
//! Strings returned are borrowed from the library; copy them before the next call.

#![allow(dead_code)]

use std::ffi::{c_char, c_double, c_float, c_int, c_uint};

pub const JM_RENDER_NONE: c_int = 0;
pub const JM_RENDER_2D: c_int = 1;
pub const JM_RENDER_3D: c_int = 2;

pub const JM_ENGINE_JUGGLEMASTER: c_int = 0;
pub const JM_ENGINE_JUGGLESAVER: c_int = 1;

pub const JM_OBJECT_DEFAULT: c_int = 0;
pub const JM_OBJECT_BALL: c_int = 1;
pub const JM_OBJECT_CLUB: c_int = 2;
pub const JM_OBJECT_RING: c_int = 3;
pub const JM_OBJECT_FISH: c_int = 6;

pub const JM_CAMERA_FRONT: c_int = 0;
pub const JM_CAMERA_LEFT: c_int = 1;
pub const JM_CAMERA_BACK: c_int = 2;
pub const JM_CAMERA_RIGHT: c_int = 3;
pub const JM_CAMERA_HIGH: c_int = 4;
pub const JM_CAMERA_TOP: c_int = 5;

pub const JM_MOTION_STILL: c_int = 0;
pub const JM_MOTION_ROTATE: c_int = 1;
pub const JM_MOTION_GLIDE: c_int = 2;
pub const JM_MOTION_SWEEP: c_int = 3;
pub const JM_MOTION_ZOOM: c_int = 4;
pub const JM_MOTION_RANDOM: c_int = 5;

pub const JM_FOLLOW_OFF: c_int = 0;
pub const JM_FOLLOW_ALL: c_int = 1;
pub const JM_FOLLOW_JUGGLER: c_int = 2;

pub const JM_STYLE_RANDOM: c_int = 0;
pub const JM_DECORATION_RANDOM: c_int = 7;

extern "C" {
    // jm_capi.h
    pub fn jm_capi_init(width: c_int, height: c_int) -> c_int;
    pub fn jm_resize(width: c_int, height: c_int);

    pub fn jm_frame();
    pub fn jm_draw();
    pub fn jm_render();
    pub fn jm_set_paused(paused: c_int);
    pub fn jm_get_paused() -> c_int;
    pub fn jm_step_frames(n: c_int);
    pub fn jm_play_to_next_throw();
    pub fn jm_get_stepping() -> c_int;
    pub fn jm_next_frame();
    pub fn jm_set_fixed_framerate(fps: c_float);

    pub fn jm_set_pattern(name: *const c_char, site: *const c_char) -> c_int;
    pub fn jm_set_pattern_ex(name: *const c_char, site: *const c_char, height: c_float, dwell: c_float) -> c_int;
    pub fn jm_set_style(style: *const c_char);
    pub fn jm_define_style(name: *const c_char, data: *const i8, rows: c_int);
    pub fn jm_get_pattern_name() -> *const c_char;
    pub fn jm_get_style() -> *const c_char;
    pub fn jm_get_engine() -> c_int;
    pub fn jm_set_engine(engine: c_int) -> c_int;
    pub fn jm_can_switch_engine() -> c_int;
    pub fn jm_get_pattern_engine() -> c_int;
    pub fn jm_set_speed(speed: c_float);
    pub fn jm_get_speed() -> c_float;

    pub fn jm_is_valid_pattern(patt: *const c_char) -> c_int;
    pub fn jm_is_valid_jm_pattern(patt: *const c_char) -> c_int;
    pub fn jm_is_valid_js_pattern(patt: *const c_char) -> c_int;
    pub fn jm_get_object_count(patt: *const c_char) -> c_int;
    pub fn jm_get_pattern_juggler_count(patt: *const c_char) -> c_int;

    pub fn jm_get_site() -> *const c_char;
    pub fn jm_get_sitepos_start() -> c_int;
    pub fn jm_get_sitepos_stop() -> c_int;
    pub fn jm_set_show_siteswap(show: c_int);
    pub fn jm_get_show_siteswap() -> c_int;

    pub fn jm_get_juggler_count() -> c_int;
    pub fn jm_get_is_feed() -> c_int;
    pub fn jm_set_feed_width(width: c_int);
    pub fn jm_get_feed_width() -> c_int;
    pub fn jm_get_feed_width_count() -> c_int;
    pub fn jm_get_feed_width_metres(width: c_int) -> c_float;
    pub fn jm_set_hands(on: c_int);
    pub fn jm_set_juggler_colors(on: c_int);
    pub fn jm_get_juggler_colors() -> c_int;
    pub fn jm_set_floor(mode: c_int);
    pub fn jm_get_floor() -> c_int;
    pub fn jm_set_shadows(mode: c_int);
    pub fn jm_get_shadows() -> c_int;
    pub fn jm_set_legs(mode: c_int);
    pub fn jm_get_legs() -> c_int;
    pub fn jm_set_stage(stage: c_int);
    pub fn jm_get_stage() -> c_int;
    pub fn jm_set_trails(mode: c_int);
    pub fn jm_get_trails() -> c_int;
    pub fn jm_set_object_coloring(mode: c_int);
    pub fn jm_get_object_coloring() -> c_int;
    pub fn jm_get_juggler_color(juggler: c_int) -> c_int;

    pub fn jm_get_site_rows() -> c_int;
    pub fn jm_get_row_site(row: c_int) -> *const c_char;
    pub fn jm_get_row_sitepos_start(row: c_int) -> c_int;
    pub fn jm_get_row_sitepos_stop(row: c_int) -> c_int;

    pub fn jm_get_part_start() -> c_int;
    pub fn jm_get_part_stop() -> c_int;
    pub fn jm_get_part_throw_start(juggler: c_int) -> c_int;
    pub fn jm_get_part_throw_stop(juggler: c_int) -> c_int;

    pub fn jm_shown_site(site: *const c_char) -> *const c_char;
    pub fn jm_shown_site_pos(site: *const c_char, pos: c_int) -> c_int;

    pub fn jm_get_diagram() -> *const c_char;
    pub fn jm_get_diagram_time() -> c_float;
    pub fn jm_get_diagram_objects() -> *const c_char;
    pub fn jm_get_pattern_sheet() -> *const c_char;

    pub fn jm_get_pattern_key(patt: *const c_char) -> *const c_char;

    pub fn jm_generate(
        kind: c_int,
        objects: c_int,
        max_period: c_int,
        max_throw: c_int,
        multiplex: c_int,
        bounce: c_int,
        flags: c_int,
        limit: c_int,
    ) -> *const c_char;

    pub fn jm_check_passing(site: *const c_char) -> *const c_char;

    pub fn jm_passing_set_throw(
        site: *const c_char,
        juggler: c_int,
        beat: c_int,
        value: c_int,
        to: c_int,
        cross: c_int,
    ) -> *const c_char;
    pub fn jm_passing_insert_beat(site: *const c_char, beat: c_int) -> *const c_char;
    pub fn jm_passing_remove_beat(site: *const c_char, beat: c_int) -> *const c_char;
    pub fn jm_passing_add_juggler(site: *const c_char) -> *const c_char;
    pub fn jm_passing_remove_juggler(site: *const c_char, juggler: c_int) -> *const c_char;
    pub fn jm_passing_value_to(site: *const c_char, juggler: c_int, value: c_int, to: c_int) -> c_int;
    pub fn jm_passing_editor(site: *const c_char) -> *const c_char;
    pub fn jm_passing_fixes(site: *const c_char, max: c_int, budget_ms: c_double) -> *const c_char;
    pub fn jm_passing_make_pass_type(
        site: *const c_char,
        juggler: c_int,
        beat: c_int,
        diagonal: c_int,
    ) -> *const c_char;

    pub fn jm_set_render_mode(mode: c_int);
    pub fn jm_set_object_type(kind: c_int);
    pub fn jm_get_object_type() -> c_int;
    pub fn jm_set_object_style(kind: c_int, style: c_int);
    pub fn jm_get_object_style(kind: c_int) -> c_int;
    pub fn jm_set_pattern_object_style(style: *const c_char);
    pub fn jm_get_object_kinds() -> c_int;
    pub fn jm_set_club_decoration(decoration: c_int);
    pub fn jm_get_club_decoration() -> c_int;
    pub fn jm_set_render_debug(no_spec: c_int, solid: c_int);
    pub fn jm_set_night_tuning(which: c_int, value: c_float);
    pub fn jm_get_night_tuning(which: c_int) -> c_float;

    pub fn jm_set_smooth_changes(enabled: c_int);
    pub fn jm_get_smooth_changes() -> c_int;

    pub fn jm_trackball_start(x: c_int, y: c_int);
    pub fn jm_trackball_move(x: c_int, y: c_int);
    pub fn jm_trackball_wheel(percent: c_int, horizontal: c_int);
    pub fn jm_orbit_camera(delta_norm_x: c_float, delta_norm_y: c_float);
    pub fn jm_pan_camera(delta_norm_x: c_float, delta_norm_y: c_float);
    pub fn jm_toggle_autorotate();
    pub fn jm_set_autorotate(enabled: c_int);
    pub fn jm_get_autorotate() -> c_int;
    pub fn jm_reset_camera();
    pub fn jm_set_camera_angle(angle: c_float);
    pub fn jm_set_camera_preset(preset: c_int);
    pub fn jm_zoom(delta: c_float);
    pub fn jm_reset_zoom();
    pub fn jm_get_zoom() -> c_float;
    pub fn jm_get_camera_moving() -> c_int;
    pub fn jm_set_camera_motion(motion: c_int);
    pub fn jm_get_camera_motion() -> c_int;
    pub fn jm_set_follow(follow: c_int);
    pub fn jm_get_follow() -> c_int;
}

/// Opaque `jm_library`.
#[repr(C)]
pub struct JmLibrary {
    _private: [u8; 0],
}

/// Opaque `jm_shuffler`.
#[repr(C)]
pub struct JmShuffler {
    _private: [u8; 0],
}

extern "C" {
    // jm_core.h
    pub fn jm_core_version() -> c_int;

    pub fn jm_state_from_query(query: *const c_char) -> *const c_char;
    pub fn jm_state_to_query(state: *const c_char) -> *const c_char;
    pub fn jm_state_remembered(query: *const c_char) -> *const c_char;
    pub fn jm_state_merge_remembered(query: *const c_char, remembered: *const c_char) -> *const c_char;
    pub fn jm_state_schema() -> *const c_char;

    pub fn jm_library_new(index: *const c_char) -> *mut JmLibrary;
    pub fn jm_library_add_file(lib: *mut JmLibrary, file: *const c_char) -> c_int;
    pub fn jm_library_free(lib: *mut JmLibrary);
    pub fn jm_library_files(lib: *mut JmLibrary) -> *const c_char;
    pub fn jm_library_json(lib: *mut JmLibrary) -> *const c_char;
    pub fn jm_library_errors(lib: *mut JmLibrary) -> *const c_char;
    pub fn jm_library_find(
        lib: *mut JmLibrary,
        site: *const c_char,
        name: *const c_char,
        category_id: *const c_char,
        style: *const c_char,
    ) -> *const c_char;
    pub fn jm_library_find_current(lib: *mut JmLibrary, current: *const c_char) -> *const c_char;
    pub fn jm_library_current_category(
        lib: *mut JmLibrary,
        pattern_id: *const c_char,
        current: *const c_char,
    ) -> *const c_char;
    pub fn jm_library_patterns_in(lib: *mut JmLibrary, category_id: *const c_char) -> *const c_char;
    pub fn jm_library_category_groups(lib: *mut JmLibrary) -> *const c_char;
    pub fn jm_library_adjacent_pattern(lib: *mut JmLibrary, current: *const c_char, step: c_int) -> *const c_char;
    pub fn jm_library_adjacent_category(lib: *mut JmLibrary, current: *const c_char, step: c_int) -> *const c_char;
    pub fn jm_library_search(
        lib: *mut JmLibrary,
        text: *const c_char,
        key: *const c_char,
        keys: *const c_char,
    ) -> *const c_char;
    pub fn jm_library_export_jm(lib: *mut JmLibrary) -> *const c_char;
    pub fn jm_library_export_js(lib: *mut JmLibrary) -> *const c_char;
    pub fn jm_library_style_rows(lib: *mut JmLibrary, name: *const c_char) -> *const c_char;
    pub fn jm_style_block(name: *const c_char, rows: *const c_char) -> *const c_char;

    pub fn jm_pattern_derive(pattern: *const c_char) -> *const c_char;
    pub fn jm_pattern_title(name: *const c_char, site: *const c_char) -> *const c_char;

    pub fn jm_shuffler_new(lib: *mut JmLibrary) -> *mut JmShuffler;
    pub fn jm_shuffler_free(shuffler: *mut JmShuffler);
    pub fn jm_shuffler_candidates(shuffler: *mut JmShuffler) -> c_int;
    pub fn jm_shuffler_next(shuffler: *mut JmShuffler, seed: c_uint) -> *const c_char;
    pub fn jm_shuffler_settings() -> *const c_char;

    pub fn jm_generator_options(options: *const c_char) -> *const c_char;
    pub fn jm_generator_schema() -> *const c_char;
    pub fn jm_generator_args(options: *const c_char) -> *const c_char;

    pub fn jm_commands() -> *const c_char;

    pub fn jm_layout_diagram(
        mode: *const c_char,
        diagram: *const c_char,
        objects: *const c_char,
        now: c_double,
        width: c_double,
        height: c_double,
    ) -> *const c_char;
    pub fn jm_layout_strip_height(mode: *const c_char, diagram: *const c_char) -> c_double;
    pub fn jm_layout_timeline(period: c_double, width: c_double) -> *const c_char;
    pub fn jm_layout_value_color(beats: c_double) -> c_int;
}

/// Opaque `jmtui_gl` from csrc/glctx.c.
#[repr(C)]
pub struct JmtuiGl {
    _private: [u8; 0],
}

extern "C" {
    pub fn jmtui_gl_create(err: *mut c_char, err_len: usize) -> *mut JmtuiGl;
    pub fn jmtui_gl_destroy(gl: *mut JmtuiGl);
    pub fn jmtui_gl_make_current(gl: *mut JmtuiGl) -> c_int;
    pub fn jmtui_gl_bind(gl: *mut JmtuiGl);
    pub fn jmtui_gl_set_size(gl: *mut JmtuiGl, width: c_int, height: c_int, err: *mut c_char, err_len: usize) -> c_int;
    pub fn jmtui_gl_read(gl: *mut JmtuiGl, rgba: *mut u8, len: usize) -> c_int;
    pub fn jmtui_gl_set_multisample(gl: *mut JmtuiGl, on: c_int, err: *mut c_char, err_len: usize) -> c_int;
}
