// include/generator/call_generator.h
#ifndef CALL_GENERATOR_H
#define CALL_GENERATOR_H

#include <stdbool.h>
#include <time.h>
#include "db/database.h"

// Forward declaration
typedef struct call_generator call_generator_t;

// Call parameters structure
typedef struct {
    int profile_id;
    char profile_name[128];
    
    // Duration parameters
    int acd_min;
    int acd_max;
    
    // ASR parameters
    double asr_percentage;
    
    // Call volume parameters
    int min_simultaneous_calls;
    int max_simultaneous_calls;
    int increase_rate;
    int decrease_rate;
    
    // Provider IDs
    int provider_a_id;
    int provider_b_id;
    
    // Scheduling
    bool autopilot_enabled;
    
    // Audio settings
    char audio_file[256];
    bool audio_loop;
} call_parameters_t;

// Main generator functions
call_generator_t* call_generator_create(database_t *db);
void call_generator_destroy(call_generator_t *gen);
int call_generator_start(call_generator_t *gen, call_parameters_t *params);
void call_generator_stop(call_generator_t *gen);
void call_generator_get_stats(call_generator_t *gen, int *active, int *total_hour, double *asr_actual);

// Routed call generation
int generate_routed_call(database_t *db, int profile_id, double asr, int acd_min, int acd_max);

// Thread functions
void* generator_thread_func(void *arg);
void* monitor_thread_func(void *arg);

#endif // CALL_GENERATOR_H
