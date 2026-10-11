CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -MMD -MP -Iinclude
LDFLAGS = -lpthread

SRCDIR = src
OBJDIR = obj
BINDIR = bin

SRCS = $(wildcard $(SRCDIR)/*.cpp)
OBJS = $(patsubst $(SRCDIR)/%.cpp, $(OBJDIR)/%.o, $(SRCS))
DEPS = $(OBJS:.o=.d)
TARGET = $(BINDIR)/telephonyd

ARM_CXX = ../../toolchain/bin/arm-linux-g++
ARM_CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Iinclude
ARM_LDFLAGS = -lpthread
ARM_TARGET = $(BINDIR)/telephonyd_arm

.PHONY: all clean arm

all: $(TARGET)

arm: $(ARM_TARGET)

$(ARM_TARGET): $(SRCS) | $(BINDIR)
	$(ARM_CXX) $(ARM_CXXFLAGS) $(SRCS) -o $@ $(ARM_LDFLAGS)
	@echo "Built ARM binary: $@"

$(TARGET): $(OBJS) | $(BINDIR)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)
	@echo "Built: $@"

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(BINDIR):
	mkdir -p $(BINDIR)

clean:
	rm -rf $(OBJDIR) $(BINDIR)

-include $(DEPS)
