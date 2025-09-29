// src/cli/cli.c - COMPLETE FIXED VERSION (NO DUPLICATES)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "cli/cli.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"

#define PROJECT_ROOT "/opt/freeswitch-call-generator"
#define DB_NAME "callgen_db"

// Function to generate provider XML configuration
void generate_provider_xml(const char *provider_name, const char *host, int port,
                           const char *auth_type, const char *username,
                           const char *password, const char *codecs) {
    // Create directory if it doesn't exist
    mkdir("/etc/freeswitch/sip_profiles/external", 0755);
    
    char provider_uuid[128];
    snprintf(provider_uuid, sizeof(provider_uuid), "callgen_provider_%s_%ld",
             provider_name, time(NULL));
    
    char xml_path[512];
    snprintf(xml_path, sizeof(xml_path), "/etc/freeswitch/sip_profiles/external/%s.xml",
             provider_uuid);
    
    FILE *fp = fopen(xml_path, "w");
    if (!fp) {
        LOG_ERROR("CLI", "Cannot create gateway XML: %s", xml_path);
        return;
    }
    
    fprintf(fp, "<include>\n");
    fprintf(fp, "  <gateway name=\"%s\">\n", provider_uuid);
    fprintf(fp, "    <!-- Provider: %s -->\n", provider_name);
    fprintf(fp, "    <param name=\"realm\" value=\"%s\"/>\n", host);
    fprintf(fp, "    <param name=\"from-domain\" value=\"%s\"/>\n", host);
    fprintf(fp, "    <param name=\"proxy\" value=\"%s\"/>\n", host);
    fprintf(fp, "    <param name=\"sip-port\" value=\"%d\"/>\n", port);
    fprintf(fp, "    <param name=\"register\" value=\"false\"/>\n");
    fprintf(fp, "    <param name=\"caller-id-in-from\" value=\"true\"/>\n");
    fprintf(fp, "    <param name=\"context\" value=\"public\"/>\n");
    fprintf(fp, "    <param name=\"codec-prefs\" value=\"%s\"/>\n", codecs);
    fprintf(fp, "    <param name=\"rtp-timeout-sec\" value=\"300\"/>\n");
    
    if (strcmp(auth_type, "userpass") == 0 && username && strlen(username) > 0) {
        fprintf(fp, "    <param name=\"username\" value=\"%s\"/>\n", username);
        fprintf(fp, "    <param name=\"password\" value=\"%s\"/>\n", password ? password : "");
        fprintf(fp, "    <param name=\"register\" value=\"true\"/>\n");
    }
    
    fprintf(fp, "    <param name=\"ping\" value=\"30\"/>\n");
    fprintf(fp, "    <param name=\"retry-seconds\" value=\"30\"/>\n");
    fprintf(fp, "  </gateway>\n");
    fprintf(fp, "</include>\n");
    
    fclose(fp);
    
    LOG_INFO("CLI", "Created gateway XML for %s: %s", provider_name, xml_path);
}

