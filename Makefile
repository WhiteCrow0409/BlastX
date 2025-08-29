CXX = g++
# Use -g for debugging or -O2 for release builds
CXXFLAGS = -std=c++17 -Wall -pthread -Iinclude -g

# The final executable name
TARGET = blastX

# Source files with the new names
SRCS = src/main.cpp src/BlastXServer.cpp src/BlastXDatabase.cpp src/BlastXCommandHandler.cpp
OBJS = $(SRCS:.cpp=.o)

.PHONY: all clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $(TARGET) $(CXXFLAGS)

%.o: %.cpp
	$(CXX) -c $< -o $@ $(CXXFLAGS)

clean:
	rm -f src/*.o $(TARGET) dump.blastx_rdb