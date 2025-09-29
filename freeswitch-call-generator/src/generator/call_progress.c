// src/generator/call_progress.c - FIXED VERSION
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <errno.h>
#include <sys/wait.h>
#include "generator/call_progress.h"
#include "common/call_state.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"
#include "validator/call_validator.h"

#define MAX_FS_RETRIES 3
#define FS_COMMAND_TIMEOUT 5

typedef struct {
    char call_uuid[128];
    char ani[64];
    char dnis[64];
    bool answer;
    int duration;
    database_t *db;
    time_t start_time;
    call_state_t state;
    pthread_mutex_t mutex;
    int provider_a_id;
    int provider_b_id;
    char provider_a_uuid[128];
    char provider_b_uuid[128];
} call_context_t;

// Global call tracking
typedef struct call_node {
    call_context_t *context;
    struct call_node *next;
} call_node_t;

static struct {
    call_node_t *calls;
    pthread_mutex_t mutex;
    int active_count;
    int total_initiated;
    int total_answered;
    int total_rejected;
    int total_failed;
} g_call_tracker = {
    .calls = NULL,
    .mutex = PTHREAD_MUTEX_INITIALIZER,
    .active_count = 0,
    .total_initiated = 0,
    .total_answered = 0,
    .total_rejected = 0,
    .total_failed = 0
};

// Execute FreeSWITCH command with validation and retry
static int execute_fs_command_with_retry(const char *command, char *output, size_t output_size) {
    if (!command) return -1;
    
    int attempts = 0;
    int status = -1;
    
    while (attempts < MAX_FS_RETRIES) {
        attempts++;
        
        LOG_DEBUG("CALL_PROGRESS", "Executing FS command (attempt %d): %.100s...", 
                  attempts, command);
        
        FILE *fp = popen(command, "r");
        if (!fp) {
            LOG_ERROR("CALL_PROGRESS", "Failed to execute command: %s", strerror(errno));
            if (attempts < MAX_FS_RETRIES) {
                usleep(100000); // 100ms delay before retry
                continue;
            }
            return -1;
        }
        
        // Set alarm for timeout
        alarm(FS_COMMAND_TIMEOUT);
        
        if (output && output_size > 0) {
            if (fgets(output, output_size, fp)) {
                // Remove newline
                size_t len = strlen(output);
                if (len > 0 && output[len-1] == '\n') {
                    output[len-1] = '\0';
                }
            }
        }
        
        // Clear alarm
        alarm(0);
        
        status = pclose(fp);
        
        if (WIFEXITED(status)) {
            int exit_code = WEXITSTATUS(status);
            if (exit_code == 0) {
                return 0; // Success
            }
            LOG_WARN("CALL_PROGRESS", "Command exited with code %d", exit_code);
        } else if (WIFSIGNALED(status)) {
            LOG_ERROR("CALL_PROGRESS", "Command terminated by signal %d", WTERMSIG(status));
        }
        
        if (attempts < MAX_FS_RETRIES) {
            usleep(200000); // 200ms delay before retry
        }
    }
    
    return status;
}

// Check if call UUID exists in FreeSWITCH
static bool fs_uuid_exists(const char *call_uuid) {
    if (!call_uuid) return false;
    
    char command[256];
    char result[128] = {0};
    
    snprintf(command, sizeof(command), 
             "fs_cli -x 'uuid_exists %s' 2>/dev/null", call_uuid);
    
    if (execute_fs_command_with_retry(command, result, sizeof(result)) == 0) {
        return (strstr(result, "true") != NULL);
    }
    
    return false;
}

// Kill call UUID in FreeSWITCH safely
static int fs_uuid_kill(const char *call_uuid, const char *cause) {
    if (!call_uuid) return -1;
    
    // First check if UUID exists
    if (!fs_uuid_exists(call_uuid)) {
        LOG_DEBUG("CALL_PROGRESS", "UUID %s does not exist, skipping kill", call_uuid);
        return 0; // Not an error if UUID doesn't exist
    }
    
    char command[512];
    snprintf(command, sizeof(command),
             "fs_cli -x 'uuid_kill %s %s' 2>/dev/null",
             call_uuid, cause ? cause : "NORMAL_CLEARING");
    
    int result = execute_fs_command_with_retry(command, NULL, 0);
    
    if (result == 0) {
        LOG_INFO("CALL_PROGRESS", "Successfully killed call %s with cause %s", 
                 call_uuid, cause ? cause : "NORMAL_CLEARING");
    } else {
        LOG_WARN("CALL_PROGRESS", "Failed to kill call %s (may have already ended)", call_uuid);
    }
    
    return result;
}

