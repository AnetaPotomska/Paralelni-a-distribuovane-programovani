#include <mpi.h>
#include <omp.h>
#include <iostream>
#include <chrono>
#include <vector>
#include <climits>
#include <fstream>
#include <iomanip>
#include <cmath>
#include <thread>
#include <string>

using namespace std;
#define SHOW_DEBUG_COMMUNICATION 0
#define SHOW_GENERATED_STATES 0
#define SHOW_GENERATED_STATES_DETAIL 0
#define SHOW_REC_CNT 0

#define NUM_OF_THREADS 48
#define EXPERIMENTAL_CONSTANT_FOR_GENERATING_STATES 32
#define STATE_VECTOR_SIZE 100
#define BUFFER_SIZE 1000
#if SHOW_DEBUG_COMMUNICATION
#define DEBUG_DIR "./debug/"
#endif

#if SHOW_REC_CNT
int recursionCnt = 0;
#endif
int best = INT_MAX;
int bestCnt = 0;

#pragma region Structs
struct State {
    State() {}
    State(int initVertex,
        int stateVector[STATE_VECTOR_SIZE],
        int stateVectorSize,
        int subsetXSize,
        int subsetYSize,
        int cutWeight) :
        initVertex(initVertex), stateVectorSize(stateVectorSize), subsetXSize(subsetXSize), subsetYSize(subsetYSize), cutWeight(cutWeight)
    {
        for (int i = 0; i < stateVectorSize; ++i) {
            this->stateVector[i] = stateVector[i];
        }
    }
    int initVertex;
    int stateVector[STATE_VECTOR_SIZE];
    int stateVectorSize;
    int subsetXSize;
    int subsetYSize;
    int cutWeight;
};

struct MessageWork {
    MessageWork() {}
    MessageWork(int best, int bestCnt, State state) : best(best), bestCnt(bestCnt), state(state) {}
    int best;
    int bestCnt;
    State state;
};

enum MPI_Flag { MASTER_SEND_WORK, MASTER_OUT_OF_WORK, SLAVE_FINISHED };
#pragma endregion


#pragma region Instance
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

    friend ostream& operator<<(ostream& os, Instance& instance) {
        os << "Soubor: " << instance.fileName << endl;
        os << "Hodnota n: " << instance.vertexCnt << endl;
        os << "Hodnota a: " << instance.aSubsetSize << endl;
        return os;
    }

    int vertexCnt; // n
    int aSubsetSize; // a 
    int naSubsetSize; // n - a
    vector<vector<int>> matrix;

private:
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
};
#pragma endregion

#pragma region Logger
#if SHOW_DEBUG_COMMUNICATION
class Logger {
public:
    void logToSharedFile(const string& message) const {
        ofstream logfile(sharedFileName, ios::app);
        if (logfile.is_open()) {
            string header = (rank ? "Slave " : "Master ") + to_string(rank) + ": ";
            logfile << header << message << endl;
            logfile.close();
        }
        else {
            cerr << "Error opening log file: " << filename << endl;
        }
    }

    void logToFile(const string& message) const {
        ofstream logfile(filename, ios::app);
        if (logfile.is_open()) {
            logfile << message << endl;
            logfile.close();
        }
        else {
            cerr << "Error opening log file: " << filename << endl;
        }
    }

    void registerFile(int rank) {
        this->rank = rank;
        filename = constructFileName(to_string(rank));
        sharedFileName = constructFileName("shared");

        initializeFile(filename);
        initializeFile(sharedFileName);
    }

    void initializeFile(string filename) {
        // Check if file exists and delete it
        std::ifstream logfile(filename);
        if (logfile.good()) {
            logfile.close();
            std::remove(filename.c_str());
        }

        // Create new file
        std::ofstream outfile(filename);
        outfile.close();
    }

private:
    string constructFileName(string id) const {
        return string(DEBUG_DIR) + "mpi_" + id + ".log";
    }

    string filename;
    string sharedFileName;
    int rank;
};
#endif
#pragma endregion

#pragma region Worker
class Worker {
public:
    Worker(int myRank, Instance* instance) : myRank(myRank), instance(instance) {
#if SHOW_DEBUG_COMMUNICATION
        logger.registerFile(myRank);
#endif
    }
    virtual void compute() = 0;
protected:
    Instance* instance;
#if SHOW_DEBUG_COMMUNICATION
    Logger logger;
#endif
    int myRank;
    int source;
    int destination;

    void virtual updateBestFromMsg(int msgBest, int msgBestCnt) = 0;
};
#pragma endregion

