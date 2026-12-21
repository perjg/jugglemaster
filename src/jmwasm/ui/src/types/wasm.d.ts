// Emscripten Module interface for JuggleMaster WASM
interface EmscriptenModule {
  // Runtime methods
  ccall: (
    ident: string,
    returnType: string | null,
    argTypes: string[],
    args: unknown[]
  ) => unknown;

  cwrap: (
    ident: string,
    returnType: string | null,
    argTypes: string[]
  ) => (...args: unknown[]) => unknown;

  // Exported functions from jmwasm.cpp and src/jmlib/jm_capi.h
  _jm_init: (width: number, height: number) => number;
  // Raw exports marshal no strings: string-taking/returning functions operate
  // on wasm heap pointers (numbers). Use ccall for string arguments/returns.
  _jm_set_pattern: (namePtr: number, sitePtr: number) => number;
  _jm_set_style: (stylePtr: number) => void;
  _jm_set_speed: (speed: number) => void;
  _jm_get_speed: () => number;
  _jm_render: () => void;
  _jm_frame: () => void;
  _jm_draw: () => void;
  _jm_set_paused: (paused: number) => void;
  _jm_get_paused: () => number;
  _jm_step_frames: (frames: number) => void;
  _jm_play_to_next_throw: () => void;
  _jm_get_stepping: () => number;
  _jm_tap_diagram: (hit: number, time: number) => void;
  _jm_get_diagram_target: () => number;
  _jm_next_frame: () => void;
  _jm_get_pattern_name: () => number;
  _jm_get_style: () => number;
  _jm_resize: (width: number, height: number) => void;
  _jm_get_version: () => number;
  _jm_get_engine: () => number;
  _jm_set_engine: (engine: number) => number;
  _jm_can_switch_engine: () => number;
  _jm_get_pattern_engine: () => number;
  _jm_set_render_mode: (mode: number) => void;
  _jm_set_render_debug: (noSpec: number, solid: number) => void;
  _jm_trackball_start: (x: number, y: number) => void;
  _jm_trackball_move: (x: number, y: number) => void;
  _jm_trackball_wheel: (percent: number, horizontal: number) => void;
  _jm_toggle_autorotate: () => void;
  _jm_reset_camera: () => void;
  _jm_set_autorotate: (enabled: number) => void;
  _jm_get_autorotate: () => number;
  _jm_zoom: (delta: number) => void;
  _jm_reset_zoom: () => void;
  _jm_get_zoom: () => number;
  _jm_set_camera_preset: (preset: number) => void;
  _jm_set_camera_angle: (angle: number) => void;
  _jm_get_camera_moving: () => number;
  _jm_set_camera_motion: (motion: number) => void;
  _jm_get_camera_motion: () => number;
  _jm_set_follow: (follow: number) => void;
  _jm_get_follow: () => number;
  _jm_set_object_type: (type: number) => void;
  _jm_get_object_type: () => number;
  _jm_set_object_style: (kind: number, style: number) => void;
  _jm_get_object_style: (kind: number) => number;
  _jm_get_object_kinds: () => number;
  _jm_set_club_decoration: (decoration: number) => void;
  _jm_get_club_decoration: () => number;
  _jm_get_site: () => number;
  _jm_get_sitepos_start: () => number;
  _jm_get_sitepos_stop: () => number;
  _jm_orbit_camera: (deltaNormX: number, deltaNormY: number) => void;
  _jm_pan_camera: (deltaNormX: number, deltaNormY: number) => void;
  _jm_set_smooth_changes: (enabled: number) => void;
  _jm_get_smooth_changes: () => number;
  _jm_set_show_siteswap: (show: number) => void;
  _jm_get_show_siteswap: () => number;
  _jm_get_juggler_count: () => number;
  _jm_set_juggler_colors: (on: number) => void;
  _jm_get_juggler_colors: () => number;
  _jm_set_floor: (mode: number) => void;
  _jm_get_floor: () => number;
  _jm_set_shadows: (mode: number) => void;
  _jm_get_shadows: () => number;
  _jm_set_object_coloring: (mode: number) => void;
  _jm_get_object_coloring: () => number;
  _jm_set_stage: (stage: number) => void;
  _jm_get_stage: () => number;
  _jm_set_trails: (mode: number) => void;
  _jm_get_trails: () => number;
  _jm_set_night_tuning: (which: number, value: number) => void;
  _jm_get_night_tuning: (which: number) => number;
  _jm_set_hands: (on: number) => void;
  _jm_get_hands: () => number;
  _jm_set_legs: (mode: number) => void;
  _jm_get_legs: () => number;
  _jm_get_juggler_color: (juggler: number) => number;
  _jm_get_is_feed: () => number;
  _jm_set_feed_width: (width: number) => void;
  _jm_get_feed_width: () => number;
  _jm_get_feed_width_count: () => number;
  _jm_get_feed_width_metres: (width: number) => number;
  _jm_get_site_rows: () => number;
  _jm_get_row_sitepos_start: (row: number) => number;
  _jm_get_row_sitepos_stop: (row: number) => number;
  _jm_get_part_start: () => number;
  _jm_get_part_stop: () => number;
  _jm_get_part_throw_start: (juggler: number) => number;
  _jm_get_part_throw_stop: (juggler: number) => number;
  _jm_is_valid_pattern: (pattPtr: number) => number;
  _jm_is_valid_jm_pattern: (pattPtr: number) => number;
  _jm_is_valid_js_pattern: (pattPtr: number) => number;
  _jm_get_diagram_time: () => number;

  // Module lifecycle callbacks
  locateFile?: (file: string) => string;
  onRuntimeInitialized?: () => void;
  onAbort?: (reason: unknown) => void;
  preRun?: (() => void)[];
  postRun?: (() => void)[];
}

declare const Module: EmscriptenModule;
