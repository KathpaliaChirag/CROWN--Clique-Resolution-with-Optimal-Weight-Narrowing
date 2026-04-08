CXX     = g++
MPICXX  = mpic++
FLAGS   = -O3 -std=c++17
PAR     = crown.exe
SEQ     = crown_seq.exe
TESTS   = tests
OUT     = outputs

all:
	$(MPICXX) $(FLAGS) main.cpp -o $(PAR)
	$(CXX) $(FLAGS) main_seq.cpp -o $(SEQ)
	@echo "compiled both -> $(PAR) and $(SEQ)"

seq:
	@mkdir -p $(OUT)/seq
	@for f in $(TESTS)/*.txt; do \
		name=$$(basename $$f .txt); \
		outfile=$(OUT)/seq/$$name.out; \
		echo "----------------------------------------"; \
		echo "input:  $$f"; \
		/usr/bin/time -f "  time: %e sec" ./$(SEQ) $$f $$outfile 2>&1; \
		echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
		echo ""; \
	done

par:
	@mkdir -p $(OUT)/par
	@for f in $(TESTS)/*.txt; do \
		name=$$(basename $$f .txt); \
		case "$$name" in \
			dense_500|dense_800|dense_1200|random_1200|sparse_1200) \
				echo "SKIPPING $$f (too large)"; continue ;; \
		esac; \
		echo "========================================"; \
		echo "TEST: $$f"; \
		for np in 1 2 4 8 16; do \
			outfile=$(OUT)/par/$${name}_np$$np.out; \
			/usr/bin/time -f "  np=$$np  time=%e sec" mpirun --oversubscribe -np $$np ./$(PAR) $$f $$outfile 2>&1; \
			echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
		done; \
	done

run:
	@mkdir -p $(OUT)/par
	@name=$$(basename $(INPUT) .txt); \
	echo "========================================"; \
	echo "TEST: $(INPUT)"; \
	for np in 1 2 4 8 16; do \
		outfile=$(OUT)/par/$${name}_np$$np.out; \
		/usr/bin/time -f "  np=$$np  time=%e sec" mpirun --oversubscribe -np $$np ./$(PAR) $(INPUT) $$outfile 2>&1; \
		echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
	done
par16:
	@mkdir -p $(OUT)/par
	@for f in $(TESTS)/*.txt; do \
		name=$$(basename $$f .txt); \
		case "$$name" in \
			dense_500|dense_800|dense_1200|random_1200|sparse_1200) \
				echo "SKIPPING $$f (too large)"; continue ;; \
		esac; \
		outfile=$(OUT)/par/$${name}_np16.out; \
		/usr/bin/time -f "np=16  time=%e sec  $$f" mpirun --oversubscribe -np 16 ./$(PAR) $$f $$outfile 2>&1; \
		echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
	done
	
run_seq:
	@mkdir -p $(OUT)/seq
	@name=$$(basename $(INPUT) .txt); \
	outfile=$(OUT)/seq/$$name.out; \
	echo "input: $(INPUT)"; \
	/usr/bin/time -f "time: %e sec" ./$(SEQ) $(INPUT) $$outfile 2>&1; \
	echo "result: $$(cat $$outfile | tr '\n' ' ')"

clean:
	rm -f $(PAR) $(SEQ)
	rm -rf $(OUT)/par $(OUT)/seq