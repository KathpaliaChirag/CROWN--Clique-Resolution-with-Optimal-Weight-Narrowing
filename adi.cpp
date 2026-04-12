// ============================================================================
// Budgeted Maximum Weight Clique — Parallel MPI Solver
// Master-Worker Dynamic Distribution Strategy
// ============================================================================
//
// THE PROBLEM:
// given a graph where vertices have profit and cost, find the most profitable
// clique (fully connected subset) without exceeding budget B.
//
// WHY BRANCH AND BOUND?
// brute force is 2^N — impossible for large N. B&B explores the search tree
// but prunes branches the moment we can prove they cannot beat the current best.
// two bounds are applied at every node before recursing:
// 1. structural bound (greedy graph coloring) — uses graph topology
// 2. resource bound (fractional knapsack) — uses budget constraint
//
// PARALLELIZATION STRATEGY — MASTER-WORKER:
// rank 0 is the MASTER. it generates work units (partial B&B states) and
// dispatches them dynamically to worker ranks on demand.
// every other rank is a WORKER. it asks for work, solves it, reports its
// best found profit back to master, asks for more work, repeat.
//
// WHY MASTER-WORKER OVER STATIC DISTRIBUTION?
// B&B subtrees are wildly uneven in size. static round-robin might give
// rank 2 five huge subtrees and rank 7 five trivial ones. master-worker
// fixes this: as soon as a worker finishes (fast or slow), it gets the
// next pending unit. load balances itself naturally.
//
// BOUND SHARING:
// when a worker reports its local best back to master, master tracks the
// global best and sends it back with the next work unit. workers use this
// to prune more aggressively — the tighter the bound, the more pruning.
// ============================================================================

#include <bits/stdc++.h>
#include <mpi.h>
using namespace std;
using ll = long long;

int N, E, B;
vector<int> profit, cost;
vector<vector<int>> adj;

// P_max       — pruning bound (includes master's global best sent back)
// local_best_P — only what THIS rank found itself (for correct result collection)
// best_clique  — always in sync with local_best_P
ll P_max = 0;
ll local_best_P = 0;
vector<int> best_clique;

static int WORDS;
using Bits = vector<uint64_t>;

inline Bits make_bits() { return Bits(WORDS, 0ULL); }
inline void bit_set(Bits &b, int i) { b[i >> 6] |= (1ULL << (i & 63)); }
inline bool bit_get(const Bits &b, int i) { return (b[i >> 6] >> (i & 63)) & 1; }

vector<Bits> nbr_bits;

// ============================================================================
// COLORING BOUND — partition candidates into independent sets
// at most one vertex per set can be in any clique
// upper bound = sum of best profit per color class
// ============================================================================
ll color_bound(const vector<int> &Cand)
{
    int n = Cand.size();
    vector<int> color(n, -1);
    vector<ll> class_best;
    for (int i = 0; i < n; i++)
    {
        int vi = Cand[i];
        vector<bool> used(class_best.size(), false);
        for (int j = 0; j < i; j++)
            if (color[j] != -1 && bit_get(nbr_bits[vi], Cand[j]))
                used[color[j]] = true;
        int c = 0;
        while (c < (int)used.size() && used[c]) c++;
        color[i] = c;
        if (c == (int)class_best.size()) class_best.push_back(0);
        class_best[c] = max(class_best[c], (ll)profit[vi]);
    }
    ll sum = 0;
    for (ll x : class_best) sum += x;
    return sum;
}

// ============================================================================
// KNAPSACK BOUND — fractional relaxation of budget constraint
// sort by p/c ratio, greedily fill, allow fractional last vertex
// always >= true integer solution, so valid upper bound
// ============================================================================
ll knapsack_bound(const vector<int> &Cand, int rem_budget)
{
    ll total = 0;
    int rem = rem_budget;
    for (int i = 0; i < (int)Cand.size(); i++)
    {
        if (rem <= 0) break;
        int v = Cand[i];
        if (cost[v] <= rem) { total += profit[v]; rem -= cost[v]; }
        else { total += (ll)((double)profit[v] * rem / cost[v]); break; }
    }
    return total;
}

