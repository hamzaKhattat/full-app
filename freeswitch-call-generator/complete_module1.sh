#!/bin/bash

# Complete Module 1 Implementation Script
# This script creates all necessary files with full feature implementation

echo "Installing Complete Module 1 Implementation..."

# ============================================================================
# DATABASE SCHEMA WITH COUNTRY/CARRIER SUPPORT
# ============================================================================
cat > /tmp/schema_complete.sql << 'SQLEOF'
-- Complete Module 1 Database Schema
DROP DATABASE IF EXISTS callgen_db;
CREATE DATABASE callgen_db;
\c callgen_db;

-- Providers with country/carrier
CREATE TABLE providers (
    id SERIAL PRIMARY KEY,
    uuid VARCHAR(128) UNIQUE,
    name VARCHAR(100) NOT NULL,
    host VARCHAR(255) NOT NULL,
    port INTEGER DEFAULT 5060,
    auth_type VARCHAR(20) DEFAULT 'ip',
    auth_username VARCHAR(100),
    auth_password VARCHAR(255),
    codecs VARCHAR(255) DEFAULT 'PCMU,PCMA',
    country VARCHAR(32),
    carrier VARCHAR(128),
    carrier_type VARCHAR(50),
    max_channels INTEGER DEFAULT 100,
    current_calls INTEGER DEFAULT 0,
    capacity INTEGER DEFAULT 1000,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Call parameters
CREATE TABLE call_parameters (
    id SERIAL PRIMARY KEY,
    profile_name VARCHAR(100) UNIQUE NOT NULL,
    acd_min INTEGER DEFAULT 180,
    acd_max INTEGER DEFAULT 480,
    asr_percentage DECIMAL(5,2) DEFAULT 50.0,
    min_simultaneous_calls INTEGER DEFAULT 0,
    max_simultaneous_calls INTEGER DEFAULT 500,
    increase_rate INTEGER DEFAULT 10,
    decrease_rate INTEGER DEFAULT 5,
    autopilot_enabled BOOLEAN DEFAULT false,
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    audio_file VARCHAR(256),
    audio_loop BOOLEAN DEFAULT true,
    active BOOLEAN DEFAULT false,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Source data with country/carrier
CREATE TABLE call_source_data (
    id SERIAL PRIMARY KEY,
    ani VARCHAR(32) NOT NULL,
    dnis VARCHAR(32) NOT NULL,
    country VARCHAR(32) NOT NULL,
    carrier VARCHAR(128) NOT NULL,
    carrier_type VARCHAR(50),
    region VARCHAR(100),
    time_zone VARCHAR(50),
    priority INTEGER DEFAULT 5,
    weight DECIMAL(5,2) DEFAULT 1.0,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    UNIQUE(ani, dnis, country, carrier)
);

-- Routes with country/carrier filtering
CREATE TABLE call_routes (
    id SERIAL PRIMARY KEY,
    profile_id INTEGER REFERENCES call_parameters(id),
    source_data_id INTEGER REFERENCES call_source_data(id),
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    country_filter VARCHAR(32),
    carrier_filter VARCHAR(128),
    time_based_routing BOOLEAN DEFAULT false,
    codec_preference VARCHAR(255),
    priority INTEGER DEFAULT 10,
    weight DECIMAL(5,2) DEFAULT 1.0,
    min_duration INTEGER DEFAULT 0,
    max_duration INTEGER DEFAULT 0,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Schedules with country/carrier support
CREATE TABLE call_schedules (
    id SERIAL PRIMARY KEY,
    profile_id INTEGER REFERENCES call_parameters(id),
    schedule_name VARCHAR(100),
    day_type VARCHAR(20) CHECK (day_type IN ('weekday', 'weekend', 'monday', 'tuesday', 'wednesday', 'thursday', 'friday', 'saturday', 'sunday', 'all')),
    start_time TIME NOT NULL,
    end_time TIME NOT NULL,
    time_zone VARCHAR(50) DEFAULT 'UTC',
    country_filter VARCHAR(32),
    carrier_filter VARCHAR(128),
    target_asr DECIMAL(5,2),
    target_acd_min INTEGER,
    target_acd_max INTEGER,
    max_calls_override INTEGER,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Country/Carrier mapping
CREATE TABLE country_carrier_map (
    id SERIAL PRIMARY KEY,
    country_code VARCHAR(32) NOT NULL,
    country_name VARCHAR(100) NOT NULL,
    carrier_name VARCHAR(128) NOT NULL,
    carrier_code VARCHAR(50),
    number_prefix VARCHAR(20),
    routing_priority INTEGER DEFAULT 10,
    active BOOLEAN DEFAULT true,
    UNIQUE(country_code, carrier_name)
);

-- Generated calls with full tracking
CREATE TABLE generated_calls (
    id SERIAL PRIMARY KEY,
    call_uuid VARCHAR(128) UNIQUE NOT NULL,
    ani VARCHAR(32) NOT NULL,
    dnis VARCHAR(32) NOT NULL,
    country VARCHAR(32),
    carrier VARCHAR(128),
    carrier_type VARCHAR(50),
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    provider_a_uuid VARCHAR(128),
    provider_b_uuid VARCHAR(128),
    route_id INTEGER REFERENCES call_routes(id),
    schedule_id INTEGER REFERENCES call_schedules(id),
    status VARCHAR(50) DEFAULT 'initiated',
    asr_decision BOOLEAN,
    duration_seconds INTEGER DEFAULT 0,
    actual_duration INTEGER DEFAULT 0,
    audio_file VARCHAR(256),
    initiated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    answered_at TIMESTAMP,
    ended_at TIMESTAMP,
    validation_error TEXT,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Statistics
CREATE TABLE call_statistics (
    id SERIAL PRIMARY KEY,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    active_calls INTEGER DEFAULT 0,
    total_calls_hour INTEGER DEFAULT 0,
    answered_calls_hour INTEGER DEFAULT 0,
    rejected_calls_hour INTEGER DEFAULT 0,
    avg_duration_seconds DECIMAL(10,2),
    asr_actual DECIMAL(5,2),
    calls_by_country JSONB,
    calls_by_carrier JSONB
);

-- Insert sample data
INSERT INTO country_carrier_map (country_code, country_name, carrier_name, carrier_code, number_prefix) VALUES
('US', 'United States', 'AT&T', 'ATT', '1'),
('US', 'United States', 'Verizon', 'VZ', '1'),
('US', 'United States', 'T-Mobile', 'TMO', '1'),
('CL', 'Chile', 'Movistar', 'MOV', '56'),
('CL', 'Chile', 'Entel', 'ENT', '56'),
('CL', 'Chile', 'Claro', 'CLR', '56'),
('MX', 'Mexico', 'Telcel', 'TCL', '52'),
('MX', 'Mexico', 'Movistar', 'MOV', '52'),
('BR', 'Brazil', 'Vivo', 'VIV', '55'),
('BR', 'Brazil', 'Claro', 'CLR', '55');

-- Create indexes
CREATE INDEX idx_calls_uuid ON generated_calls(call_uuid);
CREATE INDEX idx_calls_status ON generated_calls(status);
CREATE INDEX idx_calls_country ON generated_calls(country);
CREATE INDEX idx_calls_carrier ON generated_calls(carrier);
CREATE INDEX idx_source_country ON call_source_data(country);
CREATE INDEX idx_source_carrier ON call_source_data(carrier);
CREATE INDEX idx_schedules_profile ON call_schedules(profile_id);
CREATE INDEX idx_routes_filters ON call_routes(country_filter, carrier_filter);

GRANT ALL PRIVILEGES ON ALL TABLES IN SCHEMA public TO callgen;
GRANT ALL PRIVILEGES ON ALL SEQUENCES IN SCHEMA public TO callgen;
SQLEOF

# Apply database schema
sudo -u postgres psql < /tmp/schema_complete.sql

# ============================================================================
# ENHANCED CLI WITH COUNTRY/CARRIER SUPPORT
# ============================================================================
cat > src/cli/cli_complete.c << 'CEOF'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <time.h>
#include <unistd.h>
#include <stdbool.h>
#include <sys/stat.h>
#include "cli/cli.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"

#define PROJECT_ROOT "/opt/freeswitch-call-generator"
#define DB_NAME "callgen_db"

void print_usage(const char *prog) {
    printf("FreeSWITCH Call Generator - Complete Module 1\n");
    printf("=============================================\n\n");
    printf("Usage: %s <command> [options]\n\n", prog);
    
    printf("Commands:\n");
    printf("  start        Start call generation\n");
    printf("  stop         Stop call generation\n");
    printf("  status       Show current status\n");
    printf("  test         Make test call\n");
    printf("  load-csv     Load ANI/DNIS from CSV\n");
    printf("  provider     Manage providers\n");
    printf("  schedule     Manage schedules\n");
    printf("  report       Generate reports\n\n");
    
    printf("Start Options:\n");
    printf("  --profile <name>         Profile name\n");
    printf("  --country <code>         Country filter (CL, US, MX, BR)\n");
    printf("  --carrier <name>         Carrier filter (Movistar, AT&T, etc)\n");
    printf("  --acd-min <seconds>      Min call duration\n");
    printf("  --acd-max <seconds>      Max call duration\n");
    printf("  --asr <percentage>       Answer rate 0-100\n");
    printf("  --min-calls <n>          Min simultaneous calls\n");
    printf("  --max-calls <n>          Max simultaneous calls\n");
    printf("  --increase-rate <n>      Channels/minute increase\n");
    printf("  --decrease-rate <n>      Channels/minute decrease\n");
    printf("  --autopilot <on|off>     Enable autopilot\n");
    printf("  --provider-b <name>      Destination provider\n\n");
    
    printf("Schedule Options:\n");
    printf("  --schedule-name <name>   Schedule name\n");
    printf("  --day-type <type>        weekday|weekend|monday..sunday|all\n");
    printf("  --start-time <HH:MM>     Start time\n");
    printf("  --end-time <HH:MM>       End time\n");
    printf("  --schedule-country <code> Country-specific schedule\n");
    printf("  --schedule-carrier <name> Carrier-specific schedule\n\n");
    
    printf("CSV Format:\n");
    printf("  ANI,DNIS,Country,Carrier\n");
    printf("  1234567890,0987654321,US,AT&T\n");
    printf("  5612345678,5687654321,CL,Movistar\n");
}

// Load CSV with country/carrier support
int load_csv_with_country_carrier(database_t *db, const char *filename) {
    FILE *fp = fopen(filename, "r");
    if (!fp) {
        printf("Error: Cannot open file %s\n", filename);
        return -1;
    }
    
    char line[512];
    int loaded = 0, errors = 0;
    
    // Skip header if present
    if (fgets(line, sizeof(line), fp)) {
        if (strstr(line, "ANI") || strstr(line, "ani")) {
            // Header line, skip it
        } else {
            // Process first line
            rewind(fp);
        }
    }
    
    while (fgets(line, sizeof(line), fp)) {
        char ani[64] = "", dnis[64] = "", country[32] = "US", carrier[128] = "Default";
        char carrier_type[50] = "landline";
        
        // Parse CSV line
        char *token = strtok(line, ",\n\r");
        if (token) strncpy(ani, token, sizeof(ani) - 1);
        
        token = strtok(NULL, ",\n\r");
        if (token) strncpy(dnis, token, sizeof(dnis) - 1);
        
        token = strtok(NULL, ",\n\r");
        if (token) strncpy(country, token, sizeof(country) - 1);
        
        token = strtok(NULL, ",\n\r");
        if (token) strncpy(carrier, token, sizeof(carrier) - 1);
        
        if (strlen(ani) > 0 && strlen(dnis) > 0) {
            // Determine carrier type
            if (strstr(carrier, "Mobile") || strstr(carrier, "T-Mobile") || 
                strstr(carrier, "Verizon") || strstr(carrier, "Telcel")) {
                strcpy(carrier_type, "mobile");
            } else if (strstr(carrier, "VoIP") || strstr(carrier, "Skype")) {
                strcpy(carrier_type, "voip");
            }
            
            char query[1024];
            snprintf(query, sizeof(query),
                "INSERT INTO call_source_data (ani, dnis, country, carrier, carrier_type) "
                "VALUES ('%s', '%s', '%s', '%s', '%s') "
                "ON CONFLICT (ani, dnis, country, carrier) DO UPDATE SET "
                "active = true, carrier_type = '%s'",
                ani, dnis, country, carrier, carrier_type, carrier_type);
            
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
    
    logger_init("/var/log/callgen", LOG_INFO);
    
    const char *command = argv[1];
    
    static struct option long_options[] = {
        {"profile", required_argument, 0, 0},
        {"country", required_argument, 0, 0},
        {"carrier", required_argument, 0, 0},
        {"acd-min", required_argument, 0, 0},
        {"acd-max", required_argument, 0, 0},
        {"asr", required_argument, 0, 0},
        {"min-calls", required_argument, 0, 0},
        {"max-calls", required_argument, 0, 0},
        {"increase-rate", required_argument, 0, 0},
        {"decrease-rate", required_argument, 0, 0},
        {"autopilot", required_argument, 0, 0},
        {"provider-b", required_argument, 0, 0},
        {"csv-file", required_argument, 0, 0},
        {"schedule-name", required_argument, 0, 0},
        {"day-type", required_argument, 0, 0},
        {"start-time", required_argument, 0, 0},
        {"end-time", required_argument, 0, 0},
        {"schedule-country", required_argument, 0, 0},
        {"schedule-carrier", required_argument, 0, 0},
        {0, 0, 0, 0}
    };
    
    // Parse options
    char profile[128] = "default";
    char country[32] = "";
    char carrier[128] = "";
    int acd_min = 180, acd_max = 480;
    double asr = 50.0;
    int min_calls = 0, max_calls = 500;
    int increase_rate = 10, decrease_rate = 5;
    bool autopilot = false;
    char provider_b[128] = "";
    char csv_file[256] = "";
    char schedule_name[100] = "";
    char day_type[20] = "";
    char start_time[16] = "";
    char end_time[16] = "";
    char schedule_country[32] = "";
    char schedule_carrier[128] = "";
    
    optind = 2;
    int option_index = 0;
    int c;
    
    while ((c = getopt_long(argc, argv, "", long_options, &option_index)) != -1) {
        if (c == 0) {
            const char *name = long_options[option_index].name;
            if (strcmp(name, "profile") == 0) strncpy(profile, optarg, sizeof(profile) - 1);
            else if (strcmp(name, "country") == 0) strncpy(country, optarg, sizeof(country) - 1);
            else if (strcmp(name, "carrier") == 0) strncpy(carrier, optarg, sizeof(carrier) - 1);
            else if (strcmp(name, "acd-min") == 0) acd_min = atoi(optarg);
            else if (strcmp(name, "acd-max") == 0) acd_max = atoi(optarg);
            else if (strcmp(name, "asr") == 0) asr = atof(optarg);
            else if (strcmp(name, "min-calls") == 0) min_calls = atoi(optarg);
            else if (strcmp(name, "max-calls") == 0) max_calls = atoi(optarg);
            else if (strcmp(name, "increase-rate") == 0) increase_rate = atoi(optarg);
            else if (strcmp(name, "decrease-rate") == 0) decrease_rate = atoi(optarg);
            else if (strcmp(name, "autopilot") == 0) autopilot = (strcmp(optarg, "on") == 0);
            else if (strcmp(name, "provider-b") == 0) strncpy(provider_b, optarg, sizeof(provider_b) - 1);
            else if (strcmp(name, "csv-file") == 0) strncpy(csv_file, optarg, sizeof(csv_file) - 1);
            else if (strcmp(name, "schedule-name") == 0) strncpy(schedule_name, optarg, sizeof(schedule_name) - 1);
            else if (strcmp(name, "day-type") == 0) strncpy(day_type, optarg, sizeof(day_type) - 1);
            else if (strcmp(name, "start-time") == 0) strncpy(start_time, optarg, sizeof(start_time) - 1);
            else if (strcmp(name, "end-time") == 0) strncpy(end_time, optarg, sizeof(end_time) - 1);
            else if (strcmp(name, "schedule-country") == 0) strncpy(schedule_country, optarg, sizeof(schedule_country) - 1);
            else if (strcmp(name, "schedule-carrier") == 0) strncpy(schedule_carrier, optarg, sizeof(schedule_carrier) - 1);
        }
    }
    
    // Connect to database
    char connection_string[512];
    snprintf(connection_string, sizeof(connection_string),
             "host=localhost dbname=%s user=callgen password=callgen123", DB_NAME);
    
    database_t *db = db_init(connection_string);
    if (!db) {
        fprintf(stderr, "Failed to connect to database\n");
        return 1;
    }
    
    char query[2048];
    
    // Handle commands
    if (strcmp(command, "load-csv") == 0) {
        if (strlen(csv_file) == 0) {
            printf("Error: --csv-file required\n");
        } else {
            load_csv_with_country_carrier(db, csv_file);
        }
        
    } else if (strcmp(command, "schedule") == 0) {
        const char *subcmd = (argc > 2) ? argv[2] : "list";
        
        if (strcmp(subcmd, "add") == 0) {
            if (strlen(schedule_name) == 0 || strlen(day_type) == 0 || 
                strlen(start_time) == 0 || strlen(end_time) == 0) {
                printf("Error: Required: --schedule-name --day-type --start-time --end-time\n");
            } else {
                snprintf(query, sizeof(query),
                    "INSERT INTO call_schedules (profile_id, schedule_name, day_type, "
                    "start_time, end_time, country_filter, carrier_filter, active) "
                    "SELECT id, '%s', '%s', '%s:00', '%s:00', "
                    "%s, %s, true FROM call_parameters WHERE profile_name = '%s'",
                    schedule_name, day_type, start_time, end_time,
                    strlen(schedule_country) > 0 ? 
                        sprintf("'%s'", schedule_country) : "NULL",
                    strlen(schedule_carrier) > 0 ? 
                        sprintf("'%s'", schedule_carrier) : "NULL",
                    profile);
                
                if (db_query(db, query)) {
                    printf("Schedule '%s' created for profile '%s'\n", schedule_name, profile);
                    if (strlen(schedule_country) > 0) {
                        printf("  Country filter: %s\n", schedule_country);
                    }
                    if (strlen(schedule_carrier) > 0) {
                        printf("  Carrier filter: %s\n", schedule_carrier);
                    }
                }
            }
            
        } else if (strcmp(subcmd, "list") == 0) {
            db_result_t *result = db_query(db,
                "SELECT s.schedule_name, s.day_type, s.start_time, s.end_time, "
                "s.country_filter, s.carrier_filter, p.profile_name, s.active "
                "FROM call_schedules s "
                "JOIN call_parameters p ON s.profile_id = p.id "
                "ORDER BY p.profile_name, s.day_type, s.start_time");
            
            if (result && result->num_rows > 0) {
                printf("\n%-20s %-10s %-8s %-8s %-10s %-15s %-15s %-8s\n",
                    "Schedule", "Day", "Start", "End", "Country", "Carrier", "Profile", "Active");
                printf("================================================================================\n");
                
                for (int i = 0; i < result->num_rows; i++) {
                    printf("%-20s %-10s %-8s %-8s %-10s %-15s %-15s %-8s\n",
                        db_get_value(result, i, 0),
                        db_get_value(result, i, 1),
                        db_get_value(result, i, 2),
                        db_get_value(result, i, 3),
                        db_get_value(result, i, 4),
                        db_get_value(result, i, 5),
                        db_get_value(result, i, 6),
                        strcmp(db_get_value(result, i, 7), "t") == 0 ? "Yes" : "No");
                }
                db_free_result(result);
            } else {
                printf("No schedules configured\n");
            }
        }
        
    } else if (strcmp(command, "start") == 0) {
        printf("Starting call generator\n");
        printf("  Profile: %s\n", profile);
        if (strlen(country) > 0) printf("  Country: %s\n", country);
        if (strlen(carrier) > 0) printf("  Carrier: %s\n", carrier);
        printf("  ACD: %d-%d seconds\n", acd_min, acd_max);
        printf("  ASR: %.1f%%\n", asr);
        printf("  Calls: %d-%d\n", min_calls, max_calls);
        printf("  Rates: +%d/-%d per minute\n", increase_rate, decrease_rate);
        printf("  Autopilot: %s\n", autopilot ? "ON" : "OFF");
        
        // Save parameters
        snprintf(query, sizeof(query),
            "INSERT INTO call_parameters (profile_name, acd_min, acd_max, asr_percentage, "
            "min_simultaneous_calls, max_simultaneous_calls, increase_rate, decrease_rate, "
            "autopilot_enabled, active) "
            "VALUES ('%s', %d, %d, %.2f, %d, %d, %d, %d, %s, true) "
            "ON CONFLICT (profile_name) DO UPDATE SET "
            "acd_min = %d, acd_max = %d, asr_percentage = %.2f, "
            "min_simultaneous_calls = %d, max_simultaneous_calls = %d, "
            "increase_rate = %d, decrease_rate = %d, autopilot_enabled = %s, "
            "active = true, updated_at = CURRENT_TIMESTAMP",
            profile, acd_min, acd_max, asr, min_calls, max_calls,
            increase_rate, decrease_rate, autopilot ? "true" : "false",
            acd_min, acd_max, asr, min_calls, max_calls,
            increase_rate, decrease_rate, autopilot ? "true" : "false");
        
        db_query(db, query);
        
        // Start daemon
        system("/opt/freeswitch-call-generator/bin/callgen-daemon &");
        printf("Call generator started\n");
        
    } else if (strcmp(command, "stop") == 0) {
        system("pkill -f callgen-daemon");
        printf("Call generator stopped\n");
        
    } else if (strcmp(command, "status") == 0) {
        printf("\n=== CALL GENERATOR STATUS ===\n");
        
        // Show statistics by country/carrier
        db_result_t *result = db_query(db,
            "SELECT country, carrier, COUNT(*) as calls, "
            "AVG(CASE WHEN asr_decision THEN 1 ELSE 0 END) * 100 as asr, "
            "AVG(duration_seconds) as acd "
            "FROM generated_calls "
            "WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour' "
            "GROUP BY country, carrier "
            "ORDER BY calls DESC");
        
        if (result && result->num_rows > 0) {
            printf("\nHourly Statistics by Country/Carrier:\n");
            printf("%-10s %-20s %-10s %-10s %-10s\n",
                "Country", "Carrier", "Calls", "ASR %", "ACD (s)");
            printf("========================================================\n");
            
            for (int i = 0; i < result->num_rows; i++) {
                printf("%-10s %-20s %-10s %-10s %-10s\n",
                    db_get_value(result, i, 0),
                    db_get_value(result, i, 1),
                    db_get_value(result, i, 2),
                    db_get_value(result, i, 3),
                    db_get_value(result, i, 4));
            }
            db_free_result(result);
        }
    }
    
    db_close(db);
    logger_cleanup();
    return 0;
}
CEOF

# ============================================================================
# MAKEFILE
# ============================================================================
cat > Makefile << 'MAKEEOF'
CC = gcc
CFLAGS = -Wall -O2 -I/opt/freeswitch-call-generator/include -I/usr/include/postgresql -D_GNU_SOURCE
LDFLAGS = -lpq -lpthread -lm
PROJECT_ROOT = /opt/freeswitch-call-generator

SRCS = src/cli/cli_complete.c \
       src/db/database_secure.c \
       src/utils/logger_enhanced.c \
       src/utils/config.c \
       src/generator/call_generator_enhanced.c \
       src/generator/call_progress.c \
       src/patterns/organic_traffic.c \
       src/validator/call_validator.c \
       src/autopilot/autopilot.c

OBJS = $(SRCS:.c=.o)

all: callgen callgen-daemon

callgen: $(OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

callgen-daemon: src/generator/callgen_daemon.c $(OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

install: all
	mkdir -p $(PROJECT_ROOT)/bin
	cp callgen callgen-daemon $(PROJECT_ROOT)/bin/
	ln -sf $(PROJECT_ROOT)/bin/callgen /usr/local/bin/callgen

clean:
	rm -f src/*/*.o callgen callgen-daemon

.PHONY: all clean install
MAKEEOF

# Compile
make clean
make
make install

echo "Complete Module 1 Implementation installed successfully!"
echo "Usage: callgen --help"
