#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <pthread.h>
#include <unistd.h>
#include <math.h>
#include <signal.h>
#include "generator/call_generator.h"
#include "db/database.h"
#include "utils/logger.h"

struct call_generator {
   database_t *db;
   call_parameters_t params;
   pthread_t generator_thread;
   pthread_t monitor_thread;
   pthread_mutex_t mutex;
   bool running;
   int current_calls;
   time_t last_increase;
   time_t last_decrease;
};

// Global for signal handling
static call_generator_t *g_generator = NULL;

// Signal handler for graceful shutdown
static void signal_handler(int sig) {
   if (sig == SIGTERM || sig == SIGINT) {
       if (g_generator) {
           g_generator->running = false;
       }
   }
}

// Random duration with organic variation using Box-Muller transform for gaussian distribution
static int get_random_duration(int min_seconds, int max_seconds) {
   static int have_spare = 0;
   static double spare;
   
   double gaussian;
   if (have_spare) {
       have_spare = 0;
       gaussian = spare;
   } else {
       double u, v, s;
       do {
           u = (rand() / ((double) RAND_MAX)) * 2.0 - 1.0;
           v = (rand() / ((double) RAND_MAX)) * 2.0 - 1.0;
           s = u * u + v * v;
       } while (s >= 1.0 || s == 0.0);
       
       s = sqrt(-2.0 * log(s) / s);
       spare = v * s;
       have_spare = 1;
       gaussian = u * s;
   }
   
   // Convert gaussian to 0-1 range with center at 0.5
   gaussian = gaussian * 0.2 + 0.5;
   if (gaussian < 0) gaussian = 0;
   if (gaussian > 1) gaussian = 1;
   
   int duration = min_seconds + (int)((max_seconds - min_seconds) * gaussian);
   
   // Add small random variation
   int variation = (rand() % 10) - 5;
   duration += variation;
   
   if (duration < min_seconds) duration = min_seconds;
   if (duration > max_seconds) duration = max_seconds;
   
   return duration;
}

