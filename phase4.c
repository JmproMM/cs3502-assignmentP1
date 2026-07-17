#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

#define NUM_ACCOUNTS 2
#define NUM_THREADS 4
#define TRANSFERS_PER_THREAD 1000
#define INITIAL_BALANCE 1000.0

typedef struct {
    int account_id;
    double balance;
    int transaction_count;
    pthread_mutex_t lock;
} Account;

typedef struct {
    int thread_id;
    int from_id;
    int to_id;
    double amount;
} TransferData;

Account accounts[NUM_ACCOUNTS];

void safe_transfer(TransferData *data, int operation)
{
    int first_lock;
    int second_lock;

    /*
     * All threads acquire account locks in ascending account-ID order.
     */
    if (data->from_id < data->to_id) {
        first_lock = data->from_id;
        second_lock = data->to_id;
    } else {
        first_lock = data->to_id;
        second_lock = data->from_id;
    }

    int result = pthread_mutex_lock(&accounts[first_lock].lock);

    if (result != 0) {
        fprintf(stderr,
                "Thread %d failed to lock Account %d: %s\n",
                data->thread_id,
                first_lock,
                strerror(result));
        return;
    }

    result = pthread_mutex_lock(&accounts[second_lock].lock);

    if (result != 0) {
        fprintf(stderr,
                "Thread %d failed to lock Account %d: %s\n",
                data->thread_id,
                second_lock,
                strerror(result));

        pthread_mutex_unlock(&accounts[first_lock].lock);
        return;
    }

    if (accounts[data->from_id].balance >= data->amount) {
        accounts[data->from_id].balance -= data->amount;
        accounts[data->to_id].balance += data->amount;

        accounts[data->from_id].transaction_count++;
        accounts[data->to_id].transaction_count++;

        if (operation < 2) {
            printf(
                "Thread %d: moved $%.2f from %d to %d "
                "(locked %d first, then %d)\n",
                data->thread_id,
                data->amount,
                data->from_id,
                data->to_id,
                first_lock,
                second_lock
            );
        }
    } else {
        printf("Thread %d: insufficient funds in Account %d\n",
               data->thread_id,
               data->from_id);
    }

    pthread_mutex_unlock(&accounts[second_lock].lock);
    pthread_mutex_unlock(&accounts[first_lock].lock);
}

void *transfer_thread(void *arg)
{
    TransferData *data = (TransferData *)arg;

    printf("Thread %d started. pthread ID: %lu\n",
           data->thread_id,
           (unsigned long)pthread_self());

    for (int i = 0; i < TRANSFERS_PER_THREAD; i++) {
        safe_transfer(data, i);

        if (i % 100 == 0) {
            usleep(100);
        }
    }

    printf("Thread %d completed all transfers.\n", data->thread_id);
    return NULL;
}

int main(void)
{
    pthread_t threads[NUM_THREADS];

    TransferData transfer_data[NUM_THREADS] = {
        {
            .thread_id = 1,
            .from_id = 0,
            .to_id = 1,
            .amount = 1.0
        },
        {
            .thread_id = 2,
            .from_id = 1,
            .to_id = 0,
            .amount = 1.0
        },
        {
            .thread_id = 3,
            .from_id = 0,
            .to_id = 1,
            .amount = 1.0
        },
        {
            .thread_id = 4,
            .from_id = 1,
            .to_id = 0,
            .amount = 1.0
        }
    };

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        accounts[i].account_id = i;
        accounts[i].balance = INITIAL_BALANCE;
        accounts[i].transaction_count = 0;

        int result = pthread_mutex_init(&accounts[i].lock, NULL);

        if (result != 0) {
            fprintf(stderr,
                    "Failed to initialize Account %d mutex: %s\n",
                    i,
                    strerror(result));
            return EXIT_FAILURE;
        }
    }

    printf("========================================\n");
    printf("PHASE 4: ORDERED LOCK ACQUISITION\n");
    printf("========================================\n");
    printf("Account 0 initial balance: $%.2f\n", accounts[0].balance);
    printf("Account 1 initial balance: $%.2f\n", accounts[1].balance);
    printf("Initial total:             $%.2f\n\n",
           accounts[0].balance + accounts[1].balance);

    for (int i = 0; i < NUM_THREADS; i++) {
        int result = pthread_create(
            &threads[i],
            NULL,
            transfer_thread,
            &transfer_data[i]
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

    double final_total =
        accounts[0].balance + accounts[1].balance;

    printf("\n========================================\n");
    printf("PHASE 4 RESULTS\n");
    printf("========================================\n");
    printf("Account 0 final balance: $%.2f\n", accounts[0].balance);
    printf("Account 1 final balance: $%.2f\n", accounts[1].balance);
    printf("Final combined total:    $%.2f\n", final_total);
    printf("Expected total:          $%.2f\n",
           NUM_ACCOUNTS * INITIAL_BALANCE);

    if (final_total == NUM_ACCOUNTS * INITIAL_BALANCE) {
        printf("\nSUCCESS: All threads completed without deadlock.\n");
        printf("Ordered locking removed the circular-wait condition.\n");
    } else {
        printf("\nERROR: Account total changed unexpectedly.\n");
    }

    for (int i = 0; i < NUM_ACCOUNTS; i++) {
        int result = pthread_mutex_destroy(&accounts[i].lock);

        if (result != 0) {
            fprintf(stderr,
                    "Failed to destroy Account %d mutex: %s\n",
                    i,
                    strerror(result));
        }
    }

    return EXIT_SUCCESS;
}
