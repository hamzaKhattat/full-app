#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <math.h>
#include <time.h>
#include "autopilot/autopilot.h"
#include "patterns/organic_traffic.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"

#define AUTOPILOT_INTERVAL 60  // seconds
#define LEARNING_RATE 0.1
#define PERFORMANCE_WINDOW 3600  // 1 hour

typedef struct {
    double target_asr;
    double current_asr;
    double asr_adjustment;
    
    int target_acd_min;
    int target_acd_max;
    int current_avg_duration;
    
    int target_calls;
    int current_calls;
    
    double performance_score;
    time_t last_adjustment;
} autopilot_state_t;

typedef struct {
    autopilot_state_t state;
    pthread_t autopilot_thread;
    pthread_mutex_t mutex;
    bool running;
    database_t *db;
    traffic_pattern_t *pattern;
    int profile_id;
} autopilot_context_t;

static autopilot_context_t g_autopilot = {0};

// Calculate performance score
double calculate_performance_score(autopilot_state_t *state) {
    double asr_diff = fabs(state->target_asr - state->current_asr) / 100.0;
    double acd_target = (state->target_acd_min + state->target_acd_max) / 2.0;
    double acd_diff = fabs(acd_target - state->current_avg_duration) / acd_target;
    double call_diff = fabs(state->target_calls - state->current_calls) / 
                      (double)state->target_calls;
    
    // Weighted score (ASR most important)
    double score = 1.0 - (asr_diff * 0.5 + acd_diff * 0.3 + call_diff * 0.2);
    
    if (score < 0) score = 0;
    if (score > 1) score = 1;
    
    return score;
}

// Adjust parameters based on performance
void adjust_parameters(autopilot_state_t *state) {
    // ASR adjustment using PID-like control
    double asr_error = state->target_asr - state->current_asr;
    state->asr_adjustment = asr_error * LEARNING_RATE;
    
    // If ASR is too low, might need to:
    // 1. Reduce call rate
    // 2. Improve call quality settings
    // 3. Adjust timing
    
    if (state->current_asr < state->target_asr - 5) {
        // Significant underperformance
        LOG_WARN("AUTOPILOT", "ASR underperforming: %.1f%% (target: %.1f%%)",
                state->current_asr, state->target_asr);
        
        // Reduce call rate
        if (state->target_calls > 10) {
            state->target_calls = (int)(state->target_calls * 0.95);
        }
    } else if (state->current_asr > state->target_asr + 5) {
        // Overperforming, can increase load
        state->target_calls = (int)(state->target_calls * 1.05);
    }
    
    // ACD adjustment
    if (state->current_avg_duration < state->target_acd_min) {
        // Calls too short, adjust minimum
        state->target_acd_min = (int)(state->target_acd_min * 0.95);
    } else if (state->current_avg_duration > state->target_acd_max) {
        // Calls too long, adjust maximum
        state->target_acd_max = (int)(state->target_acd_max * 1.05);
    }
}

// Get current statistics from database
void update_current_stats(autopilot_state_t *state, database_t *db) {
    char query[512];
    snprintf(query, sizeof(query),
            "SELECT "
            "COUNT(*) as total, "
            "SUM(CASE WHEN asr_decision = true THEN 1 ELSE 0 END) as answered, "
            "AVG(CASE WHEN duration_seconds > 0 THEN duration_seconds END) as avg_duration "
            "FROM generated_calls "
            "WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour'");
    
    db_result_t *result = db_query(db, query);
    if (result && result->num_rows > 0) {
        int total = atoi(db_get_value(result, 0, 0));
        int answered = atoi(db_get_value(result, 0, 1));
        
        if (total > 0) {
            state->current_asr = (answered * 100.0) / total;
            state->current_avg_duration = atoi(db_get_value(result, 0, 2));
        }
        
        db_free_result(result);
    }
    
    // Get current active calls
    result = db_query(db,
            "SELECT COUNT(*) FROM generated_calls "
            "WHERE status IN ('initiated', 'ringing', 'answered')");
    
    if (result && result->num_rows > 0) {
        state->current_calls = atoi(db_get_value(result, 0, 0));
        db_free_result(result);
    }
}

// Apply learned parameters to profile
void apply_parameters(autopilot_context_t *ctx) {
    char query[1024];
    snprintf(query, sizeof(query),
            "UPDATE call_parameters SET "
            "asr_percentage = %.2f, "
            "acd_min = %d, "
            "acd_max = %d, "
            "max_simultaneous_calls = %d, "
            "updated_at = CURRENT_TIMESTAMP "
            "WHERE id = %d",
            ctx->state.target_asr + ctx->state.asr_adjustment,
            ctx->state.target_acd_min,
            ctx->state.target_acd_max,
            ctx->state.target_calls,
            ctx->profile_id);
    
    db_query(ctx->db, query);
}

