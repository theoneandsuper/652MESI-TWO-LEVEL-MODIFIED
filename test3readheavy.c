#include <pthread.h>
#include <stdio.h>
#include <stdint.h>

#define NUM_ITERS 1000000
#define SHARE_EVERY 16

volatile int shared[2] = {0, 0};

void* worker(void* arg) {
    long id = (long)arg;
    int local = 0;

    for (int i = 0; i < NUM_ITERS; i++) {
        local += 1;

        // Only occasionally touch shared data.
        if ((i % SHARE_EVERY) == 0) {
            shared[id]++;
        }
    }

    // Prevent compiler from optimizing local away.
    printf("thread %ld local=%d\n", id, local);
    return NULL;
}

int main() {
    pthread_t t1, t2;

    pthread_create(&t1, NULL, worker, (void*)0);
    pthread_create(&t2, NULL, worker, (void*)1);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("shared[0]=%d shared[1]=%d\n", shared[0], shared[1]);
    return 0;
}
