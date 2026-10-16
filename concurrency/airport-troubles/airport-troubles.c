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

    for (int i = 0; i < N; i++) {
        char actor_str[32];
        // Read the format: <time> <actor> <id>
        scanf("%d %s %d", &events[i].time, actor_str, &events[i].id);

        if (strcmp(actor_str, "Student") == 0) {
            events[i].type = STUDENT;
            state.total_students++;
        } else if (strcmp(actor_str, "Immigration") == 0) {
            char officer_str[32];
            scanf("%s", officer_str);   // Consume the "officer" part of the string
            events[i].type = OFFICER;
        }
    }

    // Allocate 1-indexed array for students for easier ID lookups
    state.students = calloc(state.total_students + 1, sizeof(StudentData));

    // Clean up temporary events array
    free(events);
    free(state.students);

    return EXIT_SUCCESS;
}