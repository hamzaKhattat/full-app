// src/validator/call_validator.c - FIXED VERSION
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include "validator/call_validator.h"
#include "common/call_state.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"
#include "utils/config.h"

#define VALIDATION_INTERVAL 5
#define VALIDATION_TIMEOUT 30
#define MAX_RETRY_ATTEMPTS 3

typedef struct validation_entry {
    char call_uuid[128];
    char ani[64];
    char dnis[64];
    int provider_b_id;
    char provider_b_host[256];
    call_state_t local_state;
    call_state_t remote_state;
    time_t initiated_at;
    time_t last_check;
    bool validated;
    int retry_count;
    struct validation_entry *next;
} validation_entry_t;

typedef struct {
    validation_entry_t *entries;
    pthread_mutex_t mutex;
    pthread_t validator_thread;
    bool running;
    database_t *db;
    config_t *config;
} validator_context_t;

static validator_context_t g_validator = {0};

// Get provider hostname from database
static int get_provider_host(database_t *db, int provider_id, char *host_buffer, size_t buffer_size) {
    char query[512];
    snprintf(query, sizeof(query),
            "SELECT host, port FROM providers WHERE id = %d AND active = true",
            provider_id);
    
    db_result_t *result = db_query(db, query);
    if (!result || result->num_rows == 0) {
        LOG_ERROR("VALIDATOR", "Provider %d not found or inactive", provider_id);
        if (result) db_free_result(result);
        return -1;
    }
    
    const char *host = db_get_value(result, 0, 0);
    const char *port = db_get_value(result, 0, 1);
    
    snprintf(host_buffer, buffer_size, "%s:%s", host, port);
    db_free_result(result);
    
    return 0;
}

// Query remote server for call state with retry logic
static call_state_t query_remote_state(const char *call_uuid, const char *remote_server, int *error_code) {
    if (!call_uuid || !remote_server) {
        if (error_code) *error_code = -1;
        return CALL_STATE_UNKNOWN;
    }
    
    char command[512];
    snprintf(command, sizeof(command),
            "fs_cli -H %s -x 'uuid_exists %s' 2>/dev/null",
            remote_server, call_uuid);
    
    // First check if UUID exists
    FILE *fp = popen(command, "r");
    if (!fp) {
        LOG_ERROR("VALIDATOR", "Failed to connect to remote server %s", remote_server);
        if (error_code) *error_code = -2;
        return CALL_STATE_UNKNOWN;
    }
    
    char result[128];
    if (!fgets(result, sizeof(result), fp)) {
        pclose(fp);
        if (error_code) *error_code = -3;
        return CALL_STATE_UNKNOWN;
    }
    pclose(fp);
    
    // If UUID doesn't exist
    if (strstr(result, "false") || strstr(result, "not found")) {
        if (error_code) *error_code = 0;
        return CALL_STATE_UNKNOWN;
    }
    
    // Now get the actual channel state
    snprintf(command, sizeof(command),
            "fs_cli -H %s -x 'uuid_getvar %s channel_state' 2>/dev/null",
            remote_server, call_uuid);
    
    fp = popen(command, "r");
    if (!fp) {
        if (error_code) *error_code = -2;
        return CALL_STATE_UNKNOWN;
    }
    
    if (fgets(result, sizeof(result), fp)) {
        pclose(fp);
        
        if (error_code) *error_code = 0;
        
        // Map FreeSWITCH states to our states
        if (strstr(result, "CS_NEW") || strstr(result, "CS_INIT")) {
            return CALL_STATE_INITIATED;
        } else if (strstr(result, "CS_ROUTING") || strstr(result, "CS_SOFT_EXECUTE")) {
            return CALL_STATE_RINGING;
        } else if (strstr(result, "CS_EXECUTE") || strstr(result, "CS_EXCHANGE_MEDIA")) {
            return CALL_STATE_ANSWERED;
        } else if (strstr(result, "CS_HANGUP") || strstr(result, "CS_DESTROY")) {
            return CALL_STATE_COMPLETED;
        } else if (strstr(result, "CS_RESET")) {
            return CALL_STATE_FAILED;
        }
    }
    
    pclose(fp);
    if (error_code) *error_code = 0;
    return CALL_STATE_UNKNOWN;
}