void print_usage(const char *prog) {
    printf("FreeSWITCH Call Generator\n");
    printf("========================\n\n");
    printf("Usage: %s <command> [options]\n\n", prog);
    
    printf("Commands:\n");
    printf("  provider add         Add a new provider\n");
    printf("  provider list        List all providers\n");
    printf("  provider remove      Remove a provider\n");
    printf("  start                Start call generation\n");
    printf("  stop                 Stop call generation\n");
    printf("  status               Show current status\n");
    printf("  test                 Make test call\n");
    printf("  load-csv             Load ANI/DNIS from CSV\n");
    printf("  add-number           Add single ANI/DNIS pair\n\n");
    
    printf("Provider Add Options:\n");
    printf("  --provider-name <n>      Provider name (required)\n");
    printf("  --host <address>         Provider host IP/domain (required)\n");
    printf("  --port <number>          Provider port (default: 5060)\n");
    printf("  --auth-type <type>       Authentication: ip or userpass (default: ip)\n");
    printf("  --auth-username <user>   Username for auth (if auth-type=userpass)\n");
    printf("  --auth-password <pass>   Password for auth (if auth-type=userpass)\n");
    printf("  --codecs <list>          Comma-separated codec list (default: PCMU,PCMA)\n\n");
    
    printf("Start Options:\n");
    printf("  --profile <n>            Profile name (default: default)\n");
    printf("  --provider-b <n>         Destination provider name (required)\n");
    printf("  --acd-min <seconds>      Min call duration (default: 180)\n");
    printf("  --acd-max <seconds>      Max call duration (default: 480)\n");
    printf("  --asr <percentage>       Answer seizure ratio 0-100 (default: 50)\n");
    printf("  --min-calls <number>     Min simultaneous calls (default: 0)\n");
    printf("  --max-calls <number>     Max simultaneous calls (default: 500)\n");
    printf("  --increase-rate <n>      Channels increase per minute (default: 10)\n");
    printf("  --decrease-rate <n>      Channels decrease per minute (default: 5)\n");
    printf("  --autopilot <on|off>     Enable/disable autopilot (default: off)\n\n");
    
    printf("Test Options:\n");
    printf("  --ani <number>           ANI/Caller number (required)\n");
    printf("  --dnis <number>          DNIS/Called number (required)\n");
    printf("  --provider <n>           Provider name (required)\n");
    printf("  --duration <seconds>     Call duration (default: 30)\n\n");
    
    printf("Examples:\n");
    printf("  # Add a provider\n");
    printf("  %s provider add --provider-name \"Provider1\" --host 192.168.1.100\n\n", prog);
    printf("  # Start generation\n");
    printf("  %s start --provider-b \"Provider1\" --asr 60 --max-calls 100\n\n", prog);
    printf("  # Make test call\n");
    printf("  %s test --ani 1234567890 --dnis 0987654321 --provider \"Provider1\"\n", prog);
}

