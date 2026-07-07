#include <omp.h>
#include <iostream>
#include <chrono>
#include <vector>
#include <climits>
#include <set>
#include <fstream>
#include <iomanip>
#include <array>
#include <thread>

using namespace std;
#define SHOW_REC_CNT 0

#define NUM_OF_THREADS 2

#if SHOW_REC_CNT
int recursionCnt = 0;
#endif
int best = INT_MAX;
int bestCnt = 0;

class Instance {
public:
    Instance(string fileName, int a) {
        aSubsetSize = a;
        this->fileName = fileName;
        loadInfoFromFile(fileName);

        if (a < 5 || a > this->vertexCnt / 2) {
            throw out_of_range("Argument a should be in bounds of: 5 <= a <= " + to_string(this->vertexCnt / 2));
        }

        naSubsetSize = vertexCnt - aSubsetSize;
    }

    /**
     * Time dfs solving
     */
    void solve() {
        auto start = chrono::high_resolution_clock::now();

        // All vertices are undecided at first
        int state[vertexCnt];
        for (int i = 0; i < vertexCnt; ++i) {
            state[i] = 2;
        }
#pragma omp parallel num_threads(NUM_OF_THREADS)
#pragma omp single
        dfs(0, state, 0, 0, 0);

        auto end = chrono::high_resolution_clock::now();
        this->duration = chrono::duration_cast<chrono::milliseconds>(end - start).count();
    }

    friend ostream& operator<<(ostream& os, Instance& instance) {
        os << "Soubor: " << instance.fileName << endl;
        os << "Hodnota n: " << instance.vertexCnt << endl;
        os << "Hodnota a: " << instance.aSubsetSize << endl;
        os << "Sekvenční čas [ms]: " << instance.duration << endl;
        os << "Sekvenční čas [s]: " << fixed << setprecision(2) << instance.duration / 1000.0 << endl;
#if SHOW_REC_CNT
        os << "# volání rek. fce: " << recursionCnt << endl;
#endif
        os << "Min. váha řezu: " << best << endl;
        os << "# řešení: " << bestCnt << endl;
        return os;
    }

private:

    int sizeOfSubset(int value, int state[]) {
        int cnt = 0;
        for (int i = 0; i < vertexCnt; ++i) {
            if (state[i] == value) {
                cnt++;
            }
        }
        return cnt;
    }
    /**
     * DFS_BB
     */
    void dfs(int currentVertex, int state[], int subsetXSize, int subsetYSize, int currentCutWeight) {
#if SHOW_REC_CNT
#pragma omp atomic update
        recursionCnt++;
#endif

        // Allowable intermediate state: Check validity of current subsets: min(|X|,|Y|) > a or |X|+|Y| > n, but X is assumed to be always of size equal to a, and Y n-a
        if (subsetXSize > aSubsetSize || subsetYSize > naSubsetSize) {
            return;
        }

        // 1. BB: subset X is already size of a, add remaining vertices to the other set  
        if (subsetXSize == aSubsetSize) {
            int afterCutEdgeWeight = getCutEdgeWeight(state, 0);
            updateBest(afterCutEdgeWeight + currentCutWeight);
            return;
        }
        else if (subsetYSize == naSubsetSize) {
            int afterCutEdgeWeight = getCutEdgeWeight(state, 1);
            updateBest(afterCutEdgeWeight + currentCutWeight);
            return;
        }

        // 2. BB: Current weight is greater than best
        if (currentCutWeight > best) { // this is optimalization issue, so we can skip it as critical section, in worse scenario the computation will just have to take longer
            return;
        }

        // 3 BB: Lower bound of remaining vertices is greater than best
        int potentialOverAllCutWeight = getPotentialCutWeight(currentVertex, state) + currentCutWeight;
        if (potentialOverAllCutWeight > best) {
            return;
        }

        // Try putting vertex in X
        state[currentVertex] = 0;
        int newCutWeightX = currentCutWeight;
        for (int i = 0; i < vertexCnt; ++i) {
            if (state[i] == 1) {
                newCutWeightX += matrix[currentVertex][i];
            }
        }
        vector<int> newState(vertexCnt);
        for (int i = 0; i < vertexCnt; ++i) {
            newState[i] = state[i];
        }
#pragma omp task
        dfs(currentVertex + 1, newState.data(), subsetXSize + 1, subsetYSize, newCutWeightX);
        state[currentVertex] = 2;

        // Try putting vertex in Y
        // Avoid putting first vertex to y if both subsets are supposed to be same size - it would lead to duplication of solution
        if (!(currentVertex == 0 && aSubsetSize == naSubsetSize)) {
            state[currentVertex] = 1;
            int newCutWeightY = currentCutWeight;
            for (int i = 0; i < vertexCnt; ++i) {
                if (state[i] == 0) {
                    newCutWeightY += matrix[currentVertex][i];
                }
            }
            vector<int> newState(vertexCnt);
            for (int i = 0; i < vertexCnt; ++i) {
                newState[i] = state[i];
            }
#pragma omp task
            dfs(currentVertex + 1, newState.data(), subsetXSize, subsetYSize + 1, newCutWeightY);
            state[currentVertex] = 2;
        }
    }

