// Chirag 07-04-26 :: okay so plain is simple 
// we will do following 
// 1. includes + globals
// 2. read_graph()
// 3. structural_bound()    <- coloring
// 4. resource_bound()      <- knapsack  
// 5. find_clique()         <- the recursive B&B
// 6. write_output()
// 7. main()

#include <bits/stdc++.h>
#include <mpi.h>
using namespace std;

// okay so now starts work of defining graphs 
int N, E, B;
vector<int> profit, cost;
vector<vector<bool>> adj;

// global B&B state
int P_max = 0;
vector<int> best_clique;

void read_graph(const string& filename) {
    ifstream fin(filename);
    fin >> N >> E >> B;
    profit.resize(N);
    cost.resize(N);
    adj.assign(N, vector<bool>(N, false));
    for (int i = 0; i < N; i++)
        fin >> profit[i] >> cost[i];
    for (int i = 0; i < E; i++) {
        int u, v;
        fin >> u >> v;
        adj[u][v] = true;
        adj[v][u] = true;
    }
}

bool compare_by_profit(int a, int b) {
    return profit[a] > profit[b];
}

int structural_bound(const vector<int>& cand) {
    vector<int> sorted_cand = cand;
    sort(sorted_cand.begin(), sorted_cand.end(), compare_by_profit);
    vector<vector<int>> color_classes;
    for (int i = 0; i < sorted_cand.size(); i++) {
        int v = sorted_cand[i];
        bool placed = false;
        for (int c = 0; c < color_classes.size(); c++) {
            bool conflict = false;
            for (int j = 0; j < color_classes[c].size(); j++) {
                int u = color_classes[c][j];
                if (adj[u][v]) { conflict = true; break; }
            }
            if (!conflict) {
                color_classes[c].push_back(v);
                placed = true;
                break;
            }
        }
        if (!placed) {
            vector<int> new_class;
            new_class.push_back(v);
            color_classes.push_back(new_class);
        }
    }
    int U_color = 0;
    for (int c = 0; c < color_classes.size(); c++)
        U_color += profit[color_classes[c][0]];
    return U_color;
}

bool compare_by_efficiency(int a, int b) {
    return (double)profit[a] / cost[a] > (double)profit[b] / cost[b];
}

double resource_bound(const vector<int>& cand, int remaining_budget) {
    vector<int> sorted_cand = cand;
    sort(sorted_cand.begin(), sorted_cand.end(), compare_by_efficiency);
    double U_knap = 0.0;
    int budget_left = remaining_budget;
    for (int i = 0; i < sorted_cand.size(); i++) {
        int v = sorted_cand[i];
        if (cost[v] <= budget_left) {
            U_knap += profit[v];
            budget_left -= cost[v];
        } else {
            U_knap += (double)profit[v] * budget_left / cost[v];
            break;
        }
    }
    return U_knap;
}

// FindClique — exact algorithm 1 from assignment
void find_clique(vector<int> cand, int P_curr, int W_curr, vector<int>& curr_clique) {
    // 1. structural bound
    int U_color = structural_bound(cand);
    if (P_curr + U_color <= P_max) return;
    // 2. resource bound
    double U_knap = resource_bound(cand, B - W_curr);
    if (P_curr + U_knap <= P_max) return;
    // 3. branching
    while (cand.size() > 0) {
        int v = cand.back();
        cand.pop_back();
        if (W_curr + cost[v] <= B) {
            if (P_curr + profit[v] > P_max) {
                P_max = P_curr + profit[v];
                best_clique = curr_clique;
                best_clique.push_back(v);
            }
            vector<int> next_cand;
            for (int i = 0; i < cand.size(); i++)
                if (adj[v][cand[i]])
                    next_cand.push_back(cand[i]);
            curr_clique.push_back(v);
            find_clique(next_cand, P_curr + profit[v], W_curr + cost[v], curr_clique);
            curr_clique.pop_back();
        }
    }
}

