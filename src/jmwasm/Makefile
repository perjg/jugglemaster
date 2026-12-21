EMCC = em++
EMFLAGS = -std=c++11 -O2 -Wall -fsigned-char \
    -s USE_WEBGL2=1 \
    -s FULL_ES3=1 \
    -s ALLOW_MEMORY_GROWTH=1 \
    -s EXPORTED_FUNCTIONS='["_main","_jm_init","_jm_set_pattern","_jm_set_pattern_ex","_jm_set_style","_jm_define_style","_jm_set_engine","_jm_can_switch_engine","_jm_get_pattern_engine","_jm_set_speed","_jm_get_speed","_jm_render","_jm_set_paused","_jm_step_frames","_jm_play_to_next_throw","_jm_get_stepping","_jm_tap_diagram","_jm_get_diagram_target","_jm_next_frame","_jm_set_fixed_framerate","_jm_resize","_jm_get_version","_jm_get_engine","_jm_set_render_mode","_jm_set_render_debug","_jm_trackball_start","_jm_trackball_move","_jm_trackball_wheel","_jm_toggle_autorotate","_jm_reset_camera","_jm_set_autorotate","_jm_get_autorotate","_jm_zoom","_jm_reset_zoom","_jm_get_zoom","_jm_set_camera_preset","_jm_set_camera_angle","_jm_get_camera_moving","_jm_set_camera_motion","_jm_get_camera_motion","_jm_set_follow","_jm_get_follow","_jm_set_object_type","_jm_get_object_type","_jm_set_pattern_object_style","_jm_set_object_style","_jm_get_object_style","_jm_get_object_kinds","_jm_set_club_decoration","_jm_get_club_decoration","_jm_get_site","_jm_get_sitepos_start","_jm_get_sitepos_stop","_jm_set_show_siteswap","_jm_get_show_siteswap","_jm_is_valid_pattern","_jm_is_valid_jm_pattern","_jm_is_valid_js_pattern","_jm_orbit_camera","_jm_pan_camera","_jm_set_smooth_changes","_jm_get_smooth_changes","_jm_frame","_jm_draw","_jm_get_paused","_jm_get_pattern_name","_jm_get_style","_jm_get_juggler_count","_jm_set_juggler_colors","_jm_get_juggler_colors","_jm_set_floor","_jm_get_floor","_jm_set_shadows","_jm_get_shadows","_jm_set_object_coloring","_jm_get_object_coloring","_jm_set_stage","_jm_get_stage","_jm_set_trails","_jm_get_trails","_jm_set_night_tuning","_jm_get_night_tuning","_jm_set_hands","_jm_get_hands","_jm_set_legs","_jm_get_legs","_jm_get_juggler_color","_jm_get_site_rows","_jm_get_row_site","_jm_get_row_sitepos_start","_jm_get_row_sitepos_stop","_jm_get_part_start","_jm_get_part_stop","_jm_get_part_throw_start","_jm_get_part_throw_stop","_jm_shown_site","_jm_shown_site_pos","_jm_get_is_feed","_jm_set_feed_width","_jm_get_feed_width","_jm_get_feed_width_count","_jm_get_feed_width_metres","_jm_get_object_count","_jm_get_pattern_juggler_count","_jm_get_diagram","_jm_get_diagram_time","_jm_get_diagram_objects","_jm_get_pattern_sheet","_jm_get_pattern_key","_jm_generate","_jm_check_passing","_jm_passing_set_throw","_jm_passing_insert_beat","_jm_passing_remove_beat","_jm_passing_add_juggler","_jm_passing_remove_juggler","_jm_passing_value_to","_jm_passing_editor","_jm_passing_fixes","_jm_passing_make_pass_type"]' \
    -s EXPORTED_RUNTIME_METHODS='["ccall","cwrap"]' \
    -s MODULARIZE=0 \
    --shell-file index.html

JMLIB_PATH = ../jmlib
INCLUDES = -I$(JMLIB_PATH)

JMLIB_SOURCES = \
    $(JMLIB_PATH)/jmlib.cpp \
    $(JMLIB_PATH)/jmlib_wrapper.cpp \
    $(JMLIB_PATH)/jm_capi.cpp \
    $(JMLIB_PATH)/diagram.cpp \
    $(JMLIB_PATH)/generator.cpp \
    $(JMLIB_PATH)/passing_check.cpp \
    $(JMLIB_PATH)/passing_grid.cpp \
    $(JMLIB_PATH)/render_jm_flat.cpp \
    $(JMLIB_PATH)/util.cpp \
    $(JMLIB_PATH)/validator.cpp \
    $(JMLIB_PATH)/prefs.cpp \
    $(JMLIB_PATH)/jugglesaver/engine.cpp \
    $(JMLIB_PATH)/jugglesaver/shader_manager.cpp \
    $(JMLIB_PATH)/jugglesaver/jmlib_jsaver.cpp \
    $(JMLIB_PATH)/jugglesaver/js_validator.cpp \
    $(JMLIB_PATH)/jugglesaver/js_passing.cpp \
    $(JMLIB_PATH)/jugglesaver/routine.cpp \
    $(JMLIB_PATH)/jugglesaver/formation.cpp \
    $(JMLIB_PATH)/jugglesaver/render_shader.cpp \
    $(JMLIB_PATH)/jugglesaver/render_common.cpp \
    $(JMLIB_PATH)/jugglesaver/gltrackball.cpp \
    $(JMLIB_PATH)/jugglesaver/trackball.cpp

