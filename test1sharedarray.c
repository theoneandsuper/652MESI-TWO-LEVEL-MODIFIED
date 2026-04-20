#include <stdio.h>

int main() {
    static int a[1000];

    for (int i = 0; i < 1000000; i++) {
        a[i % 1000]++;
    }

    printf("%d\n", a[0]);
    return 0;
}
