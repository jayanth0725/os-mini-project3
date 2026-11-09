#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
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

    int *distances = malloc(V * sizeof(int));
    if (!distances) {
        free(edges);
        return 1;
    }

    for (int i = 0; i < V; i++) {
        distances[i] = 1e9;
    }

    // The distance from the source node N to itself is 0
    distances[N] = 0;

    // Initialise custom barrier with T participating threads and generation counter 0
    CustomBarrier barrier;
    pthread_mutex_init(&barrier.mutex, NULL);
    pthread_cond_init(&barrier.cond, NULL);
    barrier.trip_count = T;
    barrier.current_count = 0;
    barrier.generation = 0;

    // Allocate and initialise vertex locks
    pthread_mutex_t *vertex_locks = malloc(V * sizeof(pthread_mutex_t));
    if (!vertex_locks) {
        free(distances);
        free(edges);
        pthread_mutex_destroy(&barrier.mutex);
        pthread_cond_destroy(&barrier.cond);
        return EXIT_FAILURE;
    }
    for (int i = 0; i < V; i++) {
        pthread_mutex_init(&vertex_locks[i], NULL);
    }

    // Initialise lock for the global update flag
    pthread_mutex_t flag_lock;
    pthread_mutex_init(&flag_lock, NULL);

    pthread_t *threads = malloc(T * sizeof(pthread_t));
    ThreadData *thread_args = malloc(T * sizeof(ThreadData));

    // Handle memory allocation failure
    if (!threads || !thread_args) {
        free(threads);
        free(thread_args);
        for (int i = 0; i < V; i++) {
            pthread_mutex_destroy(&vertex_locks[i]);
        }
        free(vertex_locks);
        pthread_mutex_destroy(&flag_lock);
        free(distances);
        free(edges);
        pthread_mutex_destroy(&barrier.mutex);
        pthread_cond_destroy(&barrier.cond);
        return EXIT_FAILURE;
    }

    // Determine static edge partitioning base chunk and remainder
    int total_edges = 2 * E;
    int edges_per_thread = total_edges / T;
    int remainder = total_edges % T;
    int current_edge = 0;

    bool global_updated = false;

    for (int i = 0; i < T; i++) {
        thread_args[i].start_idx = current_edge;

        // Assign the base chunk size, giving any leftover edges to the final thread
        int chunk = edges_per_thread + (i == T - 1 ? remainder : 0);

        thread_args[i].end_idx = current_edge + chunk;
        thread_args[i].V = V;
        thread_args[i].distances = distances;
        thread_args[i].edges = edges;
        thread_args[i].barrier = &barrier;
        thread_args[i].global_updated = &global_updated;
        thread_args[i].vertex_locks = vertex_locks;
        thread_args[i].flag_lock = &flag_lock;

        // Spawn the worker thread with its assigned partitioned bounds
        pthread_create(&threads[i], NULL, bellman_ford_worker, &thread_args[i]);
        current_edge += chunk;
    }

    // Suspend main thread execution until all worker threads terminate
    for (int i = 0; i < T; i++) {
        pthread_join(threads[i], NULL);
    }

    // Print the calculated shortest path distances
    for (int i = 0; i < V; i++) {
        printf("%d%s", distances[i], i == V - 1 ? "" : " ");
    }
    printf("\n");
    
    // Clean up synchronisation primitives, thread pool memory, distances, and edges
    for (int i = 0; i < V; i++) {
        pthread_mutex_destroy(&vertex_locks[i]);
    }
    free(vertex_locks);
    pthread_mutex_destroy(&flag_lock);
    pthread_mutex_destroy(&barrier.mutex);
    pthread_cond_destroy(&barrier.cond);
    free(threads);
    free(thread_args);
    free(distances);
    free(edges);
    return EXIT_SUCCESS;
}