// Validate call states match with retry logic
static bool validate_call_states(validation_entry_t *entry) {
    if (!entry || strlen(entry->provider_b_host) == 0) {
        LOG_ERROR("VALIDATOR", "Invalid entry or missing provider host");
        return false;
    }
    
    int error_code = 0;
    entry->remote_state = query_remote_state(entry->call_uuid, entry->provider_b_host, &error_code);
    
    // Handle connection errors with retry
    if (error_code < 0 && entry->retry_count < MAX_RETRY_ATTEMPTS) {
        entry->retry_count++;
        LOG_WARN("VALIDATOR", "Failed to query remote state for %s, attempt %d/%d",
                 entry->call_uuid, entry->retry_count, MAX_RETRY_ATTEMPTS);
        return true; // Allow retry
    }
    
    // Log the state comparison
    LOG_DEBUG("VALIDATOR", "Call %s states - Local: %d, Remote: %d",
              entry->call_uuid, entry->local_state, entry->remote_state);
    
    // Check if states are compatible
    switch (entry->local_state) {
        case CALL_STATE_INITIATED:
            return entry->remote_state == CALL_STATE_INITIATED ||
                   entry->remote_state == CALL_STATE_RINGING ||
                   entry->remote_state == CALL_STATE_UNKNOWN; // Allow unknown during init
            
        case CALL_STATE_RINGING:
            return entry->remote_state == CALL_STATE_RINGING ||
                   entry->remote_state == CALL_STATE_INITIATED ||
                   entry->remote_state == CALL_STATE_ANSWERED; // May have just answered
            
        case CALL_STATE_ANSWERED:
            return entry->remote_state == CALL_STATE_ANSWERED ||
                   entry->remote_state == CALL_STATE_COMPLETED; // May be ending
            
        case CALL_STATE_COMPLETED:
        case CALL_STATE_REJECTED:
            return entry->remote_state == CALL_STATE_COMPLETED ||
                   entry->remote_state == CALL_STATE_UNKNOWN; // Call may be gone
            
        case CALL_STATE_FAILED:
        case CALL_STATE_TIMEOUT:
            return true; // Terminal states, no validation needed
            
        default:
            return false;
    }
}

// Safely execute FreeSWITCH command with verification
static int execute_fs_command(const char *command, char *output, size_t output_size) {
    if (!command) return -1;
    
    FILE *fp = popen(command, "r");
    if (!fp) {
        LOG_ERROR("VALIDATOR", "Failed to execute command: %s", command);
        return -1;
    }
    
    if (output && output_size > 0) {
        if (!fgets(output, output_size, fp)) {
            pclose(fp);
            return -1;
        }
    }
    
    int status = pclose(fp);
    return WEXITSTATUS(status);
}

