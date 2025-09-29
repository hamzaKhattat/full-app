// include/generator/call_progress.h
#ifndef CALL_PROGRESS_H
#define CALL_PROGRESS_H

#include <stdbool.h>
#include "db/database.h"
#include "common/call_state.h"  // Use common definition

// Call progress data structure
typedef struct {
    char call_uuid[128];
    char ani[64];
    char dnis[64];
    bool answer;
    int duration;
    database_t *db;
} call_progress_data_t;

// Call statistics structure
typedef struct {
    int active_calls;
    int total_initiated;
    int total_answered;
    int total_rejected;
    double asr_actual;
} call_statistics_t;

// Functions
void* simulate_call_progress(void *arg);
void get_call_statistics(call_statistics_t *stats);
void* monitor_calls_thread(void *arg);

// Helper function for organic call behavior
bool should_answer_call(double asr_percentage, time_t current_time);

#endif // CALL_PROGRESS_H
