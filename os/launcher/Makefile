CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -MMD -MP \
           -Iinclude -Iapps/calls -Iapps/sms -Iapps/contacts -Iapps/calculator \
           -Iapps/clock -Iapps/alarms -Iapps/settings -Iapps/wifi
LDFLAGS = -lX11 -lpthread

SRCDIR = src
OBJDIR = obj
BINDIR = bin

SRCS = $(wildcard $(SRCDIR)/*.cpp) \
       $(wildcard apps/calls/*.cpp) \
       $(wildcard apps/sms/*.cpp) \
       $(wildcard apps/contacts/*.cpp) \
       $(wildcard apps/calculator/*.cpp) \
       $(wildcard apps/clock/*.cpp) \
       $(wildcard apps/alarms/*.cpp) \
       $(wildcard apps/settings/*.cpp) \
       $(wildcard apps/wifi/*.cpp)

OBJS = $(patsubst %.cpp, $(OBJDIR)/%.o, $(notdir $(SRCS)))
DEPS = $(OBJS:.o=.d)
TARGET = $(BINDIR)/launcher_sim

.PHONY: all clean run

all: $(TARGET)

$(TARGET): $(OBJS) | $(BINDIR)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)
	@echo "Built: $@"

# Compile from src/
$(OBJDIR)/%.o: src/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/calls/
$(OBJDIR)/%.o: apps/calls/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/sms/
$(OBJDIR)/%.o: apps/sms/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/contacts/
$(OBJDIR)/%.o: apps/contacts/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/calculator/
$(OBJDIR)/%.o: apps/calculator/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/clock/
$(OBJDIR)/%.o: apps/clock/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/alarms/
$(OBJDIR)/%.o: apps/alarms/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/settings/
$(OBJDIR)/%.o: apps/settings/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Compile from apps/wifi/
$(OBJDIR)/%.o: apps/wifi/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(OBJDIR):
	mkdir -p $(OBJDIR)

$(BINDIR):
	mkdir -p $(BINDIR)

clean:
	rm -rf $(OBJDIR) $(BINDIR)

run: $(TARGET)
	./$(TARGET)

-include $(DEPS)
