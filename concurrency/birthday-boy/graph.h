#ifndef GRAPH_H
#define GRAPH_H

#include <pthread.h>
#include <stdbool.h>

// Generation-based reusable barrier implementation using mutex and condition variable
typedef struct {
    pthread_mutex_t mutex;          // Serialises access to barrier state variables
    pthread_cond_t cond;            // Condition variable where non-final threads sleep
    int trip_count;                 // Total number of threads required to release the barrier
    int current_count;              // Number of threads currently waiting in this generation
    int generation;                 // Phase counter to protect against spurious wakeups and re-entry races
} CustomBarrier;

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
    int *distances;                 // Shared array tracking shortest path lengths
    Edge *edges;                    // Pointer to the shared array of all directed edges
    CustomBarrier *barrier;         // Shared synchronisation barrier for iteration boundaries
    bool *global_updated;           // Tracks if any edge relaxation occurred during the current iteration
    pthread_mutex_t *vertex_locks;  // Array of mutexes protecting individual vertex distances
    pthread_mutex_t *flag_lock;     // Mutex protecting the global_updated flag
} ThreadData;

// Thread function for concurrent Bellman-Ford shortest-path computation
void *bellman_ford_worker(void *arg);

// Blocks calling threads until all participating threads reach the barrier
int custom_barrier_wait(CustomBarrier *barrier);

#endif