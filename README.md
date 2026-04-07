PHASE 1 — sequential core (checkpoint 1)
  strict algorithm 1 implementation
  simple adj matrix first (correct before fast)
  test: example.txt → 13, "2 3"
  test: small hand-crafted graphs
  
  what you learn:
  - greedy coloring (what independent sets are, why max 1 per class)
  - fractional knapsack (efficiency ratio, fractional fill)
  - B&B recursion (what pruning actually does)

PHASE 2 — bitset upgrade (checkpoint 2)  
  swap vector<vector<bool>> → uint64_t bitset arrays
  candidate set becomes a bitset too
  intersection = bitwise AND (O(N/64) not O(N))
  
  what you learn:
  - bitwise operations, what uint64_t is
  - why 64 bits per word, how popcount works
  - how to represent sets as bits

PHASE 3 — MPI parallel (checkpoint 3)
  rank 0: read graph → MPI_Bcast to all ranks
  rank 0: run algorithm 1 to depth D, collect work units instead of recursing
  rank 0: sort by |C_cand| descending, distribute round-robin
  all ranks: run full B&B on assigned work units
  between work units: MPI_Allreduce to sync P_max
  rank 0: collect best, write output
  
  what you learn:
  - MPI_Init, MPI_Comm_rank, MPI_Comm_size
  - MPI_Bcast (broadcast)
  - MPI_Send / MPI_Recv (point to point)
  - MPI_Allreduce (collective reduction)
  - serialization (packing a struct into bytes)

PHASE 4 — correctness + report (checkpoint 4)
  test np=1,2,4,8,16 all give same answer
  run input_report.txt, time each np value
  plot execution time vs np
  write report.pdf