#pragma region Master
class Master : public Worker {
public:
    Master(int myRank, Instance* instance) : Worker(myRank, instance) {
    }
    virtual void compute() {
        int numOfProcesses;
        // Find out number of processes
        MPI_Comm_size(MPI_COMM_WORLD, &numOfProcesses);

        // Create vector of work for slaves
        vector<State> states = getStates();
#if SHOW_GENERATED_STATES_DETAIL
        for (auto& state : states) {
            cout << state.initVertex << ", ";
            for (int i = 0; i < state.stateVectorSize; ++i) {
                cout << state.stateVector[i] << " ";
            }
            cout << ", ";
            cout << state.subsetXSize << " " << state.subsetYSize << " " << state.cutWeight << endl;
        }
#endif

        // While there is work send single serialized work + current best to free slave
        for (int i = 0; i < states.size();) {
            auto state = states[i];
            // Wait for free slave
            int finishedMsgFlag = 0;
            MPI_Status slaveStatus;
            MPI_Iprobe(MPI_ANY_SOURCE, SLAVE_FINISHED, MPI_COMM_WORLD, &finishedMsgFlag, &slaveStatus);
            if (finishedMsgFlag) {
                // Receive if slave is finished + slave will send found best
                int slaveFoundBest[3];
                MPI_Recv(&slaveFoundBest, 3, MPI_INT, MPI_ANY_SOURCE, SLAVE_FINISHED, MPI_COMM_WORLD, &slaveStatus);
#if SHOW_DEBUG_COMMUNICATION
                logger.logToFile("received from slave " + to_string(slaveStatus.MPI_SOURCE) +
                    ": best=" + to_string(slaveFoundBest[0]) +
                    ", bestCnt=" + to_string(slaveFoundBest[1]) +
                    ", recCnt=" + to_string(slaveFoundBest[2]));
#endif
                updateBestFromMsg(slaveFoundBest[0], slaveFoundBest[1]);
#if SHOW_REC_CNT
                recursionCnt += slaveFoundBest[2];
#endif
                // Send work to this slave
                int position = 0;
                char buffer[BUFFER_SIZE];
                MessageWork msg(best, bestCnt, state);
                packSendWork(&position, buffer, msg, myRank);
#if SHOW_DEBUG_COMMUNICATION
                logger.logToFile("sending work to slave " + to_string(slaveStatus.MPI_SOURCE));
#endif
                MPI_Send(buffer, position, MPI_PACKED, slaveStatus.MPI_SOURCE, MASTER_SEND_WORK, MPI_COMM_WORLD);
                ++i;
            }
        }

        // Receive from slaves their solutions and process them
        for (source = 1; source < numOfProcesses;) {
            int finishedMsgFlag = 0;
            MPI_Iprobe(source, SLAVE_FINISHED, MPI_COMM_WORLD, &finishedMsgFlag, MPI_STATUS_IGNORE);
            if (finishedMsgFlag) {
                // Receive if slave is finished
                int slaveFoundBest[3];
                MPI_Status slaveStatus;
                MPI_Recv(&slaveFoundBest, 3, MPI_INT, source, SLAVE_FINISHED, MPI_COMM_WORLD, &slaveStatus);
#if SHOW_DEBUG_COMMUNICATION
                logger.logToFile("received solution from slave " + to_string(source) + "  with solution: best=" + to_string(slaveFoundBest[0]) +
                    ", bestCnt=" + to_string(slaveFoundBest[1]) +
                    ", recCnt=" + to_string(slaveFoundBest[2]));
#endif
                updateBestFromMsg(slaveFoundBest[0], slaveFoundBest[1]);
#if SHOW_REC_CNT
                recursionCnt += slaveFoundBest[2];
#endif
                source++;
            }
        }

        // Send termination tag to all slaves
        for (destination = 1; destination < numOfProcesses; ++destination) {
            char dummy = 'f';
            MPI_Send(&dummy, 1, MPI_CHAR, destination, MASTER_OUT_OF_WORK, MPI_COMM_WORLD);
        }
    }
private:
    void packSendWork(int* position, char* buffer, MessageWork& msg, int rank) {
        MPI_Pack(&(msg.best), 1, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);
        MPI_Pack(&(msg.bestCnt), 1, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);
        MPI_Pack(&(msg.state.initVertex), 1, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);
        MPI_Pack(&(msg.state.stateVector), STATE_VECTOR_SIZE, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);
        MPI_Pack(&(msg.state.stateVectorSize), 1, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);
        MPI_Pack(&(msg.state.subsetXSize), 1, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);
        MPI_Pack(&(msg.state.subsetYSize), 1, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);
        MPI_Pack(&(msg.state.cutWeight), 1, MPI_INT, buffer, BUFFER_SIZE, position, MPI_COMM_WORLD);

#if SHOW_DEBUG_COMMUNICATION
        logger.logToFile("packed work to send: best=" + to_string(msg.best) +
            ", bestCnt=" + to_string(msg.bestCnt) +
            ", initVertex=" + to_string(msg.state.initVertex) +
            ", stateVectorSize=" + to_string(msg.state.stateVectorSize) +
            ", subsetXSize=" + to_string(msg.state.subsetXSize) +
            ", subsetYSize=" + to_string(msg.state.subsetYSize) +
            ", cutWeight=" + to_string(msg.state.cutWeight));
#endif
    }

