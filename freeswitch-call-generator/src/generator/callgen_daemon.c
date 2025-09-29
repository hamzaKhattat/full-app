// src/generator/callgen_daemon.c - COMPLETE FIXED VERSION
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <time.h>
#include <pthread.h>
#include <stdbool.h>
#include <errno.h>
#include "db/database.h"
#include "utils/logger.h"

typedef struct {
    database_t *db;
    int profile_id;
    double asr;
    int acd_min;
    int acd_max;
    int min_calls;
    int max_calls;
    int current_calls;
    int provider_b_id;
    bool running;
    pthread_mutex_t mutex;
    time_t last_call_time;
    int calls_this_minute;
} daemon_state_t;

typedef struct {
    int provider_a_id;
    int provider_b_id;
    int route_id;
    char provider_a_uuid[128];
    char provider_b_uuid[128];
    char codecs[256];
} route_info_t;

static daemon_state_t g_state = {0};

// Write PID file
static void write_pid_file(void) {
    FILE *fp = fopen("/var/run/callgen.pid", "w");
    if (fp) {
        fprintf(fp, "%d\n", getpid());
        fclose(fp);
    }
}

// Remove PID file
static void remove_pid_file(void) {
    unlink("/var/run/callgen.pid");
}

// Enhanced route selection with fallback
static int select_route(database_t *db, int profile_id, const char *ani, const char *dnis, route_info_t *route) {
    if (!db || !route || !ani || !dnis) return -1;
    
    memset(route, 0, sizeof(route_info_t));
    char query[1024];
    
    // First try: Find specific route for this ANI/DNIS
    snprintf(query, sizeof(query),
        "SELECT r.id, "
        "COALESCE(r.provider_a_id, 0), "
        "COALESCE(r.provider_b_id, 0), "
        "COALESCE(pa.uuid, ''), "
        "COALESCE(pb.uuid, ''), "
        "COALESCE(r.codec_preference, pb.codecs, 'PCMU,PCMA') "
        "FROM call_routes r "
        "JOIN call_source_data s ON r.source_data_id = s.id "
        "LEFT JOIN providers pa ON r.provider_a_id = pa.id "
        "LEFT JOIN providers pb ON r.provider_b_id = pb.id "
        "WHERE r.profile_id = %d "
        "AND s.ani = '%s' "
        "AND s.dnis = '%s' "
        "AND r.active = true "
        "ORDER BY r.priority ASC, RANDOM() "
        "LIMIT 1",
        profile_id, ani, dnis);
    
    db_result_t *result = db_query(db, query);
    
    if (result && result->num_rows > 0) {
        route->route_id = atoi(db_get_value(result, 0, 0));
        route->provider_a_id = atoi(db_get_value(result, 0, 1));
        route->provider_b_id = atoi(db_get_value(result, 0, 2));
        
        const char *pa_uuid = db_get_value(result, 0, 3);
        const char *pb_uuid = db_get_value(result, 0, 4);
        const char *codecs = db_get_value(result, 0, 5);
        
        if (pa_uuid) strncpy(route->provider_a_uuid, pa_uuid, sizeof(route->provider_a_uuid) - 1);
        if (pb_uuid) strncpy(route->provider_b_uuid, pb_uuid, sizeof(route->provider_b_uuid) - 1);
        if (codecs) strncpy(route->codecs, codecs, sizeof(route->codecs) - 1);
        
        db_free_result(result);
        LOG_INFO("Found specific route %d for %s -> %s", route->route_id, ani, dnis);
        return 0;
    }
    
    if (result) db_free_result(result);
    
    // Second try: Use default provider from profile
    LOG_INFO("No specific route for %s -> %s, trying default provider", ani, dnis);
    
    snprintf(query, sizeof(query),
        "SELECT "
        "COALESCE(cp.provider_b_id, 0), "
        "COALESCE(p.uuid, ''), "
        "COALESCE(p.codecs, 'PCMU,PCMA'), "
        "COALESCE(p.name, 'Unknown') "
        "FROM call_parameters cp "
        "LEFT JOIN providers p ON cp.provider_b_id = p.id "
        "WHERE cp.id = %d",
        profile_id);
    
    result = db_query(db, query);
    
    if (result && result->num_rows > 0) {
        int provider_id = atoi(db_get_value(result, 0, 0));
        const char *uuid = db_get_value(result, 0, 1);
        const char *codecs = db_get_value(result, 0, 2);
        const char *name = db_get_value(result, 0, 3);
        
        if (provider_id > 0 && uuid && strlen(uuid) > 0) {
            route->route_id = 0;  // Default route
            route->provider_a_id = 0;
            route->provider_b_id = provider_id;
            strncpy(route->provider_b_uuid, uuid, sizeof(route->provider_b_uuid) - 1);
            strncpy(route->codecs, codecs, sizeof(route->codecs) - 1);
            
            db_free_result(result);
            LOG_INFO("Using default provider %s (ID: %d) for %s -> %s", 
                     name, provider_id, ani, dnis);
            return 0;
        }
        
        db_free_result(result);
    }
    
    LOG_WARN("No route or default provider available for %s -> %s", ani, dnis);
    return -1;
}