// Get call state from FreeSWITCH
// static call_state_t fs_get_call_state(const char *call_uuid) {
//     if (!call_uuid) return CALL_STATE_UNKNOWN;
//     
//     char command[256];
//     char result[128] = {0};
//     
//     snprintf(command, sizeof(command),
//              "fs_cli -x 'uuid_getvar %s channel_state' 2>/dev/null", call_uuid);
//     
//     if (execute_fs_command_with_retry(command, result, sizeof(result)) == 0) {
//         if (strstr(result, "CS_NEW") || strstr(result, "CS_INIT")) {
//             return CALL_STATE_INITIATED;
//         } else if (strstr(result, "CS_ROUTING") || strstr(result, "CS_SOFT_EXECUTE")) {
//             return CALL_STATE_RINGING;
//         } else if (strstr(result, "CS_EXECUTE") || strstr(result, "CS_EXCHANGE_MEDIA")) {
//             return CALL_STATE_ANSWERED;
//         } else if (strstr(result, "CS_HANGUP") || strstr(result, "CS_DESTROY")) {
//             return CALL_STATE_COMPLETED;
//         }
//     }
//     
//     return CALL_STATE_UNKNOWN;
// }

// Add call to tracker
static void track_call(call_context_t *context) {
    pthread_mutex_lock(&g_call_tracker.mutex);
    
    call_node_t *node = calloc(1, sizeof(call_node_t));
    if (!node) {
        LOG_ERROR("CALL_PROGRESS", "Failed to allocate memory for call tracking");
        pthread_mutex_unlock(&g_call_tracker.mutex);
        return;
    }
    
    node->context = context;
    node->next = g_call_tracker.calls;
    g_call_tracker.calls = node;
    
    g_call_tracker.active_count++;
    g_call_tracker.total_initiated++;
    
    pthread_mutex_unlock(&g_call_tracker.mutex);
    
    LOG_DEBUG("CALL_PROGRESS", "Tracking call %s (active: %d)", 
              context->call_uuid, g_call_tracker.active_count);
}

// Remove call from tracker
static void untrack_call(const char *call_uuid) {
    pthread_mutex_lock(&g_call_tracker.mutex);
    
    call_node_t **current = &g_call_tracker.calls;
    while (*current) {
        if (strcmp((*current)->context->call_uuid, call_uuid) == 0) {
            call_node_t *to_remove = *current;
            call_context_t *ctx = to_remove->context;
            
            *current = (*current)->next;
            
            g_call_tracker.active_count--;
            
            if (ctx->state == CALL_STATE_COMPLETED && ctx->answer) {
                g_call_tracker.total_answered++;
            } else if (ctx->state == CALL_STATE_REJECTED || !ctx->answer) {
                g_call_tracker.total_rejected++;
            } else if (ctx->state == CALL_STATE_FAILED || ctx->state == CALL_STATE_TIMEOUT) {
                g_call_tracker.total_failed++;
            }
            
            LOG_DEBUG("CALL_PROGRESS", "Untracking call %s (active: %d)", 
                      call_uuid, g_call_tracker.active_count);
            
            pthread_mutex_destroy(&ctx->mutex);
            free(ctx);
            free(to_remove);
            break;
        }
        current = &(*current)->next;
    }
    
    pthread_mutex_unlock(&g_call_tracker.mutex);
}

