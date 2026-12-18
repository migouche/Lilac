ifeq ($(origin CXX),default)
CXX := clang++
endif
LLVM_CONFIG ?= llvm-config

BUILD_DIR := build
OBJ_DIR := $(BUILD_DIR)/obj
BIN_DIR := $(BUILD_DIR)/bin
BIN := $(BIN_DIR)/lilac

# ---------------------------------------------------------------------------
# Installed LLVM must match the API this project is written against.
# ---------------------------------------------------------------------------
LLVM_VERSION := $(shell $(LLVM_CONFIG) --version 2>/dev/null)
LLVM_MAJOR := $(word 1,$(subst ., ,$(LLVM_VERSION)))
ifeq ($(strip $(LLVM_MAJOR)),)
$(error $(LLVM_CONFIG) not found; install LLVM 23 development packages)
endif
ifneq ($(LLVM_MAJOR),23)
$(error Installed LLVM is $(LLVM_VERSION); Lilac requires LLVM 23.x)
endif

# ---------------------------------------------------------------------------
# Sources and flags
# ---------------------------------------------------------------------------
SOURCES := $(shell find src -name '*.cpp' ! -name 'main.cpp' | sort)
MAIN_SOURCE := src/main.cpp
OBJECTS := $(SOURCES:src/%.cpp=$(OBJ_DIR)/%.o)
MAIN_OBJECT := $(OBJ_DIR)/main.o
DEPS := $(OBJECTS:.o=.d) $(MAIN_OBJECT:.o=.d)

TESTUDO ?= $(HOME)/local/bin/testudo
TESTUDO_INCLUDE := $(HOME)/local/include
TESTUDO_LIB := $(HOME)/local/lib
TTD_SOURCES := $(shell find tests/testudo -name '*.ttd' 2>/dev/null | sort)
TTD_BINS := $(TTD_SOURCES:tests/%.ttd=$(OBJ_DIR)/tests/%.ttb)
TEST_LIB := $(BUILD_DIR)/liblilac.so

LLVM_CXXFLAGS := $(filter-out -std=% -fno-exceptions,$(shell $(LLVM_CONFIG) --cxxflags))
LLVM_LDFLAGS := $(shell $(LLVM_CONFIG) --ldflags)
LLVM_LIBS := $(shell $(LLVM_CONFIG) --link-shared --libs)

CPPFLAGS += -Iinclude -Ilibs $(LLVM_CXXFLAGS) -DLLVM_DISABLE_EXP_DEBUGINFO_ITERATORS
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++23 -fexceptions -fPIC -Wall -Wextra -Wpedantic -Wshadow \
            -Wnon-virtual-dtor -Woverloaded-virtual \
            -Wimplicit-fallthrough -Wno-unused-parameter
LDFLAGS += $(LLVM_LDFLAGS)
LDLIBS += $(LLVM_LIBS) -lclang-cpp

ifeq ($(DEBUG),1)
CXXFLAGS += -O0 -g3
endif

ifeq ($(SANITIZE),1)
SANITIZER_FLAGS := -fsanitize=address,undefined -fno-omit-frame-pointer
CXXFLAGS += $(SANITIZER_FLAGS)
LDFLAGS += $(SANITIZER_FLAGS)
endif

# ---------------------------------------------------------------------------
# Build
# ---------------------------------------------------------------------------
.PHONY: all build debug release test run clean format

all: $(BIN)

build: all

release: all

debug:
	$(MAKE) DEBUG=1 all

$(BIN): $(OBJECTS) $(MAIN_OBJECT)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJECTS) $(MAIN_OBJECT) -o $@ $(LDFLAGS) $(LDLIBS)

$(OBJ_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(TEST_LIB): $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CXX) -shared $(OBJECTS) -o $@ $(LDFLAGS) $(LDLIBS)

$(OBJ_DIR)/tests/%.ttb: tests/%.ttd $(TEST_LIB)
	@mkdir -p $(dir $@)
	$(CXX) -std=c++23 -fexceptions -fPIC -shared -Iinclude -Ilibs -I$(TESTUDO_INCLUDE) \
		$(CPPFLAGS) -DLILAC_SOURCE_DIR='"$(CURDIR)"' \
		-x c++ $< -L$(BUILD_DIR) -llilac -Wl,-rpath,$(CURDIR)/$(BUILD_DIR) \
		-L$(TESTUDO_LIB) -ltestudo -Wl,-rpath,$(TESTUDO_LIB) -o $@

-include $(DEPS)

CMAKE ?= cmake
CTEST ?= ctest
CMAKE_BUILD_DIR ?= $(BUILD_DIR)

test:
	$(CMAKE) -S . -B $(CMAKE_BUILD_DIR) -DCMAKE_BUILD_TYPE=Debug -DLILAC_BUILD_TESTS=ON
	$(CMAKE) --build $(CMAKE_BUILD_DIR) -j
	$(CTEST) --test-dir $(CMAKE_BUILD_DIR) -V

# `make run` defaults to data/function.llc. A .llc goal (or FILE=) overrides it.
RUN_GOALS := $(filter-out run,$(MAKECMDGOALS))
RUN_SOURCE := $(if $(FILE),$(FILE),$(firstword $(filter %.llc,$(RUN_GOALS))))
RUN_SOURCE := $(if $(RUN_SOURCE),$(RUN_SOURCE),data/function.llc)

# Extra .llc goals after `run` are arguments, not build targets.
ifneq ($(filter run,$(MAKECMDGOALS)),)
.PHONY: $(filter %.llc,$(RUN_GOALS))
$(filter %.llc,$(RUN_GOALS)):
	@:
endif

run: build
	$(BIN) $(RUN_SOURCE) -o $(BUILD_DIR)/output.out || exit $$?; \
	$(BUILD_DIR)/output.out; status=$$?; echo "program exited with status $$status"

clean:
	rm -rf $(BUILD_DIR) build-release build-asan build-clang

format:
	clang-format -i $(SOURCES) $(MAIN_SOURCE) $(shell find include -name '*.h')
