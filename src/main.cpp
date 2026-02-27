#include <iostream>
#include <cstdint>
#include <string>
#include <vector>
#include <random>
#include <algorithm>
#include <chrono>
#include <thread>
#include <vector>
#include <numeric>

typedef uint32_t Card;

// The first 13 primes assigned to ranks 0 (Deuce) through 12 (Ace)
constexpr uint32_t primes[] = {2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41};

// Helper to create a card at compile time
constexpr Card makeCard(uint32_t rank, uint32_t suit) {
    return (primes[rank]) | (rank << 8) | (suit << 12) | (1 << (16 + rank));
}

// Hand category rankings
enum HandRank {
    HIGH_CARD = 0, PAIR, TWO_PAIR, TRIPS, STRAIGHT, FLUSH, FULL_HOUSE, QUADS, STRAIGHT_FLUSH
};

enum Suit {
    CLUBS = 1,
    DIAMONDS = 2,
    HEARTS = 4,
    SPADES = 8
};
// Usage: Card p2_h2 = makeCard(11, CLUBS);

// Hand Evaluator
int evaluateHand(Card c1, Card c2, Card c3, Card c4, Card c5) {
    bool isFlush = (c1 & c2 & c3 & c4 & c5 & 0xF000) != 0;
    uint32_t ranks = (c1 | c2 | c3 | c4 | c5) >> 16;
    int uniqueRanks = __builtin_popcount(ranks);

    // PATH A: No Duplicates (Flush, Straight, High Card)
    if (uniqueRanks == 5) {
        uint32_t lsB = ranks & -ranks; 
        bool isStraight = (ranks == lsB * 31);
        
        // Wheel straight (A-2-3-4-5) tie-breaker fix: Make the 5 the highest card, not the Ace.
        if (ranks == 4111) { 
            isStraight = true;
            ranks = 15; // 15 is binary 01111 (5-high)
        }

        // We shift the Category up by 16 bits, and attach the exact ranks as the tie-breaker
        if (isFlush && isStraight) return (STRAIGHT_FLUSH << 16) | ranks;
        if (isFlush) return (FLUSH << 16) | ranks;
        if (isStraight) return (STRAIGHT << 16) | ranks;
        return (HIGH_CARD << 16) | ranks;
    }

    // PATH B: Duplicates (Pairs, Trips, etc.)
    int counts[13] = {0};
    counts[(c1 >> 8) & 0xF]++;
    counts[(c2 >> 8) & 0xF]++;
    counts[(c3 >> 8) & 0xF]++;
    counts[(c4 >> 8) & 0xF]++;
    counts[(c5 >> 8) & 0xF]++;

    int quadRank = 0, tripRank = 0, pair1Rank = 0, pair2Rank = 0;
    int kickers = 0;

    // Loop from Ace (12) down to Deuce (0) to preserve highest kickers
    for (int i = 12; i >= 0; i--) {
        if (counts[i] == 4) quadRank = i;
        else if (counts[i] == 3) tripRank = i;
        else if (counts[i] == 2) {
            if (pair1Rank == 0) pair1Rank = i;
            else pair2Rank = i;
        } else if (counts[i] == 1) {
            // Pack the kickers tightly together
            kickers = (kickers << 4) | i; 
        }
    }

    // Returns packed score
    if (quadRank) return (QUADS << 16) | (quadRank << 12) | kickers;
    if (tripRank && pair1Rank) return (FULL_HOUSE << 16) | (tripRank << 12) | (pair1Rank << 8);
    if (tripRank) return (TRIPS << 16) | (tripRank << 12) | kickers;
    if (pair1Rank && pair2Rank) return (TWO_PAIR << 16) | (pair1Rank << 12) | (pair2Rank << 8) | kickers;
    if (pair1Rank) return (PAIR << 16) | (pair1Rank << 12) | kickers;

    return (HIGH_CARD << 16) | ranks;
}

// 7-Card Evaluator
int getBest5OutOf7(Card hole1, Card hole2, Card b1, Card b2, Card b3, Card b4, Card b5) {
    Card pool[7] = {hole1, hole2, b1, b2, b3, b4, b5};
    int bestScore = 0;

    // Start with the first combination: 5 lowest bits set (binary: 0011111 = 31)
    uint32_t mask = 0b0011111; 

    // Iterate until we exceed 7 bits (1 << 7 = 128)
    while (mask < 128) { 
        Card c[5];
        uint32_t tempMask = mask;
        
        // __builtin_ctz counts trailing zeros, finding the lowest set bit's index.
        // This is executed directly in hardware, completely branchless.
        for (int i = 0; i < 5; i++) {
            int bitIndex = __builtin_ctz(tempMask); 
            c[i] = pool[bitIndex];
            
            // Brian Kernighan's trick to instantly clear the lowest set bit
            tempMask &= tempMask - 1; 
        }

        int currentScore = evaluateHand(c[0], c[1], c[2], c[3], c[4]);
        if (currentScore > bestScore) bestScore = currentScore;

        // Gosper's Hack: Compute the next permutation of 5 bits
        uint32_t lowest_bit = mask & -mask;
        uint32_t ripple = mask + lowest_bit;
        mask = (((ripple ^ mask) >> 2) / lowest_bit) | ripple;
    }

    return bestScore;
}

