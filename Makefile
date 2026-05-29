# TTF VM Renderer - C++ Build
CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Werror \
            -fno-exceptions -fno-rtti -fno-threadsafe-statics \
            -DVM_STATIC_ALLOC
LDFLAGS  :=

SRCDIR   := src
OBJDIR   := build
TARGET   := ttf_vm_render

# All implementation is in headers; only main.cpp is a compilation unit
SRCS     := $(SRCDIR)/main.cpp
OBJS     := $(OBJDIR)/main.o

.PHONY: all clean test

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OBJDIR):
	mkdir -p $(OBJDIR)

clean:
	rm -rf $(OBJDIR) $(TARGET)

test: $(TARGET)
	./$(TARGET)
