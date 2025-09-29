#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include <math.h>
#include <signal.h>
#include <sys/stat.h>
#include "generator/call_generator.h"
#include "generator/call_progress.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"
#include "utils/config.h"
#include "patterns/organic_traffic.h"
#include "autopilot/autopilot.h"
#include "validator/call_validator.h"

// Consistent path definitions
#define FREESWITCH_BASE "/usr/local/freeswitch"
#define SCRIPTS_DIR FREESWITCH_BASE "/scripts"
#define SOUNDS_DIR FREESWITCH_BASE "/sounds/callgen"
#define GATEWAY_DIR FREESWITCH_BASE "/conf/sip_profiles/external"
#define LUA_SCRIPTS_DIR SCRIPTS_DIR "/lua"

// Provider information structure
typedef struct {
    int id;
    char uuid[128];
    char name[128];
    char host[256];
    int port;
    char auth_type[32];
    char codecs[256];
    int current_calls;
    int capacity;
    bool active;
} provider_info_t;

// Route information structure
typedef struct {
    int route_id;
    provider_info_t provider_a;
    provider_info_t provider_b;
    char codec_preference[256];
    int priority;
    double weight;
} route_info_t;

// Call generator structure
struct call_generator {
    database_t *db;
    config_t *config;
    call_parameters_t params;
    pthread_t generator_thread;
    pthread_t monitor_thread;
    pthread_mutex_t mutex;
    bool running;
    int current_calls;
    time_t last_increase;
    time_t last_decrease;
    traffic_pattern_t *traffic_pattern;
    autopilot_status_t autopilot_status;
};

// Global for signal handling
static call_generator_t *g_generator = NULL;

// Signal handler for graceful shutdown
static void signal_handler(int sig) {
    if (sig == SIGTERM || sig == SIGINT) {
        LOG_INFO("GENERATOR", "Received signal %d, shutting down...", sig);
        if (g_generator) {
            g_generator->running = false;
        }
    }
}

// Ensure directories exist
static void ensure_directories(void) {
    struct stat st;
    
    // Create directories if they don't exist
    const char *dirs[] = {
        SCRIPTS_DIR,
        LUA_SCRIPTS_DIR,
        SOUNDS_DIR,
        GATEWAY_DIR,
        "/var/log/callgen",
        "/var/run",
        NULL
    };
    
    for (int i = 0; dirs[i] != NULL; i++) {
        if (stat(dirs[i], &st) == -1) {
            if (mkdir(dirs[i], 0755) == 0) {
                LOG_INFO("GENERATOR", "Created directory: %s", dirs[i]);
            } else {
                LOG_WARN("GENERATOR", "Failed to create directory: %s", dirs[i]);
            }
        }
    }
}

