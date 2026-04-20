#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define NUM_THREADS 7 
#define ITERS 20
#define READS_PER_PHASE 64

typedef struct __attribute__((aligned(64))) {
    volatile uint64_t x;
    char pad[64 - sizeof(uint64_t)];
} shared_line_t;

static shared_line_t shared_data;
static volatile uint64_t sink = 0;

/*
 * phase values:
 *   0 -> idle / reset
 *   1 -> all threads do shared reads
 *   2 -> exactly one chosen writer does the write
 *   3 -> iteration finished, everyone can move on
 */
static volatile int phase = 0;
static volatile int ready_count = 0;
static volatile int done_count = 0;
static volatile int writer_tid = 0;

static inline void cpu_relax(void)
{
    __asm__ volatile("" ::: "memory");
}

void *worker(void *arg)
{
    long tid = (long)arg;

    for (int iter = 0; iter < ITERS; iter++) {
        /* Announce arrival for this iteration */
        __sync_fetch_and_add(&ready_count, 1);

        /* Wait for main/read phase */
        while (phase != 1) {
            cpu_relax();
        }

        /* Phase 1: all threads repeatedly read same cache line */
        uint64_t v = 0;
        for (int k = 0; k < READS_PER_PHASE; k++) {
            v = shared_data.x;
            sink += (v & 1);
        }

        /* Report read phase done */
        __sync_fetch_and_add(&done_count, 1);

        /* Wait for write phase */
        while (phase != 2) {
            cpu_relax();
        }

        /*
         * Phase 2: only one thread writes this round.
         * Writer rotates across threads.
         */
        if (tid == writer_tid) {
            shared_data.x = (uint64_t)(iter + tid + 1);
        } else {
            /* Non-writers still touch it lightly to keep timing realistic */
            sink += (shared_data.x & 1);
        }

        /* Report write phase done */
        __sync_fetch_and_add(&done_count, 1);

        /* Wait until iteration is fully released */
        while (phase != 3) {
            cpu_relax();
        }

        /* Small touch after release */
        sink += (shared_data.x & 1);

        /*
         * Wait until controller thread resets phase back to 0
         * before starting next iteration, so counters don't mix.
         */
        while (phase != 0) {
            cpu_relax();
        }
    }

    return NULL;
}

int main(void)
{
    pthread_t threads[NUM_THREADS];

    shared_data.x = 0;

    for (long t = 0; t < NUM_THREADS; t++) {
        if (pthread_create(&threads[t], NULL, worker, (void *)t) != 0) {
            perror("pthread_create");
            return 1;
        }
    }

    for (int iter = 0; iter < ITERS; iter++) {
        /* Wait until all workers arrive */
        while (ready_count != NUM_THREADS) {
            cpu_relax();
        }

        /* Choose writer for this round */
        writer_tid = iter % NUM_THREADS;

        /* Start read-sharing phase */
        done_count = 0;
        phase = 1;

        while (done_count != NUM_THREADS) {
            cpu_relax();
        }

        /* Start single-writer phase */
        done_count = 0;
        phase = 2;

        while (done_count != NUM_THREADS) {
            cpu_relax();
        }

        /* Release iteration */
        phase = 3;

        /*
         * Give workers a little time to observe phase 3 and exit
         * their local wait loops before resetting for next round.
         */
        for (volatile int k = 0; k < 1000; k++) {
            cpu_relax();
        }

        /* Reset for next iteration */
        ready_count = 0;
        done_count = 0;
        phase = 0;
    }

    for (int t = 0; t < NUM_THREADS; t++) {
        if (pthread_join(threads[t], NULL) != 0) {
            perror("pthread_join");
            return 1;
        }
    }

    printf("%llu\n", (unsigned long long)shared_data.x);
    return 0;
}
