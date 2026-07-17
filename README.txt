CS 3502 Project 1
Multi-Threaded Banking System

Student: Jonathan Mears

This project demonstrates four pthread phases:

Phase 1:
Multiple threads update a shared account without protection.
This causes race conditions and incorrect balances.

Phase 2:
A pthread mutex protects the shared account.
The final balance and transaction count are correct.

Phase 3:
Two threads lock two accounts in opposite orders.
This creates a deadlock.

Phase 4:
All threads lock accounts in increasing account ID order.
This prevents circular wait and resolves the deadlock.

Compile:

gcc -Wall -Wextra -pthread phase1.c -o phase1
gcc -Wall -Wextra -pthread phase2.c -o phase2
gcc -Wall -Wextra -pthread phase3.c -o phase3
gcc -Wall -Wextra -pthread phase4.c -o phase4

Run:

./phase1
./phase2
./phase3
./phase4