// Update call state with validation
static void update_call_state(call_context_t *context, call_state_t new_state) {
    pthread_mutex_lock(&context->mutex);
    
    call_state_t old_state = context->state;
    context->state = new_state;
    
    pthread_mutex_unlock(&context->mutex);
    
    // Log state transition
    const char *state_names[] = {
        "INITIATED", "RINGING", "ANSWERED", "REJECTED", "COMPLETED", "FAILED", "TIMEOUT"
    };
    
    LOG_INFO("CALL_PROGRESS", "Call %s: %s -> %s",
             context->call_uuid, 
             (old_state >= 0 && old_state <= 6) ? state_names[old_state] : "UNKNOWN",
             (new_state >= 0 && new_state <= 6) ? state_names[new_state] : "UNKNOWN");
    
    // Log to call-specific log
    logger_log_call(context->call_uuid, state_names[new_state],
                    context->ani, context->dnis, NULL);
    
    // Update database
    char query[1024];
    const char *status = (new_state >= 0 && new_state <= 6) ? state_names[new_state] : "UNKNOWN";
    
    if (new_state == CALL_STATE_ANSWERED) {
        snprintf(query, sizeof(query),
                "UPDATE generated_calls SET status = '%s', answered_at = CURRENT_TIMESTAMP "
                "WHERE call_uuid = '%s'",
                status, context->call_uuid);
    } else if (new_state == CALL_STATE_COMPLETED || new_state == CALL_STATE_REJECTED) {
        int actual_duration = (new_state == CALL_STATE_COMPLETED && context->answer) ? 
                             (time(NULL) - context->start_time) : 0;
        
        snprintf(query, sizeof(query),
                "UPDATE generated_calls SET status = '%s', ended_at = CURRENT_TIMESTAMP, "
                "duration_seconds = %d WHERE call_uuid = '%s'",
                status, actual_duration, context->call_uuid);
    } else {
        snprintf(query, sizeof(query),
                "UPDATE generated_calls SET status = '%s', updated_at = CURRENT_TIMESTAMP "
                "WHERE call_uuid = '%s'",
                status, context->call_uuid);
    }
    
    if (!db_query(context->db, query)) {
        LOG_ERROR("CALL_PROGRESS", "Failed to update call status in database");
    }
    
    // Notify validator of state change
    validator_update_state(context->call_uuid, new_state);
}

