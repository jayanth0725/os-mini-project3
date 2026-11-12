#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <limits.h>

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
    int input_index;
} Event;

typedef struct {
    int id;
    int arrival_time;
    int target_time;             // Determines when this thread wakes up next
    int input_index;
    int has_arrived;
    int is_approved;
    int waiting_for_stamp;       // Lets the officer know who to approve
    int stamp_received;
    int bag_ready;
    int bag_loading_in_progress; // Prevents handlers from claiming the same bag
    int bag_loaded;              // Lets the student know it is on the belt   
    int bag_collected;
} StudentData;

typedef struct {
    int time;
    int input_index;
    int has_arrived;
} OfficerVisit;

typedef struct {
    int global_time;
    int active_threads;             // Number of threads executing in the current time step
    int total_students;
    int students_finished;          // Track how many students have fully exited the airport

    // Resource Counters
    int scanners_in_use;
    int bags_on_belt;
    int simulation_finished;
    int handlers_waiting_for_bags;
    int handlers_waiting_for_belt;
    int students_waiting_bag;

    // Hall State
    int students_in_hall;
    int officer_in_hall;
    int officer_waiting_for_scans;  // To prevent phantom signals
    int students_waiting_hall;
    int students_waiting_scanner;
    int students_ready_for_approval;

    // Officer arrival tracking
    OfficerVisit* officer_visits;
    int num_officer_arrivals;
    int current_officer_visits;

    // Target times for non-student actors to track active_threads
    int officer_target_time;
    int handler1_target_time;
    int handler2_target_time;

    // Synchronisation Primitives
    pthread_mutex_t lock;
    pthread_cond_t clock_cv;
    pthread_cond_t arrival_cv;
    pthread_cond_t main_cv;         // Coordinator waits on this
    pthread_cond_t scanner_cv;
    pthread_cond_t officer_cv;
    pthread_cond_t belt_cv;
    pthread_cond_t bag_ready_cv;
    pthread_cond_t stamp_cv;
    pthread_cond_t bag_loaded_cv;
    pthread_cond_t scans_done_cv;

    StudentData* students;
} GlobalState;

GlobalState state;

// Thread routines