// Get provider info by ID with UUID consistency
static int get_provider_info(database_t *db, int provider_id, provider_info_t *info) {
    if (!db || !info || provider_id <= 0) return -1;
    
    memset(info, 0, sizeof(provider_info_t));
    
    char query[512];
    snprintf(query, sizeof(query),
            "SELECT id, uuid, name, host, port, auth_type, codecs, "
            "current_calls, capacity, active "
            "FROM providers WHERE id = %d",
            provider_id);
    
    db_result_t *result = db_query(db, query);
    if (!result || result->num_rows == 0) {
        LOG_ERROR("GENERATOR", "Provider %d not found", provider_id);
        if (result) db_free_result(result);
        return -1;
    }
    
    info->id = atoi(db_get_value(result, 0, 0));
    strncpy(info->uuid, db_get_value(result, 0, 1), sizeof(info->uuid) - 1);
    strncpy(info->name, db_get_value(result, 0, 2), sizeof(info->name) - 1);
    strncpy(info->host, db_get_value(result, 0, 3), sizeof(info->host) - 1);
    info->port = atoi(db_get_value(result, 0, 4));
    strncpy(info->auth_type, db_get_value(result, 0, 5), sizeof(info->auth_type) - 1);
    strncpy(info->codecs, db_get_value(result, 0, 6), sizeof(info->codecs) - 1);
    info->current_calls = atoi(db_get_value(result, 0, 7));
    info->capacity = atoi(db_get_value(result, 0, 8));
    info->active = (strcmp(db_get_value(result, 0, 9), "t") == 0);
    
    db_free_result(result);
    
    // Ensure provider has a UUID, generate if missing
    if (strlen(info->uuid) == 0) {
        snprintf(info->uuid, sizeof(info->uuid), "callgen_%s_%ld_%d",
                info->name, time(NULL), rand() % 10000);
        
        // Update database with new UUID
        snprintf(query, sizeof(query),
                "UPDATE providers SET uuid = '%s' WHERE id = %d",
                info->uuid, info->id);
        db_query(db, query);
        
        LOG_INFO("GENERATOR", "Generated UUID for provider %s: %s", 
                info->name, info->uuid);
    }
    
    LOG_DEBUG("GENERATOR", "Loaded provider: ID=%d, UUID=%s, Name=%s, Host=%s:%d",
              info->id, info->uuid, info->name, info->host, info->port);
    
    return 0;
}

// Select best route for call with consistent UUID usage
static int select_route(database_t *db, int profile_id, const char *ani, 
                       const char *dnis, route_info_t *route) {
    if (!db || !route || !ani || !dnis) return -1;
    
    memset(route, 0, sizeof(route_info_t));
    
    char query[1024];
    
    // Try to find specific route for this ANI/DNIS
    snprintf(query, sizeof(query),
            "SELECT r.id, r.provider_a_id, r.provider_b_id, "
            "r.codec_preference, r.priority, r.weight "
            "FROM call_routes r "
            "JOIN call_source_data s ON r.source_data_id = s.id "
            "WHERE r.profile_id = %d AND s.ani = '%s' AND s.dnis = '%s' "
            "AND r.active = true "
            "ORDER BY r.priority, RANDOM() * r.weight DESC "
            "LIMIT 1",
            profile_id, ani, dnis);
    
    db_result_t *result = db_query(db, query);
    
    if (result && result->num_rows > 0) {
        route->route_id = atoi(db_get_value(result, 0, 0));
        int provider_a_id = atoi(db_get_value(result, 0, 1));
        int provider_b_id = atoi(db_get_value(result, 0, 2));
        strncpy(route->codec_preference, db_get_value(result, 0, 3), 
                sizeof(route->codec_preference) - 1);
        route->priority = atoi(db_get_value(result, 0, 4));
        route->weight = atof(db_get_value(result, 0, 5));
        db_free_result(result);
        
        // Get provider A info
        if (get_provider_info(db, provider_a_id, &route->provider_a) != 0) {
            LOG_ERROR("GENERATOR", "Failed to get provider A info for route %d", route->route_id);
            return -1;
        }
        
        // Get provider B info
        if (get_provider_info(db, provider_b_id, &route->provider_b) != 0) {
            LOG_ERROR("GENERATOR", "Failed to get provider B info for route %d", route->route_id);
            return -1;
        }
        
        // Check capacity
        if (route->provider_a.current_calls >= route->provider_a.capacity ||
            route->provider_b.current_calls >= route->provider_b.capacity) {
            LOG_WARN("GENERATOR", "Route %d at capacity, finding alternative", route->route_id);
            return -1;
        }
        
        // Update provider call counts
        snprintf(query, sizeof(query),
                "UPDATE providers SET current_calls = current_calls + 1 "
                "WHERE id IN (%d, %d)",
                route->provider_a.id, route->provider_b.id);
        db_query(db, query);
        
        LOG_DEBUG("GENERATOR", "Selected route %d: %s(%s) -> %s(%s)",
                  route->route_id, 
                  route->provider_a.name, route->provider_a.uuid,
                  route->provider_b.name, route->provider_b.uuid);
        
        return 0;
    }
    
    if (result) db_free_result(result);
    
    // Fall back to default providers from profile
    snprintf(query, sizeof(query),
            "SELECT cp.provider_a_id, cp.provider_b_id "
            "FROM call_parameters cp WHERE cp.id = %d",
            profile_id);
    
    result = db_query(db, query);
    
    if (result && result->num_rows > 0) {
        route->route_id = 0;  // Default route
        int provider_a_id = atoi(db_get_value(result, 0, 0));
        int provider_b_id = atoi(db_get_value(result, 0, 1));
        db_free_result(result);
        
        // Get provider info
        if (provider_a_id > 0) {
            if (get_provider_info(db, provider_a_id, &route->provider_a) != 0) {
                LOG_WARN("GENERATOR", "No provider A configured");
            }
        }
        
        if (provider_b_id > 0) {
            if (get_provider_info(db, provider_b_id, &route->provider_b) != 0) {
                LOG_ERROR("GENERATOR", "No provider B configured");
                return -1;
            }
        } else {
            LOG_ERROR("GENERATOR", "No provider B configured for profile");
            return -1;
        }
        
        // Use provider codecs if no preference
        if (strlen(route->codec_preference) == 0) {
            strncpy(route->codec_preference, route->provider_a.codecs,
                    sizeof(route->codec_preference) - 1);
        }
        
        return 0;
    }
    
    if (result) db_free_result(result);
    
    LOG_ERROR("GENERATOR", "No route available for %s -> %s", ani, dnis);
    return -1;
}

