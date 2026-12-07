CXX=g++
CXXFLAGS=-std=c++17 -O2 -Wall -Wextra
test: test_cryptocore.cpp cryptocore.hpp chacha.hpp
	$(CXX) $(CXXFLAGS) test_cryptocore.cpp -o test_cryptocore
	./test_cryptocore
clean:
	rm -f test_cryptocore
