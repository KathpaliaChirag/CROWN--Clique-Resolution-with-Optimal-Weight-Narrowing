CXX      = g++
MPICXX   = mpic++
FLAGS    = -O3 -std=c++17
PAR      = crown.exe
SEQ      = crown_seq.exe
TESTS    = tests
OUT      = outputs
PERF     = perf.txt
MPIFLAGS = --mca opal_warn_on_missing_libcuda 0 --mca pml ob1

all:
	$(MPICXX) $(FLAGS) main.cpp -o $(PAR)
	$(CXX) $(FLAGS) main_seq.cpp -o $(SEQ)
	@echo "compiled both -> $(PAR) and $(SEQ)"

seq:
	@mkdir -p $(OUT)/seq
	@> $(PERF)
	@for f in $(TESTS)/*.txt; do \
		name=$$(basename $$f .txt); \
		outfile=$(OUT)/seq/$$name.out; \
		{ \
		echo "----------------------------------------"; \
		echo "input:  $$f"; \
		/usr/bin/time -f "  time: %e sec" timeout 3000 ./$(SEQ) $$f $$outfile 2>&1; \
		if [ $$? -eq 124 ]; then \
			echo "  TIMEOUT after 5min"; \
		else \
			echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
		fi; \
		echo ""; \
		} | tee -a $(PERF); \
	done

par:
	@mkdir -p $(OUT)/par
	@> $(PERF)
	@for f in $(TESTS)/*.txt; do \
		name=$$(basename $$f .txt); \
		case "$$name" in \
			dense_500|dense_800|dense_1200|random_1200|sparse_1200) \
				echo "SKIPPING $$f (too large)" | tee -a $(PERF); continue ;; \
		esac; \
		{ \
		echo "========================================"; \
		echo "TEST: $$f"; \
		} | tee -a $(PERF); \
		for np in 16; do \
			outfile=$(OUT)/par/$${name}_np$$np.out; \
			{ \
			/usr/bin/time -f "  np=$$np  time=%e sec" timeout 3000 mpirun $(MPIFLAGS) --oversubscribe -np $$np ./$(PAR) $$f $$outfile 2>&1; \
			if [ $$? -eq 124 ]; then \
				echo "  TIMEOUT after 5min"; \
			else \
				echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
			fi; \
			} | tee -a $(PERF); \
		done; \
	done

run:
	@mkdir -p $(OUT)/par
	@> $(PERF)
	@name=$$(basename $(INPUT) .txt); \
	{ \
	echo "========================================"; \
	echo "TEST: $(INPUT)"; \
	} | tee -a $(PERF); \
	for np in 16; do \
		outfile=$(OUT)/par/$${name}_np$$np.out; \
		{ \
		/usr/bin/time -f "  np=$$np  time=%e sec" timeout 3000 mpirun $(MPIFLAGS) --oversubscribe -np $$np ./$(PAR) $(INPUT) $$outfile 2>&1; \
		if [ $$? -eq 124 ]; then \
			echo "  TIMEOUT after 5min"; \
		else \
			echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
		fi; \
		} | tee -a $(PERF); \
	done

par16:
	@mkdir -p $(OUT)/par
	@> $(PERF)
	@for f in $(TESTS)/*.txt; do \
		name=$$(basename $$f .txt); \
		outfile=$(OUT)/par/$${name}_np16.out; \
		{ \
		/usr/bin/time -f "np=16  time=%e sec  $$f" \
			timeout 3000 mpirun $(MPIFLAGS) --oversubscribe -np 16 ./$(PAR) $$f $$outfile 2>&1; \
		if [ $$? -eq 124 ]; then \
			echo "  TIMEOUT after 5min"; \
		else \
			echo "  result: $$(cat $$outfile | tr '\n' ' ')"; \
		fi; \
		} | tee -a $(PERF); \
	done

run_seq:
	@mkdir -p $(OUT)/seq
	@> $(PERF)
	@name=$$(basename $(INPUT) .txt); \
	outfile=$(OUT)/seq/$$name.out; \
	{ \
	echo "input: $(INPUT)"; \
	/usr/bin/time -f "time: %e sec" timeout 3000 ./$(SEQ) $(INPUT) $$outfile 2>&1; \
	if [ $$? -eq 124 ]; then \
		echo "  TIMEOUT after 5min"; \
	else \
		echo "result: $$(cat $$outfile | tr '\n' ' ')"; \
	fi; \
	} | tee -a $(PERF)

clean:
	rm -f $(PAR) $(SEQ)
	rm -rf $(OUT)/par $(OUT)/seq
	rm -f $(PERF)