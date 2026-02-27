# High-Performance Monte-Carlo Poker Engine

![C++](https://img.shields.io/badge/Language-C%2B%2B17-blue)
![License](https://img.shields.io/badge/License-MIT-green)

A pre-flop poker equity calculator utilising **low-level bit manipulation and optimisations to achieve 3M+ simulations per second on 8-core M1 Macbook Pro.

## Performance Demo
![Poker Engine Demo: Ace-King Suited against Pocket Queens](demo1.gif)

![Poker Engine Demo: Pocket Aces against Pocket Kings](demo2.gif)

![Poker Engine Demo: Ace-Queen Suited against King-Jack Off-Suit](demo3.gif)

![Poker Engine Demo: Ace-Queen Off-Suit against King-Jack Off-Suit](demo4.gif)

## Technical Highlights
- **Gosper's Hack:** Used for branchless combinatorial selection of 5-out-of-7 cards.
- **O(1) Evaluation:** Hand states encoded into 32-bit integers for single-cycle rank detection using `__builtin_ctz`.
- **Linear-Performance Scaling:** Each thread utilizes a unique seed and thread-local PRNG to eliminate mutex contention.

## Build & Run
Ensure you have `g++` installed.
```bash
make
./main
```