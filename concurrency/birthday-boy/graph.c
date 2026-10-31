#include <stddef.h>
#include "graph.h"

void *bellman_ford_worker(void *arg) {
    ThreadData *data = (ThreadData *)arg;
    (void)data;

    // Bellman-Ford iteration and edge relaxation logic

    return NULL;
}