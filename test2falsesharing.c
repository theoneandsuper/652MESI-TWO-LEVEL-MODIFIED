#include <pthread.h>
#include <stdio.h>

int a[2];

void* worker(void* arg) {
    int id = (long)arg;

    for (int i = 0; i < 1000000; i++) {
        a[id]++;
    }
    return NULL;
}

int main() {
    pthread_t t1, t2;

    pthread_create(&t1, NULL, worker, (void*)0);
    pthread_create(&t2, NULL, worker, (void*)1);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);

    printf("%d\n", a[0]);
}