// ASR decision with time-based variation
static bool should_answer_call(double asr_percentage, time_t current_time) {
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

// Check if within schedule
static bool is_within_schedule(call_generator_t *gen) {
   time_t now = time(NULL);
   struct tm *tm = localtime(&now);
   
   const char *day_names[] = {"sunday", "monday", "tuesday", "wednesday", 
                              "thursday", "friday", "saturday"};
   const char *current_day = day_names[tm->tm_wday];
   const char *day_type = (tm->tm_wday >= 1 && tm->tm_wday <= 5) ? "weekday" : "weekend";
   
   char query[512];
   snprintf(query, sizeof(query),
       "SELECT COUNT(*) FROM call_schedules "
       "WHERE profile_id = %d AND active = true "
       "AND (day_type = '%s' OR day_type = '%s') "
       "AND '%02d:%02d:00' BETWEEN start_time AND end_time",
       gen->params.profile_id, day_type, current_day,
       tm->tm_hour, tm->tm_min);
   
   db_result_t *result = db_query(gen->db, query);
   bool within = false;
   
   if (result && result->num_rows > 0) {
       int count = atoi(db_get_value(result, 0, 0));
       within = (count > 0);
       db_free_result(result);
   }
   
   return within;
}

// Generate a single call
static int generate_call(call_generator_t *gen) {
   // Get random source data
   db_result_t *result = db_query(gen->db,
       "SELECT ani, dnis FROM call_source_data "
       "WHERE active = true ORDER BY RANDOM() LIMIT 1");
   
   if (!result || result->num_rows == 0) {
       LOG_WARN("No source numbers available");
       if (result) db_free_result(result);
       return -1;
   }
   
   char ani[64], dnis[64];
   strncpy(ani, db_get_value(result, 0, 0), sizeof(ani) - 1);
   strncpy(dnis, db_get_value(result, 0, 1), sizeof(dnis) - 1);
   db_free_result(result);
   
   // Generate unique call UUID
   char call_uuid[64];
   snprintf(call_uuid, sizeof(call_uuid), "%ld-%d-%d", 
            time(NULL), getpid(), rand());
   
   // Make ASR decision with time variation
   bool answer = should_answer_call(gen->params.asr_percentage, time(NULL));
   int duration = 0;
   
   if (answer) {
       duration = get_random_duration(gen->params.acd_min, gen->params.acd_max);
   }
   
   // Insert call record
   char query[1024];
   snprintf(query, sizeof(query),
       "INSERT INTO generated_calls (call_uuid, ani, dnis, provider_a_id, provider_b_id, "
       "status, asr_decision, duration_seconds) "
       "VALUES ('%s', '%s', '%s', %d, %d, 'initiated', %s, %d)",
       call_uuid, ani, dnis, 
       gen->params.provider_a_id, gen->params.provider_b_id,
       answer ? "true" : "false", duration);
   
   if (!db_query(gen->db, query)) {
       LOG_ERROR("Failed to insert call record");
       return -1;
   }
   
   // Generate FreeSWITCH originate command
   char fs_command[1024];
   if (gen->params.provider_b_id > 0) {
       // Get provider UUID
       snprintf(query, sizeof(query), 
           "SELECT uuid FROM providers WHERE id = %d", gen->params.provider_b_id);
       result = db_query(gen->db, query);
       
       if (result && result->num_rows > 0) {
           const char *provider_uuid = db_get_value(result, 0, 0);
           
           snprintf(fs_command, sizeof(fs_command),
               "originate {origination_uuid=%s,origination_caller_id_number=%s,"
               "call_timeout=60,hangup_after_bridge=true}"
               "sofia/gateway/%s/%s &park()",
               call_uuid, ani, provider_uuid, dnis);
           
           db_free_result(result);
       } else {
           LOG_ERROR("Provider not found");
           return -1;
       }
   } else {
       // Local test call
       snprintf(fs_command, sizeof(fs_command),
           "originate {origination_uuid=%s,origination_caller_id_number=%s}"
           "sofia/internal/%s@127.0.0.1 &park()",
           call_uuid, ani, dnis);
   }
   
   // Execute FreeSWITCH command
   char system_cmd[1536];
   snprintf(system_cmd, sizeof(system_cmd), "fs_cli -x \"%s\" > /dev/null 2>&1", fs_command);
   system(system_cmd);
   
   LOG_INFO("Generated call: %s -> %s (UUID: %s, Answer: %s, Duration: %ds)",
            ani, dnis, call_uuid, answer ? "Yes" : "No", duration);
   
   // Update counter
   pthread_mutex_lock(&gen->mutex);
   gen->current_calls++;
   pthread_mutex_unlock(&gen->mutex);
   
   // Simulate call progress in background
   pthread_t progress_thread;
   call_progress_data_t *progress_data = malloc(sizeof(call_progress_data_t));
   strncpy(progress_data->call_uuid, call_uuid, sizeof(progress_data->call_uuid) - 1);
   progress_data->answer = answer;
   progress_data->duration = duration;
   progress_data->gen = gen;
   
   pthread_create(&progress_thread, NULL, simulate_call_progress, progress_data);
   pthread_detach(progress_thread);
   
   return 0;
}

// Simulate call progress
void* simulate_call_progress(void *arg) {
   call_progress_data_t *data = (call_progress_data_t*)arg;
   call_generator_t *gen = (call_generator_t*)data->gen;
   char query[512];
   
   // Simulate ringing (2-8 seconds with variation)
   int ring_time = 2 + rand() % 7;
   sleep(ring_time);
   
   snprintf(query, sizeof(query),
       "UPDATE generated_calls SET status = 'ringing' WHERE call_uuid = '%s'",
       data->call_uuid);
   db_query(gen->db, query);
   
   if (data->answer) {
       // Answer delay (1-5 seconds)
       sleep(1 + rand() % 5);
       
       snprintf(query, sizeof(query),
           "UPDATE generated_calls SET status = 'answered', answered_at = CURRENT_TIMESTAMP "
           "WHERE call_uuid = '%s'", data->call_uuid);
       db_query(gen->db, query);
       
       LOG_INFO("Call %s answered, holding for %d seconds", 
                data->call_uuid, data->duration);
       
       // Hold for duration with small variation
       int actual_duration = data->duration + (rand() % 10) - 5;
       if (actual_duration < 1) actual_duration = 1;
       sleep(actual_duration);
       
       snprintf(query, sizeof(query),
           "UPDATE generated_calls SET status = 'completed', ended_at = CURRENT_TIMESTAMP, "
           "duration_seconds = %d WHERE call_uuid = '%s'",
           actual_duration, data->call_uuid);
   } else {
       // Reject after ring time
       sleep(3 + rand() % 10);
       
       snprintf(query, sizeof(query),
           "UPDATE generated_calls SET status = 'rejected', ended_at = CURRENT_TIMESTAMP "
           "WHERE call_uuid = '%s'", data->call_uuid);
   }
   
   db_query(gen->db, query);
   
   // Hangup via FreeSWITCH
   char fs_command[256];
   snprintf(fs_command, sizeof(fs_command), 
            "fs_cli -x \"uuid_kill %s\" > /dev/null 2>&1", data->call_uuid);
   system(fs_command);
   
   // Update counter
   pthread_mutex_lock(&gen->mutex);
   gen->current_calls--;
   pthread_mutex_unlock(&gen->mutex);
   
   LOG_INFO("Call %s ended (status: %s)", 
            data->call_uuid, data->answer ? "completed" : "rejected");
   
   free(data);
   return NULL;
}

// Main generator thread
void* generator_thread_func(void *arg) {
   call_generator_t *gen = (call_generator_t*)arg;
   
   LOG_INFO("Call generator thread started");
   LOG_INFO("Profile parameters: ACD=%d-%d, ASR=%.1f%%, Calls=%d-%d",
            gen->params.acd_min, gen->params.acd_max, gen->params.asr_percentage,
            gen->params.min_simultaneous_calls, gen->params.max_simultaneous_calls);
   
   time_t last_call_time = 0;
   int calls_this_minute = 0;
   
   while (gen->running) {
       pthread_mutex_lock(&gen->mutex);
       int current = gen->current_calls;
       pthread_mutex_unlock(&gen->mutex);
       
       // Check schedule
       if (!gen->params.autopilot_enabled && !is_within_schedule(gen)) {
           if (current > 0) {
               LOG_INFO("Outside schedule, waiting for %d calls to complete", current);
           }
           sleep(30);
           continue;
       }
       
       time_t now = time(NULL);
       
       // Reset minute counter
       if (now / 60 != last_call_time / 60) {
           calls_this_minute = 0;
           last_call_time = now;
       }
       
       // Organic traffic pattern
       if (current < gen->params.max_simultaneous_calls) {
           // Calculate target based on time of day for organic pattern
           struct tm *tm = localtime(&now);
           double time_factor = 1.0;
           
           // Create organic daily pattern
           if (tm->tm_hour < 6) {
               time_factor = 0.1;  // Very low at night
           } else if (tm->tm_hour < 9) {
               time_factor = 0.3 + (tm->tm_hour - 6) * 0.2;  // Morning ramp
           } else if (tm->tm_hour < 12) {
               time_factor = 0.9;  // Morning peak
           } else if (tm->tm_hour < 14) {
               time_factor = 0.7;  // Lunch dip
           } else if (tm->tm_hour < 18) {
               time_factor = 1.0;  // Afternoon peak
           } else if (tm->tm_hour < 22) {
               time_factor = 0.8 - (tm->tm_hour - 18) * 0.1;  // Evening decline
           } else {
               time_factor = 0.2;  // Late evening
           }
           
           int target = gen->params.min_simultaneous_calls + 
                       (int)((gen->params.max_simultaneous_calls - gen->params.min_simultaneous_calls) * time_factor);
           
           // Add random variation (±10%)
           int variation = (rand() % 21) - 10;
           target = target + (target * variation / 100);
           
           if (target < gen->params.min_simultaneous_calls) 
               target = gen->params.min_simultaneous_calls;
           if (target > gen->params.max_simultaneous_calls) 
               target = gen->params.max_simultaneous_calls;
           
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
       }
       
       sleep(1);
   }
   
   LOG_INFO("Call generator thread stopped");
   return NULL;
}

// Monitor thread
void* monitor_thread_func(void *arg) {
   call_generator_t *gen = (call_generator_t*)arg;
   
   LOG_INFO("Statistics monitor thread started");
   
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
           
           LOG_INFO("Stats - Active: %d, Hourly: %d (Ans: %d, Rej: %d), "
                   "Avg Duration: %.1fs, ASR: %.1f%% (Target: %.1f%%)",
                   active, total, answered, rejected, avg_duration, 
                   actual_asr, gen->params.asr_percentage);
           
           db_free_result(result);
       }
   }
   
   LOG_INFO("Statistics monitor thread stopped");
   return NULL;
}

