#include <omp.h>
#include <iostream>
#include <chrono>
#include <vector>
#include <climits>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <thread>

using namespace std;
#define SHOW_REC_CNT 0
#define SHOW_GENERATED_STATES 0

#define NUM_OF_THREADS 48
#define EXPERIMENTAL_CONSTANT_FOR_GENERATING_STATES 8

#if SHOW_REC_CNT
int recursionCnt = 0;
#endif
int best = INT_MAX;
int bestCnt = 0;

struct State {
    State(int initVertex,
        vector<int> stateVector,
        int subsetXSize,
        int subsetYSize,
        int cutWeight) :
        initVertex(initVertex), stateVector(stateVector), subsetXSize(subsetXSize), subsetYSize(subsetYSize), cutWeight(cutWeight)
    {
    }
    int initVertex;
    vector<int> stateVector;
    int subsetXSize;
    int subsetYSize;
    int cutWeight;
};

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

        vector<State> states = getStates();
#if SHOW_GENERATED_STATES
        for (auto& state : states) {
            cout << state.initVertex << ", ";
            for (int i = 0; i < state.stateVector.size(); ++i) {
                cout << state.stateVector[i] << " ";
            }
            cout << ", ";
            cout << state.subsetXSize << " " << state.subsetYSize << " " << state.cutWeight << endl;
        }
#endif
#pragma omp parallel for
        for (auto& state : states) {
            dfs(state.initVertex, state.stateVector.data(), state.subsetXSize, state.subsetYSize, state.cutWeight);
        }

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
    void generateCombinationsHelper(int length, vector<int>& current, vector<vector<int>>& result) {
        // If current combination is done add to result array
        if (current.size() == length) {
            result.push_back(current);
            return;
        }

        // Force first to be from X subset
        if (current.empty()) {
            current.push_back(0);
            generateCombinationsHelper(length, current, result);
            current.pop_back();
        }
        else {
            // Try adding 0
            current.push_back(0);
            generateCombinationsHelper(length, current, result);
            // Backtrack
            current.pop_back();

            // Try adding 1
            current.push_back(1);
            generateCombinationsHelper(length, current, result);
            // Backtrack
            current.pop_back();
        }
    }

    // Generator of 0,1 combinations, each combination should have length
    vector<vector<int>> generateCombinations(int length) {
        vector<vector<int>> result;
        vector<int> current;
        generateCombinationsHelper(length, current, result);
        return result;
    }

    int determineSingleCombinationLen() {
        // Number of threads what processor has
        unsigned int numThreads = omp_get_num_threads();
#if SHOW_GENERATED_STATES
        cout << "numOfThreads " << to_string(numThreads) << endl;
#endif
        // We want to go for at least thread len worth of combinations 
        // Multiply with some constant, so we have more tasks than threads - so threads that are done, can pick up some more of tasks
        double desiredTotalCombinations = numThreads * EXPERIMENTAL_CONSTANT_FOR_GENERATING_STATES;
        // We are starting with single combination length, so it needs to be square root
        int desiredSingleCombinationLen = sqrt(desiredTotalCombinations);
#if SHOW_GENERATED_STATES
        cout << "first " << to_string(desiredSingleCombinationLen) << " generated from single state" << endl;
#endif
        return desiredSingleCombinationLen;
    }

    // Get init states for data parallelism
    vector<State> getStates() {
        int singleCombinationLen = determineSingleCombinationLen();
        int remainingVerticesCnt = vertexCnt - singleCombinationLen;

        vector<vector<int>> combinations = generateCombinations(singleCombinationLen);
        int combinationsLen = combinations.size();

        vector<State> states;
        for (const auto& comb : combinations) {
            int subsetXSize = 0;
            int subsetYSize = 0;
            int cutWeight = 0;
            vector<int> stateVector;
            // Go through generated combination
            for (int i = 0; i < singleCombinationLen; ++i) {
                // Save it to stateVector
                stateVector.push_back(comb[i]);
                // If bit is supposed to be from X set
                if (comb[i] == 0) {
                    subsetXSize++;
                    // Get cutWeight for combinations with this vertex from X with every vertex from set Y
                    for (int j = 0; j < singleCombinationLen; ++j) {
                        if (comb[j] == 1) {
                            cutWeight += matrix[i][j];
                        }
                    }
                }
                // If bit is supposed to be from Y set
                else if (comb[i] == 1) {
                    subsetYSize++;
                }
            }
            // Add remaining vertices
            for (int i = 0; i < remainingVerticesCnt; ++i) {
                stateVector.push_back(2);
            }
            states.push_back(State(singleCombinationLen, stateVector, subsetXSize, subsetYSize, cutWeight));
        }
        return states;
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
        if (currentCutWeight > best) {
            return;
        }

        // 3 BB: Lower bound of remaining vertices is greater than best
        if (getPotentialCutWeight(currentVertex, state) + currentCutWeight > best) {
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

        dfs(currentVertex + 1, state, subsetXSize + 1, subsetYSize, newCutWeightX);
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

            dfs(currentVertex + 1, state, subsetXSize, subsetYSize + 1, newCutWeightY);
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
     * Change in state from to toChange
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

    // Set threads
    int maxHWThreads = thread::hardware_concurrency();
    omp_set_num_threads(NUM_OF_THREADS > maxHWThreads ? maxHWThreads : NUM_OF_THREADS);

    // Run
    instance.solve();

    // Print
    cout << instance << endl;
    return 0;
}
