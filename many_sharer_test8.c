#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define NUM_THREADS 7
#define ITERS 100

typedef struct __attribute__((aligned(64))) {
    volatile uint64_t x;
    char pad[64 - sizeof(uint64_t)];
} shared_line_t;

static shared_line_t shared_data;
static pthread_barrier_t barrier;
static volatile uint64_t sink = 0;

void *worker(void *arg) {
    long tid = (long)arg;

    for (int iter = 0; iter < ITERS; iter++) {
        // Phase 1: all 8 threads repeatedly read the same cache line
        // This is meant to maximize the chance that many L1s hold it as sharers.
        uint64_t v = 0;
        for (int k = 0; k < 64; k++) {
            v = shared_data.x;
            sink += (v & 1);
        }

        pthread_barrier_wait(&barrier);

        // Phase 2: only one thread writes in this round
        // Writer rotates among 8 threads.
        if ((iter % NUM_THREADS) == tid) {
            shared_data.x = v + 1;
        }

        pthread_barrier_wait(&barrier);
    }

    return NULL;
}

int main() {
    pthread_t threads[NUM_THREADS];

    shared_data.x = 0;

    if (pthread_barrier_init(&barrier, NULL, NUM_THREADS) != 0) {
        perror("pthread_barrier_init");
        return 1;
    }

    for (long i = 0; i < NUM_THREADS; i++) {
        if (pthread_create(&threads[i], NULL, worker, (void *)i) != 0) {
            perror("pthread_create");
            return 1;
        }
    }

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    pthread_barrier_destroy(&barrier);

    printf("%llu\n", (unsigned long long)shared_data.x);
    return 0;
}
