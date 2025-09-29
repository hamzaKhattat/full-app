// src/cli/cli_fixed.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <time.h>
#include <unistd.h>
#include <stdbool.h>
#include "cli/cli.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"

#define PROJECT_ROOT "/opt/freeswitch-call-generator"
#define DB_NAME "callgen_db"  // Fixed database name

// Function declarations from call_generator_fixed.c
extern void generate_provider_xml(const char *provider_name, const char *host, int port, 
                                  const char *auth_type, const char *username, 
                                  const char *password, const char *codecs);
extern void initialize_audio_files(void);
extern void list_audio_files(void);
extern int generate_call_with_audio(database_t *db, const char *ani, const char *dnis,
                                    int provider_id, bool answer, int duration,
                                    const char *audio_file);

void print_usage(const char *prog) {
    printf("FreeSWITCH Call Generator - Enhanced with Audio Support\n");
    printf("=======================================================\n\n");
    printf("Usage: %s <command> [options]\n\n", prog);
    
    printf("Commands:\n");
    printf("  start        Start call generation\n");
    printf("  stop         Stop call generation\n");
    printf("  status       Show current status\n");
    printf("  load-csv     Load ANI/DNIS from CSV file\n");
    printf("  add-number   Add single ANI/DNIS pair\n");
    printf("  provider     Manage providers\n");
    printf("  audio        Manage audio files\n");
    printf("  schedule     Manage schedules\n");
    printf("  parameters   Configure call parameters\n");
    printf("  report       Generate CDR report\n");
    printf("  test         Quick test call\n\n");
    
    printf("Start Options:\n");
    printf("  --profile <name>         Parameter profile name\n");
    printf("  --audio-file <file>      Audio file to play (optional)\n");
    printf("  --audio-loop <yes|no>    Loop audio file (default: yes)\n");
    printf("  --acd-min <seconds>      Minimum call duration (default: 180)\n");
    printf("  --acd-max <seconds>      Maximum call duration (default: 480)\n");
    printf("  --asr <percentage>       Answer seizure ratio 0-100 (default: 50)\n");
    printf("  --min-calls <number>     Minimum simultaneous calls (default: 0)\n");
    printf("  --max-calls <number>     Maximum simultaneous calls (default: 500)\n");
    printf("  --increase-rate <n>      Channels increase per minute (default: 10)\n");
    printf("  --decrease-rate <n>      Channels decrease per minute (default: 5)\n");
    printf("  --autopilot <on|off>     Enable/disable autopilot (default: off)\n");
    printf("  --provider-b <name>      Destination provider name\n\n");
    
    printf("Provider Options:\n");
    printf("  --provider-name <name>   Provider name (required)\n");
    printf("  --host <address>         Provider host address\n");
    printf("  --port <number>          Provider port (default: 5060)\n");
    printf("  --auth-type <type>       Authentication type (ip|userpass)\n");
    printf("  --auth-username <user>   Authentication username\n");
    printf("  --auth-password <pass>   Authentication password\n");
    printf("  --codecs <list>          Comma-separated codec list\n\n");
    
    printf("Audio Commands:\n");
    printf("  audio list               List available audio files\n");
    printf("  audio generate           Generate sample audio files\n");
    printf("  audio add <file>         Add custom audio file\n\n");
    
    printf("Test Command:\n");
    printf("  test --ani <number> --dnis <number> --provider <name> [--audio <file>]\n");
}

