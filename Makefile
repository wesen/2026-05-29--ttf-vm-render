# TTF VM Renderer - C++ Build
CXX      := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Werror \
            -fno-exceptions -fno-rtti -fno-threadsafe-statics \
            -DVM_STATIC_ALLOC
LDFLAGS  :=

SRCDIR   := src
OBJDIR   := build
TARGET   := ttf_vm_render

# All implementation is in headers; only main.cpp/batch_render.cpp are compilation units
SRCS     := $(SRCDIR)/main.cpp
OBJS     := $(OBJDIR)/main.o
BATCH_SRCS := $(SRCDIR)/batch_render.cpp
BATCH_OBJS := $(OBJDIR)/batch_render.o
BATCH_TARGET := batch_render

.PHONY: all clean test

all: $(TARGET) $(BATCH_TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(BATCH_TARGET): $(BATCH_OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

$(OBJDIR)/%.o: $(SRCDIR)/%.cpp | $(OBJDIR)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OBJDIR):
	mkdir -p $(OBJDIR)

clean:
	rm -rf $(OBJDIR) $(TARGET)

test: $(TARGET)
	./$(TARGET)