// Predict optimal parameters for time of day
void predict_optimal_parameters(autopilot_state_t *state, struct tm *time_info) {
    // Use historical data to predict optimal settings
    // This is a simplified version - real implementation would use ML
    
    // Night hours - lower ASR expected
    if (time_info->tm_hour >= 22 || time_info->tm_hour < 6) {
        state->target_asr *= 0.7;
    }
    // Business hours - higher ASR
    else if (time_info->tm_hour >= 9 && time_info->tm_hour < 17) {
        state->target_asr *= 1.1;
    }
    
    // Weekend adjustments
    if (time_info->tm_wday == 0 || time_info->tm_wday == 6) {
        state->target_acd_min = (int)(state->target_acd_min * 1.2);
        state->target_acd_max = (int)(state->target_acd_max * 1.2);
    }
}

// Autopilot main thread
void* autopilot_thread(void *arg) {
    autopilot_context_t *ctx = (autopilot_context_t*)arg;
    
    LOG_INFO("AUTOPILOT", "Autopilot thread started");
    
    while (ctx->running) {
        sleep(AUTOPILOT_INTERVAL);
        
        pthread_mutex_lock(&ctx->mutex);
        
        // Update current statistics
        update_current_stats(&ctx->state, ctx->db);
        
        // Calculate performance
        ctx->state.performance_score = calculate_performance_score(&ctx->state);
        
        LOG_INFO("AUTOPILOT", "Performance score: %.2f, ASR: %.1f%% (target: %.1f%%), "
                "Calls: %d (target: %d)",
                ctx->state.performance_score,
                ctx->state.current_asr, ctx->state.target_asr,
                ctx->state.current_calls, ctx->state.target_calls);
        
        // Adjust if performance is poor
        if (ctx->state.performance_score < 0.8) {
            adjust_parameters(&ctx->state);
            apply_parameters(ctx);
            
            LOG_INFO("AUTOPILOT", "Parameters adjusted - ASR adj: %.2f, Target calls: %d",
                    ctx->state.asr_adjustment, ctx->state.target_calls);
        }
        
        // Predict optimal parameters for next period
        time_t now = time(NULL);
        struct tm *tm = localtime(&now);
        predict_optimal_parameters(&ctx->state, tm);
        
        // Use organic pattern for call targets
        if (ctx->pattern) {
            ctx->state.target_calls = calculate_target_calls(ctx->pattern);
        }
        
        ctx->state.last_adjustment = now;
        
        pthread_mutex_unlock(&ctx->mutex);
        
        // Log autopilot decisions
        char query[1024];
        snprintf(query, sizeof(query),
                "INSERT INTO autopilot_log (timestamp, performance_score, "
                "current_asr, target_asr, current_calls, target_calls, "
                "adjustments) VALUES (CURRENT_TIMESTAMP, %.2f, %.2f, %.2f, %d, %d, '%s')",
                ctx->state.performance_score,
                ctx->state.current_asr, ctx->state.target_asr,
                ctx->state.current_calls, ctx->state.target_calls,
                "auto");
        db_query(ctx->db, query);
    }
    
    LOG_INFO("AUTOPILOT", "Autopilot thread stopped");
    return NULL;
}

// Initialize autopilot
int autopilot_init(database_t *db, int profile_id) {
    g_autopilot.db = db;
    g_autopilot.profile_id = profile_id;
    g_autopilot.pattern = traffic_pattern_create();
    pthread_mutex_init(&g_autopilot.mutex, NULL);
    
    // Load initial parameters
    char query[512];
    snprintf(query, sizeof(query),
            "SELECT asr_percentage, acd_min, acd_max, max_simultaneous_calls "
            "FROM call_parameters WHERE id = %d", profile_id);
    
    db_result_t *result = db_query(db, query);
    if (result && result->num_rows > 0) {
        g_autopilot.state.target_asr = atof(db_get_value(result, 0, 0));
        g_autopilot.state.target_acd_min = atoi(db_get_value(result, 0, 1));
        g_autopilot.state.target_acd_max = atoi(db_get_value(result, 0, 2));
        g_autopilot.state.target_calls = atoi(db_get_value(result, 0, 3));
        db_free_result(result);
    }
    
    g_autopilot.running = true;
    
    if (pthread_create(&g_autopilot.autopilot_thread, NULL, autopilot_thread, &g_autopilot) != 0) {
        LOG_ERROR("AUTOPILOT", "Failed to create autopilot thread");
        return -1;
    }
    
    LOG_INFO("AUTOPILOT", "Autopilot initialized for profile %d", profile_id);
    return 0;
}

// Shutdown autopilot
void autopilot_shutdown(void) {
    g_autopilot.running = false;
    pthread_join(g_autopilot.autopilot_thread, NULL);
    pthread_mutex_destroy(&g_autopilot.mutex);
    
    if (g_autopilot.pattern) {
        traffic_pattern_destroy(g_autopilot.pattern);
    }
    
    LOG_INFO("AUTOPILOT", "Autopilot shutdown");
}

// Get autopilot status
void autopilot_get_status(autopilot_status_t *status) {
    pthread_mutex_lock(&g_autopilot.mutex);
    
    status->enabled = g_autopilot.running;
    status->performance_score = g_autopilot.state.performance_score;
    status->current_asr = g_autopilot.state.current_asr;
    status->target_asr = g_autopilot.state.target_asr;
    status->current_calls = g_autopilot.state.current_calls;
    status->target_calls = g_autopilot.state.target_calls;
    
    pthread_mutex_unlock(&g_autopilot.mutex);
}