    void virtual updateBestFromMsg(int msgBest, int msgBestCnt) {
        if (msgBest < best) {
            best = msgBest;
            bestCnt = msgBestCnt;
        }
        else if (msgBest == best) {
            bestCnt += msgBestCnt;
        }
    }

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
        int remainingVerticesCnt = instance->vertexCnt - singleCombinationLen;

        vector<vector<int>> combinations = generateCombinations(singleCombinationLen);
        int combinationsLen = combinations.size();

        vector<State> states;
        for (const auto& comb : combinations) {
            int subsetXSize = 0;
            int subsetYSize = 0;
            int cutWeight = 0;
            int stateVector[STATE_VECTOR_SIZE];
            int stateVectorIndex = 0;
            // Go through generated combination
            for (int i = 0; i < singleCombinationLen; ++i) {
                // Save it to stateVector
                stateVector[stateVectorIndex] = comb[i];
                stateVectorIndex++;
                // If bit is supposed to be from X set
                if (comb[i] == 0) {
                    subsetXSize++;
                    // Get cutWeight for combinations with this vertex from X with every vertex from set Y
                    for (int j = 0; j < singleCombinationLen; ++j) {
                        if (comb[j] == 1) {
                            cutWeight += instance->matrix[i][j];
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
                stateVector[stateVectorIndex] = 2;
                stateVectorIndex++;
            }

            states.push_back(State(singleCombinationLen, stateVector, instance->vertexCnt, subsetXSize, subsetYSize, cutWeight));
        }
#if SHOW_GENERATED_STATES
        cout << to_string(states.size()) << " number of generated states" << endl;
#endif
        return states;
    }
};
#pragma endregion

#pragma region Slave
class Slave : public Worker {
public:
    Slave(int myRank, Instance* instance) : Worker(myRank, instance) {
        source = 0; // slaves only take msgs from master
        destination = 0; // slaves sends msgs only to master
    }
    virtual void compute() {
        bool endFlag = false;

        // Send master that slave is ready for work
        int slaveFoundBest[3];
        slaveFoundBest[0] = best;
        slaveFoundBest[1] = bestCnt;

#if SHOW_REC_CNT
        slaveFoundBest[2] = recursionCnt;
#else
        slaveFoundBest[2] = 0;
#endif
#if SHOW_DEBUG_COMMUNICATION
        logger.logToFile("sent initial ready message to master");
#endif
        MPI_Send(&slaveFoundBest, 3, MPI_INT, destination, SLAVE_FINISHED, MPI_COMM_WORLD);

        // While there isn't termination tag send
        while (!endFlag) {
            // Wait for work message
            int workMsgFlag = 0;
            MPI_Iprobe(source, MASTER_SEND_WORK, MPI_COMM_WORLD, &workMsgFlag, MPI_STATUS_IGNORE);
            if (workMsgFlag) {
                char buffer[BUFFER_SIZE];
                int position = 0;
                MessageWork msg;

                MPI_Recv(buffer, BUFFER_SIZE, MPI_PACKED, source, MASTER_SEND_WORK, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
#if SHOW_DEBUG_COMMUNICATION
                logger.logToFile("received work from master");
#endif

                // Deserialize them 
                unpackReceiveWork(&position, buffer, msg, myRank);

                // Update best
                updateBestFromMsg(msg.best, msg.bestCnt);

                // Run task parallelism
#pragma omp parallel
#pragma omp single
                dfs(msg.state.initVertex, msg.state.stateVector, msg.state.subsetXSize, msg.state.subsetYSize, msg.state.cutWeight);

                // Send found solution
                if (msg.best < best) {
                    throw logic_error("Slave cannot compute worse best than it already got.");
                }
                int slaveFoundBest[3];
                slaveFoundBest[0] = best;
                slaveFoundBest[1] = bestCnt;
#if SHOW_REC_CNT
                slaveFoundBest[2] = recursionCnt;
#else
                slaveFoundBest[2] = 0;
#endif


#if SHOW_DEBUG_COMMUNICATION
                logger.logToFile("sent results to master: best=" + to_string(slaveFoundBest[0]) +
                    ", bestCnt=" + to_string(slaveFoundBest[1]) +
                    ", recCnt=" + to_string(slaveFoundBest[2]));
#endif
                MPI_Send(&slaveFoundBest, 3, MPI_INT, destination, SLAVE_FINISHED, MPI_COMM_WORLD);
            }
            // Wait for termination message
            int terminationMsgFlag = 0;
            MPI_Iprobe(source, MASTER_OUT_OF_WORK, MPI_COMM_WORLD, &terminationMsgFlag, MPI_STATUS_IGNORE);
            if (terminationMsgFlag) {
                char dummy;
                MPI_Recv(&dummy, 1, MPI_CHAR, source, MASTER_OUT_OF_WORK, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
#if SHOW_DEBUG_COMMUNICATION
                logger.logToFile("received termination message");
#endif
                // If message has termination tag, end slave
                endFlag = true;
            }
        }
    }
private:
    void unpackReceiveWork(int* position, char* buffer, MessageWork& msg, int rank) {
        MPI_Unpack(buffer, BUFFER_SIZE, position, &msg.best, 1, MPI_INT, MPI_COMM_WORLD);
        MPI_Unpack(buffer, BUFFER_SIZE, position, &msg.bestCnt, 1, MPI_INT, MPI_COMM_WORLD);
        MPI_Unpack(buffer, BUFFER_SIZE, position, &msg.state.initVertex, 1, MPI_INT, MPI_COMM_WORLD);
        MPI_Unpack(buffer, BUFFER_SIZE, position, msg.state.stateVector, STATE_VECTOR_SIZE, MPI_INT, MPI_COMM_WORLD);
        MPI_Unpack(buffer, BUFFER_SIZE, position, &msg.state.stateVectorSize, 1, MPI_INT, MPI_COMM_WORLD);
        MPI_Unpack(buffer, BUFFER_SIZE, position, &msg.state.subsetXSize, 1, MPI_INT, MPI_COMM_WORLD);
        MPI_Unpack(buffer, BUFFER_SIZE, position, &msg.state.subsetYSize, 1, MPI_INT, MPI_COMM_WORLD);
        MPI_Unpack(buffer, BUFFER_SIZE, position, &msg.state.cutWeight, 1, MPI_INT, MPI_COMM_WORLD);

#if SHOW_DEBUG_COMMUNICATION
        logger.logToFile("unpacked received work: best=" + to_string(msg.best) +
            ", bestCnt=" + to_string(msg.bestCnt) +
            ", initVertex=" + to_string(msg.state.initVertex) +
            ", stateVectorSize=" + to_string(msg.state.stateVectorSize) +
            ", subsetXSize=" + to_string(msg.state.subsetXSize) +
            ", subsetYSize=" + to_string(msg.state.subsetYSize) +
            ", cutWeight=" + to_string(msg.state.cutWeight));
#endif
    }

    void virtual updateBestFromMsg(int msgBest, int msgBestCnt) {
        bestCnt = 0;
#if SHOW_REC_CNT
        recursionCnt = 0;
#endif
        if (msgBest < best) {
            best = msgBest;
        }
        else  if (msgBest > best) {
            throw logic_error("Slave cannot get worse best than it already computed.");
        }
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
        if (subsetXSize > instance->aSubsetSize || subsetYSize > instance->naSubsetSize) {
            return;
        }

        // 1. BB: subset X is already size of a, add remaining vertices to the other set  
        if (subsetXSize == instance->aSubsetSize) {
            int afterCutEdgeWeight = getCutEdgeWeight(state, 0);
            updateBest(afterCutEdgeWeight + currentCutWeight, state, 1);
            return;
        }
        else if (subsetYSize == instance->naSubsetSize) {
            int afterCutEdgeWeight = getCutEdgeWeight(state, 1);
            updateBest(afterCutEdgeWeight + currentCutWeight, state, 0);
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
        for (int i = 0; i < instance->vertexCnt; ++i) {
            if (state[i] == 1) {
                newCutWeightX += instance->matrix[currentVertex][i];
            }
        }
        vector<int> newState(instance->vertexCnt);
        for (int i = 0; i < instance->vertexCnt; ++i) {
            newState[i] = state[i];
        }
#pragma omp task
        dfs(currentVertex + 1, newState.data(), subsetXSize + 1, subsetYSize, newCutWeightX);
        state[currentVertex] = 2;

        // Try putting vertex in Y
        // Avoid putting first vertex to y if both subsets are supposed to be same size - it would lead to duplication of solution
        if (!(currentVertex == 0 && instance->aSubsetSize == instance->naSubsetSize)) {
            state[currentVertex] = 1;
            int newCutWeightY = currentCutWeight;
            for (int i = 0; i < instance->vertexCnt; ++i) {
                if (state[i] == 0) {
                    newCutWeightY += instance->matrix[currentVertex][i];
                }
            }
            vector<int> newState(instance->vertexCnt);
            for (int i = 0; i < instance->vertexCnt; ++i) {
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
        for (int remainingVertex = currentVertex; remainingVertex < instance->vertexCnt; ++remainingVertex) {
            potentialFromX = 0;
            potentialFromY = 0;

            for (int i = 0; i < instance->vertexCnt; ++i) {
                if (state[i] == 0) {
                    potentialFromX += instance->matrix[i][remainingVertex];
                }
                else if (state[i] == 1) {
                    potentialFromY += instance->matrix[remainingVertex][i];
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

        for (int i = 0; i < instance->vertexCnt; ++i) {
            if (state[i] == 2) {
                for (int j = 0; j < instance->vertexCnt; ++j) {
                    if (state[j] == from) {
                        newCutWeight += instance->matrix[i][j];
                    }
                }
            }
        }

        return newCutWeight;
    }

    /**
     * Update best solution or its count
     */
    void updateBest(int currentCutWeight, int state[], int changeTwosTo) {
        // Better solution found
        if (currentCutWeight < best) {
#pragma omp critical
            if (currentCutWeight < best) {
                best = currentCutWeight;
                bestCnt = 1;

#if SHOW_DEBUG_COMMUNICATION
                logUpdatedBest("new", state, changeTwosTo);
#endif
            }
        }
        // Found yet another best
        else if (currentCutWeight == best) {
#pragma omp critical
            if (currentCutWeight == best) {
                bestCnt++;


#if SHOW_DEBUG_COMMUNICATION
                logUpdatedBest("updated", state, changeTwosTo);
#endif
            }
        }
    }

#if SHOW_DEBUG_COMMUNICATION
    void logUpdatedBest(string headerMessage, int state[], int changeTwosTo) {
        string Xexample = "";
        string Yexample = "";
        for (int i = 0; i < instance->vertexCnt; i++) {
            string pos = to_string(i);
            switch (state[i]) {
            case 0: {
                Xexample += pos + ", ";
                break;
            }
            case 1: {
                Yexample += pos + ", ";
                break;
            }
            case 2: {
                if (changeTwosTo == 0) {
                    Xexample += pos + ", ";
                }
                else {
                    Yexample += pos + ", ";
                }
                break;
            }
            default: throw new logic_error("State cannot contain nothing else than 0, 1 or 2.");
            }
        }

        logger.logToSharedFile(headerMessage + " best (best: " + to_string(best) + ", bestCnt: " + to_string(bestCnt) + "):\nXexample: " + Xexample + "\nYexample: " + Yexample);
    }
#endif
};
#pragma endregion

#pragma region Solver
class Solver {
public:
    Solver(Instance* instance) : instance(instance) {}

    /**
     * Time dfs solving
     */
    void solve() {
        int myRank;

        // Find out process rank
        MPI_Comm_rank(MPI_COMM_WORLD, &myRank);

        if (myRank == 0) { // master
            // Run timer only on master
            auto start = chrono::high_resolution_clock::now();

            Master master(myRank, instance);
            master.compute();

            // End chrono
            auto end = chrono::high_resolution_clock::now();
            this->duration = chrono::duration_cast<chrono::milliseconds>(end - start).count();

            // Print
            cout << *this;
        }
        else { // slave
            Slave slave(myRank, instance);
            slave.compute();
        }
    }

    friend ostream& operator<<(ostream& os, Solver& solver) {
        os << *solver.instance;
        os << "Sekvenční čas [ms]: " << solver.duration << endl;
        os << "Sekvenční čas [s]: " << fixed << setprecision(2) << solver.duration / 1000.0 << endl;
#if SHOW_REC_CNT
        os << "# volání rek. fce: " << recursionCnt << endl;
#endif
        os << "Min. váha řezu: " << best << endl;
        os << "# řešení: " << bestCnt << endl;
        return os;
    }

private:
    Instance* instance;
    int64_t duration;
};
#pragma endregion

#pragma region Main
int main(int argc, char* argv[]) {
    // Start up MPI
    MPI_Init(&argc, &argv);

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
    omp_set_num_threads(NUM_OF_THREADS);

    // Run
    Solver solver(&instance);
    solver.solve();

    // End MPI
    MPI_Finalize();

    return 0;
}
#pragma endregion