// Create generator
call_generator_t* call_generator_create(database_t *db) {
   call_generator_t *gen = calloc(1, sizeof(call_generator_t));
   if (!gen) return NULL;
   
   gen->db = db;
   pthread_mutex_init(&gen->mutex, NULL);
   gen->running = false;
   gen->current_calls = 0;
   
   // Seed random number generator
   srand(time(NULL) ^ getpid());
   
   return gen;
}

// Destroy generator
void call_generator_destroy(call_generator_t *gen) {
   if (!gen) return;
   
   call_generator_stop(gen);
   pthread_mutex_destroy(&gen->mutex);
   free(gen);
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
   
   // Start threads
   if (pthread_create(&gen->generator_thread, NULL, generator_thread_func, gen) != 0) {
       LOG_ERROR("Failed to create generator thread");
       gen->running = false;
       return -1;
   }
   
   if (pthread_create(&gen->monitor_thread, NULL, monitor_thread_func, gen) != 0) {
       LOG_ERROR("Failed to create monitor thread");
       gen->running = false;
       pthread_cancel(gen->generator_thread);
       return -1;
   }
   
   LOG_INFO("Call generator started");
   return 0;
}

// Stop generator
void call_generator_stop(call_generator_t *gen) {
   if (!gen || !gen->running) return;
   
   LOG_INFO("Stopping call generator");
   gen->running = false;
   
   pthread_join(gen->generator_thread, NULL);
   pthread_join(gen->monitor_thread, NULL);
   
   LOG_INFO("Call generator stopped");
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