void write_output(const string& filename) {
    ofstream fout(filename);
    sort(best_clique.begin(), best_clique.end());
    fout << P_max << "\n";
    for (int i = 0; i < best_clique.size(); i++) {
        if (i > 0) fout << " ";
        fout << best_clique[i];
    }
    fout << "\n";
}

// work unit — snapshot of B&B state at some depth
struct WorkUnit {
    vector<int> cand;
    int P_curr;
    int W_curr;
    vector<int> clique;
};

vector<WorkUnit> work_units;

void generate_work_units(vector<int> cand, int P_curr, int W_curr,
                          vector<int> curr_clique, int depth) {
    // save state as work unit if depth reached or no candidates
    if (depth == 0 || cand.empty()) {
        WorkUnit wu;
        wu.cand   = cand;
        wu.P_curr = P_curr;
        wu.W_curr = W_curr;
        wu.clique = curr_clique;
        work_units.push_back(wu);
        return;
    }
    // apply bounds — if pruned, skip this branch entirely
    int U_color = structural_bound(cand);
    if (P_curr + U_color <= P_max) return;
    double U_knap = resource_bound(cand, B - W_curr);
    if (P_curr + U_knap <= P_max) return;
    // expand one level
    vector<int> cand_copy = cand;
    while (cand_copy.size() > 0) {
        int v = cand_copy.back();
        cand_copy.pop_back();
        if (W_curr + cost[v] <= B) {
            if (P_curr + profit[v] > P_max) {
                P_max = P_curr + profit[v];
                best_clique = curr_clique;
                best_clique.push_back(v);
            }
            vector<int> next_cand;
            for (int i = 0; i < cand_copy.size(); i++)
                if (adj[v][cand_copy[i]])
                    next_cand.push_back(cand_copy[i]);
            curr_clique.push_back(v);
            generate_work_units(next_cand, P_curr + profit[v],
                                 W_curr + cost[v], curr_clique, depth - 1);
            curr_clique.pop_back();
        }
    }
}

// pack work unit into flat int array for MPI sending
vector<int> serialize_wu(const WorkUnit& wu) {
    vector<int> buf;
    buf.push_back(wu.cand.size());
    for (int i = 0; i < wu.cand.size(); i++)
        buf.push_back(wu.cand[i]);
    buf.push_back(wu.P_curr);
    buf.push_back(wu.W_curr);
    buf.push_back(wu.clique.size());
    for (int i = 0; i < wu.clique.size(); i++)
        buf.push_back(wu.clique[i]);
    return buf;
}

// unpack flat int array back into work unit
WorkUnit deserialize_wu(const vector<int>& buf) {
    WorkUnit wu;
    int idx = 0;
    int cand_size = buf[idx++];
    for (int i = 0; i < cand_size; i++)
        wu.cand.push_back(buf[idx++]);
    wu.P_curr = buf[idx++];
    wu.W_curr = buf[idx++];
    int clique_size = buf[idx++];
    for (int i = 0; i < clique_size; i++)
        wu.clique.push_back(buf[idx++]);
    return wu;
}