// Simulate organic call progress
void* simulate_call_progress(void *arg) {
    call_progress_data_t *data = (call_progress_data_t*)arg;
    
    // Create call context
    call_context_t *context = calloc(1, sizeof(call_context_t));
    if (!context) {
        LOG_ERROR("CALL_PROGRESS", "Failed to allocate call context");
        free(data);
        return NULL;
    }
    
    strncpy(context->call_uuid, data->call_uuid, sizeof(context->call_uuid) - 1);
    strncpy(context->ani, data->ani, sizeof(context->ani) - 1);
    strncpy(context->dnis, data->dnis, sizeof(context->dnis) - 1);
    context->answer = data->answer;
    context->duration = data->duration;
    context->db = data->db;
    context->start_time = time(NULL);
    context->state = CALL_STATE_INITIATED;
    pthread_mutex_init(&context->mutex, NULL);
    
    // Get provider information from database
    char query[512];
    snprintf(query, sizeof(query),
            "SELECT provider_a_id, provider_b_id FROM generated_calls WHERE call_uuid = '%s'",
            context->call_uuid);
    
    db_result_t *result = db_query(context->db, query);
    if (result && result->num_rows > 0) {
        context->provider_a_id = atoi(db_get_value(result, 0, 0));
        context->provider_b_id = atoi(db_get_value(result, 0, 1));
        db_free_result(result);
        
        // Get provider UUIDs
        if (context->provider_a_id > 0) {
            snprintf(query, sizeof(query),
                    "SELECT uuid FROM providers WHERE id = %d", context->provider_a_id);
            result = db_query(context->db, query);
            if (result && result->num_rows > 0) {
                strncpy(context->provider_a_uuid, db_get_value(result, 0, 0), 
                        sizeof(context->provider_a_uuid) - 1);
                db_free_result(result);
            }
        }
        
        if (context->provider_b_id > 0) {
            snprintf(query, sizeof(query),
                    "SELECT uuid FROM providers WHERE id = %d", context->provider_b_id);
            result = db_query(context->db, query);
            if (result && result->num_rows > 0) {
                strncpy(context->provider_b_uuid, db_get_value(result, 0, 0), 
                        sizeof(context->provider_b_uuid) - 1);
                db_free_result(result);
            }
        }
    }
    
    // Track the call
    track_call(context);
    
    // Add to validator
    validator_add_call(context->call_uuid, CALL_STATE_INITIATED);
    
    LOG_INFO("CALL_PROGRESS", "Starting call simulation: %s (%s -> %s) via %s->%s",
             context->call_uuid, context->ani, context->dnis,
             context->provider_a_uuid, context->provider_b_uuid);
    
    // Verify call exists in FreeSWITCH
    if (!fs_uuid_exists(context->call_uuid)) {
        LOG_WARN("CALL_PROGRESS", "Call %s not found in FreeSWITCH, may have failed to originate",
                 context->call_uuid);
        update_call_state(context, CALL_STATE_FAILED);
        untrack_call(context->call_uuid);
        free(data);
        return NULL;
    }
    
    // Phase 1: Ringing (2-8 seconds with variation)
    int ring_base = 2 + rand() % 5;
    int ring_variation = rand() % 2000 - 1000;  // ±1 second in milliseconds
    int ring_time_ms = (ring_base * 1000) + ring_variation;
    
    usleep(ring_time_ms * 1000);
    
    // Check if call still exists
    if (!fs_uuid_exists(context->call_uuid)) {
        LOG_WARN("CALL_PROGRESS", "Call %s disappeared during ringing", context->call_uuid);
        update_call_state(context, CALL_STATE_FAILED);
        untrack_call(context->call_uuid);
        free(data);
        return NULL;
    }
    
    update_call_state(context, CALL_STATE_RINGING);
    
    // Log SIP INVITE (simulated)
    logger_log_sip("OUTGOING", "INVITE", context->ani, context->dnis,
                   context->call_uuid, "SDP: m=audio 10000 RTP/AVP 0 8 18");
    
    // Phase 2: Answer decision
    if (!context->answer) {
        // Reject after additional ring time
        int reject_delay = 3000 + rand() % 7000;  // 3-10 seconds
        usleep(reject_delay * 1000);
        
        // Log SIP response
        int reject_codes[] = {486, 480, 603, 404};  // Busy, Timeout, Decline, Not Found
        int code = reject_codes[rand() % 4];
        char sip_msg[128];
        snprintf(sip_msg, sizeof(sip_msg), "SIP/2.0 %d", code);
        logger_log_sip("INCOMING", sip_msg, context->dnis, context->ani,
                      context->call_uuid, NULL);
        
        update_call_state(context, CALL_STATE_REJECTED);
        
        // Hangup the call
        fs_uuid_kill(context->call_uuid, "CALL_REJECTED");
        
        LOG_INFO("CALL_PROGRESS", "Call rejected: %s (SIP %d)", context->call_uuid, code);
        
    } else {
        // Answer delay (1-5 seconds)
        int answer_delay = 1000 + rand() % 4000;
        usleep(answer_delay * 1000);
        
        // Check if call still exists before answering
        if (!fs_uuid_exists(context->call_uuid)) {
            LOG_WARN("CALL_PROGRESS", "Call %s disappeared before answer", context->call_uuid);
            update_call_state(context, CALL_STATE_FAILED);
            untrack_call(context->call_uuid);
            free(data);
            return NULL;
        }
        
        // Log SIP 200 OK
        logger_log_sip("INCOMING", "200 OK", context->dnis, context->ani,
                      context->call_uuid, "SDP: m=audio 10002 RTP/AVP 0 8");
        
        update_call_state(context, CALL_STATE_ANSWERED);
        
        LOG_INFO("CALL_PROGRESS", "Call answered: %s, holding for %d seconds",
                 context->call_uuid, context->duration);
        
        // Phase 3: Call duration with organic behavior
        int actual_duration = context->duration;
        
        // Add small variation (±5%)
        int variation = (context->duration * 5) / 100;
        actual_duration += (rand() % (variation * 2 + 1)) - variation;
        
        if (actual_duration < 1) actual_duration = 1;
        
        // Simulate call hold with periodic checks
        int elapsed = 0;
        while (elapsed < actual_duration) {
            // Sleep for 1-3 seconds at a time
            int sleep_interval = 1 + rand() % 3;
            if (elapsed + sleep_interval > actual_duration) {
                sleep_interval = actual_duration - elapsed;
            }
            
            sleep(sleep_interval);
            elapsed += sleep_interval;
            
            // Check if call still exists
            if (!fs_uuid_exists(context->call_uuid)) {
                LOG_INFO("CALL_PROGRESS", "Call %s ended externally after %d seconds", 
                         context->call_uuid, elapsed);
                break;
            }
            
            // Periodically log RTP statistics
            if (elapsed % 20 == 0 && elapsed > 0) {
                char rtp_stats[256];
                snprintf(rtp_stats, sizeof(rtp_stats),
                        "RTP Stats - Packets: %d, Lost: %d, Jitter: %dms",
                        elapsed * 50, rand() % 5, 10 + rand() % 20);
                
                logger_log_call(context->call_uuid, "RTP_STATS",
                               context->ani, context->dnis, rtp_stats);
            }
            
            // Small chance of early hangup (organic behavior)
            if (rand() % 100 < 2) {  // 2% chance per check
                LOG_INFO("CALL_PROGRESS", "Call ended early: %s", context->call_uuid);
                break;
            }
        }
        
        // Log SIP BYE
        logger_log_sip("OUTGOING", "BYE", context->ani, context->dnis,
                      context->call_uuid, NULL);
        
        update_call_state(context, CALL_STATE_COMPLETED);
        
        // Hangup the call
        fs_uuid_kill(context->call_uuid, "NORMAL_CLEARING");
        
        LOG_INFO("CALL_PROGRESS", "Call completed: %s (Duration: %d seconds)",
                 context->call_uuid, elapsed);
    }
    
    // Final logging
    char details[512];
    snprintf(details, sizeof(details),
            "Final State: %s, Duration: %ld seconds, ASR: %s",
            context->state == CALL_STATE_COMPLETED ? "COMPLETED" : "REJECTED",
            time(NULL) - context->start_time,
            context->answer ? "ANSWERED" : "NOT_ANSWERED");
    
    logger_log_call(context->call_uuid, "CALL_END",
                   context->ani, context->dnis, details);
    
    // Cleanup
    untrack_call(context->call_uuid);
    free(data);
    
    return NULL;
}

