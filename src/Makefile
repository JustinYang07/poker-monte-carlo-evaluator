# Compiler and Flags
CXX = g++
CXXFLAGS = -O3 -march=native -std=c++17 -pthread

# Target binary name
TARGET = main

# Source files
SRC = main.cpp

# Default build command
all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)

# Clean command to remove binary
clean:
	rm -f $(TARGET)