# JuggleSaver engine tests (no GL). `make check` compares against golden.txt and runs the passing tests;
# `make record` rewrites golden.txt and is only for intentional engine changes.
JMLIB    = ../../src/jmlib
CXX     ?= clang++
CXXFLAGS = -std=c++17 -O2 -fsigned-char -DGL_SILENCE_DEPRECATION -I$(JMLIB) -I$(JMLIB)/jugglesaver
SOURCES  = $(JMLIB)/jugglesaver/engine.cpp $(JMLIB)/jugglesaver/js_passing.cpp $(JMLIB)/jugglesaver/js_validator.cpp $(JMLIB)/jugglesaver/routine.cpp $(JMLIB)/jugglesaver/formation.cpp $(JMLIB)/validator.cpp $(JMLIB)/core/json.cpp
# The apps' shared logic (jm_core.h): no GL, no engine
CORE_SOURCES = $(wildcard $(JMLIB)/core/*.cpp)
CORE_HEADERS = $(wildcard $(JMLIB)/core/*.h $(JMLIB)/core/include/*.h)
BUILD    = build

.PHONY: check record clean collisions
LIBRARY  = ../../data/library

check: $(BUILD)/core_test $(BUILD)/state_test $(BUILD)/core_library_test $(BUILD)/core_commands_test $(BUILD)/core_shuffle_test $(BUILD)/core_layout_test $(BUILD)/engine_golden $(BUILD)/passing_test $(BUILD)/diagram_test $(BUILD)/library_test $(BUILD)/multiplex_test $(BUILD)/style_test $(BUILD)/bounce_test $(BUILD)/routine_test $(BUILD)/generator_test $(BUILD)/passing_check_test $(BUILD)/passing_grid_test $(BUILD)/flight_path_test $(BUILD)/behind_test
	$(BUILD)/core_test
	$(BUILD)/state_test
	$(BUILD)/core_library_test $(LIBRARY)
	$(BUILD)/core_commands_test
	$(BUILD)/core_shuffle_test
	$(BUILD)/core_layout_test
	$(BUILD)/engine_golden check $(LIBRARY) golden.txt
	$(BUILD)/passing_test $(LIBRARY)
	$(BUILD)/diagram_test $(LIBRARY)
	$(BUILD)/library_test $(LIBRARY)
	$(BUILD)/multiplex_test $(LIBRARY)
	$(BUILD)/style_test $(LIBRARY)
	$(BUILD)/bounce_test $(LIBRARY)
	$(BUILD)/routine_test $(LIBRARY)
	$(BUILD)/generator_test
	$(BUILD)/passing_check_test $(LIBRARY)
	$(BUILD)/passing_grid_test
	$(BUILD)/flight_path_test
	$(BUILD)/behind_test $(LIBRARY)

$(BUILD)/core_test: core_test.cpp $(CORE_SOURCES) $(CORE_HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Wall -Wextra core_test.cpp $(CORE_SOURCES) -o $@

$(BUILD)/state_test: state_test.cpp $(CORE_SOURCES) $(CORE_HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Wall -Wextra state_test.cpp $(CORE_SOURCES) -o $@

$(BUILD)/core_library_test: core_library_test.cpp library_json.h $(CORE_SOURCES) $(CORE_HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Wall -Wextra core_library_test.cpp $(CORE_SOURCES) -o $@

$(BUILD)/core_commands_test: core_commands_test.cpp $(CORE_SOURCES) $(CORE_HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Wall -Wextra core_commands_test.cpp $(CORE_SOURCES) -o $@

$(BUILD)/core_shuffle_test: core_shuffle_test.cpp $(CORE_SOURCES) $(CORE_HEADERS) $(JMLIB)/generator.h
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Wall -Wextra core_shuffle_test.cpp $(CORE_SOURCES) -o $@

$(BUILD)/core_layout_test: core_layout_test.cpp $(CORE_SOURCES) $(CORE_HEADERS)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -Wall -Wextra core_layout_test.cpp $(CORE_SOURCES) -o $@

record: $(BUILD)/engine_golden
	$(BUILD)/engine_golden record $(LIBRARY) golden.txt

$(BUILD)/engine_golden: engine_golden.cpp library_json.h $(CORE_HEADERS) $(SOURCES) $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w engine_golden.cpp $(SOURCES) -o $@

# A report of what goes into what in the library's JuggleSaver patterns (not part of check):
# `make collisions`, or with ARGS (e.g. ARGS=-i, ARGS="--pattern 3-ball-cascade"); `ARGS=--help` lists them
collisions: $(BUILD)/collision_check
	$(BUILD)/collision_check $(LIBRARY) $(ARGS)

$(BUILD)/collision_check: collision_check.cpp juggler_shape.h library_json.h $(CORE_HEADERS) $(SOURCES) $(JMLIB)/jugglesaver/render_common.cpp $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w collision_check.cpp $(SOURCES) $(JMLIB)/jugglesaver/render_common.cpp -o $@

$(BUILD)/behind_test: behind_test.cpp juggler_shape.h library_json.h $(CORE_HEADERS) $(SOURCES) $(JMLIB)/jugglesaver/render_common.cpp $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w behind_test.cpp $(SOURCES) $(JMLIB)/jugglesaver/render_common.cpp -o $@

$(BUILD)/bounce_test: bounce_test.cpp library_json.h $(CORE_HEADERS) $(SOURCES) $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w bounce_test.cpp $(SOURCES) -o $@

$(BUILD)/routine_test: routine_test.cpp library_json.h $(CORE_HEADERS) $(SOURCES) $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w routine_test.cpp $(SOURCES) -o $@

$(BUILD)/passing_test: passing_test.cpp library_json.h $(CORE_HEADERS) $(SOURCES) $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w passing_test.cpp $(SOURCES) -o $@

# JuggleMaster without the JuggleSaver wrapper (no GL); the diagram builder with JuggleSaver support
JM_SOURCES = $(JMLIB)/jmlib.cpp $(JMLIB)/util.cpp $(JMLIB)/prefs.cpp $(JMLIB)/patterns.cpp $(JMLIB)/randompatt.cpp
$(BUILD)/diagram_test: diagram_test.cpp library_json.h $(CORE_HEADERS) $(JMLIB)/diagram.cpp $(JMLIB)/diagram.h $(JM_SOURCES) $(SOURCES) $(wildcard $(JMLIB)/*.h $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w -DJUGGLESAVER_SUPPORT -c $(JMLIB)/diagram.cpp -o $(BUILD)/diagram.o
	$(CXX) $(CXXFLAGS) -w diagram_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@

$(BUILD)/flight_path_test: flight_path_test.cpp $(BUILD)/diagram_test
	$(CXX) $(CXXFLAGS) -w flight_path_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@

$(BUILD)/multiplex_test: multiplex_test.cpp library_json.h $(CORE_HEADERS) $(BUILD)/diagram_test
	$(CXX) $(CXXFLAGS) -w multiplex_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@

clean:
	rm -rf $(BUILD)

# The apps' C API (jm_capi), linked natively for tools; it is never initialised, so no GL context is made
CAPI_SOURCES = $(JMLIB)/jmlib.cpp $(JMLIB)/jmlib_wrapper.cpp $(JMLIB)/jm_capi.cpp $(JMLIB)/diagram.cpp $(JMLIB)/generator.cpp $(JMLIB)/passing_check.cpp $(JMLIB)/passing_grid.cpp \
    $(JMLIB)/render_jm_flat.cpp $(JMLIB)/util.cpp $(JMLIB)/validator.cpp $(JMLIB)/prefs.cpp \
    $(JMLIB)/jugglesaver/engine.cpp $(JMLIB)/jugglesaver/shader_manager.cpp $(JMLIB)/jugglesaver/jmlib_jsaver.cpp \
    $(JMLIB)/jugglesaver/js_validator.cpp $(JMLIB)/jugglesaver/js_passing.cpp $(JMLIB)/jugglesaver/routine.cpp $(JMLIB)/jugglesaver/formation.cpp $(JMLIB)/jugglesaver/render_shader.cpp \
    $(JMLIB)/jugglesaver/render_common.cpp $(JMLIB)/jugglesaver/gltrackball.cpp $(JMLIB)/jugglesaver/trackball.cpp
CAPI_OBJECTS = $(patsubst $(JMLIB)/%.cpp,$(BUILD)/capi/%.o,$(CAPI_SOURCES))
CAPI_FLAGS = -DJUGGLESAVER_SUPPORT -DUSE_SHADER_RENDERING
GL_LIBS = $(if $(filter Darwin,$(shell uname)),-framework OpenGL,-lGL)

$(BUILD)/capi/%.o: $(JMLIB)/%.cpp $(wildcard $(JMLIB)/*.h $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(CAPI_FLAGS) -w -c $< -o $@

$(BUILD)/library_test: library_test.cpp library_json.h $(CORE_HEADERS) $(CAPI_OBJECTS)
	$(CXX) $(CXXFLAGS) -w library_test.cpp $(CAPI_OBJECTS) $(JMLIB)/core/json.cpp $(GL_LIBS) -o $@

$(BUILD)/generator_test: generator_test.cpp $(CAPI_OBJECTS)
	$(CXX) $(CXXFLAGS) -w generator_test.cpp $(CAPI_OBJECTS) $(GL_LIBS) -o $@

$(BUILD)/passing_check_test: passing_check_test.cpp library_json.h $(CORE_HEADERS) $(CAPI_OBJECTS)
	$(CXX) $(CXXFLAGS) -w passing_check_test.cpp $(CAPI_OBJECTS) $(JMLIB)/core/json.cpp $(GL_LIBS) -o $@

$(BUILD)/passing_grid_test: passing_grid_test.cpp $(CAPI_OBJECTS)
	$(CXX) $(CXXFLAGS) -w passing_grid_test.cpp $(CAPI_OBJECTS) $(GL_LIBS) -o $@

$(BUILD)/library_tool: library_tool.cpp $(CAPI_OBJECTS)
	$(CXX) $(CXXFLAGS) -w library_tool.cpp $(CAPI_OBJECTS) $(GL_LIBS) -o $@

$(BUILD)/style_test: style_test.cpp library_json.h $(CORE_HEADERS) $(BUILD)/diagram_test
	$(CXX) $(CXXFLAGS) -w style_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@