// Deck Builder
std::vector<Card> buildDeck(Card p1_h1, Card p1_h2, Card p2_h1, Card p2_h2) {
    std::vector<Card> deck;
    deck.reserve(48);
    for (int rank = 0; rank < 13; rank++) {
        int suits[] = {1, 2, 4, 8}; 
        for (int suit : suits) {
            Card newCard = makeCard(rank, suit);
            if (newCard != p1_h1 && newCard != p1_h2 && newCard != p2_h1 && newCard != p2_h2) {
                deck.push_back(newCard);
            }
        }
    }
    return deck;
}
// Struct to hold the local results of each thread
struct SimulationResult {
    int p1Wins = 0;
    int p2Wins = 0;
    int ties = 0;
};

// The worker function executed by each thread
void workerThread(int simsToRun, Card p1_h1, Card p1_h2, Card p2_h1, Card p2_h2, SimulationResult& result) {
    std::vector<Card> deck = buildDeck(p1_h1, p1_h2, p2_h1, p2_h2);
    
    // Thread-local random number generator to prevent race conditions
    std::random_device rd;
    std::mt19937 g(rd());

    int localP1 = 0, localP2 = 0, localTies = 0;

    for (int i = 0; i < simsToRun; i++) {
        std::shuffle(deck.begin(), deck.end(), g);
        Card b1 = deck[0], b2 = deck[1], b3 = deck[2], b4 = deck[3], b5 = deck[4];

        int p1Best = getBest5OutOf7(p1_h1, p1_h2, b1, b2, b3, b4, b5);
        int p2Best = getBest5OutOf7(p2_h1, p2_h2, b1, b2, b3, b4, b5);

        if (p1Best > p2Best) localP1++;
        else if (p2Best > p1Best) localP2++;
        else localTies++;
    }

    // Write final local tally to the shared result struct once at the end
    result.p1Wins = localP1;
    result.p2Wins = localP2;
    result.ties = localTies;
}

// Multi-threaded Monte Carlo Simulator
void runMonteCarlo(Card p1_h1, Card p1_h2, Card p2_h1, Card p2_h2, int numSimulations) {
    // Detect available hardware threads (fallback to 4 if detection fails)
    unsigned int numThreads = std::thread::hardware_concurrency();
    if (numThreads == 0) numThreads = 4; 

    int simsPerThread = numSimulations / numThreads;
    int remainingSims = numSimulations % numThreads;

    std::vector<std::thread> threads;
    std::vector<SimulationResult> results(numThreads);

    auto start_time = std::chrono::high_resolution_clock::now();

    // Spawn threads
    for (unsigned int i = 0; i < numThreads; i++) {
        // Give any leftover simulations to the last thread
        int simsToRun = simsPerThread + (i == numThreads - 1 ? remainingSims : 0);
        
        threads.push_back(std::thread(workerThread, simsToRun, p1_h1, p1_h2, p2_h1, p2_h2, std::ref(results[i])));
    }

    // Wait for all threads to finish
    for (auto& t : threads) {
        t.join();
    }

    auto end_time = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end_time - start_time;

    // Aggregate results from all threads
    int totalP1Wins = 0, totalP2Wins = 0, totalTies = 0;
    for (const auto& res : results) {
        totalP1Wins += res.p1Wins;
        totalP2Wins += res.p2Wins;
        totalTies += res.ties;
    }

    double p1Equity = (double)(totalP1Wins + (totalTies / 2.0)) / numSimulations * 100;
    double p2Equity = (double)(totalP2Wins + (totalTies / 2.0)) / numSimulations * 100;

    std::cout << "--- MULTITHREADED SIMULATION RESULTS (" << numSimulations << " runs across " << numThreads << " threads) ---\n";
    std::cout << "Player 1 Equity: " << p1Equity << "%\n";
    std::cout << "Player 2 Equity: " << p2Equity << "%\n";
    std::cout << "Time elapsed: " << elapsed.count() << " seconds\n";
    std::cout << "Simulations per second: " << (numSimulations / elapsed.count()) << "\n";
}

int main() {
    // Player 1: Ace-Queen Off-Suit
    Card p1_h1 = makeCard(12, HEARTS); 
    Card p1_h2 = makeCard(10, CLUBS); 

    // Player 2: King-Jack Off-Suit
    Card p2_h1 = makeCard(11, DIAMONDS);
    Card p2_h2 = makeCard(9, SPADES);

    std::cout << "Evaluating Ace-Queen Off-Suit vs King-Jack Off-Suit...\n";
    runMonteCarlo(p1_h1, p1_h2, p2_h1, p2_h2, 5000000);

    return 0;
}