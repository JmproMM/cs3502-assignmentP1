#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>

#define NUM_THREADS 4
#define TRANSACTIONS_PER_THREAD 1000
#define DEPOSIT_AMOUNT 1.0
#define INITIAL_BALANCE 1000.0

typedef struct {
    int account_id;
    double balance;
    int transaction_count;
} Account;

typedef struct {
    int thread_id;
} ThreadData;

Account account = {
    .account_id = 0,
    .balance = INITIAL_BALANCE,
    .transaction_count = 0
};

double elapsed_seconds(struct timespec start, struct timespec end)
{
    return (end.tv_sec - start.tv_sec) +
           (end.tv_nsec - start.tv_nsec) / 1000000000.0;
}

void *teller_thread(void *arg)
{
    ThreadData *data = (ThreadData *)arg;

    printf("Thread %d started. pthread ID: %lu\n",
           data->thread_id,
           (unsigned long)pthread_self());

    for (int i = 0; i < TRANSACTIONS_PER_THREAD; i++) {
        /*
         * Intentionally unsafe read-modify-write operation.
         * Multiple threads may read the same old balance.
         */
        double temporary_balance = account.balance;
        int temporary_count = account.transaction_count;

        usleep(10);

        temporary_balance += DEPOSIT_AMOUNT;
        temporary_count++;

        account.balance = temporary_balance;
        account.transaction_count = temporary_count;

        if (i < 3) {
            printf("Thread %d: deposit %d, new observed balance = %.2f\n",
                   data->thread_id,
                   i + 1,
                   account.balance);
        }
    }

    printf("Thread %d finished.\n", data->thread_id);
    return NULL;
}

int main(void)
{
    pthread_t threads[NUM_THREADS];
    ThreadData thread_data[NUM_THREADS];
    struct timespec start;
    struct timespec end;

    printf("========================================\n");
    printf("PHASE 1: UNSYNCHRONIZED SHARED ACCOUNT\n");
    printf("========================================\n");

    printf("Initial balance: $%.2f\n", account.balance);
    printf("Threads: %d\n", NUM_THREADS);
    printf("Deposits per thread: %d\n", TRANSACTIONS_PER_THREAD);
    printf("Deposit amount: $%.2f\n\n", DEPOSIT_AMOUNT);

    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int i = 0; i < NUM_THREADS; i++) {
        thread_data[i].thread_id = i + 1;

        int result = pthread_create(
            &threads[i],
            NULL,
            teller_thread,
            &thread_data[i]
        );

        if (result != 0) {
            fprintf(stderr, "Failed to create thread %d\n", i + 1);
            return EXIT_FAILURE;
        }
    }

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    clock_gettime(CLOCK_MONOTONIC, &end);

    double expected_balance =
        INITIAL_BALANCE +
        NUM_THREADS * TRANSACTIONS_PER_THREAD * DEPOSIT_AMOUNT;

    int expected_transactions =
        NUM_THREADS * TRANSACTIONS_PER_THREAD;

    printf("\n========================================\n");
    printf("PHASE 1 RESULTS\n");
    printf("========================================\n");
    printf("Expected balance:       $%.2f\n", expected_balance);
    printf("Actual balance:         $%.2f\n", account.balance);
    printf("Expected transactions:  %d\n", expected_transactions);
    printf("Actual transactions:    %d\n", account.transaction_count);
    printf("Execution time:         %.6f seconds\n",
           elapsed_seconds(start, end));

    if (account.balance != expected_balance ||
        account.transaction_count != expected_transactions) {
        printf("\nRACE CONDITION OBSERVED\n");
        printf("Updates were lost because the account was not protected.\n");
    } else {
        printf("\nNo incorrect result appeared during this run.\n");
        printf("Run the program again to observe the race condition.\n");
    }

    return EXIT_SUCCESS;
}