void* student_routine(void* arg) {
    StudentData* self = (StudentData*)arg;
    pthread_mutex_lock(&state.lock);

    // Initial wait for arrival time
    while (state.global_time < self->target_time) {
        pthread_cond_wait(&state.clock_cv, &state.lock);
    }

    // Enforce input line ordering for actors arriving at the same timestamp
    int can_arrive = 0;
    while (!can_arrive) {
        can_arrive = 1;
        // Wait until all preceding students with the same arrival time have arrived
        for (int i = 1; i <= state.total_students; i++) {
            if (state.students[i].arrival_time == self->arrival_time && state.students[i].input_index < self->input_index && !state.students[i].has_arrived) {
                can_arrive = 0;
                break;
            }
        }
        // Wait until any preceding officer visit at the same arrival time has arrived
        if (can_arrive) {
            for (int i = 0; i < state.num_officer_arrivals; i++) {
                if (state.officer_visits[i].time == self->arrival_time && state.officer_visits[i].input_index < self->input_index && !state.officer_visits[i].has_arrived) {
                    can_arrive = 0;
                    break;
                }
            }
        }
        if (!can_arrive) {
            pthread_cond_wait(&state.arrival_cv, &state.lock);
        }
    }
    self->has_arrived = 1;
    pthread_cond_broadcast(&state.arrival_cv);

    // Try to enter the hall. Block if the officer is currently inside.
    while (state.officer_in_hall) {
        state.students_waiting_hall++;
        self->target_time = -1; // Suspend from clock fast-forwarding

        state.active_threads--;
        pthread_cond_signal(&state.main_cv);

        pthread_cond_wait(&state.officer_cv, &state.lock);
        // Eager decrement applied by officer
    }

    // Enter the hall
    state.students_in_hall++;
    printf("%d Student %d enters\n", state.global_time, self->id);

    // Time-Step: Entering takes 1 time unit
    self->target_time = state.global_time + 1;
    state.active_threads--;
    pthread_cond_signal(&state.main_cv);
    while (state.global_time < self->target_time) {
        pthread_cond_wait(&state.clock_cv, &state.lock);
    }

    // Try to acquire a passport scanner
    while (state.scanners_in_use == MAX_SCANNERS) {
        state.students_waiting_scanner++;
        self->target_time = -1;

        state.active_threads--;
        pthread_cond_signal(&state.main_cv);

        pthread_cond_wait(&state.scanner_cv, &state.lock);
        // Eager decrement applied by releaser
    }

    // Acquire scanner and execute scan
    state.scanners_in_use++;
    printf("%d Student %d scans passport\n", state.global_time, self->id);

    // Time-Step transition: Scan takes 2 time units
    self->target_time = state.global_time + 2;
    state.active_threads--;
    pthread_cond_signal(&state.main_cv);

    while (state.global_time < self->target_time) {
        pthread_cond_wait(&state.clock_cv, &state.lock);
    }

    // Release scanner and perform thread handoff if someone is waiting
    state.scanners_in_use--;
    if (state.students_waiting_scanner > 0) {
        state.students_waiting_scanner--;       // Eager decrement
        state.active_threads++;
        pthread_cond_signal(&state.scanner_cv); // Wake exactly one waiting student
    }

    // Wait for the immigration officer to approve the batch
    self->waiting_for_stamp = 1;
    state.students_ready_for_approval++;

    // Only handoff to the officer if they are actually blocked waiting for this routine
    if (state.officer_waiting_for_scans && state.students_ready_for_approval == state.students_in_hall) {
        state.officer_waiting_for_scans = 0; // Eager reset to prevent double-signals
        state.active_threads++;
        pthread_cond_signal(&state.scans_done_cv);
    }

    while (!self->is_approved) {
        self->target_time = -1;
        state.active_threads--;
        pthread_cond_signal(&state.main_cv);

        pthread_cond_wait(&state.stamp_cv, &state.lock);
        // Officer increments active_threads for all approved students
    }
    self->waiting_for_stamp = 0;

    printf("%d Student %d receives stamp\n", state.global_time, self->id);

    // Time-Step: Receiving stamp takes 1 unit time
    self->target_time = state.global_time + 1;
    state.active_threads--;
    pthread_cond_signal(&state.main_cv);
    while (state.global_time < self->target_time) {
        pthread_cond_wait(&state.clock_cv, &state.lock);
    }

    // Trigger handlers to start looking for this bag
    self->bag_ready = 1;
    if (state.handlers_waiting_for_bags > 0) {
        state.handlers_waiting_for_bags--;        // Eager decrement
        state.active_threads++;
        pthread_cond_signal(&state.bag_ready_cv); // Wake up exactly one handler
    }

    // Leave the hall
    printf("%d Student %d leaves hall\n", state.global_time, self->id);
    state.students_in_hall--;

    // Time-Step transition for leaving hall
    self->target_time = state.global_time + 1;
    state.active_threads--;
    pthread_cond_signal(&state.main_cv);
    while (state.global_time < self->target_time) {
        pthread_cond_wait(&state.clock_cv, &state.lock);
    }

    // Wait for bag on belt
    while (!self->bag_loaded) {
        state.students_waiting_bag++;   // Moved inside loop for eager re-registration
        self->target_time = -1;
        state.active_threads--;
        pthread_cond_signal(&state.main_cv);

        pthread_cond_wait(&state.bag_loaded_cv, &state.lock);
        // Eager decrement applied by handler broadcast
    }

    // Collect bag
    printf("%d Student %d collects bag\n", state.global_time, self->id);

    // Time-Step: Collecting bag takes 1 time unit
    self->target_time = state.global_time + 1;
    state.active_threads--;
    pthread_cond_signal(&state.main_cv);
    while (state.global_time < self->target_time) {
        pthread_cond_wait(&state.clock_cv, &state.lock);
    }

    // Collection complete: free the belt slot for handlers
    state.bags_on_belt--;
    if (state.handlers_waiting_for_belt > 0) {
        state.handlers_waiting_for_belt--; // Eager decrement
        state.active_threads++;
        pthread_cond_signal(&state.belt_cv);
    }

    // Exit airport
    state.students_finished++;
    state.active_threads--;
    pthread_cond_signal(&state.main_cv);

    pthread_mutex_unlock(&state.lock);
    return NULL;
}

