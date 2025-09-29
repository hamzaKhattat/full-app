#ifndef AUTOPILOT_H
#define AUTOPILOT_H

#include <stdbool.h>
#include "db/database.h"

typedef struct {
    bool enabled;
    double performance_score;
    double current_asr;
    double target_asr;
    int current_calls;
    int target_calls;
} autopilot_status_t;

// Autopilot functions
int autopilot_init(database_t *db, int profile_id);
void autopilot_shutdown(void);
void autopilot_get_status(autopilot_status_t *status);

// Learning functions
void autopilot_learn_pattern(int hour, int calls, double asr);
void autopilot_predict_next_hour(int *predicted_calls, double *predicted_asr);

#endif
