CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -g -O0 -pthread

program: main.cpp OrderProcessing.cpp OrderProcessing.h
	$(CXX) $(CXXFLAGS) main.cpp OrderProcessing.cpp -o main

clean:
	rm -f main