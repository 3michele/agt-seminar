CXX ?= g++
PYTHON ?= python3
CPPFLAGS += -Iinclude
CXXFLAGS ?= -O3
CXXFLAGS += -std=c++23 -Wall -Wextra -Wpedantic -MMD -MP
BUILD_DIR := build
COMMON_SRC := rng matrix gibbs instances algorithm validation stats record config
COMMON_OBJ := $(addprefix $(BUILD_DIR)/,$(addsuffix .o,$(COMMON_SRC)))
PROGRAMS := main augmented augmented_large crosscheck adaptive_checks
DRIVER_OBJ := $(BUILD_DIR)/experiment_driver.o

.PHONY: all help check smoke validate syntax verify analyze figures log clean
all: $(PROGRAMS)

help:
	@echo "all       Build all five C++ executables (default)"
	@echo "verify    Run numerical checks, smoke tests, syntax and archive validation"
	@echo "check     Run focused numerical checks in double and float32 modes"
	@echo "smoke     Run end-to-end CLI, replay and CSV validation checks"
	@echo "validate  Validate all archived raw trajectories without rerunning them"
	@echo "analyze   Rebuild aggregate CSVs and summary.json from the archive"
	@echo "figures   Rebuild six PDF/PNG figure pairs (requires requirements.txt)"
	@echo "log       Rebuild results.txt (requires pandas)"
	@echo "clean     Remove executables and C++ build products"

main crosscheck adaptive_checks: %: $(COMMON_OBJ) $(BUILD_DIR)/%.o
augmented augmented_large: %: $(COMMON_OBJ) $(DRIVER_OBJ) $(BUILD_DIR)/%.o
$(PROGRAMS):
	$(CXX) $(CXXFLAGS) $(LDFLAGS) $^ $(LDLIBS) -o $@

$(BUILD_DIR)/%.o: src/%.cpp
	@mkdir -p $(BUILD_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

check: crosscheck adaptive_checks
	./crosscheck
	./adaptive_checks
	AGT_COMPACT_MATRIX=1 ./crosscheck
	AGT_COMPACT_MATRIX=1 ./adaptive_checks

smoke: all
	$(PYTHON) scripts/smoke_test.py

validate:
	$(PYTHON) scripts/run_augmented_grid.py --validate-only --workers 4

syntax:
	$(PYTHON) -m compileall -q scripts
	bash -n scripts/run_all.sh

verify: check smoke syntax validate

analyze:
	$(PYTHON) scripts/analyze_results.py

figures:
	$(PYTHON) scripts/make_figures.py

log:
	$(PYTHON) scripts/write_results.py

clean:
	rm -rf $(BUILD_DIR) $(PROGRAMS)

-include $(wildcard $(BUILD_DIR)/*.d)
