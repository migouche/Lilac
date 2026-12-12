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

TEST_SOURCES := $(shell find tests/unit -name '*.cpp' 2>/dev/null | sort)
TEST_OBJECTS := $(TEST_SOURCES:tests/%.cpp=$(OBJ_DIR)/tests/%.o)
TEST_BIN := $(BIN_DIR)/lilac_tests
DEPS += $(TEST_OBJECTS:.o=.d)

LLVM_CXXFLAGS := $(filter-out -std=% -fno-exceptions,$(shell $(LLVM_CONFIG) --cxxflags))
LLVM_LDFLAGS := $(shell $(LLVM_CONFIG) --ldflags)
LLVM_LIBS := $(shell $(LLVM_CONFIG) --link-shared --libs)

CPPFLAGS += -Iinclude -Ilibs $(LLVM_CXXFLAGS) -DLLVM_DISABLE_EXP_DEBUGINFO_ITERATORS
CXXFLAGS ?= -O2 -g
CXXFLAGS += -std=c++23 -fexceptions -Wall -Wextra -Wpedantic -Wshadow \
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
.PHONY: all debug release test run clean format

all: $(BIN)

release: all

debug:
	$(MAKE) DEBUG=1 all

$(BIN): $(OBJECTS) $(MAIN_OBJECT)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJECTS) $(MAIN_OBJECT) -o $@ $(LDFLAGS) $(LDLIBS)

$(OBJ_DIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@

$(TEST_BIN): $(OBJECTS) $(TEST_OBJECTS)
	@mkdir -p $(dir $@)
	$(CXX) $(OBJECTS) $(TEST_OBJECTS) -o $@ $(LDFLAGS) $(LDLIBS) -lgtest -lgtest_main -pthread

$(OBJ_DIR)/tests/%.o: tests/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DLILAC_SOURCE_DIR='"$(CURDIR)"' -MMD -MP -c $< -o $@

-include $(DEPS)

test: $(BIN) $(TEST_BIN)
	$(TEST_BIN)
	bash tests/integration.sh $(BIN)
	bash tests/header_self_containment.sh

run: all
	$(BIN) data/function.llc -o $(BUILD_DIR)/output.out

clean:
	rm -rf $(BUILD_DIR) build-release build-asan build-clang

format:
	clang-format -i $(SOURCES) $(MAIN_SOURCE) $(shell find include -name '*.h')