// Load CSV function
int load_csv(database_t *db, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        printf("Error: Cannot open file %s\n", filename);
        return -1;
    }
    
    char line[512];
    int loaded = 0, errors = 0;
    
    // Check for header
    if (fgets(line, sizeof(line), fp)) {
        if (strstr(line, "ANI") || strstr(line, "ani") || 
            strstr(line, "DNIS") || strstr(line, "dnis")) {
            // Skip header
        } else {
            rewind(fp);
        }
    }
    
    while (fgets(line, sizeof(line), fp)) {
        char ani[64] = "", dnis[64] = "", country[32] = "US", carrier[128] = "Default";
        
        // Remove newline
        line[strcspn(line, "\n\r")] = 0;
        
        // Parse CSV line
        char *token = strtok(line, ",");
        if (token) strncpy(ani, token, sizeof(ani) - 1);
        
        token = strtok(NULL, ",");
        if (token) strncpy(dnis, token, sizeof(dnis) - 1);
        
        token = strtok(NULL, ",");
        if (token && strlen(token) > 0) strncpy(country, token, sizeof(country) - 1);
        
        token = strtok(NULL, ",");
        if (token && strlen(token) > 0) strncpy(carrier, token, sizeof(carrier) - 1);
        
        if (strlen(ani) > 0 && strlen(dnis) > 0) {
            char query[1024];
            snprintf(query, sizeof(query),
                "INSERT INTO call_source_data (ani, dnis, country, carrier, active) "
                "VALUES ('%s', '%s', '%s', '%s', true) "
                "ON CONFLICT (ani, dnis) DO UPDATE SET "
                "country = '%s', carrier = '%s', active = true",
                ani, dnis, country, carrier, country, carrier);
            
            if (db_query(db, query)) {
                loaded++;
            } else {
                errors++;
            }
        }
    }
    
    fclose(fp);
    printf("Loaded %d numbers (%d errors) from %s\n", loaded, errors, filename);
    return loaded;
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 1;
    }
    
    // Initialize logger
    logger_init("/var/log/callgen", LOG_INFO);
    
    const char *command = argv[1];
    
    // Connect to database
    char connection_string[512];
    snprintf(connection_string, sizeof(connection_string),
             "host=localhost dbname=%s user=callgen password=callgen123", DB_NAME);
    
    database_t *db = db_init(connection_string);
    if (!db) {
        fprintf(stderr, "Failed to connect to database\n");
        logger_cleanup();
        return 1;
    }
    
    // PROVIDER COMMAND
    if (strcmp(command, "provider") == 0) {
        const char *subcommand = (argc > 2) ? argv[2] : "list";
        
        if (strcmp(subcommand, "add") == 0) {
            // Parse provider add arguments
            char provider_name[128] = "";
            char host[256] = "";
            int port = 5060;
            char auth_type[32] = "ip";
            char auth_username[128] = "";
            char auth_password[256] = "";
            char codecs[256] = "PCMU,PCMA";
            
            // Manual argument parsing
            for (int i = 3; i < argc; i++) {
                if (strcmp(argv[i], "--provider-name") == 0 && i + 1 < argc) {
                    strncpy(provider_name, argv[++i], sizeof(provider_name) - 1);
                } else if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
                    strncpy(host, argv[++i], sizeof(host) - 1);
                } else if (strcmp(argv[i], "--port") == 0 && i + 1 < argc) {
                    port = atoi(argv[++i]);
                } else if (strcmp(argv[i], "--auth-type") == 0 && i + 1 < argc) {
                    strncpy(auth_type, argv[++i], sizeof(auth_type) - 1);
                } else if (strcmp(argv[i], "--auth-username") == 0 && i + 1 < argc) {
                    strncpy(auth_username, argv[++i], sizeof(auth_username) - 1);
                } else if (strcmp(argv[i], "--auth-password") == 0 && i + 1 < argc) {
                    strncpy(auth_password, argv[++i], sizeof(auth_password) - 1);
                } else if (strcmp(argv[i], "--codecs") == 0 && i + 1 < argc) {
                    strncpy(codecs, argv[++i], sizeof(codecs) - 1);
                }
            }
            
            // Validate required fields
            if (strlen(provider_name) == 0 || strlen(host) == 0) {
                fprintf(stderr, "Error: --provider-name and --host are required\n");
                db_close(db);
                logger_cleanup();
                return 1;
            }
            
            // Generate provider UUID
            char provider_uuid[128];
            snprintf(provider_uuid, sizeof(provider_uuid), "callgen_provider_%s_%ld",
                     provider_name, time(NULL));
            
            // Insert provider
            char query[1024];
            snprintf(query, sizeof(query),
                "INSERT INTO providers (uuid, name, host, port, auth_type, "
                "auth_username, auth_password, codecs, active, capacity, current_calls) "
                "VALUES ('%s', '%s', '%s', %d, '%s', '%s', '%s', '%s', true, 1000, 0) "
                "ON CONFLICT (name) DO UPDATE SET "
                "uuid = '%s', host = '%s', port = %d, auth_type = '%s', "
                "auth_username = '%s', auth_password = '%s', codecs = '%s', "
                "active = true, updated_at = CURRENT_TIMESTAMP",
                provider_uuid, provider_name, host, port, auth_type,
                auth_username, auth_password, codecs,
                provider_uuid, host, port, auth_type,
                auth_username, auth_password, codecs);
            
            if (db_query(db, query)) {
                printf("Provider added successfully:\n");
                printf("  Name: %s\n", provider_name);
                printf("  UUID: %s\n", provider_uuid);
                printf("  Host: %s:%d\n", host, port);
                printf("  Auth: %s\n", auth_type);
                if (strcmp(auth_type, "userpass") == 0 && strlen(auth_username) > 0) {
                    printf("  Username: %s\n", auth_username);
                }
                printf("  Codecs: %s\n", codecs);
                
                // Generate FreeSWITCH XML
                generate_provider_xml(provider_name, host, port, auth_type,
                                    auth_username, auth_password, codecs);
                
                printf("\nFreeSWITCH gateway configured.\n");
                printf("Reload with: fs_cli -x 'sofia profile external rescan'\n");
            } else {
                printf("Failed to add provider (may already exist)\n");
            }
            
        } else if (strcmp(subcommand, "list") == 0) {
            db_result_t *result = db_query(db,
                "SELECT name, host, port, auth_type, codecs, current_calls, capacity, active "
                "FROM providers ORDER BY name");
            
            if (result && result->num_rows > 0) {
                printf("\n%-20s %-20s %-8s %-10s %-15s %-10s %-8s\n",
                    "Name", "Host", "Port", "Auth", "Codecs", "Calls/Cap", "Active");
                printf("================================================================================\n");
                
                for (int i = 0; i < result->num_rows; i++) {
                    char capacity[32];
                    snprintf(capacity, sizeof(capacity), "%s/%s",
                        db_get_value(result, i, 5), db_get_value(result, i, 6));
                    
                    printf("%-20s %-20s %-8s %-10s %-15s %-10s %-8s\n",
                        db_get_value(result, i, 0),
                        db_get_value(result, i, 1),
                        db_get_value(result, i, 2),
                        db_get_value(result, i, 3),
                        db_get_value(result, i, 4),
                        capacity,
                        strcmp(db_get_value(result, i, 7), "t") == 0 ? "Yes" : "No");
                }
                db_free_result(result);
            } else {
                printf("No providers configured.\n");
                printf("Add one with: callgen provider add --provider-name <n> --host <ip>\n");
            }
            
        } else if (strcmp(subcommand, "remove") == 0) {
            char provider_name[128] = "";
            
            for (int i = 3; i < argc; i++) {
                if (strcmp(argv[i], "--provider-name") == 0 && i + 1 < argc) {
                    strncpy(provider_name, argv[++i], sizeof(provider_name) - 1);
                }
            }
            
            if (strlen(provider_name) == 0) {
                printf("Error: --provider-name required\n");
            } else {
                char query[512];
                snprintf(query, sizeof(query),
                    "UPDATE providers SET active = false WHERE name = '%s'",
                    provider_name);
                
                if (db_query(db, query)) {
                    printf("Provider '%s' deactivated.\n", provider_name);
                } else {
                    printf("Provider '%s' not found.\n", provider_name);
                }
            }
        } else {
            printf("Unknown provider subcommand: %s\n", subcommand);
            printf("Valid subcommands: add, list, remove\n");
        }
        
    // START COMMAND
    } else if (strcmp(command, "start") == 0) {
        char profile[128] = "default";
        char provider_b[128] = "";
        int acd_min = 180, acd_max = 480;
        double asr = 50.0;
        int min_calls = 0, max_calls = 500;
        int increase_rate = 10, decrease_rate = 5;
        bool autopilot = false;
        
        // Parse arguments
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--profile") == 0 && i + 1 < argc) {
                strncpy(profile, argv[++i], sizeof(profile) - 1);
            } else if (strcmp(argv[i], "--provider-b") == 0 && i + 1 < argc) {
                strncpy(provider_b, argv[++i], sizeof(provider_b) - 1);
            } else if (strcmp(argv[i], "--acd-min") == 0 && i + 1 < argc) {
                acd_min = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--acd-max") == 0 && i + 1 < argc) {
                acd_max = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--asr") == 0 && i + 1 < argc) {
                asr = atof(argv[++i]);
            } else if (strcmp(argv[i], "--min-calls") == 0 && i + 1 < argc) {
                min_calls = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--max-calls") == 0 && i + 1 < argc) {
                max_calls = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--increase-rate") == 0 && i + 1 < argc) {
                increase_rate = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--decrease-rate") == 0 && i + 1 < argc) {
                decrease_rate = atoi(argv[++i]);
            } else if (strcmp(argv[i], "--autopilot") == 0 && i + 1 < argc) {
                autopilot = (strcmp(argv[++i], "on") == 0);
            }
        }
        
        if (strlen(provider_b) == 0) {
            printf("Error: --provider-b is required\n");
            printf("Use 'callgen provider list' to see available providers\n");
            db_close(db);
            logger_cleanup();
            return 1;
        }
        
        // Verify provider exists
        char query[2048];
        snprintf(query, sizeof(query),
                "SELECT id FROM providers WHERE name = '%s' AND active = true",
                provider_b);
        db_result_t *result = db_query(db, query);
        
        if (!result || result->num_rows == 0) {
            printf("Error: Provider '%s' not found or not active\n", provider_b);
            if (result) db_free_result(result);
            db_close(db);
            logger_cleanup();
            return 1;
        }
        
        int provider_b_id = atoi(db_get_value(result, 0, 0));
        db_free_result(result);
        
        printf("Starting call generator:\n");
        printf("  Profile: %s\n", profile);
        printf("  Provider B: %s (ID: %d)\n", provider_b, provider_b_id);
        printf("  ACD Range: %d-%d seconds\n", acd_min, acd_max);
        printf("  ASR Target: %.1f%%\n", asr);
        printf("  Simultaneous Calls: %d-%d\n", min_calls, max_calls);
        printf("  Increase Rate: %d channels/minute\n", increase_rate);
        printf("  Decrease Rate: %d channels/minute\n", decrease_rate);
        printf("  Autopilot: %s\n", autopilot ? "ENABLED" : "DISABLED");
        
        // Save parameters - FIXED SQL
        snprintf(query, sizeof(query),
            "INSERT INTO call_parameters ("
            "profile_name, acd_min, acd_max, asr_percentage, "
            "min_simultaneous_calls, max_simultaneous_calls, "
            "increase_rate, decrease_rate, provider_b_id, "
            "autopilot_enabled, active"
            ") VALUES ("
            "'%s', %d, %d, %.2f, %d, %d, %d, %d, %d, %s, true"
            ") ON CONFLICT (profile_name) DO UPDATE SET "
            "acd_min = %d, "
            "acd_max = %d, "
            "asr_percentage = %.2f, "
            "min_simultaneous_calls = %d, "
            "max_simultaneous_calls = %d, "
            "increase_rate = %d, "
            "decrease_rate = %d, "
            "provider_b_id = %d, "
            "autopilot_enabled = %s, "
            "active = true, "
            "updated_at = CURRENT_TIMESTAMP",
            // INSERT values
            profile, acd_min, acd_max, asr, min_calls, max_calls,
            increase_rate, decrease_rate, provider_b_id, 
            autopilot ? "true" : "false",
            // UPDATE values
            acd_min, acd_max, asr, min_calls, max_calls,
            increase_rate, decrease_rate, provider_b_id,
            autopilot ? "true" : "false");
        
        if (!db_query(db, query)) {
            LOG_ERROR("CLI", "Failed to save call parameters");
        }
        
        // Start daemon
        system("/opt/freeswitch-call-generator/bin/callgen-daemon &");
        printf("\nCall generator started.\n");
        printf("Monitor with: callgen status\n");
        
    // STOP COMMAND
    } else if (strcmp(command, "stop") == 0) {
        system("pkill -f callgen-daemon");
        printf("Call generator stopped.\n");
        
    // STATUS COMMAND
    } else if (strcmp(command, "status") == 0) {
        printf("\n=== CALL GENERATOR STATUS ===\n");
        
        // Show active profile
        db_result_t *result = db_query(db,
            "SELECT cp.profile_name, cp.acd_min, cp.acd_max, cp.asr_percentage, "
            "cp.min_simultaneous_calls, cp.max_simultaneous_calls, "
            "cp.increase_rate, cp.decrease_rate, cp.autopilot_enabled, p.name "
            "FROM call_parameters cp "
            "LEFT JOIN providers p ON cp.provider_b_id = p.id "
            "WHERE cp.active = true");
        
        if (result && result->num_rows > 0) {
            printf("\nActive Profile: %s\n", db_get_value(result, 0, 0));
            printf("  ACD: %s-%s seconds\n", db_get_value(result, 0, 1), db_get_value(result, 0, 2));
            printf("  ASR: %s%%\n", db_get_value(result, 0, 3));
            printf("  Calls: %s-%s\n", db_get_value(result, 0, 4), db_get_value(result, 0, 5));
            printf("  Rates: +%s/-%s per minute\n", db_get_value(result, 0, 6), db_get_value(result, 0, 7));
            printf("  Autopilot: %s\n", strcmp(db_get_value(result, 0, 8), "t") == 0 ? "ON" : "OFF");
            printf("  Provider B: %s\n", db_get_value(result, 0, 9));
            db_free_result(result);
        } else {
            printf("\nNo active profile.\n");
        }
        
        // Show statistics
        result = db_query(db,
            "SELECT COUNT(*) as total, "
            "SUM(CASE WHEN asr_decision = true THEN 1 ELSE 0 END) as answered, "
            "AVG(CASE WHEN duration_seconds > 0 THEN duration_seconds END) as avg_duration "
            "FROM generated_calls "
            "WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour'");
        
        if (result && result->num_rows > 0) {
            int total = atoi(db_get_value(result, 0, 0));
            int answered = atoi(db_get_value(result, 0, 1));
            double avg_duration = atof(db_get_value(result, 0, 2));
            double actual_asr = total > 0 ? (answered * 100.0 / total) : 0;
            
            printf("\nHourly Statistics:\n");
            printf("  Total Calls: %d\n", total);
            printf("  Answered: %d\n", answered);
            printf("  Actual ASR: %.1f%%\n", actual_asr);
            if (avg_duration > 0) {
                printf("  Avg Duration: %.1f seconds\n", avg_duration);
            }
            db_free_result(result);
        }
        
        // Check daemon status
        if (system("pgrep -f callgen-daemon > /dev/null 2>&1") == 0) {
            printf("\nDaemon Status: RUNNING\n");
        } else {
            printf("\nDaemon Status: STOPPED\n");
        }
        
    // LOAD-CSV COMMAND
    } else if (strcmp(command, "load-csv") == 0) {
        char csv_file[256] = "";
        
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--csv-file") == 0 && i + 1 < argc) {
                strncpy(csv_file, argv[++i], sizeof(csv_file) - 1);
            }
        }
        
        if (strlen(csv_file) == 0) {
            printf("Error: --csv-file required\n");
        } else {
            load_csv(db, csv_file);
        }
        
    // ADD-NUMBER COMMAND
    } else if (strcmp(command, "add-number") == 0) {
        char ani[64] = "", dnis[64] = "";
        char country[32] = "US", carrier[128] = "Default";
        
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--ani") == 0 && i + 1 < argc) {
                strncpy(ani, argv[++i], sizeof(ani) - 1);
            } else if (strcmp(argv[i], "--dnis") == 0 && i + 1 < argc) {
                strncpy(dnis, argv[++i], sizeof(dnis) - 1);
            } else if (strcmp(argv[i], "--country") == 0 && i + 1 < argc) {
                strncpy(country, argv[++i], sizeof(country) - 1);
            } else if (strcmp(argv[i], "--carrier") == 0 && i + 1 < argc) {
                strncpy(carrier, argv[++i], sizeof(carrier) - 1);
            }
        }
        
        if (strlen(ani) == 0 || strlen(dnis) == 0) {
            printf("Error: --ani and --dnis are required\n");
        } else {
            char query[512];
            snprintf(query, sizeof(query),
                "INSERT INTO call_source_data (ani, dnis, country, carrier, active) "
                "VALUES ('%s', '%s', '%s', '%s', true) "
                "ON CONFLICT (ani, dnis) DO UPDATE SET "
                "country = '%s', carrier = '%s', active = true",
                ani, dnis, country, carrier, country, carrier);
            
            if (db_query(db, query)) {
                printf("Number added: %s -> %s (Country: %s, Carrier: %s)\n",
                       ani, dnis, country, carrier);
            } else {
                printf("Failed to add number.\n");
            }
        }
        
    // TEST COMMAND
    } else if (strcmp(command, "test") == 0) {
        char ani[64] = "", dnis[64] = "", provider[128] = "";
        int duration = 30;
        
        for (int i = 2; i < argc; i++) {
            if (strcmp(argv[i], "--ani") == 0 && i + 1 < argc) {
                strncpy(ani, argv[++i], sizeof(ani) - 1);
            } else if (strcmp(argv[i], "--dnis") == 0 && i + 1 < argc) {
                strncpy(dnis, argv[++i], sizeof(dnis) - 1);
            } else if (strcmp(argv[i], "--provider") == 0 && i + 1 < argc) {
                strncpy(provider, argv[++i], sizeof(provider) - 1);
            } else if (strcmp(argv[i], "--duration") == 0 && i + 1 < argc) {
                duration = atoi(argv[++i]);
            }
        }
        
        if (strlen(ani) == 0 || strlen(dnis) == 0 || strlen(provider) == 0) {
            printf("Error: --ani, --dnis, and --provider are required\n");
        } else {
            // Get provider details
            char query[512];
            snprintf(query, sizeof(query),
                    "SELECT id, uuid FROM providers WHERE name = '%s' AND active = true",
                    provider);
            db_result_t *result = db_query(db, query);
            
            if (!result || result->num_rows == 0) {
                printf("Error: Provider '%s' not found or not active\n", provider);
                if (result) db_free_result(result);
            } else {
                int provider_id = atoi(db_get_value(result, 0, 0));
                const char *provider_uuid = db_get_value(result, 0, 1);
                
                printf("Test call: %s -> %s via %s\n", ani, dnis, provider);
                printf("Duration: %d seconds\n", duration);
                
                // Generate test call UUID
                char call_uuid[128];
                snprintf(call_uuid, sizeof(call_uuid), "test_%ld_%d",
                        time(NULL), rand() % 10000);
                
                // Insert test call record
                snprintf(query, sizeof(query),
                    "INSERT INTO generated_calls (call_uuid, ani, dnis, provider_b_id, "
                    "status, asr_decision, duration_seconds) "
                    "VALUES ('%s', '%s', '%s', %d, 'initiated', true, %d)",
                    call_uuid, ani, dnis, provider_id, duration);
                
                db_query(db, query);
                
                // Generate FreeSWITCH command
                char fs_command[1024];
                snprintf(fs_command, sizeof(fs_command),
                    "originate {origination_uuid=%s,"
                    "origination_caller_id_number=%s,"
                    "call_timeout=60}"
                    "sofia/gateway/%s/%s &park()",
                    call_uuid, ani, provider_uuid, dnis);
                
                char system_cmd[1536];
                snprintf(system_cmd, sizeof(system_cmd),
                        "fs_cli -x \"%s\" > /dev/null 2>&1 &", fs_command);
                
                if (system(system_cmd) == 0) {
                    printf("Test call initiated successfully.\n");
                    printf("Check status with: fs_cli -x 'show channels'\n");
                } else {
                    printf("Failed to initiate test call.\n");
                }
                
                db_free_result(result);
            }
        }
        
    } else {
        fprintf(stderr, "Unknown command: %s\n", command);
        print_usage(argv[0]);
        db_close(db);
        logger_cleanup();
        return 1;
    }
    
    db_close(db);
    logger_cleanup();
    return 0;
}