// Generate dynamic Lua script for call
static int generate_lua_script(const char *call_uuid, const char *ani, const char *dnis,
                               bool answer, int duration, const char *audio_file) {
    char lua_path[512];
    snprintf(lua_path, sizeof(lua_path), "%s/call_%s.lua", LUA_SCRIPTS_DIR, call_uuid);
    
    FILE *fp = fopen(lua_path, "w");
    if (!fp) {
        LOG_ERROR("GENERATOR", "Cannot create Lua script: %s", lua_path);
        return -1;
    }
    
    fprintf(fp, "-- Auto-generated call script\n");
    fprintf(fp, "-- UUID: %s, ANI: %s, DNIS: %s\n\n", call_uuid, ani, dnis);
    
    fprintf(fp, "session:setVariable(\"call_uuid\", \"%s\")\n", call_uuid);
    fprintf(fp, "session:setVariable(\"effective_caller_id_number\", \"%s\")\n", ani);
    fprintf(fp, "session:setVariable(\"effective_destination_number\", \"%s\")\n", dnis);
    fprintf(fp, "\n");
    
    if (!answer) {
        // Reject call scenario
        fprintf(fp, "-- Call rejection scenario\n");
        fprintf(fp, "session:execute(\"ring_ready\")\n");
        fprintf(fp, "session:sleep(%d)\n", 3000 + (rand() % 5000));
        
        const char *causes[] = {"USER_BUSY", "NO_ANSWER", "CALL_REJECTED", "NORMAL_CLEARING"};
        fprintf(fp, "session:hangup(\"%s\")\n", causes[rand() % 4]);
    } else {
        // Answer call scenario
        fprintf(fp, "-- Call answer scenario\n");
        fprintf(fp, "session:execute(\"ring_ready\")\n");
        fprintf(fp, "session:sleep(%d)\n", 2000 + (rand() % 4000));
        fprintf(fp, "session:answer()\n");
        fprintf(fp, "session:sleep(1000)\n\n");
        
        if (audio_file && strlen(audio_file) > 0) {
            fprintf(fp, "-- Play audio file\n");
            fprintf(fp, "local audio = \"%s\"\n", audio_file);
            fprintf(fp, "local end_time = os.time() + %d\n", duration);
            fprintf(fp, "while os.time() < end_time and session:ready() do\n");
            fprintf(fp, "    session:execute(\"playback\", audio)\n");
            fprintf(fp, "end\n");
        } else {
            fprintf(fp, "-- Default audio behavior\n");
            fprintf(fp, "session:execute(\"playback\", \"silence_stream://%d\")\n", 
                    duration * 1000);
        }
        
        fprintf(fp, "\nif session:ready() then\n");
        fprintf(fp, "    session:hangup(\"NORMAL_CLEARING\")\n");
        fprintf(fp, "end\n");
    }
    
    fclose(fp);
    
    LOG_DEBUG("GENERATOR", "Created Lua script: %s", lua_path);
    return 0;
}