SOURCES = jmwasm.cpp $(JMLIB_SOURCES)

# Headers are inputs too (shaders.h, matrix_stack.h, ...) — without these a
# header edit yields a stale .wasm
HEADERS = $(wildcard $(JMLIB_PATH)/*.h $(JMLIB_PATH)/jugglesaver/*.h $(JMLIB_PATH)/core/include/*.h)

DEFINES = -DUSE_OPENGL_ES -DUSE_SHADER_RENDERING -D__EMSCRIPTEN__ -DJUGGLESAVER_SUPPORT

# The apps' shared logic (../jmlib/core, jm_core.h): no GL, so a module of its own that the UI loads before it
# renders, and that node loads for the ui/scripts checks
CORE_PATH = $(JMLIB_PATH)/core
CORE_SOURCES = $(wildcard $(CORE_PATH)/*.cpp)
CORE_HEADERS = $(wildcard $(CORE_PATH)/*.h $(CORE_PATH)/include/*.h)
CORE_EXPORTS = "_malloc","_free","_jm_core_version","_jm_state_from_query","_jm_state_to_query","_jm_state_remembered","_jm_state_merge_remembered","_jm_state_schema","_jm_library_new","_jm_library_add_file","_jm_library_free","_jm_library_files","_jm_library_json","_jm_library_errors","_jm_library_find","_jm_library_find_current","_jm_library_current_category","_jm_library_patterns_in","_jm_library_category_groups","_jm_library_adjacent_pattern","_jm_library_adjacent_category","_jm_library_search","_jm_library_export_jm","_jm_library_export_js","_jm_library_style_rows","_jm_style_block","_jm_pattern_derive","_jm_pattern_title","_jm_shuffler_new","_jm_shuffler_free","_jm_shuffler_candidates","_jm_shuffler_next","_jm_shuffler_settings","_jm_generator_options","_jm_generator_schema","_jm_generator_args","_jm_commands","_jm_layout_diagram","_jm_layout_strip_height","_jm_layout_timeline","_jm_layout_value_color"
CORE_FLAGS = -std=c++17 -O2 -Wall -fsigned-char \
    -s MODULARIZE=1 -s EXPORT_NAME=createJMCore -s ENVIRONMENT=web,node \
    -s ALLOW_MEMORY_GROWTH=1 -s FILESYSTEM=0 \
    -s EXPORTED_FUNCTIONS='[$(CORE_EXPORTS)]' \
    -s EXPORTED_RUNTIME_METHODS='["UTF8ToString","stringToUTF8","lengthBytesUTF8"]'

all: jmwasm.js jmcore.js copy-to-public

jmcore.js: $(CORE_SOURCES) $(CORE_HEADERS) Makefile
	$(EMCC) $(CORE_FLAGS) $(CORE_SOURCES) -o jmcore.js

jmwasm.js: $(SOURCES) $(HEADERS) index.html Makefile
	$(EMCC) $(EMFLAGS) $(INCLUDES) $(DEFINES) $(SOURCES) -o jmwasm.html

# Copy WASM files and pattern files to ui/public for Vite build
copy-to-public: jmwasm.js jmcore.js
	@echo "Copying WASM files to ui/public/..."
	@mkdir -p ui/public
	@cp jmwasm.js ui/public/
	@cp jmwasm.wasm ui/public/ 2>/dev/null || true
	@cp jmcore.js jmcore.wasm ui/public/
	@echo "Copying pattern files to ui/public/..."
	@mkdir -p ui/public/library
	@cp ../../data/library/*.json ui/public/library/
	@cp ../../data/patterns.jm ui/public/
	@cp ../../data/moresites.txt ui/public/
	@echo "Files copied successfully"

clean:
	rm -f jmwasm.js jmwasm.wasm jmwasm.html jmwasm.data jmcore.js jmcore.wasm
	rm -f ui/public/jmwasm.js ui/public/jmwasm.wasm ui/public/jmcore.js ui/public/jmcore.wasm
	rm -rf ui/public/patterns.jm ui/public/moresites.txt ui/public/library

serve:
	@echo "Starting web server on http://localhost:8000"
	@echo "Open http://localhost:8000/jmwasm.html in your browser"
	python3 -m http.server 8000

.PHONY: all clean serve copy-to-public