// Validation thread
static void* validation_thread(void *arg) {
    LOG_INFO("VALIDATOR", "Validation thread started");
    
    while (g_validator.running) {
        sleep(VALIDATION_INTERVAL);
        
        pthread_mutex_lock(&g_validator.mutex);
        
        validation_entry_t *entry = g_validator.entries;
        validation_entry_t *prev = NULL;
        time_t now = time(NULL);
        
        while (entry) {
            validation_entry_t *next = entry->next;
            
            // Skip if already validated or in terminal state
            if (entry->validated || 
                entry->local_state == CALL_STATE_COMPLETED ||
                entry->local_state == CALL_STATE_REJECTED ||
                entry->local_state == CALL_STATE_FAILED) {
                
                // Remove old completed entries (older than 60 seconds)
                if (entry->validated && (now - entry->last_check) > 60) {
                    if (prev) {
                        prev->next = next;
                    } else {
                        g_validator.entries = next;
                    }
                    LOG_DEBUG("VALIDATOR", "Removing old entry for call %s", entry->call_uuid);
                    free(entry);
                    entry = next;
                    continue;
                }
                
                prev = entry;
                entry = next;
                continue;
            }
            
            // Check timeout
            if (now - entry->initiated_at > VALIDATION_TIMEOUT) {
                LOG_WARN("VALIDATOR", "Call %s validation timeout after %d seconds",
                         entry->call_uuid, VALIDATION_TIMEOUT);
                
                // Verify UUID exists before trying to kill it
                char check_cmd[256];
                snprintf(check_cmd, sizeof(check_cmd),
                        "fs_cli -x 'uuid_exists %s' 2>/dev/null", entry->call_uuid);
                
                char result[128] = {0};
                if (execute_fs_command(check_cmd, result, sizeof(result)) == 0 && 
                    strstr(result, "true")) {
                    // UUID exists, kill it
                    char kill_cmd[256];
                    snprintf(kill_cmd, sizeof(kill_cmd),
                            "fs_cli -x 'uuid_kill %s VALIDATION_TIMEOUT' 2>/dev/null",
                            entry->call_uuid);
                    execute_fs_command(kill_cmd, NULL, 0);
                    LOG_INFO("VALIDATOR", "Killed timed-out call %s", entry->call_uuid);
                }
                
                // Update database
                char query[512];
                snprintf(query, sizeof(query),
                        "UPDATE generated_calls SET status = 'timeout', "
                        "validation_error = 'Validation timeout after %d seconds', "
                        "ended_at = CURRENT_TIMESTAMP WHERE call_uuid = '%s'",
                        VALIDATION_TIMEOUT, entry->call_uuid);
                db_query(g_validator.db, query);
                
                entry->validated = true;
                entry->local_state = CALL_STATE_TIMEOUT;
            } else {
                // Validate states
                if (!validate_call_states(entry)) {
                    LOG_ERROR("VALIDATOR", "Call %s state mismatch: local=%d, remote=%d",
                             entry->call_uuid, entry->local_state, entry->remote_state);
                    
                    // Verify UUID exists before trying to kill it
                    char check_cmd[256];
                    snprintf(check_cmd, sizeof(check_cmd),
                            "fs_cli -x 'uuid_exists %s' 2>/dev/null", entry->call_uuid);
                    
                    char result[128] = {0};
                    if (execute_fs_command(check_cmd, result, sizeof(result)) == 0 && 
                        strstr(result, "true")) {
                        // UUID exists, kill it
                        char kill_cmd[256];
                        snprintf(kill_cmd, sizeof(kill_cmd),
                                "fs_cli -x 'uuid_kill %s STATE_MISMATCH' 2>/dev/null",
                                entry->call_uuid);
                        execute_fs_command(kill_cmd, NULL, 0);
                        LOG_INFO("VALIDATOR", "Killed mismatched call %s", entry->call_uuid);
                    }
                    
                    // Update database
                    char query[512];
                    snprintf(query, sizeof(query),
                            "UPDATE generated_calls SET status = 'validation_failed', "
                            "validation_error = 'State mismatch: local=%d, remote=%d', "
                            "ended_at = CURRENT_TIMESTAMP WHERE call_uuid = '%s'",
                            entry->local_state, entry->remote_state, entry->call_uuid);
                    db_query(g_validator.db, query);
                    
                    entry->validated = true;
                    entry->local_state = CALL_STATE_FAILED;
                } else {
                    entry->last_check = now;
                    entry->retry_count = 0; // Reset retry count on success
                    LOG_DEBUG("VALIDATOR", "Call %s validated successfully", entry->call_uuid);
                }
            }
            
            prev = entry;
            entry = next;
        }
        
        pthread_mutex_unlock(&g_validator.mutex);
    }
    
    LOG_INFO("VALIDATOR", "Validation thread stopped");
    return NULL;
}

// Initialize validator
int validator_init(database_t *db) {
    if (!db) {
        LOG_ERROR("VALIDATOR", "Invalid database connection");
        return -1;
    }
    
    g_validator.db = db;
    g_validator.config = config_load(NULL);
    pthread_mutex_init(&g_validator.mutex, NULL);
    g_validator.running = true;
    
    if (pthread_create(&g_validator.validator_thread, NULL, validation_thread, NULL) != 0) {
        LOG_ERROR("VALIDATOR", "Failed to create validation thread");
        pthread_mutex_destroy(&g_validator.mutex);
        if (g_validator.config) config_free(g_validator.config);
        return -1;
    }
    
    LOG_INFO("VALIDATOR", "Call validator initialized");
    return 0;
}