// Generate gateway XML configuration
static int generate_gateway_xml(const provider_info_t *provider) {
    if (!provider || strlen(provider->uuid) == 0) return -1;
    
    char xml_path[512];
    snprintf(xml_path, sizeof(xml_path), "%s/%s.xml", GATEWAY_DIR, provider->uuid);
    
    FILE *fp = fopen(xml_path, "w");
    if (!fp) {
        LOG_ERROR("GENERATOR", "Cannot create gateway XML: %s", xml_path);
        return -1;
    }
    
    fprintf(fp, "<include>\n");
    fprintf(fp, "  <gateway name=\"%s\">\n", provider->uuid);
    fprintf(fp, "    <!-- Provider: %s (ID: %d) -->\n", provider->name, provider->id);
    fprintf(fp, "    <param name=\"realm\" value=\"%s\"/>\n", provider->host);
    fprintf(fp, "    <param name=\"from-domain\" value=\"%s\"/>\n", provider->host);
    fprintf(fp, "    <param name=\"proxy\" value=\"%s\"/>\n", provider->host);
    fprintf(fp, "    <param name=\"sip-port\" value=\"%d\"/>\n", provider->port);
    fprintf(fp, "    <param name=\"register\" value=\"false\"/>\n");
    fprintf(fp, "    <param name=\"caller-id-in-from\" value=\"true\"/>\n");
    fprintf(fp, "    <param name=\"context\" value=\"public\"/>\n");
    fprintf(fp, "    <param name=\"codec-prefs\" value=\"%s\"/>\n", provider->codecs);
    fprintf(fp, "    <param name=\"rtp-timeout-sec\" value=\"300\"/>\n");
    fprintf(fp, "    <param name=\"rtp-hold-timeout-sec\" value=\"1800\"/>\n");
    
    if (strcmp(provider->auth_type, "userpass") == 0) {
        // Get credentials from database
        char query[512];
        snprintf(query, sizeof(query),
                "SELECT auth_username, auth_password FROM providers WHERE id = %d",
                provider->id);
        
        database_t *db = db_init(NULL);
        if (db) {
            db_result_t *result = db_query(db, query);
            if (result && result->num_rows > 0) {
                const char *username = db_get_value(result, 0, 0);
                const char *password = db_get_value(result, 0, 1);
                
                if (username && strlen(username) > 0) {
                    fprintf(fp, "    <param name=\"username\" value=\"%s\"/>\n", username);
                    fprintf(fp, "    <param name=\"password\" value=\"%s\"/>\n", 
                            password ? password : "");
                    fprintf(fp, "    <param name=\"register\" value=\"true\"/>\n");
                }
                
                db_free_result(result);
            }
            db_close(db);
        }
    }
    
    fprintf(fp, "    <param name=\"ping\" value=\"30\"/>\n");
    fprintf(fp, "    <param name=\"retry-seconds\" value=\"30\"/>\n");
    fprintf(fp, "  </gateway>\n");
    fprintf(fp, "</include>\n");
    
    fclose(fp);
    
    LOG_INFO("GENERATOR", "Created/Updated gateway XML for %s: %s", 
             provider->name, xml_path);
    
    // Reload FreeSWITCH profile
    char command[256];
    snprintf(command, sizeof(command), 
             "fs_cli -x 'sofia profile external rescan' 2>/dev/null");
    system(command);
    
    return 0;
}