int main(int argc, char* argv[]) {
    MPI_Init(&argc, &argv);

    int rank, num_procs;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &num_procs);

    // phase 0: rank 0 reads graph
    if (rank == 0)
        read_graph(argv[1]);

    // broadcast N, E, B
    MPI_Bcast(&N, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&E, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&B, 1, MPI_INT, 0, MPI_COMM_WORLD);

    // other ranks allocate
    if (rank != 0) {
        profit.resize(N);
        cost.resize(N);
        adj.assign(N, vector<bool>(N, false));
    }

    // broadcast profit and cost
    MPI_Bcast(profit.data(), N, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(cost.data(), N, MPI_INT, 0, MPI_COMM_WORLD);

    // flatten adj, broadcast, unflatten
    vector<int> adj_flat(N * N, 0);
    if (rank == 0) {
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++)
                adj_flat[i * N + j] = adj[i][j] ? 1 : 0;
    }
    MPI_Bcast(adj_flat.data(), N * N, MPI_INT, 0, MPI_COMM_WORLD);
    if (rank != 0) {
        for (int i = 0; i < N; i++)
            for (int j = 0; j < N; j++)
                adj[i][j] = adj_flat[i * N + j] == 1;
    }

    // phase 1: rank 0 generates work units
    // phase 1: rank 0 generates work units
    if (rank == 0) {
        vector<int> all_vertices(N);
        for (int i = 0; i < N; i++)
            all_vertices[i] = i;
        
        // sort ascending so popping from back gives highest profit first
        // high profit vertices explored first = better solutions found early = more pruning
        sort(all_vertices.begin(), all_vertices.end(), compare_by_profit);
        reverse(all_vertices.begin(), all_vertices.end());

        vector<int> curr_clique;
        int target = 4 * num_procs;

        for (int depth = 1; depth <= 5; depth++) {
            work_units.clear();
            P_max = 0;
            best_clique.clear();
            generate_work_units(all_vertices, 0, 0, curr_clique, depth);
            if ((int)work_units.size() >= target) break;
        }
    }
    // broadcast total work units and P_max found during generation
    int total_wu = 0;
    if (rank == 0) total_wu = work_units.size();
    MPI_Bcast(&total_wu, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&P_max, 1, MPI_INT, 0, MPI_COMM_WORLD);

    // phase 2: distribute work units round-robin
    vector<WorkUnit> my_work_units;

    for (int i = 0; i < total_wu; i++) {
        int target_rank = i % num_procs;

        if (rank == 0) {
            vector<int> buf = serialize_wu(work_units[i]);
            int buf_size = buf.size();
            if (target_rank == 0) {
                my_work_units.push_back(work_units[i]);
            } else {
                MPI_Send(&buf_size, 1, MPI_INT, target_rank, 0, MPI_COMM_WORLD);
                MPI_Send(buf.data(), buf_size, MPI_INT, target_rank, 1, MPI_COMM_WORLD);
            }
        } else if (rank == target_rank) {
            int buf_size;
            MPI_Recv(&buf_size, 1, MPI_INT, 0, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            vector<int> buf(buf_size);
            MPI_Recv(buf.data(), buf_size, MPI_INT, 0, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            my_work_units.push_back(deserialize_wu(buf));
        }
    }

    // phase 3: solve work units
    // all ranks loop max_count times so allreduce stays in sync
    int local_count = my_work_units.size();
    int max_count;
    MPI_Allreduce(&local_count, &max_count, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);

    for (int i = 0; i < max_count; i++) {
        if (i < (int)my_work_units.size()) {
            WorkUnit& wu = my_work_units[i];
            vector<int> clique_copy = wu.clique;
            find_clique(wu.cand, wu.P_curr, wu.W_curr, clique_copy);
        }
        // all ranks sync P_max after every work unit
        int local_P = P_max;
        int global_P;
        MPI_Allreduce(&local_P, &global_P, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
        if (global_P > P_max)
            P_max = global_P;
    }

    // phase 4: collect best result at rank 0
    int local_P = P_max;
    int global_P;
    MPI_Allreduce(&local_P, &global_P, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);

    // find lowest rank that has the best solution
    int my_best_rank = (P_max == global_P) ? rank : num_procs;
    int global_best_rank;
    MPI_Allreduce(&my_best_rank, &global_best_rank, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);

    if (rank == global_best_rank && rank != 0) {
        int clique_size = best_clique.size();
        MPI_Send(&clique_size, 1, MPI_INT, 0, 2, MPI_COMM_WORLD);
        MPI_Send(best_clique.data(), clique_size, MPI_INT, 0, 3, MPI_COMM_WORLD);
    }
    if (rank == 0 && global_best_rank != 0) {
        int clique_size;
        MPI_Recv(&clique_size, 1, MPI_INT, global_best_rank, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        best_clique.resize(clique_size);
        MPI_Recv(best_clique.data(), clique_size, MPI_INT, global_best_rank, 3, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }

    P_max = global_P;

    if (rank == 0)
        write_output(argv[2]);

    MPI_Finalize();
    return 0;
}