// Get call statistics
void get_call_statistics(call_statistics_t *stats) {
    if (!stats) return;
    
    pthread_mutex_lock(&g_call_tracker.mutex);
    
    stats->active_calls = g_call_tracker.active_count;
    stats->total_initiated = g_call_tracker.total_initiated;
    stats->total_answered = g_call_tracker.total_answered;
    stats->total_rejected = g_call_tracker.total_rejected;
    
    if (stats->total_initiated > 0) {
        stats->asr_actual = (stats->total_answered * 100.0) / stats->total_initiated;
    } else {
        stats->asr_actual = 0.0;
    }
    
    pthread_mutex_unlock(&g_call_tracker.mutex);
    
    LOG_DEBUG("CALL_PROGRESS", "Stats - Active: %d, Initiated: %d, Answered: %d, Rejected: %d, ASR: %.1f%%",
              stats->active_calls, stats->total_initiated, stats->total_answered,
              stats->total_rejected, stats->asr_actual);
}

// Monitor active calls thread
void* monitor_calls_thread(void *arg) {
    database_t *db = (database_t*)arg;
    (void)db; // Currently unused
    
    LOG_INFO("CALL_PROGRESS", "Call monitor thread started");
    
    while (1) {
        sleep(30);  // Check every 30 seconds
        
        pthread_mutex_lock(&g_call_tracker.mutex);
        
        call_node_t *current = g_call_tracker.calls;
        time_t now = time(NULL);
        int timeout_count = 0;
        
        while (current) {
            call_context_t *ctx = current->context;
            int elapsed = now - ctx->start_time;
            
            // Check for timeout (max 30 minutes)
            if (elapsed > 1800) {
                LOG_WARN("CALL_PROGRESS", "Call timeout detected: %s (elapsed: %d seconds)", 
                         ctx->call_uuid, elapsed);
                
                pthread_mutex_lock(&ctx->mutex);
                if (ctx->state != CALL_STATE_COMPLETED && 
                    ctx->state != CALL_STATE_REJECTED &&
                    ctx->state != CALL_STATE_FAILED) {
                    ctx->state = CALL_STATE_TIMEOUT;
                    timeout_count++;
                    
                    // Kill the call if it still exists
                    fs_uuid_kill(ctx->call_uuid, "TIMEOUT");
                }
                pthread_mutex_unlock(&ctx->mutex);
            }
            
            current = current->next;
        }
        
        pthread_mutex_unlock(&g_call_tracker.mutex);
        
        if (timeout_count > 0) {
            LOG_WARN("CALL_PROGRESS", "Cleaned up %d timed-out calls", timeout_count);
        }
        
        // Log statistics
        call_statistics_t stats;
        get_call_statistics(&stats);
        
        LOG_INFO("MONITOR", "Active: %d, Total: %d, Answered: %d, Rejected: %d, Failed: %d, ASR: %.1f%%",
                stats.active_calls, stats.total_initiated, stats.total_answered,
                stats.total_rejected, g_call_tracker.total_failed, stats.asr_actual);
    }
    
    return NULL;
}