// Generate a single call with proper UUID handling
static int generate_call(call_generator_t *gen) {
    if (!gen || !gen->db) return -1;
    
    // Get random ANI/DNIS
    db_result_t *result = db_query(gen->db,
            "SELECT ani, dnis FROM call_source_data "
            "WHERE active = true ORDER BY RANDOM() LIMIT 1");
    
    if (!result || result->num_rows == 0) {
        LOG_WARN("GENERATOR", "No source numbers available");
        if (result) db_free_result(result);
        return -1;
    }
    
    char ani[64], dnis[64];
    strncpy(ani, db_get_value(result, 0, 0), sizeof(ani) - 1);
    strncpy(dnis, db_get_value(result, 0, 1), sizeof(dnis) - 1);
    db_free_result(result);
    
    // Select route
    route_info_t route;
    if (select_route(gen->db, gen->params.profile_id, ani, dnis, &route) != 0) {
        LOG_WARN("GENERATOR", "No route available for %s -> %s", ani, dnis);
        return -1;
    }
    
    // Generate unique call UUID
    char call_uuid[128];
    snprintf(call_uuid, sizeof(call_uuid), "%ld_%d_%d_%d", 
             time(NULL), getpid(), rand() % 10000, gen->current_calls);
    
    // ASR decision with organic variation
    bool answer = should_answer_call(gen->params.asr_percentage, time(NULL));
    int duration = 0;
    
    if (answer) {
        duration = generate_organic_duration(gen->params.acd_min, gen->params.acd_max);
    }
    
    // Get audio file if configured
    char audio_file[256] = "";
    if (gen->params.audio_file && strlen(gen->params.audio_file) > 0) {
        strncpy(audio_file, gen->params.audio_file, sizeof(audio_file) - 1);
    }
    
    // Insert call record with provider UUIDs
    char query[1024];
    snprintf(query, sizeof(query),
            "INSERT INTO generated_calls (call_uuid, ani, dnis, "
            "provider_a_id, provider_b_id, route_id, "
            "provider_a_uuid, provider_b_uuid, "
            "status, asr_decision, duration_seconds, audio_file) "
            "VALUES ('%s', '%s', '%s', %d, %d, %d, '%s', '%s', "
            "'initiated', %s, %d, '%s')",
            call_uuid, ani, dnis,
            route.provider_a.id, route.provider_b.id, route.route_id,
            route.provider_a.uuid, route.provider_b.uuid,
            answer ? "true" : "false", duration, audio_file);
    
    if (!db_query(gen->db, query)) {
        LOG_ERROR("GENERATOR", "Failed to insert call record");
        
        // Decrement provider call counts
        snprintf(query, sizeof(query),
                "UPDATE providers SET current_calls = GREATEST(0, current_calls - 1) "
                "WHERE id IN (%d, %d)",
                route.provider_a.id, route.provider_b.id);
        db_query(gen->db, query);
        
        return -1;
    }
    
    // Ensure gateway configuration exists
    generate_gateway_xml(&route.provider_b);
    
    // Generate Lua script for this call
    generate_lua_script(call_uuid, ani, dnis, answer, duration, audio_file);
    
    // Build FreeSWITCH originate command using provider UUID
    char fs_command[2048];
    snprintf(fs_command, sizeof(fs_command),
            "originate {origination_uuid=%s,"
            "origination_caller_id_number=%s,"
            "origination_caller_id_name='CallGen',"
            "codec_string='%s',"
            "sip_h_X-Route-ID=%d,"
            "sip_h_X-Provider-A=%s,"
            "sip_h_X-Provider-B=%s,"
            "sip_h_X-ASR=%s,"
            "sip_h_X-Duration=%d,"
            "ignore_early_media=true,"
            "call_timeout=60}"
            "sofia/gateway/%s/%s "
            "&lua(call_%s.lua)",
            call_uuid, ani,
            strlen(route.codec_preference) > 0 ? route.codec_preference : route.provider_b.codecs,
            route.route_id,
            route.provider_a.uuid,
            route.provider_b.uuid,
            answer ? "answer" : "reject",
            duration,
            route.provider_b.uuid,  // Use UUID instead of name
            dnis,
            call_uuid);
    
    // Execute via fs_cli
    char system_cmd[2560];
    snprintf(system_cmd, sizeof(system_cmd), 
             "fs_cli -x \"%s\" > /dev/null 2>&1 &", fs_command);
    
    int exec_result = system(system_cmd);
    
    if (exec_result != 0) {
        LOG_ERROR("GENERATOR", "Failed to originate call: %s", call_uuid);
        
        // Update call status
        snprintf(query, sizeof(query),
                "UPDATE generated_calls SET status = 'failed', "
                "ended_at = CURRENT_TIMESTAMP WHERE call_uuid = '%s'",
                call_uuid);
        db_query(gen->db, query);
        
        // Decrement provider call counts
        snprintf(query, sizeof(query),
                "UPDATE providers SET current_calls = GREATEST(0, current_calls - 1) "
                "WHERE id IN (%d, %d)",
                route.provider_a.id, route.provider_b.id);
        db_query(gen->db, query);
        
        return -1;
    }
    
    LOG_INFO("GENERATOR", "Call initiated: %s -> %s via %s(%s)->%s(%s) [UUID: %s, ASR: %s, Duration: %ds]",
             ani, dnis,
             route.provider_a.name, route.provider_a.uuid,
             route.provider_b.name, route.provider_b.uuid,
             call_uuid, answer ? "Yes" : "No", duration);
    
    // Update counter
    pthread_mutex_lock(&gen->mutex);
    gen->current_calls++;
    pthread_mutex_unlock(&gen->mutex);
    
    // Start call progress simulation
    pthread_t progress_thread;
    call_progress_data_t *progress_data = calloc(1, sizeof(call_progress_data_t));
    if (progress_data) {
        strncpy(progress_data->call_uuid, call_uuid, sizeof(progress_data->call_uuid) - 1);
        strncpy(progress_data->ani, ani, sizeof(progress_data->ani) - 1);
        strncpy(progress_data->dnis, dnis, sizeof(progress_data->dnis) - 1);
        progress_data->answer = answer;
        progress_data->duration = duration;
        progress_data->db = gen->db;
        
        pthread_create(&progress_thread, NULL, simulate_call_progress, progress_data);
        pthread_detach(progress_thread);
    }
    
    return 0;
}

