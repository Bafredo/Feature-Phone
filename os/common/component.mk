CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra
CPPFLAGS += $(INCLUDES)
ARM_CXX ?= $(OS_ROOT)/toolchain/bin/arm-linux-g++
SOURCES := $(wildcard src/*.cpp apps/*/*.cpp) $(EXTRA_SOURCES)
ARM_SOURCES := $(filter-out src/x11_display.cpp,$(SOURCES))
OBJECTS := $(patsubst %.cpp,obj/native/%.o,$(SOURCES))
ARM_OBJECTS := $(patsubst %.cpp,obj/arm/%.o,$(ARM_SOURCES))
# Shared sources outside this component have an explicit object rule.
OBJECTS := $(filter-out obj/native/../%,$(OBJECTS)) $(if $(EXTRA_SOURCES),obj/native/shared_ipc.o)
ARM_OBJECTS := $(filter-out obj/arm/../%,$(ARM_OBJECTS)) $(if $(EXTRA_SOURCES),obj/arm/shared_ipc.o)
all: bin/$(NATIVE_NAME)
arm: bin/$(ARM_NAME)
bin/$(NATIVE_NAME): $(OBJECTS)
	mkdir -p $(@D)
	$(CXX) $^ -o $@ $(NATIVE_LIBS) -pthread
bin/$(ARM_NAME): $(ARM_OBJECTS)
	mkdir -p $(@D)
	$(ARM_CXX) $^ -o $@ -pthread
obj/native/%.o: %.cpp
	mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
obj/arm/%.o: %.cpp
	mkdir -p $(@D)
	$(ARM_CXX) $(CPPFLAGS) $(CXXFLAGS) -DTARGET_EMBEDDED -MMD -MP -c $< -o $@
obj/native/shared_ipc.o: $(EXTRA_SOURCES)
	mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -MMD -MP -c $< -o $@
obj/arm/shared_ipc.o: $(EXTRA_SOURCES)
	mkdir -p $(@D)
	$(ARM_CXX) $(CPPFLAGS) $(CXXFLAGS) -DTARGET_EMBEDDED -MMD -MP -c $< -o $@
-include $(OBJECTS:.o=.d) $(ARM_OBJECTS:.o=.d)
.PHONY: all arm run
run: all
	./bin/$(NATIVE_NAME)
