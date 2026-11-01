#include <stddef.h>
#include "graph.h"

void *bellman_ford_worker(void *arg) {
    ThreadData *data = (ThreadData *)arg;
    int V = data->V;
    int start = data->start_idx;
    int end = data->end_idx;
    _Atomic int *distances = data->distances;
    Edge *edges = data->edges;
    pthread_barrier_t *barrier = data->barrier;
    _Atomic bool *global_updated = data->global_updated;

    for (int i = 0; i < V - 1; i++) {
        // Edge Relaxation
        for (int j = start; j < end; j++) {
            int u = edges[j].src;
            int v = edges[j].dest;
            int dist_u = atomic_load_explicit(&distances[u], memory_order_relaxed);

            if (dist_u != 1e9) {
                int new_dist = dist_u + 1; // Implicit weight of 1
                int dist_v = atomic_load_explicit(&distances[v], memory_order_relaxed);

                // Lock-free Compare-and-Swap loop
                while (new_dist < dist_v) {
                    if (atomic_compare_exchange_weak_explicit(&distances[v], &dist_v,new_dist, memory_order_relaxed, memory_order_relaxed)) {
                        atomic_store_explicit(global_updated, true, memory_order_relaxed);
                        break;
                    }
                }
            }
        }

        // Barrier 1: Wait for all threads to finish checking/relaxing edges
        int wait_status = pthread_barrier_wait(barrier);

        // Read the global flag locally before the serial thread resets it
        bool local_updated = atomic_load_explicit(global_updated, memory_order_relaxed);

        // Barrier 2: Ensure all threads have finished reading before any modifications
        pthread_barrier_wait(barrier);

        // Safely Reset Flag: Only one thread does this, after every other thread has read it
        if (wait_status == PTHREAD_BARRIER_SERIAL_THREAD) {
            atomic_store_explicit(global_updated, false, memory_order_relaxed);
        }

        // Barrier 3: Ensure the reset completes before any thread begins the next iteration
        pthread_barrier_wait(barrier);

        // Early Termination Check using the safely captured local state
        if (!local_updated) {
            break;
        }
    }

    return NULL;
}