// Helper function for organic ASR decision
bool should_answer_call(double asr_percentage, time_t current_time) {
    // Add time-based variation to ASR
    struct tm *tm = localtime(&current_time);
    double time_factor = 1.0;
    
    // Lower ASR during night hours (more realistic)
    if (tm->tm_hour >= 22 || tm->tm_hour < 6) {
        time_factor = 0.7;  // 30% lower ASR at night
    } else if (tm->tm_hour >= 6 && tm->tm_hour < 9) {
        time_factor = 0.9;  // Morning ramp-up
    } else if (tm->tm_hour >= 18 && tm->tm_hour < 22) {
        time_factor = 1.1;  // Evening peak
    }
    
    double adjusted_asr = asr_percentage * time_factor;
    if (adjusted_asr > 100) adjusted_asr = 100;
    
    double random_val = ((double)rand() / RAND_MAX) * 100.0;
    return random_val < adjusted_asr;
}

// Create generator
call_generator_t* call_generator_create(database_t *db) {
    call_generator_t *gen = calloc(1, sizeof(call_generator_t));
    if (!gen) return NULL;
    
    gen->db = db;
    gen->config = config_load(NULL);
    pthread_mutex_init(&gen->mutex, NULL);
    gen->running = false;
    gen->current_calls = 0;
    gen->traffic_pattern = traffic_pattern_create();
    
    // Seed random number generator
    srand(time(NULL) ^ getpid());
    
    // Ensure directories exist
    ensure_directories();
    
    return gen;
}

