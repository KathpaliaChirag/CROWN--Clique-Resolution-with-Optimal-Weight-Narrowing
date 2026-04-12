// CROWN — Clique Resolution with Optimal Weight Narrowing
// Chirag Kathpalia 2025MCS2098

#include <bits/stdc++.h>
#include <mpi.h>
using namespace std;

int N, E, B;
vector<int> profit, cost;
vector<vector<bool>> adj;

// P_max       — pruning bound, updated by allreduce (may contain other ranks' finds)
// local_best_P — only updated when THIS rank finds something, stays clean
// best_clique  — always in sync with local_best_P
int P_max = 0;
int local_best_P = 0;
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
    for (int i = 0; i < (int)sorted_cand.size(); i++) {
        int v = sorted_cand[i];
        bool placed = false;
        for (int c = 0; c < (int)color_classes.size(); c++) {
            bool conflict = false;
            for (int j = 0; j < (int)color_classes[c].size(); j++) {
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
    for (int c = 0; c < (int)color_classes.size(); c++)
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
    for (int i = 0; i < (int)sorted_cand.size(); i++) {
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

void find_clique(vector<int> cand, int P_curr, int W_curr, vector<int>& curr_clique) {
    int U_color = structural_bound(cand);
    if (P_curr + U_color <= P_max) return;
    double U_knap = resource_bound(cand, B - W_curr);
    if (P_curr + U_knap <= P_max) return;

    while (cand.size() > 0) {
        int v = cand.back();
        cand.pop_back();
        if (W_curr + cost[v] <= B) {
            int new_profit = P_curr + profit[v];

            // update pruning bound always (includes allreduce values)
            if (new_profit > P_max)
                P_max = new_profit;

            // update best clique only when THIS rank finds something better
            if (new_profit > local_best_P) {
                local_best_P = new_profit;
                best_clique = curr_clique;
                best_clique.push_back(v);
            }

            vector<int> next_cand;
            for (int i = 0; i < (int)cand.size(); i++)
                if (adj[v][cand[i]])
                    next_cand.push_back(cand[i]);
            curr_clique.push_back(v);
            find_clique(next_cand, new_profit, W_curr + cost[v], curr_clique);
            curr_clique.pop_back();
        }
    }
}

void write_output(const string& filename) {
    ofstream fout(filename);
    sort(best_clique.begin(), best_clique.end());
    fout << P_max << "\n";
    for (int i = 0; i < (int)best_clique.size(); i++) {
        if (i > 0) fout << " ";
        fout << best_clique[i];
    }
    fout << "\n";
}

struct WorkUnit {
    vector<int> cand;
    int P_curr;
    int W_curr;
    vector<int> clique;
};

vector<WorkUnit> work_units;

void generate_work_units(vector<int> cand, int P_curr, int W_curr,
                          vector<int> curr_clique, int depth) {
    if (depth == 0 || cand.empty()) {
        WorkUnit wu;
        wu.cand   = cand;
        wu.P_curr = P_curr;
        wu.W_curr = W_curr;
        wu.clique = curr_clique;
        work_units.push_back(wu);
        return;
    }
    int U_color = structural_bound(cand);
    if (P_curr + U_color <= P_max) return;
    double U_knap = resource_bound(cand, B - W_curr);
    if (P_curr + U_knap <= P_max) return;

    vector<int> cand_copy = cand;
    while (cand_copy.size() > 0) {
        int v = cand_copy.back();
        cand_copy.pop_back();
        if (W_curr + cost[v] <= B) {
            int new_profit = P_curr + profit[v];
            if (new_profit > P_max)
                P_max = new_profit;
            if (new_profit > local_best_P) {
                local_best_P = new_profit;
                best_clique = curr_clique;
                best_clique.push_back(v);
            }
            vector<int> next_cand;
            for (int i = 0; i < (int)cand_copy.size(); i++)
                if (adj[v][cand_copy[i]])
                    next_cand.push_back(cand_copy[i]);
            curr_clique.push_back(v);
            generate_work_units(next_cand, new_profit,
                                 W_curr + cost[v], curr_clique, depth - 1);
            curr_clique.pop_back();
        }
    }
}

vector<int> serialize_wu(const WorkUnit& wu) {
    vector<int> buf;
    buf.push_back(wu.cand.size());
    for (int i = 0; i < (int)wu.cand.size(); i++)
        buf.push_back(wu.cand[i]);
    buf.push_back(wu.P_curr);
    buf.push_back(wu.W_curr);
    buf.push_back(wu.clique.size());
    for (int i = 0; i < (int)wu.clique.size(); i++)
        buf.push_back(wu.clique[i]);
    return buf;
}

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

    MPI_Bcast(&N, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&E, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&B, 1, MPI_INT, 0, MPI_COMM_WORLD);

    if (rank != 0) {
        profit.resize(N);
        cost.resize(N);
        adj.assign(N, vector<bool>(N, false));
    }

    MPI_Bcast(profit.data(), N, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(cost.data(), N, MPI_INT, 0, MPI_COMM_WORLD);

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
    if (rank == 0) {
        vector<int> all_vertices(N);
        for (int i = 0; i < N; i++)
            all_vertices[i] = i;
        sort(all_vertices.begin(), all_vertices.end(), compare_by_profit);
        reverse(all_vertices.begin(), all_vertices.end());

        vector<int> curr_clique;
        int target = 4 * num_procs;

        for (int depth = 1; depth <= 5; depth++) {
            work_units.clear();
            P_max = 0;
            local_best_P = 0;
            best_clique.clear();
            generate_work_units(all_vertices, 0, 0, curr_clique, depth);
            if ((int)work_units.size() >= target) break;
        }
    }

    // broadcast P_max from generation to all ranks
    MPI_Bcast(&P_max, 1, MPI_INT, 0, MPI_COMM_WORLD);
    // local_best_P stays 0 on non-zero ranks — they haven't found anything yet

    int total_wu = 0;
    if (rank == 0) total_wu = work_units.size();
    MPI_Bcast(&total_wu, 1, MPI_INT, 0, MPI_COMM_WORLD);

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

    // phase 3: solve work units with global bound sharing
    int local_count = my_work_units.size();
    int max_count;
    MPI_Allreduce(&local_count, &max_count, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);

    for (int i = 0; i < max_count; i++) {
        if (i < (int)my_work_units.size()) {
            WorkUnit& wu = my_work_units[i];
            vector<int> clique_copy = wu.clique;
            find_clique(wu.cand, wu.P_curr, wu.W_curr, clique_copy);
        }
        // sync pruning bound — NOT local_best_P
        int lp = P_max, gp;
        MPI_Allreduce(&lp, &gp, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
        if (gp > P_max) P_max = gp;
    }

    // phase 4: collect best result at rank 0
    // use local_best_P — what THIS rank actually found
    int local_P = local_best_P;
    int global_P;
    MPI_Allreduce(&local_P, &global_P, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);

    // only ranks whose local_best_P == global_P claim ownership
    int my_best_rank = (local_P == global_P) ? rank : num_procs;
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