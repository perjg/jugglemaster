# JuggleSaver engine tests (no GL). `make check` compares against golden.txt and runs the passing tests;
# `make record` rewrites golden.txt and is only for intentional engine changes.
JMLIB    = ../../src/jmlib
CXX     ?= clang++
CXXFLAGS = -std=c++17 -O2 -fsigned-char -DGL_SILENCE_DEPRECATION -I$(JMLIB) -I$(JMLIB)/jugglesaver
SOURCES  = $(JMLIB)/jugglesaver/engine.cpp $(JMLIB)/jugglesaver/js_passing.cpp $(JMLIB)/jugglesaver/js_validator.cpp $(JMLIB)/validator.cpp
BUILD    = build

.PHONY: check record clean
check: $(BUILD)/engine_golden $(BUILD)/passing_test $(BUILD)/diagram_test $(BUILD)/library_test $(BUILD)/multiplex_test $(BUILD)/style_test
	$(BUILD)/engine_golden check ../../data/moresites.txt golden.txt
	$(BUILD)/passing_test ../../data/moresites.txt
	$(BUILD)/diagram_test ../../data/patterns.jm ../../data/moresites.txt
	$(BUILD)/library_test ../../data/moresites.txt
	$(BUILD)/multiplex_test ../../data/patterns.jm ../../data/moresites.txt
	$(BUILD)/style_test ../../data/patterns.jm ../../data/moresites.txt

record: $(BUILD)/engine_golden
	$(BUILD)/engine_golden record ../../data/moresites.txt golden.txt

$(BUILD)/engine_golden: engine_golden.cpp $(SOURCES) $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w engine_golden.cpp $(SOURCES) -o $@

$(BUILD)/passing_test: passing_test.cpp $(SOURCES) $(wildcard $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w passing_test.cpp $(SOURCES) -o $@

# JuggleMaster without the JuggleSaver wrapper (no GL); the diagram builder with JuggleSaver support
JM_SOURCES = $(JMLIB)/jmlib.cpp $(JMLIB)/util.cpp $(JMLIB)/prefs.cpp $(JMLIB)/patterns.cpp $(JMLIB)/randompatt.cpp
$(BUILD)/diagram_test: diagram_test.cpp $(JMLIB)/diagram.cpp $(JMLIB)/diagram.h $(JM_SOURCES) $(SOURCES) $(wildcard $(JMLIB)/*.h $(JMLIB)/jugglesaver/*.h)
	@mkdir -p $(BUILD)
	$(CXX) $(CXXFLAGS) -w -DJUGGLESAVER_SUPPORT -c $(JMLIB)/diagram.cpp -o $(BUILD)/diagram.o
	$(CXX) $(CXXFLAGS) -w diagram_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@

$(BUILD)/library_test: library_test.cpp $(BUILD)/diagram_test
	$(CXX) $(CXXFLAGS) -w library_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@

$(BUILD)/multiplex_test: multiplex_test.cpp $(BUILD)/diagram_test
	$(CXX) $(CXXFLAGS) -w multiplex_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@

clean:
	rm -rf $(BUILD)

$(BUILD)/style_test: style_test.cpp $(BUILD)/diagram_test
	$(CXX) $(CXXFLAGS) -w style_test.cpp $(BUILD)/diagram.o $(JM_SOURCES) $(SOURCES) -o $@