// Generate a single call
static int generate_call(daemon_state_t *state) {
    if (!state || !state->db) return -1;
    
    // Get random ANI/DNIS pair
    db_result_t *result = db_query(state->db,
        "SELECT ani, dnis FROM call_source_data "
        "WHERE active = true "
        "ORDER BY RANDOM() LIMIT 1");
    
    if (!result || result->num_rows == 0) {
        LOG_WARN("No active source numbers available");
        if (result) db_free_result(result);
        return -1;
    }
    
    char ani[64] = {0}, dnis[64] = {0};
    strncpy(ani, db_get_value(result, 0, 0), sizeof(ani) - 1);
    strncpy(dnis, db_get_value(result, 0, 1), sizeof(dnis) - 1);
    db_free_result(result);
    
    // Select route with fallback
    route_info_t route;
    if (select_route(state->db, state->profile_id, ani, dnis, &route) != 0) {
        return -1;
    }
    
    // Generate unique call UUID
    char call_uuid[128];
    snprintf(call_uuid, sizeof(call_uuid), "call_%ld_%d_%d", 
             time(NULL), getpid(), rand() % 10000);
    
    // Make ASR decision
    bool answer = ((double)rand() / RAND_MAX * 100.0) < state->asr;
    
    // Calculate duration with variation
    int duration = 0;
    if (answer) {
        int range = state->acd_max - state->acd_min;
        duration = state->acd_min + (rand() % (range + 1));
        // Add small variation
        int variation = (rand() % 10) - 5;
        duration += variation;
        if (duration < state->acd_min) duration = state->acd_min;
        if (duration > state->acd_max) duration = state->acd_max;
    }
    
    // Insert call record
    char query[1024];
    snprintf(query, sizeof(query),
        "INSERT INTO generated_calls ("
        "call_uuid, ani, dnis, "
        "provider_a_id, provider_b_id, route_id, "
        "status, asr_decision, duration_seconds, initiated_at"
        ") VALUES ("
        "'%s', '%s', '%s', "
        "%s, %d, %d, "
        "'initiated', %s, %d, CURRENT_TIMESTAMP"
        ")",
        call_uuid, ani, dnis,
        route.provider_a_id > 0 ? "route.provider_a_id" : "NULL",
        route.provider_b_id, route.route_id,
        answer ? "true" : "false", duration);
    
    if (!db_query(state->db, query)) {
        LOG_ERROR("Failed to insert call record for %s", call_uuid);
        return -1;
    }
    
    // Generate FreeSWITCH command if provider UUID exists
    if (strlen(route.provider_b_uuid) > 0) {
        char fs_command[1024];
        snprintf(fs_command, sizeof(fs_command),
            "originate {"
            "origination_uuid=%s,"
            "origination_caller_id_number=%s,"
            "codec_string='%s',"
            "sip_h_X-Route-ID=%d,"
            "sip_h_X-ASR=%s,"
            "sip_h_X-Duration=%d"
            "}sofia/gateway/%s/%s &park()",
            call_uuid, ani, route.codecs, route.route_id,
            answer ? "answer" : "reject", duration,
            route.provider_b_uuid, dnis);
        
        char system_cmd[1536];
        snprintf(system_cmd, sizeof(system_cmd), 
                 "fs_cli -x \"%s\" > /dev/null 2>&1", fs_command);
        
        if (system(system_cmd) != 0) {
            LOG_WARN("FreeSWITCH command may have failed for %s", call_uuid);
        }
    }
    
    LOG_INFO("Call generated: %s -> %s (UUID: %s, Route: %d, ASR: %s, Duration: %ds)",
             ani, dnis, call_uuid, route.route_id,
             answer ? "Yes" : "No", duration);
    
    pthread_mutex_lock(&state->mutex);
    state->current_calls++;
    state->calls_this_minute++;
    pthread_mutex_unlock(&state->mutex);
    
    return 0;
}

// Update call count from database
static void update_call_count(daemon_state_t *state) {
    if (!state || !state->db) return;
    
    db_result_t *result = db_query(state->db,
        "SELECT COUNT(*) FROM generated_calls "
        "WHERE status IN ('initiated', 'ringing', 'answered') "
        "AND initiated_at >= CURRENT_TIMESTAMP - INTERVAL '5 minutes'");
    
    if (result && result->num_rows > 0) {
        pthread_mutex_lock(&state->mutex);
        state->current_calls = atoi(db_get_value(result, 0, 0));
        pthread_mutex_unlock(&state->mutex);
        db_free_result(result);
    }
}