// ============================================================================
// FINDCLIQUE — exact B&B, unchanged from sequential
//
// two separate tracking variables:
// P_max        — used for pruning, may include master's global best
// local_best_P — only updated when THIS worker finds something itself
//                keeps best_clique correctly in sync
// ============================================================================
void FindClique(vector<int> Cand, ll P_curr, int W_curr, vector<int> &curr_clique)
{
    if (Cand.empty()) return;
    if (P_curr + color_bound(Cand) <= P_max) return;
    if (P_curr + knapsack_bound(Cand, B - W_curr) <= P_max) return;

    for (int idx = 0; idx < (int)Cand.size(); idx++)
    {
        int v = Cand[idx];
        if (W_curr + cost[v] > B) continue;

        ll new_profit = P_curr + profit[v];
        int new_cost  = W_curr + cost[v];

        // always update pruning bound
        if (new_profit > P_max) P_max = new_profit;

        // only update our clique record for our own finds
        if (new_profit > local_best_P)
        {
            local_best_P = new_profit;
            best_clique = curr_clique;
            best_clique.push_back(v);
        }

        vector<int> C_next;
        C_next.reserve(Cand.size());
        for (int j = idx + 1; j < (int)Cand.size(); j++)
            if (bit_get(nbr_bits[v], Cand[j]))
                C_next.push_back(Cand[j]);

        curr_clique.push_back(v);
        FindClique(C_next, new_profit, new_cost, curr_clique);
        curr_clique.pop_back();
    }
}

// ============================================================================
// WORK UNIT — snapshot of B&B state at depth D
// stores everything needed to resume B&B from this point
// ============================================================================
struct WorkUnit {
    vector<int> cand;
    ll   P_curr;
    int  W_curr;
    vector<int> clique;
};

vector<WorkUnit> work_units;

// same as FindClique but stops at depth D and saves state instead of recursing
void generate_work_units(vector<int> Cand, ll P_curr, int W_curr,
                          vector<int> curr_clique, int depth)
{
    if (Cand.empty() || depth == 0)
    {
        WorkUnit wu;
        wu.cand = Cand; wu.P_curr = P_curr;
        wu.W_curr = W_curr; wu.clique = curr_clique;
        work_units.push_back(wu);
        return;
    }
    if (P_curr + color_bound(Cand) <= P_max) return;
    if (P_curr + knapsack_bound(Cand, B - W_curr) <= P_max) return;

    for (int idx = 0; idx < (int)Cand.size(); idx++)
    {
        int v = Cand[idx];
        if (W_curr + cost[v] > B) continue;
        ll new_profit = P_curr + profit[v];
        int new_cost  = W_curr + cost[v];
        if (new_profit > P_max) P_max = new_profit;
        if (new_profit > local_best_P)
        {
            local_best_P = new_profit;
            best_clique = curr_clique;
            best_clique.push_back(v);
        }
        vector<int> C_next;
        C_next.reserve(Cand.size());
        for (int j = idx + 1; j < (int)Cand.size(); j++)
            if (bit_get(nbr_bits[v], Cand[j]))
                C_next.push_back(Cand[j]);
        curr_clique.push_back(v);
        generate_work_units(C_next, new_profit, new_cost, curr_clique, depth - 1);
        curr_clique.pop_back();
    }
}

// ============================================================================
// SERIALIZATION — pack/unpack work units for MPI transmission
// MPI can only send flat arrays, not C++ structs with vectors inside
// P_curr is 64-bit so split into two 32-bit ints for MPI_INT transfer
// ============================================================================
vector<int> serialize_wu(const WorkUnit &wu)
{
    vector<int> buf;
    buf.push_back((int)wu.cand.size());
    for (int x : wu.cand) buf.push_back(x);
    buf.push_back((int)(wu.P_curr >> 32));
    buf.push_back((int)(wu.P_curr & 0xFFFFFFFF));
    buf.push_back(wu.W_curr);
    buf.push_back((int)wu.clique.size());
    for (int x : wu.clique) buf.push_back(x);
    return buf;
}

WorkUnit deserialize_wu(const vector<int> &buf)
{
    WorkUnit wu;
    int idx = 0;
    int cs = buf[idx++];
    for (int i = 0; i < cs; i++) wu.cand.push_back(buf[idx++]);
    int hi = buf[idx++], lo = buf[idx++];
    wu.P_curr = ((ll)hi << 32) | (unsigned int)lo;
    wu.W_curr = buf[idx++];
    int cls = buf[idx++];
    for (int i = 0; i < cls; i++) wu.clique.push_back(buf[idx++]);
    return wu;
}

// ============================================================================
// MPI MESSAGE TAGS — used to distinguish message types
// workers and master send different kinds of messages, tags keep them sorted
// ============================================================================
const int TAG_REQUEST   = 10; // worker -> master: "i am idle, give me work"
const int TAG_WORK      = 11; // master -> worker: "here is a work unit"
const int TAG_NO_WORK   = 12; // master -> worker: "no more work, you can stop"
const int TAG_RESULT    = 13; // worker -> master: "here is my best profit"
const int TAG_BOUND     = 14; // master -> worker: "here is the current global best"
const int TAG_CLIQUE    = 15; // worker -> master: "here is my best clique"

