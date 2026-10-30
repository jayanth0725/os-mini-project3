#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include "graph.h"

int main(void) {
    int V, E, N, T;

    if (scanf("%d %d %d %d", &V, &E, &N, &T) != 4) {
        return EXIT_FAILURE;
    }

    Edge *edges = malloc(2 * E * sizeof(Edge));
    if (!edges) {
        return EXIT_FAILURE;
    }

    for (int i = 0; i < E; i++) {
        int u, v;
        if (scanf("%d %d", &u, &v) != 2) {
            free(edges);
            return EXIT_FAILURE;
        }

        // Store both directions for bidirectional edges
        edges[2 * i].src = u;
        edges[2 * i].dest = v;
        edges[2 * i + 1].src = v;
        edges[2 * i + 1].dest = u;
    }

    _Atomic int *distances = malloc(V * sizeof(_Atomic int));
    if (!distances) {
        free(edges);
        return 1;
    }

    for (int i = 0; i < V; i++) {
        atomic_init(&distances[i], 1e9);
    }

    // The distance from the source node N to itself is 0
    atomic_init(&distances[N], 0);

    free(distances);
    free(edges);
    return EXIT_SUCCESS;
}