    /**
     * From remaining vertices get lower bound of possible weight gain.
     */
    int getPotentialCutWeight(int currentVertex, int state[]) {
        int potentialCutWeight = 0;
        int potentialFromX;
        int potentialFromY;
        for (int remainingVertex = currentVertex; remainingVertex < vertexCnt; ++remainingVertex) {
            potentialFromX = 0;
            potentialFromY = 0;

            for (int i = 0; i < vertexCnt; ++i) {
                if (state[i] == 0) {
                    potentialFromX += matrix[i][remainingVertex];
                }
                else if (state[i] == 1) {
                    potentialFromY += matrix[remainingVertex][i];
                }
            }
            potentialCutWeight += min(potentialFromX, potentialFromY);
        }
        return potentialCutWeight;
    }

    /**
     * Get cut weight that can be obtained if all undecided vertices were in the other set than from
     */
    int getCutEdgeWeight(int state[], int from) {
        int newCutWeight = 0;

        for (int i = 0; i < vertexCnt; ++i) {
            if (state[i] == 2) {
                for (int j = 0; j < vertexCnt; ++j) {
                    if (state[j] == from) {
                        newCutWeight += matrix[i][j];
                    }
                }
            }
        }

        return newCutWeight;
    }

    /**
     * Update best solution or its count
     */
    void updateBest(int currentCutWeight) {
        // Better solution found
        if (currentCutWeight < best) {
#pragma omp critical
            if (currentCutWeight < best) {
                best = currentCutWeight;
                bestCnt = 1;
            }
        }
        // Found yet another best
        else if (currentCutWeight == best) {
#pragma omp critical
            if (currentCutWeight == best) {
                bestCnt++;
            }
        }
    }

    /**
     * Load n and matrix from file
     */
    void loadInfoFromFile(string fileName) {
        ifstream file(fileName);
        if (!file) {
            throw runtime_error("Failed to open file: " + fileName);
        }

        file >> vertexCnt;

        if (vertexCnt < 10 || vertexCnt >= 100) {
            throw out_of_range("Vertex count read from file " + fileName + " should be in bounds: 10 <= n < 100");
        }

        matrix.resize(vertexCnt, vector<int>(vertexCnt, 0));

        for (int i = 0; i < vertexCnt; ++i) {
            for (int j = 0; j < vertexCnt; ++j) {
                file >> matrix[i][j];
            }
        }

    }

    string fileName;
    int vertexCnt; // n
    int aSubsetSize; // a 
    int naSubsetSize; // n - a
    vector<vector<int>> matrix;
    int64_t duration;
};


int main(int argc, char* argv[]) {
    // Read
    if (argc < 3) {
        cerr << "Usage: " << argv[0] << " <file_name> <a>" << endl;
        return 1;
    }
    string dataDir = "../data/";
    string fileName = argv[1];
    int a = stoi(argv[2]);
    Instance instance(dataDir + fileName, a);

    // Run
    instance.solve();

    // Print
    cout << instance << endl;
    return 0;
}