void* officer_routine(void* arg) {
    (void)arg;
    pthread_mutex_lock(&state.lock);

    while (state.current_officer_visits < state.num_officer_arrivals) {
        // Wait for arrival
        while (state.global_time < state.officer_target_time) {
            pthread_cond_wait(&state.clock_cv, &state.lock);
        }

        // Enforce input line ordering for officer visit against same-timestamp student arrivals
        int my_time = state.officer_visits[state.current_officer_visits].time;
        int my_idx = state.officer_visits[state.current_officer_visits].input_index;

        int can_arrive = 0;
        while (!can_arrive) {
            can_arrive = 1;
            // Wait until all preceding students with the same arrival time have arrived
            for (int i = 1; i <= state.total_students; i++) {
                if (state.students[i].arrival_time == my_time && state.students[i].input_index < my_idx && !state.students[i].has_arrived) {
                    can_arrive = 0;
                    break;
                }
            }
            if (!can_arrive) {
                pthread_cond_wait(&state.arrival_cv, &state.lock);
            }
        }
        state.officer_visits[state.current_officer_visits].has_arrived = 1;
        pthread_cond_broadcast(&state.arrival_cv);

        // Lock the hall and enter
        state.officer_in_hall = 1;
        printf("%d Immigration officer 1 enters\n", state.global_time);

        // Time-Step: Entering takes 1 time unit
        state.officer_target_time = state.global_time + 1;
        state.active_threads--;
        pthread_cond_signal(&state.main_cv);
        while (state.global_time < state.officer_target_time) {
            pthread_cond_wait(&state.clock_cv, &state.lock);
        }

        // Wait for all students in the hall to finish scanning
        state.officer_waiting_for_scans = 1;
        while (state.students_ready_for_approval < state.students_in_hall) {
            state.officer_target_time = -1;
            state.active_threads--;
            pthread_cond_signal(&state.main_cv);

            pthread_cond_wait(&state.scans_done_cv, &state.lock);
        }

        // Approve batch
        printf("%d Immigration officer 1 approves\n", state.global_time);

        // Time-Step: Approving takes 1 time unit
        state.officer_target_time = state.global_time + 1;
        state.active_threads--;
        pthread_cond_signal(&state.main_cv);
        while (state.global_time < state.officer_target_time) {
            pthread_cond_wait(&state.clock_cv, &state.lock);
        }

        // Wake up approved students and reset
        int approved_count = 0;
        for (int i = 1; i <= state.total_students; i++) {
            if (state.students[i].waiting_for_stamp && !state.students[i].is_approved) {
                state.students[i].is_approved = 1;
                approved_count++;
            }
        }

        if (approved_count > 0) {
            state.active_threads += approved_count;
            pthread_cond_broadcast(&state.stamp_cv);
        }
        state.students_ready_for_approval -= approved_count;

        // Leave the hall: action starts now (takes 1 time unit)
        printf("%d Immigration officer 1 leaves\n", state.global_time);

        // Time-Step: Leaving takes 1 time unit
        state.officer_target_time = state.global_time + 1;
        state.active_threads--;
        pthread_cond_signal(&state.main_cv);
        while (state.global_time < state.officer_target_time) {
            pthread_cond_wait(&state.clock_cv, &state.lock);
        }

        // Officer has now left the hall: unlock it for waiting students
        state.officer_in_hall = 0;

        if (state.students_waiting_hall > 0) {
            state.active_threads += state.students_waiting_hall;
            state.students_waiting_hall = 0; // Eager decrement for broadcast
            pthread_cond_broadcast(&state.officer_cv);
        }

        // Setup next visit
        state.current_officer_visits++;
        if (state.current_officer_visits < state.num_officer_arrivals) {
            state.officer_target_time = state.officer_visits[state.current_officer_visits].time;
        } else {
            state.officer_target_time = -1; // No more visits
        }

        // Yield for the completion of this visit
        state.active_threads--;
        pthread_cond_signal(&state.main_cv);
    }

    pthread_mutex_unlock(&state.lock);
    return NULL;
}