// Destroy generator
void call_generator_destroy(call_generator_t *gen) {
    if (!gen) return;
    
    call_generator_stop(gen);
    pthread_mutex_destroy(&gen->mutex);
    
    if (gen->traffic_pattern) {
        traffic_pattern_destroy(gen->traffic_pattern);
    }
    
    if (gen->config) {
        config_free(gen->config);
    }
    
    free(gen);
}

// Generator thread function
void* generator_thread_func(void *arg) {
    call_generator_t *gen = (call_generator_t*)arg;
    
    LOG_INFO("GENERATOR", "Generator thread started");
    LOG_INFO("GENERATOR", "Profile parameters: ACD=%d-%d, ASR=%.1f%%, Calls=%d-%d",
            gen->params.acd_min, gen->params.acd_max, gen->params.asr_percentage,
            gen->params.min_simultaneous_calls, gen->params.max_simultaneous_calls);
    
    time_t last_call_time = 0;
    int calls_this_minute = 0;
    
    while (gen->running) {
        pthread_mutex_lock(&gen->mutex);
        int current = gen->current_calls;
        pthread_mutex_unlock(&gen->mutex);
        
        time_t now = time(NULL);
        
        // Reset minute counter
        if (now / 60 != last_call_time / 60) {
            calls_this_minute = 0;
            last_call_time = now;
        }
        
        // Calculate target based on traffic pattern
        int target = gen->params.min_simultaneous_calls;
        
        if (gen->traffic_pattern) {
            target = calculate_target_calls(gen->traffic_pattern);
        } else {
            // Simple linear increase to max
            if (current < gen->params.max_simultaneous_calls) {
                target = current + 1;
            }
        }
        
        // Generate calls to reach target
        if (current < target && calls_this_minute < gen->params.increase_rate) {
            int to_generate = (target - current);
            if (to_generate > gen->params.increase_rate - calls_this_minute) {
                to_generate = gen->params.increase_rate - calls_this_minute;
            }
            
            for (int i = 0; i < to_generate && gen->running; i++) {
                if (generate_call(gen) == 0) {
                    calls_this_minute++;
                    
                    // Random delay between calls (100ms to 2s)
                    usleep(100000 + rand() % 1900000);
                }
            }
        }
        
        sleep(1);
    }
    
    LOG_INFO("GENERATOR", "Generator thread stopped");
    return NULL;
}

// Monitor thread function
void* monitor_thread_func(void *arg) {
    call_generator_t *gen = (call_generator_t*)arg;
    
    LOG_INFO("GENERATOR", "Monitor thread started");
    
    while (gen->running) {
        sleep(60);  // Update every minute
        
        // Calculate statistics
        db_result_t *result = db_query(gen->db,
            "SELECT COUNT(*) as total, "
            "SUM(CASE WHEN status IN ('completed', 'answered') THEN 1 ELSE 0 END) as answered, "
            "SUM(CASE WHEN status = 'rejected' THEN 1 ELSE 0 END) as rejected, "
            "AVG(CASE WHEN duration_seconds > 0 THEN duration_seconds ELSE NULL END) as avg_duration "
            "FROM generated_calls "
            "WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour'");
        
        if (result && result->num_rows > 0) {
            int total = atoi(db_get_value(result, 0, 0));
            int answered = atoi(db_get_value(result, 0, 1));
            int rejected = atoi(db_get_value(result, 0, 2));
            double avg_duration = atof(db_get_value(result, 0, 3));
            double actual_asr = total > 0 ? (answered * 100.0 / total) : 0;
            
            pthread_mutex_lock(&gen->mutex);
            int active = gen->current_calls;
            pthread_mutex_unlock(&gen->mutex);
            
            // Insert statistics
            char query[512];
            snprintf(query, sizeof(query),
                "INSERT INTO call_statistics (active_calls, total_calls_hour, "
                "answered_calls_hour, rejected_calls_hour, avg_duration_seconds, asr_actual) "
                "VALUES (%d, %d, %d, %d, %.2f, %.2f)",
                active, total, answered, rejected, avg_duration, actual_asr);
            
            db_query(gen->db, query);
            
            LOG_INFO("GENERATOR", "Stats - Active: %d, Hourly: %d (Ans: %d, Rej: %d), "
                    "Avg Duration: %.1fs, ASR: %.1f%% (Target: %.1f%%)",
                    active, total, answered, rejected, avg_duration, 
                    actual_asr, gen->params.asr_percentage);
            
            db_free_result(result);
        }
    }
    
    LOG_INFO("GENERATOR", "Monitor thread stopped");
    return NULL;
}

