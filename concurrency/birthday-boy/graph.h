#ifndef GRAPH_H
#define GRAPH_H

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

// Represents a single directed edge for the Bellman-Ford graph
typedef struct {
    int src;
    int dest;
} Edge;

// Payload passed to each worker thread upon creation to avoid global variables
typedef struct {
    int start_idx;                  // Starting index of this thread's assigned edge chunk
    int end_idx;                    // Non-inclusive ending index of the edge chunk
    int V;                          // Total number of vertices in the graph
    _Atomic int *distances;         // Shared lock-free array tracking shortest path lengths
    Edge *edges;                    // Pointer to the shared array of all directed edges
    pthread_barrier_t *barrier;     // Shared synchronisation barrier for iteration boundaries
    _Atomic bool *global_updated;   // Tracks if any edge relaxation occurred during the current iteration
} ThreadData;

// Thread function for concurrent Bellman-Ford shortest-path computation
void *bellman_ford_worker(void *arg);

#endif