#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <string.h>

#define NUM_THREADS 4
#define TRANSACTIONS_PER_THREAD 1000
#define DEPOSIT_AMOUNT 1.0
#define INITIAL_BALANCE 1000.0

typedef struct {
    int account_id;
    double balance;
    int transaction_count;
    pthread_mutex_t lock;
} Account;

typedef struct {
    int thread_id;
} ThreadData;

Account account;

double elapsed_seconds(struct timespec start, struct timespec end)
{
    return (end.tv_sec - start.tv_sec) +
           (end.tv_nsec - start.tv_nsec) / 1000000000.0;
}

void deposit(Account *target, double amount, int thread_id, int operation)
{
    int result = pthread_mutex_lock(&target->lock);

    if (result != 0) {
        fprintf(stderr,
                "Thread %d failed to lock mutex: %s\n",
                thread_id,
                strerror(result));
        return;
    }

    /*
     * Critical section:
     * Only one thread can modify the account at a time.
     */
    double temporary_balance = target->balance;
    int temporary_count = target->transaction_count;

    usleep(10);

    temporary_balance += amount;
    temporary_count++;

    target->balance = temporary_balance;
    target->transaction_count = temporary_count;

    if (operation < 3) {
        printf("Thread %d: protected deposit %d, balance = %.2f\n",
               thread_id,
               operation + 1,
               target->balance);
    }

    result = pthread_mutex_unlock(&target->lock);

    if (result != 0) {
        fprintf(stderr,
                "Thread %d failed to unlock mutex: %s\n",
                thread_id,
                strerror(result));
    }
}

void *teller_thread(void *arg)
{
    ThreadData *data = (ThreadData *)arg;

    printf("Thread %d started. pthread ID: %lu\n",
           data->thread_id,
           (unsigned long)pthread_self());

    for (int i = 0; i < TRANSACTIONS_PER_THREAD; i++) {
        deposit(&account, DEPOSIT_AMOUNT, data->thread_id, i);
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

    account.account_id = 0;
    account.balance = INITIAL_BALANCE;
    account.transaction_count = 0;

    int result = pthread_mutex_init(&account.lock, NULL);

    if (result != 0) {
        fprintf(stderr, "Mutex initialization failed: %s\n",
                strerror(result));
        return EXIT_FAILURE;
    }

    printf("========================================\n");
    printf("PHASE 2: MUTEX-PROTECTED ACCOUNT\n");
    printf("========================================\n");

    printf("Initial balance: $%.2f\n", account.balance);
    printf("Threads: %d\n", NUM_THREADS);
    printf("Deposits per thread: %d\n", TRANSACTIONS_PER_THREAD);
    printf("Deposit amount: $%.2f\n\n", DEPOSIT_AMOUNT);

    clock_gettime(CLOCK_MONOTONIC, &start);

    for (int i = 0; i < NUM_THREADS; i++) {
        thread_data[i].thread_id = i + 1;

        result = pthread_create(
            &threads[i],
            NULL,
            teller_thread,
            &thread_data[i]
        );

        if (result != 0) {
            fprintf(stderr,
                    "Failed to create thread %d: %s\n",
                    i + 1,
                    strerror(result));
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
    printf("PHASE 2 RESULTS\n");
    printf("========================================\n");
    printf("Expected balance:       $%.2f\n", expected_balance);
    printf("Actual balance:         $%.2f\n", account.balance);
    printf("Expected transactions:  %d\n", expected_transactions);
    printf("Actual transactions:    %d\n", account.transaction_count);
    printf("Execution time:         %.6f seconds\n",
           elapsed_seconds(start, end));

    if (account.balance == expected_balance &&
        account.transaction_count == expected_transactions) {
        printf("\nSUCCESS: Mutex protection prevented lost updates.\n");
    } else {
        printf("\nERROR: The final result was incorrect.\n");
    }

    result = pthread_mutex_destroy(&account.lock);

    if (result != 0) {
        fprintf(stderr, "Mutex destruction failed: %s\n",
                strerror(result));
        return EXIT_FAILURE;
    }

    return EXIT_SUCCESS;
}
