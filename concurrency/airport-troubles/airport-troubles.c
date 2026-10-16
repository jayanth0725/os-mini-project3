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
    return 0;
}