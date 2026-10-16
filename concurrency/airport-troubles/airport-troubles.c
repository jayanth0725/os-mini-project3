#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>

#define MAX_SCANNERS 3
#define MAX_BELT_CAPACITY 2

typedef enum { 
    STUDENT,
    OFFICER,
    HANDLER
} ActorType;

typedef struct {
    int time;
    ActorType type;
    int id;
} Event;

typedef struct {
    int id;
    int arrival_time;
    int target_time;    // Determines when this thread wakes up next
    int is_approved;
    int stamp_received;
    int bag_ready;
    int bag_collected;
} StudentData;

typedef struct {
    int global_time;
    int active_threads; // Number of threads executing in the current time step
    int total_students;

    // Resource Counters
    int scanners_in_use;
    int bags_on_belt;

    // Hall State
    int students_in_hall;
    int officer_in_hall;

    // Officer arrival tracking
    int* officer_arrivals;
    int num_officer_arrivals;
    int current_officer_visits;

    // Target times for non-student actors to track active_threads
    int officer_target_time;
    int handler1_target_time;
    int handler2_target_time;

    // Synchronisation Primitives
    pthread_mutex_t lock;
    pthread_cond_t clock_cv;
    pthread_cond_t main_cv;     // Coordinator waits on this
    pthread_cond_t scanner_cv;
    pthread_cond_t officer_cv;
    pthread_cond_t belt_cv;
    pthread_cond_t bag_ready_cv;

    StudentData* students;
} GlobalState;

GlobalState state;

int main() {
    int N;

    // Parse the total number of input lines
    if (scanf("%d", &N) != 1) {
        return EXIT_FAILURE;
    }

    Event* events = malloc(N * sizeof(Event));
    state.total_students = 0;
    state.num_officer_arrivals = 0;

    // First Pass: Safely parse the input buffer and count entities
    for (int i = 0; i < N; i++) {
        char actor_word1[32];
        scanf("%d %s", &events[i].time, actor_word1);

        if (strcmp(actor_word1, "Student") == 0) {
            scanf("%d", &events[i].id);
            events[i].type = STUDENT;
            state.total_students++;
        } else if (strcmp(actor_word1, "Immigration") == 0) {
            char actor_word2[32];
            scanf("%s %d", actor_word2, &events[i].id);   // Consume the "officer" part of the string and read ID
            events[i].type = OFFICER;
            state.num_officer_arrivals++;
        }
    }

    // Allocate persistent state arrays
    state.students = calloc(state.total_students + 1, sizeof(StudentData));
    state.officer_arrivals = malloc(state.num_officer_arrivals * sizeof(int));
    state.current_officer_visits = 0;

    int officer_idx = 0;

    // Second Pass: Populate global state before freeing the temporary events buffer
    for (int i = 0; i < N; i++) {
        if (events[i].type == STUDENT) {
            int sid = events[i].id;
            state.students[sid].id = sid;
            state.students[sid].arrival_time = events[i].time;
            state.students[sid].target_time = events[i].time;   // Initial wake up time
        } else if (events[i].type == OFFICER) {
            state.officer_arrivals[officer_idx++] = events[i].time;
        }
    }

    // Set the officer's first target time (if they exist in the input)
    if (state.num_officer_arrivals > 0) {
        state.officer_target_time = state.officer_arrivals[0];
    } else {
        state.officer_target_time = -1;
    }

    // Clean up temporary events array
    free(events);

    // Clean up persistent state arrays
    free(state.students);
    free(state.officer_arrivals);

    return EXIT_SUCCESS;
}