// Start generator
int call_generator_start(call_generator_t *gen, call_parameters_t *params) {
    if (!gen || !params || gen->running) return -1;
    
    memcpy(&gen->params, params, sizeof(call_parameters_t));
    gen->running = true;
    gen->last_increase = time(NULL);
    gen->last_decrease = time(NULL);
    
    // Set up signal handling
    g_generator = gen;
    signal(SIGTERM, signal_handler);
    signal(SIGINT, signal_handler);
    
    // Configure traffic pattern
    if (gen->traffic_pattern) {
        gen->traffic_pattern->min_calls = params->min_simultaneous_calls;
        gen->traffic_pattern->max_calls = params->max_simultaneous_calls;
    }
    
    // Start threads
    if (pthread_create(&gen->generator_thread, NULL, generator_thread_func, gen) != 0) {
        LOG_ERROR("GENERATOR", "Failed to create generator thread");
        gen->running = false;
        return -1;
    }
    
    if (pthread_create(&gen->monitor_thread, NULL, monitor_thread_func, gen) != 0) {
        LOG_ERROR("GENERATOR", "Failed to create monitor thread");
        gen->running = false;
        pthread_cancel(gen->generator_thread);
        return -1;
    }
    
    // Initialize autopilot if enabled
    if (params->autopilot_enabled) {
        if (autopilot_init(gen->db, params->profile_id) == 0) {
            LOG_INFO("GENERATOR", "Autopilot initialized");
        }
    }
    
    LOG_INFO("GENERATOR", "Call generator started with profile %d", params->profile_id);
    return 0;
}

// Stop generator
void call_generator_stop(call_generator_t *gen) {
    if (!gen || !gen->running) return;
    
    LOG_INFO("GENERATOR", "Stopping call generator");
    gen->running = false;
    
    // Stop autopilot if running
    if (gen->params.autopilot_enabled) {
        autopilot_shutdown();
    }
    
    pthread_join(gen->generator_thread, NULL);
    pthread_join(gen->monitor_thread, NULL);
    
    // Update provider call counts
    char query[256];
    snprintf(query, sizeof(query),
            "UPDATE providers SET current_calls = 0 WHERE current_calls > 0");
    db_query(gen->db, query);
    
    LOG_INFO("GENERATOR", "Call generator stopped");
}

// Get statistics
void call_generator_get_stats(call_generator_t *gen, int *active, int *total_hour, double *asr_actual) {
    if (!gen) return;
    
    pthread_mutex_lock(&gen->mutex);
    if (active) *active = gen->current_calls;
    pthread_mutex_unlock(&gen->mutex);
    
    // Get from database
    db_result_t *result = db_query(gen->db,
        "SELECT total_calls_hour, asr_actual FROM call_statistics "
        "ORDER BY timestamp DESC LIMIT 1");
    
    if (result && result->num_rows > 0) {
        if (total_hour) *total_hour = atoi(db_get_value(result, 0, 0));
        if (asr_actual) *asr_actual = atof(db_get_value(result, 0, 1));
        db_free_result(result);
    }
}