int main(int argc, char *argv[])
{
    MPI_Init(&argc, &argv);
    int rank, num_procs;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &num_procs);
    if (argc < 3) { MPI_Finalize(); return 1; }

    // ========================================================================
    // PHASE 0 — GRAPH BROADCAST
    // rank 0 reads, everyone gets a copy via MPI_Bcast
    // ========================================================================
    if (rank == 0)
    {
        ifstream in(argv[1]);
        in >> N >> E >> B;
        profit.resize(N); cost.resize(N);
        for (int i = 0; i < N; i++) in >> profit[i] >> cost[i];
        adj.assign(N, {});
        for (int i = 0; i < E; i++)
        {
            int u, v; in >> u >> v;
            adj[u].push_back(v); adj[v].push_back(u);
        }
        for (int i = 0; i < N; i++) sort(adj[i].begin(), adj[i].end());
    }

    MPI_Bcast(&N, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&E, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&B, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank != 0) { profit.resize(N); cost.resize(N); }
    MPI_Bcast(profit.data(), N, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(cost.data(),   N, MPI_INT, 0, MPI_COMM_WORLD);

    // flatten adj for broadcast (variable-length lists need flat format)
    vector<int> adj_flat;
    if (rank == 0)
        for (int u = 0; u < N; u++)
        {
            adj_flat.push_back((int)adj[u].size());
            for (int v : adj[u]) adj_flat.push_back(v);
        }
    int afs = (int)adj_flat.size();
    MPI_Bcast(&afs, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank != 0) adj_flat.resize(afs);
    MPI_Bcast(adj_flat.data(), afs, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank != 0)
    {
        adj.assign(N, {});
        int pos = 0;
        for (int u = 0; u < N; u++)
        {
            int deg = adj_flat[pos++];
            for (int i = 0; i < deg; i++) adj[u].push_back(adj_flat[pos++]);
        }
    }

    // all ranks build bitset adjacency independently (saves broadcast bandwidth)
    WORDS = (N + 63) / 64;
    nbr_bits.assign(N, make_bits());
    for (int u = 0; u < N; u++)
        for (int v : adj[u]) bit_set(nbr_bits[u], v);

    // all ranks compute the same vertex ordering (deterministic sort)
    // sorted by p/c ratio descending so knapsack bound works correctly
    vector<int> vertex_order(N);
    iota(vertex_order.begin(), vertex_order.end(), 0);
    sort(vertex_order.begin(), vertex_order.end(), [](int a, int b)
    {
        double ra = (double)profit[a]/cost[a], rb = (double)profit[b]/cost[b];
        if (ra != rb) return ra > rb;
        return adj[a].size() > adj[b].size();
    });
    vector<int> Cand;
    Cand.reserve(N);
    for (int v : vertex_order)
        if (cost[v] <= B) Cand.push_back(v);

    // ========================================================================
    // PHASE 1 — WORK UNIT GENERATION (RANK 0 ONLY)
    // run B&B to shallow depth, save partial states as work units
    // ========================================================================
    if (rank == 0)
    {
        int target = 4 * num_procs;
        for (int depth = 1; depth <= 5; depth++)
        {
            work_units.clear();
            P_max = 0; local_best_P = 0; best_clique.clear();
            generate_work_units(Cand, 0, 0, {}, depth);
            if ((int)work_units.size() >= target) break;
        }
    }

    // broadcast initial P_max to give all workers a head start on pruning
    int P_init = (rank == 0) ? (int)P_max : 0;
    MPI_Bcast(&P_init, 1, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank != 0) P_max = P_init;

    // ========================================================================
    // PHASE 2+3 — MASTER-WORKER EXECUTION
    //
    // MASTER (rank 0):
    // - maintains a queue of work units
    // - tracks global best profit seen so far
    // - when a worker sends TAG_REQUEST, master sends next work unit
    //   along with current global best (so worker can prune better)
    // - when no work left, sends TAG_NO_WORK to that worker
    // - when a worker sends TAG_RESULT, master updates global best
    // - after all workers done, collects the best clique
    //
    // WORKER (rank 1..num_procs-1):
    // - sends TAG_REQUEST to master
    // - if receives TAG_WORK: solve it, report profit, ask for more
    // - if receives TAG_NO_WORK: done, exit loop
    //
    // KEY DIFFERENCE FROM ROUND-ROBIN:
    // dynamic dispatch — fast workers get more units automatically.
    // slow workers don't block fast ones. true load balancing.
    // ========================================================================

    if (rank == 0)
    {
        // MASTER LOGIC
        int next_wu = 0;                    // index of next work unit to dispatch
        int global_best = (int)P_max;       // best profit across all workers
        int active_workers = num_procs - 1; // how many workers still running
        int best_worker = -1;               // which worker found global best

        // keep going until all workers have finished
        while (active_workers > 0)
        {
            MPI_Status status;

            // wait for ANY message from ANY worker
            // MPI_ANY_SOURCE means we don't care which worker contacts us first
            // the fastest worker gets the next unit automatically
            int msg;
            MPI_Recv(&msg, 1, MPI_INT, MPI_ANY_SOURCE, MPI_ANY_TAG,
                     MPI_COMM_WORLD, &status);

            int worker = status.MPI_SOURCE;
            int tag    = status.MPI_TAG;

            if (tag == TAG_REQUEST)
            {
                // worker is idle and wants work
                if (next_wu < (int)work_units.size())
                {
                    // send the work unit
                    vector<int> buf = serialize_wu(work_units[next_wu++]);
                    int bs = (int)buf.size();

                    // first send global best so worker can prune with it
                    MPI_Send(&global_best, 1, MPI_INT, worker, TAG_BOUND, MPI_COMM_WORLD);
                    // then send work unit size and data
                    MPI_Send(&bs, 1, MPI_INT, worker, TAG_WORK, MPI_COMM_WORLD);
                    MPI_Send(buf.data(), bs, MPI_INT, worker, TAG_WORK, MPI_COMM_WORLD);
                }
                else
                {
                    // no more work — tell worker to stop
                    MPI_Send(&msg, 1, MPI_INT, worker, TAG_NO_WORK, MPI_COMM_WORLD);
                    active_workers--;
                }
            }
            else if (tag == TAG_RESULT)
            {
                // worker finished a unit and is reporting its best profit
                // msg contains the worker's local_best_P for this unit
                if (msg > global_best)
                {
                    global_best = msg;
                    best_worker = worker;
                }
            }
        }

        // collect the best clique from the worker that found global best
        // (if master itself has the best, best_worker stays -1)
        if (best_worker != -1)
        {
            // ask that worker for its clique
            int dummy = 0;
            MPI_Send(&dummy, 1, MPI_INT, best_worker, TAG_CLIQUE, MPI_COMM_WORLD);
            int cs;
            MPI_Recv(&cs, 1, MPI_INT, best_worker, TAG_CLIQUE, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            best_clique.resize(cs);
            MPI_Recv(best_clique.data(), cs, MPI_INT, best_worker, TAG_CLIQUE, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }

        P_max = global_best;

        // write output
        ofstream fout(argv[2]);
        sort(best_clique.begin(), best_clique.end());
        fout << P_max << "\n";
        for (int i = 0; i < (int)best_clique.size(); i++)
        {
            if (i) fout << " ";
            fout << best_clique[i];
        }
        fout << "\n";
    }
    else
    {
        // WORKER LOGIC
        while (true)
        {
            // tell master we are ready for work
            int dummy = 0;
            MPI_Send(&dummy, 1, MPI_INT, 0, TAG_REQUEST, MPI_COMM_WORLD);

            // receive the global best bound from master first
            int global_bound;
            MPI_Status status;
            MPI_Recv(&global_bound, 1, MPI_INT, 0, MPI_ANY_TAG, MPI_COMM_WORLD, &status);

            if (status.MPI_TAG == TAG_NO_WORK)
                break; // no more work, exit loop

            // update our pruning bound with master's global best
            if (global_bound > (int)P_max) P_max = global_bound;

            // receive work unit
            int bs;
            MPI_Recv(&bs, 1, MPI_INT, 0, TAG_WORK, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            vector<int> buf(bs);
            MPI_Recv(buf.data(), bs, MPI_INT, 0, TAG_WORK, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            WorkUnit wu = deserialize_wu(buf);

            // solve it
            vector<int> clique_copy = wu.clique;
            FindClique(wu.cand, wu.P_curr, wu.W_curr, clique_copy);

            // report best profit found to master
            int result = (int)local_best_P;
            MPI_Send(&result, 1, MPI_INT, 0, TAG_RESULT, MPI_COMM_WORLD);
        }

        // wait to see if master wants our clique
        // master will send TAG_CLIQUE only if we have the global best
        // use a non-blocking probe so we don't hang if master doesn't ask
        MPI_Status status;
        int flag;
        MPI_Iprobe(0, TAG_CLIQUE, MPI_COMM_WORLD, &flag, &status);
        if (flag)
        {
            int dummy;
            MPI_Recv(&dummy, 1, MPI_INT, 0, TAG_CLIQUE, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            int cs = (int)best_clique.size();
            MPI_Send(&cs, 1, MPI_INT, 0, TAG_CLIQUE, MPI_COMM_WORLD);
            MPI_Send(best_clique.data(), cs, MPI_INT, 0, TAG_CLIQUE, MPI_COMM_WORLD);
        }
    }

    MPI_Finalize();
    return 0;
}