// Generator thread
static void* generator_thread(void *arg) {
    daemon_state_t *state = (daemon_state_t*)arg;
    
    LOG_INFO("Generator thread started");
    LOG_INFO("Parameters: ACD=%d-%d, ASR=%.1f%%, Calls=%d-%d",
             state->acd_min, state->acd_max, state->asr,
             state->min_calls, state->max_calls);
    
    time_t last_update = 0;
    
    while (state->running) {
        time_t now = time(NULL);
        
        // Reset minute counter
        if (now / 60 != state->last_call_time / 60) {
            pthread_mutex_lock(&state->mutex);
            state->calls_this_minute = 0;
            state->last_call_time = now;
            pthread_mutex_unlock(&state->mutex);
        }
        
        // Update call count every 5 seconds
        if (now - last_update >= 5) {
            update_call_count(state);
            last_update = now;
        }
        
        pthread_mutex_lock(&state->mutex);
        int current = state->current_calls;
        int calls_minute = state->calls_this_minute;
        pthread_mutex_unlock(&state->mutex);
        
        // Generate calls if below max and within rate limit
        if (current < state->max_calls && calls_minute < 10) {
            if (generate_call(state) == 0) {
                // Random delay between calls (0.5 to 2 seconds)
                usleep(500000 + rand() % 1500000);
            } else {
                // If generation failed, wait longer
                sleep(2);
            }
        } else {
            // Wait before checking again
            sleep(1);
        }
    }
    
    LOG_INFO("Generator thread stopped");
    return NULL;
}

// Signal handler
static void signal_handler(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        LOG_INFO("Received signal %d, shutting down...", sig);
        g_state.running = false;
    }
}

// Main function
int main(int argc, char *argv[]) {
    LOG_INFO("FreeSWITCH Call Generator Daemon Starting");
    
    // Initialize
    srand(time(NULL));
    pthread_mutex_init(&g_state.mutex, NULL);
    write_pid_file();
    
    // Connect to database
    g_state.db = db_init(NULL);
    if (!g_state.db) {
        LOG_ERROR("Failed to connect to database");
        remove_pid_file();
        return 1;
    }
    
    // Load active profile
    db_result_t *result = db_query(g_state.db,
        "SELECT id, acd_min, acd_max, asr_percentage, "
        "min_simultaneous_calls, max_simultaneous_calls, "
        "COALESCE(provider_b_id, 0) "
        "FROM call_parameters "
        "WHERE active = true "
        "ORDER BY updated_at DESC "
        "LIMIT 1");
    
    if (!result || result->num_rows == 0) {
        LOG_ERROR("No active profile found. Create one with: callgen start --profile <name>");
        db_close(g_state.db);
        remove_pid_file();
        return 1;
    }
    
    g_state.profile_id = atoi(db_get_value(result, 0, 0));
    g_state.acd_min = atoi(db_get_value(result, 0, 1));
    g_state.acd_max = atoi(db_get_value(result, 0, 2));
    g_state.asr = atof(db_get_value(result, 0, 3));
    g_state.min_calls = atoi(db_get_value(result, 0, 4));
    g_state.max_calls = atoi(db_get_value(result, 0, 5));
    g_state.provider_b_id = atoi(db_get_value(result, 0, 6));
    db_free_result(result);
    
    LOG_INFO("Loaded profile %d: ACD=%d-%d, ASR=%.1f%%, Calls=%d-%d",
             g_state.profile_id, g_state.acd_min, g_state.acd_max,
             g_state.asr, g_state.min_calls, g_state.max_calls);
    
    // Verify we have source numbers
    result = db_query(g_state.db, "SELECT COUNT(*) FROM call_source_data WHERE active = true");
    if (result) {
        int count = atoi(db_get_value(result, 0, 0));
        db_free_result(result);
        if (count == 0) {
            LOG_ERROR("No source numbers available. Add with: callgen add-number --ani <n> --dnis <n>");
            db_close(g_state.db);
            remove_pid_file();
            return 1;
        }
        LOG_INFO("Found %d active source numbers", count);
    }
    
    // Set up signal handling
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGPIPE, SIG_IGN);
    
    // Start generator thread
    g_state.running = true;
    pthread_t generator_tid;
    if (pthread_create(&generator_tid, NULL, generator_thread, &g_state) != 0) {
        LOG_ERROR("Failed to create generator thread");
        db_close(g_state.db);
        remove_pid_file();
        return 1;
    }
    
    // Main loop - monitor and report stats
    while (g_state.running) {
        sleep(30);
        
        if (!g_state.running) break;
        
        pthread_mutex_lock(&g_state.mutex);
        int current = g_state.current_calls;
        pthread_mutex_unlock(&g_state.mutex);
        
        // Get statistics
        result = db_query(g_state.db,
            "SELECT COUNT(*), "
            "SUM(CASE WHEN asr_decision = true THEN 1 ELSE 0 END) "
            "FROM generated_calls "
            "WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour'");
        
        if (result && result->num_rows > 0) {
            int total = atoi(db_get_value(result, 0, 0));
            int answered = atoi(db_get_value(result, 0, 1));
            double asr = total > 0 ? (answered * 100.0 / total) : 0;
            
            LOG_INFO("Status: %d active, %d total/hour, ASR: %.1f%% (target: %.1f%%)",
                     current, total, asr, g_state.asr);
            
            db_free_result(result);
        }
    }
    
    // Cleanup
    LOG_INFO("Shutting down daemon...");
    pthread_join(generator_tid, NULL);
    pthread_mutex_destroy(&g_state.mutex);
    db_close(g_state.db);
    remove_pid_file();
    
    LOG_INFO("Daemon stopped");
    return 0;
}
