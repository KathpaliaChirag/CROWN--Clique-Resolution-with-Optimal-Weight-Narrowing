CXX = g++
CXXFLAGS = -O3 -std=c++17
TARGET = crown.exe
SRC = main.cpp
TESTS_DIR = tests
OUTPUT_DIR = outputs

# default: just compile
all:
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET)
	@echo "compiled successfully -> $(TARGET)"

# run all test cases sequentially
seq:
	@mkdir -p $(OUTPUT_DIR)
	@for f in $(TESTS_DIR)/*.txt; do \
		outfile=$(OUTPUT_DIR)/$$(basename $$f .txt).out; \
		echo "----------------------------------------"; \
		echo "input:  $$f"; \
		time ./$(TARGET) $$f $$outfile; \
		echo "output: $$outfile"; \
		cat $$outfile; \
		echo ""; \
	done

# run specific input: make run INPUT=tests/sparse_50.txt
run:
	@mkdir -p $(OUTPUT_DIR)
	@outfile=$(OUTPUT_DIR)/$$(basename $(INPUT) .txt).out; \
	echo "----------------------------------------"; \
	echo "input:  $(INPUT)"; \
	time ./$(TARGET) $(INPUT) $$outfile; \
	echo "output: $$outfile"; \
	cat $$outfile

clean:
	rm -f $(TARGET) $(OUTPUT_DIR)/*.out