#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#define NUM_ACCOUNTS 2
#define INITIAL_BALANCE 1000.0
#define WATCHDOG_SECONDS 3

typedef struct {
    int account_id;
    double balance;
    pthread_mutex_t lock;
} Account;

typedef struct {
    int thread_id;
    int from_id;
    int to_id;
    double amount;
} TransferData;

Account accounts[NUM_ACCOUNTS];
pthread_barrier_t first_lock_barrier;

void lock_or_exit(pthread_mutex_t *mutex, int thread_id, int account_id)
{
    int result = pthread_mutex_lock(mutex);

    if (result != 0) {
        fprintf(stderr,
                "Thread %d failed to lock Account %d: %s\n",
                thread_id,
                account_id,
                strerror(result));
        exit(EXIT_FAILURE);
    }
}

void *unsafe_transfer(void *arg)
{
    TransferData *data = (TransferData *)arg;

    printf("Thread %d (%lu): transferring $%.2f from Account %d to Account %d\n",
           data->thread_id,
           (unsigned long)pthread_self(),
           data->amount,
           data->from_id,
           data->to_id);

    printf("Thread %d: attempting to lock Account %d\n",
           data->thread_id,
           data->from_id);

    lock_or_exit(
        &accounts[data->from_id].lock,
        data->thread_id,
        data->from_id
    );

    printf("Thread %d: LOCKED Account %d\n",
           data->thread_id,
           data->from_id);

    /*
     * Wait until both transfer threads hold their first lock.
     * This guarantees circular wait when each requests its second lock.
     */
    int barrier_result = pthread_barrier_wait(&first_lock_barrier);

    if (barrier_result != 0 &&
        barrier_result != PTHREAD_BARRIER_SERIAL_THREAD) {
        fprintf(stderr, "Barrier wait failed.\n");
        return NULL;
    }

    printf("Thread %d: waiting for Account %d\n",
           data->thread_id,
           data->to_id);
    fflush(stdout);

    /*
     * Neither thread can pass this point:
     * Thread 1 owns Account 0 and waits for Account 1.
     * Thread 2 owns Account 1 and waits for Account 0.
     */
    lock_or_exit(
        &accounts[data->to_id].lock,
        data->thread_id,
        data->to_id
    );

    accounts[data->from_id].balance -= data->amount;
    accounts[data->to_id].balance += data->amount;

    pthread_mutex_unlock(&accounts[data->to_id].lock);
    pthread_mutex_unlock(&accounts[data->from_id].lock);

    return NULL;
}

void *deadlock_watchdog(void *arg)
{
    (void)arg;

    sleep(WATCHDOG_SECONDS);

    printf("\n========================================\n");
    printf("DEADLOCK DETECTED\n");
    printf("========================================\n");
    printf("No transfer completed for %d seconds.\n", WATCHDOG_SECONDS);
    printf("Thread 1 holds Account 0 and waits for Account 1.\n");
    printf("Thread 2 holds Account 1 and waits for Account 0.\n");
    printf("All four Coffman conditions are present:\n");
    printf("1. Mutual exclusion\n");
    printf("2. Hold and wait\n");
    printf("3. No preemption\n");
    printf("4. Circular wait\n");
    printf("The watchdog will now terminate the demonstration.\n");

    fflush(stdout);

    /*
     * _Exit ends the demonstration without running cleanup handlers.
     * This is intentional because both worker threads are deadlocked.
     */
    _Exit(EXIT_SUCCESS);
}

int main(void)
{
    pthread_t transfer_threads[2];
    pthread_t watchdog_thread;

    TransferData transfers[2] = {
        {
            .thread_id = 1,
            .from_id = 0,
            .to_id = 1,
            .amount = 100.0
        },
        {
            .thread_id = 2,
            .from_id = 1,
            .to_id = 0,
            .amount = 50.0
        }
    };

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        accounts[i].account_id = i;
        accounts[i].balance = INITIAL_BALANCE;

        int result = pthread_mutex_init(&accounts[i].lock, NULL);

        if (result != 0) {
            fprintf(stderr,
                    "Failed to initialize Account %d mutex: %s\n",
                    i,
                    strerror(result));
            return EXIT_FAILURE;
        }
    }

    int result = pthread_barrier_init(&first_lock_barrier, NULL, 2);

    if (result != 0) {
        fprintf(stderr, "Barrier initialization failed: %s\n",
                strerror(result));
        return EXIT_FAILURE;
    }

    printf("========================================\n");
    printf("PHASE 3: DELIBERATE DEADLOCK\n");
    printf("========================================\n");
    printf("Account 0 balance: $%.2f\n", accounts[0].balance);
    printf("Account 1 balance: $%.2f\n\n", accounts[1].balance);

    result = pthread_create(
        &watchdog_thread,
        NULL,
        deadlock_watchdog,
        NULL
    );

    if (result != 0) {
        fprintf(stderr, "Failed to create watchdog: %s\n",
                strerror(result));
        return EXIT_FAILURE;
    }

    for (int i = 0; i < 2; i++) {
        result = pthread_create(
            &transfer_threads[i],
            NULL,
            unsafe_transfer,
            &transfers[i]
        );

        if (result != 0) {
            fprintf(stderr,
                    "Failed to create transfer thread %d: %s\n",
                    i + 1,
                    strerror(result));
            return EXIT_FAILURE;
        }
    }

    /*
     * These joins cannot complete because the transfer threads deadlock.
     * The watchdog terminates the demonstration after three seconds.
     */
    pthread_join(transfer_threads[0], NULL);
    pthread_join(transfer_threads[1], NULL);
    pthread_join(watchdog_thread, NULL);

    return EXIT_SUCCESS;
}