void* handler_routine(void* arg) {
    int id = *(int*)arg;    
    pthread_mutex_lock(&state.lock);

    // Handlers loop indefinitely, waiting for bags to load. Since their target_time is initially -1, the main thread does not wait for them.
    while (1) {
        if (state.simulation_finished)
            break;
        
        // Find a bag to load
        int target_student_id = -1;
        for (int i = 1; i <= state.total_students; i++) {
            if (state.students[i].bag_ready && !state.students[i].bag_loading_in_progress && !state.students[i].bag_loaded) {
                target_student_id = i;
                state.students[i].bag_loading_in_progress = 1; // Claim the bag
                break;
            }
        }

        if (target_student_id == -1) {
            state.handlers_waiting_for_bags++;

            // Yield the active thread count before sleeping indefinitely
            state.active_threads--;
            pthread_cond_signal(&state.main_cv);

            pthread_cond_wait(&state.bag_ready_cv, &state.lock);
            // Eager decrement applied by student
            continue; // Loop back to check simulation_finished and find a bag
        }

        // Thread handoff: Wait for belt space
        while (state.bags_on_belt == MAX_BELT_CAPACITY) {
            state.handlers_waiting_for_belt++;
            state.active_threads--;
            pthread_cond_signal(&state.main_cv);

            pthread_cond_wait(&state.belt_cv, &state.lock);
            // Eager decrement applied by student
            if (state.simulation_finished)
                break;
        }

        if (state.simulation_finished)
            break;

        // Load the bag (action starts now, takes 1 time unit)
        printf("%d Baggage handler %d loads bag for Student %d\n", state.global_time, id, state.students[target_student_id].id);
        state.bags_on_belt++;

        // Time-Step: Loading takes 1 time unit 
        int *my_target = (id == 1) ? &state.handler1_target_time : &state.handler2_target_time;
        *my_target = state.global_time + 1;

        state.active_threads--;
        pthread_cond_signal(&state.main_cv);
        while (state.global_time < *my_target) {
            pthread_cond_wait(&state.clock_cv, &state.lock);    
        }
        *my_target = -1; // Reset target time so that it will be ignored by the fast-forward logic

        // Loading is now complete: bag is on the belt
        state.students[target_student_id].bag_loaded = 1;

        // Thread handoff: Wake up all students waiting for a bag
        if (state.students_waiting_bag > 0) {
            state.active_threads += state.students_waiting_bag;
            state.students_waiting_bag = 0; // Eager decrement for broadcast
            pthread_cond_broadcast(&state.bag_loaded_cv);
        }
    }

    pthread_mutex_unlock(&state.lock);
    return NULL;
}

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
        events[i].input_index = i;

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
    state.officer_visits = malloc(state.num_officer_arrivals * sizeof(OfficerVisit));
    state.current_officer_visits = 0;

    int officer_idx = 0;

    // Second Pass: Populate global state sequentially to safely support arbitrary student IDs
    int student_idx = 1;
    for (int i = 0; i < N; i++) {
        if (events[i].type == STUDENT) {
            state.students[student_idx].id = events[i].id;
            state.students[student_idx].arrival_time = events[i].time;
            state.students[student_idx].target_time = events[i].time;   // Initial wake up time

            state.students[student_idx].input_index = events[i].input_index;
            state.students[student_idx].has_arrived = 0;
            student_idx++;
        } else if (events[i].type == OFFICER) {
            state.officer_visits[officer_idx].time = events[i].time;
            state.officer_visits[officer_idx].input_index = events[i].input_index;
            state.officer_visits[officer_idx].has_arrived = 0;
            officer_idx++;
        }
    }

    // Sort officer visits chronologically to handle unordered input timestamps
    for (int i = 0; i < state.num_officer_arrivals - 1; i++) {
        for (int j = 0; j < state.num_officer_arrivals - i - 1; j++) {
            if (state.officer_visits[j].time > state.officer_visits[j + 1].time) {
                OfficerVisit temp = state.officer_visits[j];
                state.officer_visits[j] = state.officer_visits[j + 1];
                state.officer_visits[j + 1] = temp;
            }
        }
    }

    // Set the officer's first target time (if they exist in the input)
    if (state.num_officer_arrivals > 0) {
        state.officer_target_time = state.officer_visits[0].time;
    } else {
        state.officer_target_time = -1;
    }

    // Clean up temporary events array
    free(events);

    // Initialise synchronisation primitives
    pthread_mutex_init(&state.lock, NULL);
    pthread_cond_init(&state.clock_cv, NULL);
    pthread_cond_init(&state.arrival_cv, NULL);
    pthread_cond_init(&state.main_cv, NULL);
    pthread_cond_init(&state.scanner_cv, NULL);
    pthread_cond_init(&state.officer_cv, NULL);
    pthread_cond_init(&state.belt_cv, NULL);
    pthread_cond_init(&state.bag_ready_cv, NULL);
    pthread_cond_init(&state.stamp_cv, NULL);
    pthread_cond_init(&state.bag_loaded_cv, NULL);
    pthread_cond_init(&state.scans_done_cv, NULL);

    state.simulation_finished = 0;
    state.handlers_waiting_for_bags = 0;
    state.handlers_waiting_for_belt = 0;
    state.students_waiting_bag = 0;

    state.global_time = -1;
    state.active_threads = 0;
    state.students_finished = 0;

    // Handlers are active continuously, set to -1 until their threads start
    state.handler1_target_time = -1;
    state.handler2_target_time = -1;

    // Allocate thread arrays
    pthread_t* student_threads = malloc((state.total_students + 1) * sizeof(pthread_t));
    pthread_t officer_thread;
    pthread_t handler_threads[2];

    // Spawn student threads
    for (int i = 1; i <= state.total_students; i++) {
        pthread_create(&student_threads[i], NULL, student_routine, &state.students[i]);
    }

    // Spawn officer thread if applicable
    if (state.num_officer_arrivals > 0) {
        pthread_create(&officer_thread, NULL, officer_routine, NULL);
    }

    // Spawn baggage handler threads
    int h1_id = 1, h2_id = 2;
    state.active_threads += 2; // Give initial tickets for their startup yield
    pthread_create(&handler_threads[0], NULL, handler_routine, &h1_id);
    pthread_create(&handler_threads[1], NULL, handler_routine, &h2_id);

    pthread_mutex_lock(&state.lock);

    // Run coordinator until all students finish and all scheduled officer visits complete
    while (state.students_finished < state.total_students || state.current_officer_visits < state.num_officer_arrivals) {
        // Wait until all threads running in the current tick finish their actions
        while (state.active_threads > 0) {
            pthread_cond_wait(&state.main_cv, &state.lock);
        }

        // Fast-forward logic: Find the nearest target_time in the future
        int next_wake_time = INT_MAX;

        for (int i = 1; i <= state.total_students; i++) {
            if (state.students[i].target_time > state.global_time && state.students[i].target_time < next_wake_time) {
                next_wake_time = state.students[i].target_time;
            }
        }

        if (state.officer_target_time > state.global_time && state.officer_target_time < next_wake_time)
            next_wake_time = state.officer_target_time;
        if (state.handler1_target_time > state.global_time && state.handler1_target_time < next_wake_time)
            next_wake_time = state.handler1_target_time;
        if (state.handler2_target_time > state.global_time && state.handler2_target_time < next_wake_time)
            next_wake_time = state.handler2_target_time;
        
        // Jump directly to the next event if it is more than 1 tick away
        if (next_wake_time != INT_MAX && next_wake_time > state.global_time + 1) {
            state.global_time = next_wake_time;
        } else {
            state.global_time++;
        }

        // Recalculate active threads for the new time step
        state.active_threads = 0;
        for (int i = 1; i <= state.total_students; i++) {
            if (state.students[i].target_time == state.global_time) {
                state.active_threads++;
            }
        }

        if (state.officer_target_time == state.global_time)
            state.active_threads++;
        if (state.handler1_target_time == state.global_time)
            state.active_threads++;
        if (state.handler2_target_time == state.global_time)
            state.active_threads++;
        
        pthread_cond_broadcast(&state.clock_cv);
    }
    
    // Simulation finished: shut down background threads
    state.simulation_finished = 1;
    pthread_cond_broadcast(&state.bag_ready_cv);
    pthread_cond_broadcast(&state.belt_cv);

    pthread_mutex_unlock(&state.lock);

    // Join all threads
    for (int i = 1; i <= state.total_students; i++) {
        pthread_join(student_threads[i], NULL);
    }
    if (state.num_officer_arrivals > 0) {
        pthread_join(officer_thread, NULL);
    }
    pthread_join(handler_threads[0], NULL);
    pthread_join(handler_threads[1], NULL);

    // Clean up allocated thread array
    free(student_threads);

    // Clean up persistent state arrays
    free(state.students);
    free(state.officer_visits);

    // Clean up all the synchronisation primitives
    pthread_mutex_destroy(&state.lock);
    pthread_cond_destroy(&state.clock_cv);
    pthread_cond_destroy(&state.arrival_cv);
    pthread_cond_destroy(&state.main_cv);
    pthread_cond_destroy(&state.scanner_cv);
    pthread_cond_destroy(&state.officer_cv);
    pthread_cond_destroy(&state.belt_cv);
    pthread_cond_destroy(&state.bag_ready_cv);
    pthread_cond_destroy(&state.stamp_cv);
    pthread_cond_destroy(&state.bag_loaded_cv);
    pthread_cond_destroy(&state.scans_done_cv);

    return EXIT_SUCCESS;
}