// Add call for validation with provider information
void validator_add_call(const char *call_uuid, call_state_t initial_state) {
    if (!call_uuid) return;
    
    validation_entry_t *entry = calloc(1, sizeof(validation_entry_t));
    if (!entry) {
        LOG_ERROR("VALIDATOR", "Failed to allocate memory for validation entry");
        return;
    }
    
    strncpy(entry->call_uuid, call_uuid, sizeof(entry->call_uuid) - 1);
    entry->local_state = initial_state;
    entry->remote_state = CALL_STATE_UNKNOWN;
    entry->initiated_at = time(NULL);
    entry->last_check = time(NULL);
    entry->validated = false;
    entry->retry_count = 0;
    
    // Get call details from database to find provider
    char query[512];
    snprintf(query, sizeof(query),
            "SELECT ani, dnis, provider_b_id FROM generated_calls WHERE call_uuid = '%s'",
            call_uuid);
    
    db_result_t *result = db_query(g_validator.db, query);
    if (result && result->num_rows > 0) {
        strncpy(entry->ani, db_get_value(result, 0, 0), sizeof(entry->ani) - 1);
        strncpy(entry->dnis, db_get_value(result, 0, 1), sizeof(entry->dnis) - 1);
        entry->provider_b_id = atoi(db_get_value(result, 0, 2));
        
        // Get provider host
        if (entry->provider_b_id > 0) {
            get_provider_host(g_validator.db, entry->provider_b_id, 
                            entry->provider_b_host, sizeof(entry->provider_b_host));
        }
        
        db_free_result(result);
    }
    
    pthread_mutex_lock(&g_validator.mutex);
    entry->next = g_validator.entries;
    g_validator.entries = entry;
    pthread_mutex_unlock(&g_validator.mutex);
    
    LOG_INFO("VALIDATOR", "Added call %s for validation (Provider: %s)", 
             call_uuid, entry->provider_b_host);
}

// Update call state
void validator_update_state(const char *call_uuid, call_state_t new_state) {
    if (!call_uuid) return;
    
    pthread_mutex_lock(&g_validator.mutex);
    
    validation_entry_t *entry = g_validator.entries;
    while (entry) {
        if (strcmp(entry->call_uuid, call_uuid) == 0) {
            call_state_t old_state = entry->local_state;
            entry->local_state = new_state;
            entry->last_check = time(NULL);
            
            LOG_DEBUG("VALIDATOR", "Updated call %s state: %d -> %d", 
                     call_uuid, old_state, new_state);
            
            if (new_state == CALL_STATE_COMPLETED || 
                new_state == CALL_STATE_REJECTED ||
                new_state == CALL_STATE_FAILED) {
                entry->validated = true;
            }
            break;
        }
        entry = entry->next;
    }
    
    pthread_mutex_unlock(&g_validator.mutex);
}

// Manual cleanup of old entries
void validator_cleanup(void) {
    pthread_mutex_lock(&g_validator.mutex);
    
    validation_entry_t **current = &g_validator.entries;
    time_t now = time(NULL);
    int removed_count = 0;
    
    while (*current) {
        validation_entry_t *entry = *current;
        
        // Remove if completed and older than 60 seconds
        if (entry->validated && (now - entry->last_check) > 60) {
            *current = entry->next;
            LOG_DEBUG("VALIDATOR", "Cleanup: removing entry for call %s", entry->call_uuid);
            free(entry);
            removed_count++;
        } else {
            current = &entry->next;
        }
    }
    
    if (removed_count > 0) {
        LOG_INFO("VALIDATOR", "Cleanup: removed %d old entries", removed_count);
    }
    
    pthread_mutex_unlock(&g_validator.mutex);
}

// Shutdown validator
void validator_shutdown(void) {
    LOG_INFO("VALIDATOR", "Shutting down validator...");
    
    g_validator.running = false;
    pthread_join(g_validator.validator_thread, NULL);
    
    // Clean up all entries
    validation_entry_t *entry = g_validator.entries;
    int count = 0;
    while (entry) {
        validation_entry_t *next = entry->next;
        free(entry);
        entry = next;
        count++;
    }
    
    if (g_validator.config) {
        config_free(g_validator.config);
    }
    
    pthread_mutex_destroy(&g_validator.mutex);
    LOG_INFO("VALIDATOR", "Validator shutdown complete (cleaned %d entries)", count);
}
