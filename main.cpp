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
using namespace std;

// okay so now starts work of defigning graphs 
int N,E,B;
vector<int> profit , cost;
vector<vector<bool>> adj;

// well now we will have a glocbal state 
int P_max;
vector<int> best_clique;

// okay soo first comes first idea is simpler we will de a read graph function 
void read_graph(const string& filename)
{
    ifstream fin(filename);
    fin >> N >> E >> B;
    profit.resize(N);
    cost.resize(N);
    adj.assign(N, vector<bool>(N, false));

    for(int i =0; i<N; i++)
        fin>> profit[i]>>cost[i];

    for(int i =0 ; i<E; i++)
    {
        int u,v;
        fin>>u >>v;
        adj[u][v] = true;
        adj[v][u] = true;

    }
// were added for debug task only
cout << "N=" << N << " E=" << E << " B=" << B << endl;
cout << "profit: ";
for(int i = 0; i < N; i++) cout << profit[i] << " ";
cout << endl;
}

// next function that i have in mind to write about is structural bound
// for understanding i have isused llm here what i understant so far is ver simplee and goes so 
// okay so there is the idea of independet sets invlved so in an independent set the vertices do not have an edge bw them
// now if we sorta divide graph into k such classes then from each class we can simply pick the max proofit vertex
// thus making profit as maximum 
//algo goes somehwhat here
// sort C_cand by profit descending
// for each vertex v in that order:
//     try to place v in the first color class where
//     v shares no edge with ANY existing member
//     if no class works -> create a new class for 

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
                if (adj[u][v]) {
                    conflict = true;
                    break;
                }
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
            // take vertex fully
            U_knap += profit[v];
            budget_left -= cost[v];
        } else {
            // take fractional part and stop
            U_knap += (double)profit[v] * budget_left / cost[v];
            break;
        }
    }
    
    return U_knap;
}

// FindClique(C_cand, P_curr, W_curr):
//   1. color bound -> if P_curr + U_color <= P_max -> return
//   2. knapsack bound -> if P_curr + U_knap <= P_max -> return
//   3. while C_cand not empty:
//        v = pop last from C_cand
//        if W_curr + c(v) <= B:
//            P_max = max(P_max, P_curr + p(v))
//            C_next = C_cand ∩ Neighbors(v)
//            FindClique(C_next, P_curr + p(v), W_curr + c(v))

void find_clique(vector<int> cand, int P_curr, int W_curr, vector<int> curr_clique) {
    // 1. structural bound
    int U_color = structural_bound(cand);
    if (P_curr + U_color <= P_max)
        return;
    
    // 2. resource bound
    double U_knap = resource_bound(cand, B - W_curr);
    if (P_curr + U_knap <= P_max)
        return;
    
    // 3. branching
    while (cand.size() > 0) {
        int v = cand.back();
        cand.pop_back();
        
        if (W_curr + cost[v] <= B) {
            // v is added to clique — update global best
            if (P_curr + profit[v] > P_max) {
                P_max = P_curr + profit[v];
                best_clique = curr_clique;
                best_clique.push_back(v);
            }
            
            // C_next = cand ∩ Neighbors(v)
            vector<int> next_cand;
            for (int i = 0; i < cand.size(); i++) {
                if (adj[v][cand[i]])
                    next_cand.push_back(cand[i]);
            }
            
            // recurse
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
int main(int argc, char* argv[]) {
    read_graph(argv[1]);
    
    vector<int> all_vertices(N);
    for (int i = 0; i < N; i++)
        all_vertices[i] = i;
    
    vector<int> curr_clique;
    find_clique(all_vertices, 0, 0, curr_clique);
    
    write_output(argv[2]);
    return 0;
}