int main(int argc, char *argv[]) {
    // Initialize logger
    logger_init("/var/log/callgen", LOG_INFO);
    
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }
    
    const char *command = argv[1];
    
    // Extended options list
    static struct option long_options[] = {
        {"profile", required_argument, 0, 'p'},
        {"audio-file", required_argument, 0, 'a'},
        {"audio-loop", required_argument, 0, 0},
        {"acd-min", required_argument, 0, 0},
        {"acd-max", required_argument, 0, 0},
        {"asr", required_argument, 0, 0},
        {"min-calls", required_argument, 0, 0},
        {"max-calls", required_argument, 0, 0},
        {"increase-rate", required_argument, 0, 0},
        {"decrease-rate", required_argument, 0, 0},
        {"autopilot", required_argument, 0, 0},
        {"provider-b", required_argument, 0, 0},
        {"provider-name", required_argument, 0, 0},
        {"csv-file", required_argument, 0, 'f'},
        {"ani", required_argument, 0, 0},
        {"dnis", required_argument, 0, 0},
        {"country", required_argument, 0, 0},
        {"carrier", required_argument, 0, 0},
        {"host", required_argument, 0, 0},
        {"port", required_argument, 0, 0},
        {"auth-type", required_argument, 0, 0},
        {"auth-username", required_argument, 0, 0},
        {"auth-password", required_argument, 0, 0},
        {"codecs", required_argument, 0, 0},
        {"schedule-day", required_argument, 0, 0},
        {"schedule-start", required_argument, 0, 0},
        {"schedule-end", required_argument, 0, 0},
        {"start-date", required_argument, 0, 0},
        {"end-date", required_argument, 0, 0},
        {"provider", required_argument, 0, 0},
        {"audio", required_argument, 0, 0},
        {0, 0, 0, 0}
    };
    
    // Parameter variables
    char profile[128] = "default";
    char audio_file[256] = "";
    bool audio_loop = true;
    int acd_min = 180, acd_max = 480;
    double asr = 50.0;
    int min_calls = 0, max_calls = 500;
    int increase_rate = 10, decrease_rate = 5;
    bool autopilot = false;
    char provider_b[128] = "";
    char provider_name[128] = "";
    char csv_file[256] = "";
    char ani[64] = "";
    char dnis[64] = "";
    char country[32] = "US";
    char carrier[128] = "";
    char host[256] = "";
    char auth_type[32] = "ip";
    char auth_username[128] = "";
    char auth_password[256] = "";
    char codecs[256] = "PCMU,PCMA";
    int port = 5060;
    
    // Reset optind for parsing
    optind = 2;
    int option_index = 0;
    int c;
    
    while ((c = getopt_long(argc, argv, "p:a:f:", long_options, &option_index)) != -1) {
        switch (c) {
            case 'p':
                strncpy(profile, optarg, sizeof(profile) - 1);
                break;
            case 'a':
                strncpy(audio_file, optarg, sizeof(audio_file) - 1);
                break;
            case 'f':
                strncpy(csv_file, optarg, sizeof(csv_file) - 1);
                break;
            case 0:
                // Long options
                if (strcmp(long_options[option_index].name, "audio-loop") == 0)
                    audio_loop = (strcmp(optarg, "yes") == 0);
                else if (strcmp(long_options[option_index].name, "acd-min") == 0)
                    acd_min = atoi(optarg);
                else if (strcmp(long_options[option_index].name, "acd-max") == 0)
                    acd_max = atoi(optarg);
                else if (strcmp(long_options[option_index].name, "asr") == 0)
                    asr = atof(optarg);
                else if (strcmp(long_options[option_index].name, "min-calls") == 0)
                    min_calls = atoi(optarg);
                else if (strcmp(long_options[option_index].name, "max-calls") == 0)
                    max_calls = atoi(optarg);
                else if (strcmp(long_options[option_index].name, "increase-rate") == 0)
                    increase_rate = atoi(optarg);
                else if (strcmp(long_options[option_index].name, "decrease-rate") == 0)
                    decrease_rate = atoi(optarg);
                else if (strcmp(long_options[option_index].name, "autopilot") == 0)
                    autopilot = (strcmp(optarg, "on") == 0);
                else if (strcmp(long_options[option_index].name, "provider-b") == 0)
                    strncpy(provider_b, optarg, sizeof(provider_b) - 1);
                else if (strcmp(long_options[option_index].name, "provider-name") == 0)
                    strncpy(provider_name, optarg, sizeof(provider_name) - 1);
                else if (strcmp(long_options[option_index].name, "ani") == 0)
                    strncpy(ani, optarg, sizeof(ani) - 1);
                else if (strcmp(long_options[option_index].name, "dnis") == 0)
                    strncpy(dnis, optarg, sizeof(dnis) - 1);
                else if (strcmp(long_options[option_index].name, "country") == 0)
                    strncpy(country, optarg, sizeof(country) - 1);
                else if (strcmp(long_options[option_index].name, "carrier") == 0)
                    strncpy(carrier, optarg, sizeof(carrier) - 1);
                else if (strcmp(long_options[option_index].name, "host") == 0)
                    strncpy(host, optarg, sizeof(host) - 1);
                else if (strcmp(long_options[option_index].name, "port") == 0)
                    port = atoi(optarg);
                else if (strcmp(long_options[option_index].name, "auth-type") == 0)
                    strncpy(auth_type, optarg, sizeof(auth_type) - 1);
                else if (strcmp(long_options[option_index].name, "auth-username") == 0)
                    strncpy(auth_username, optarg, sizeof(auth_username) - 1);
                else if (strcmp(long_options[option_index].name, "auth-password") == 0)
                    strncpy(auth_password, optarg, sizeof(auth_password) - 1);
                else if (strcmp(long_options[option_index].name, "codecs") == 0)
                    strncpy(codecs, optarg, sizeof(codecs) - 1);
                else if (strcmp(long_options[option_index].name, "provider") == 0)
                    strncpy(provider_name, optarg, sizeof(provider_name) - 1);
                else if (strcmp(long_options[option_index].name, "audio") == 0)
                    strncpy(audio_file, optarg, sizeof(audio_file) - 1);
                break;
        }
    }
    
    // Fixed database connection string with correct database name
    char connection_string[512];
    snprintf(connection_string, sizeof(connection_string),
             "host=localhost dbname=%s user=callgen password=callgen123", DB_NAME);
    
    database_t *db = db_init(connection_string);
    if (!db) {
        fprintf(stderr, "Failed to connect to database %s\n", DB_NAME);
        return 1;
    }
    
    char query[2048];
    
    // HANDLE AUDIO COMMAND
    if (strcmp(command, "audio") == 0) {
        const char *subcmd = (argc > 2) ? argv[2] : "list";
        
        if (strcmp(subcmd, "list") == 0) {
            list_audio_files();
        } else if (strcmp(subcmd, "generate") == 0) {
            initialize_audio_files();
            printf("Audio files generated successfully.\n");
        } else if (strcmp(subcmd, "add") == 0 && argc > 3) {
            const char *file = argv[3];
            char cmd[512];
            snprintf(cmd, sizeof(cmd), "cp %s /usr/share/freeswitch/sounds/callgen/", file);
            if (system(cmd) == 0) {
                printf("Audio file added: %s\n", file);
            } else {
                printf("Failed to add audio file: %s\n", file);
            }
        } else {
            printf("Usage: callgen audio [list|generate|add <file>]\n");
        }
        
    // HANDLE TEST COMMAND
    } else if (strcmp(command, "test") == 0) {
        if (strlen(ani) == 0 || strlen(dnis) == 0 || strlen(provider_name) == 0) {
            printf("Error: --ani, --dnis, and --provider required for test\n");
            db_close(db);
            return 1;
        }
        
        // Get provider ID
        snprintf(query, sizeof(query), 
                "SELECT id FROM providers WHERE name = '%s'", provider_name);
        db_result_t *result = db_query(db, query);
        
        int provider_id = 0;
        if (result && result->num_rows > 0) {
            provider_id = atoi(db_get_value(result, 0, 0));
            db_free_result(result);
        } else {
            printf("Provider '%s' not found. Please add it first.\n", provider_name);
            db_close(db);
            return 1;
        }
        
        printf("Test call: %s -> %s via %s\n", ani, dnis, provider_name);
        if (strlen(audio_file) > 0) {
            printf("Audio: %s\n", audio_file);
        }
        
        // Make test call
        bool answer = true;  // Always answer test calls
        int duration = 30;   // 30 second test duration
        
        if (generate_call_with_audio(db, ani, dnis, provider_id, answer, duration, audio_file) == 0) {
            printf("Test call initiated successfully.\n");
            printf("Check status with: fs_cli -x 'show channels'\n");
        } else {
            printf("Failed to initiate test call.\n");
        }
        
    // HANDLE PROVIDER COMMAND
    } else if (strcmp(command, "provider") == 0) {
        const char *subcmd = (argc > 2) ? argv[2] : "list";
        
        if (strcmp(subcmd, "add") == 0) {
            if (strlen(provider_name) == 0 || strlen(host) == 0) {
                fprintf(stderr, "Error: --provider-name and --host required\n");
                db_close(db);
                return 1;
            }
            
            // Generate unique UUID for provider
            char provider_uuid[128];
            snprintf(provider_uuid, sizeof(provider_uuid), "callgen_provider_%s_%ld", 
                     provider_name, time(NULL));
            
            // Insert provider into database
            snprintf(query, sizeof(query),
                "INSERT INTO providers (uuid, name, host, port, auth_type, "
                "auth_username, auth_password, codecs, active, capacity) "
                "VALUES ('%s', '%s', '%s', %d, '%s', '%s', '%s', '%s', true, 1000)",
                provider_uuid, provider_name, host, port, auth_type,
                auth_username, auth_password, codecs);
            
            if (db_query(db, query)) {
                printf("Provider added successfully:\n");
                printf("  Name: %s\n", provider_name);
                printf("  UUID: %s\n", provider_uuid);
                printf("  Host: %s:%d\n", host, port);
                printf("  Auth: %s\n", auth_type);
                printf("  Codecs: %s\n", codecs);
                
                // Generate FreeSWITCH XML gateway configuration
                generate_provider_xml(provider_name, host, port, auth_type,
                                    auth_username, auth_password, codecs);
                
                printf("FreeSWITCH gateway configured and reloaded.\n");
            } else {
                printf("Failed to add provider.\n");
            }
            
        } else if (strcmp(subcmd, "list") == 0) {
            db_result_t *result = db_query(db,
                "SELECT name, host, port, auth_type, codecs, current_calls, capacity, active, uuid "
                "FROM providers ORDER BY name");
            
            if (result && result->num_rows > 0) {
                printf("\n%-20s %-20s %-8s %-10s %-15s %-8s %-30s\n",
                    "Name", "Host", "Port", "Auth", "Calls/Cap", "Active", "UUID");
                printf("====================================================================================================\n");
                
                for (int i = 0; i < result->num_rows; i++) {
                    char capacity[32];
                    snprintf(capacity, sizeof(capacity), "%s/%s",
                        db_get_value(result, i, 5), db_get_value(result, i, 6));
                    
                    printf("%-20s %-20s %-8s %-10s %-15s %-8s %-30s\n",
                        db_get_value(result, i, 0),
                        db_get_value(result, i, 1),
                        db_get_value(result, i, 2),
                        db_get_value(result, i, 3),
                        capacity,
                        strcmp(db_get_value(result, i, 7), "t") == 0 ? "Yes" : "No",
                        db_get_value(result, i, 8));
                }
                db_free_result(result);
            } else {
                printf("No providers configured\n");
                printf("Add one: callgen provider add --provider-name <name> --host <ip> [options]\n");
            }
            
        } else if (strcmp(subcmd, "remove") == 0) {
            if (strlen(provider_name) == 0) {
                printf("Error: --provider-name required\n");
            } else {
                snprintf(query, sizeof(query),
                    "UPDATE providers SET active = false WHERE name = '%s'",
                    provider_name);
                
                if (db_query(db, query)) {
                    printf("Provider '%s' deactivated.\n", provider_name);
                }
            }
        }
        
    // HANDLE START COMMAND
    } else if (strcmp(command, "start") == 0) {
        printf("Starting call generator with profile: %s\n", profile);
        printf("=====================================\n");
        printf("Parameters:\n");
        printf("  ACD Range: %d-%d seconds\n", acd_min, acd_max);
        printf("  ASR Target: %.1f%%\n", asr);
        printf("  Simultaneous Calls: %d-%d\n", min_calls, max_calls);
        printf("  Increase Rate: %d channels/minute\n", increase_rate);
        printf("  Decrease Rate: %d channels/minute\n", decrease_rate);
        printf("  Autopilot: %s\n", autopilot ? "ENABLED" : "DISABLED");
        
        if (strlen(audio_file) > 0) {
            printf("  Audio File: %s\n", audio_file);
            printf("  Audio Loop: %s\n", audio_loop ? "YES" : "NO");
        }
        
        // Get provider ID if specified
        int provider_b_id = 0;
        if (strlen(provider_b) > 0) {
            snprintf(query, sizeof(query), "SELECT id FROM providers WHERE name = '%s'", provider_b);
            db_result_t *result = db_query(db, query);
            if (result && result->num_rows > 0) {
                provider_b_id = atoi(db_get_value(result, 0, 0));
                printf("  Provider B: %s (ID: %d)\n", provider_b, provider_b_id);
                db_free_result(result);
            } else {
                printf("Warning: Provider '%s' not found\n", provider_b);
            }
        }
        
        // Save or update parameters with audio settings
        snprintf(query, sizeof(query),
            "INSERT INTO call_parameters (profile_name, acd_min, acd_max, asr_percentage, "
            "min_simultaneous_calls, max_simultaneous_calls, increase_rate, decrease_rate, "
            "autopilot_enabled, provider_b_id, audio_file, audio_loop, active) "
            "VALUES ('%s', %d, %d, %.2f, %d, %d, %d, %d, %s, %s, '%s', %s, true) "
            "ON CONFLICT (profile_name) DO UPDATE SET "
            "acd_min = %d, acd_max = %d, asr_percentage = %.2f, "
            "min_simultaneous_calls = %d, max_simultaneous_calls = %d, "
            "increase_rate = %d, decrease_rate = %d, autopilot_enabled = %s, "
            "provider_b_id = %s, audio_file = '%s', audio_loop = %s, "
            "active = true, updated_at = CURRENT_TIMESTAMP",
            profile, acd_min, acd_max, asr, min_calls, max_calls,
            increase_rate, decrease_rate, autopilot ? "true" : "false",
            provider_b_id > 0 ? "provider_b_id" : "NULL",
            audio_file, audio_loop ? "true" : "false",
            acd_min, acd_max, asr, min_calls, max_calls,
            increase_rate, decrease_rate, autopilot ? "true" : "false",
            provider_b_id > 0 ? "provider_b_id" : "NULL",
            audio_file, audio_loop ? "true" : "false");
        
        db_query(db, query);
        
        // Create PID file
        FILE *pid_file = fopen("/var/run/callgen.pid", "w");
        if (pid_file) {
            fprintf(pid_file, "%d\n", getpid());
            fclose(pid_file);
        }
        
        // Start the daemon
        system("systemctl start callgen 2>/dev/null || /opt/freeswitch-call-generator/bin/callgen-daemon &");
        
        printf("\nCall generator started successfully\n");
        printf("Monitor with: callgen-monitor\n");
        
    // HANDLE STOP COMMAND
    } else if (strcmp(command, "stop") == 0) {
        unlink("/var/run/callgen.pid");
        system("pkill -f callgen-daemon 2>/dev/null");
        system("systemctl stop callgen 2>/dev/null");
        
        // Clean up Lua scripts
        system("rm -f /etc/freeswitch/scripts/call_*.lua 2>/dev/null");
        
        printf("Call generator stopped\n");
        
    // HANDLE STATUS COMMAND
    } else if (strcmp(command, "status") == 0) {
        printf("\n=== SYSTEM STATUS ===\n");
        
        // Show active profile with audio settings
        db_result_t *result = db_query(db,
            "SELECT cp.profile_name, cp.acd_min, cp.acd_max, cp.asr_percentage, "
            "cp.min_simultaneous_calls, cp.max_simultaneous_calls, "
            "cp.increase_rate, cp.decrease_rate, cp.autopilot_enabled, "
            "pb.name as provider_b, cp.audio_file, cp.audio_loop "
            "FROM call_parameters cp "
            "LEFT JOIN providers pb ON cp.provider_b_id = pb.id "
            "WHERE cp.active = true");
        
        if (result && result->num_rows > 0) {
            printf("\nActive Profile: %s\n", db_get_value(result, 0, 0));
            printf("  ACD: %s-%s seconds\n", db_get_value(result, 0, 1), db_get_value(result, 0, 2));
            printf("  ASR: %s%%\n", db_get_value(result, 0, 3));
            printf("  Calls: %s-%s\n", db_get_value(result, 0, 4), db_get_value(result, 0, 5));
            printf("  Rates: +%s/-%s per minute\n", db_get_value(result, 0, 6), db_get_value(result, 0, 7));
            printf("  Autopilot: %s\n", strcmp(db_get_value(result, 0, 8), "t") == 0 ? "ON" : "OFF");
            printf("  Provider B: %s\n", db_get_value(result, 0, 9));
            
            const char *audio = db_get_value(result, 0, 10);
            if (audio && strlen(audio) > 0) {
                printf("  Audio File: %s\n", audio);
                printf("  Audio Loop: %s\n", strcmp(db_get_value(result, 0, 11), "t") == 0 ? "YES" : "NO");
            }
            
            db_free_result(result);
        }
        
        // Show statistics
        result = db_query(db,
            "SELECT active_calls, total_calls_hour, answered_calls_hour, "
            "rejected_calls_hour, avg_duration_seconds, asr_actual "
            "FROM call_statistics ORDER BY timestamp DESC LIMIT 1");
        
        if (result && result->num_rows > 0) {
            printf("\nCurrent Statistics:\n");
            printf("  Active calls: %s\n", db_get_value(result, 0, 0));
            printf("  Total calls/hour: %s\n", db_get_value(result, 0, 1));
            printf("  Answered calls/hour: %s\n", db_get_value(result, 0, 2));
            printf("  Rejected calls/hour: %s\n", db_get_value(result, 0, 3));
            printf("  Average duration: %s seconds\n", db_get_value(result, 0, 4));
            printf("  Actual ASR: %s%%\n", db_get_value(result, 0, 5));
            db_free_result(result);
        }
        
        // Check daemon status
        if (access("/var/run/callgen.pid", F_OK) == 0) {
            printf("\nGenerator Status: RUNNING\n");
        } else {
            printf("\nGenerator Status: STOPPED\n");
        }
        
    } else {
        fprintf(stderr, "Unknown command: %s\n", command);
        print_usage(argv[0]);
    }
    
    db_close(db);
    logger_cleanup();
    return 0;
}
