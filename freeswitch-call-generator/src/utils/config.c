// src/utils/config.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include "utils/config.h"
#include "utils/logger_enhanced.h"

#define MAX_LINE_LENGTH 1024
#define MAX_KEY_LENGTH 128
#define MAX_VALUE_LENGTH 512

typedef struct config_entry {
    char key[MAX_KEY_LENGTH];
    char value[MAX_VALUE_LENGTH];
    struct config_entry *next;
} config_entry_t;

struct config {
    config_entry_t *entries;
    char filepath[256];
};

// Trim whitespace from string
static char* trim(char *str) {
    if (!str) return NULL;
    
    // Trim leading
    while (isspace(*str)) str++;
    
    // Trim trailing
    char *end = str + strlen(str) - 1;
    while (end > str && isspace(*end)) end--;
    *(end + 1) = '\0';
    
    return str;
}

// Load configuration from file
config_t* config_load(const char *filepath) {
    if (!filepath) filepath = "/etc/callgen/config.ini";
    
    config_t *config = calloc(1, sizeof(config_t));
    if (!config) return NULL;
    
    strncpy(config->filepath, filepath, sizeof(config->filepath) - 1);
    
    FILE *fp = fopen(filepath, "r");
    if (!fp) {
        // Try to create default config
        config_create_default(filepath);
        fp = fopen(filepath, "r");
        if (!fp) {
            LOG_ERROR("CONFIG", "Cannot open config file: %s", filepath);
            free(config);
            return NULL;
        }
    }
    
    char line[MAX_LINE_LENGTH];
    char section[MAX_KEY_LENGTH] = "";
    
    while (fgets(line, sizeof(line), fp)) {
        char *trimmed = trim(line);
        
        // Skip comments and empty lines
        if (!trimmed || *trimmed == '#' || *trimmed == ';' || *trimmed == '\0') {
            continue;
        }
        
        // Section header
        if (*trimmed == '[') {
            char *end = strchr(trimmed, ']');
            if (end) {
                *end = '\0';
                strncpy(section, trimmed + 1, sizeof(section) - 1);
            }
            continue;
        }
        
        // Key-value pair
        char *equals = strchr(trimmed, '=');
        if (equals) {
            *equals = '\0';
            char *key = trim(trimmed);
            char *value = trim(equals + 1);
            
            // Remove quotes from value
            if (*value == '"' || *value == '\'') {
                value++;
                char *end = value + strlen(value) - 1;
                if (*end == '"' || *end == '\'') *end = '\0';
            }
            
            // Build full key with section
            char full_key[MAX_KEY_LENGTH];
            if (strlen(section) > 0) {
                snprintf(full_key, sizeof(full_key), "%s.%s", section, key);
            } else {
                strncpy(full_key, key, sizeof(full_key) - 1);
            }
            
            // Add to config
            config_entry_t *entry = calloc(1, sizeof(config_entry_t));
            strncpy(entry->key, full_key, sizeof(entry->key) - 1);
            strncpy(entry->value, value, sizeof(entry->value) - 1);
            
            entry->next = config->entries;
            config->entries = entry;
            
            LOG_DEBUG("CONFIG", "Loaded: %s = %s", full_key, value);
        }
    }
    
    fclose(fp);
    LOG_INFO("CONFIG", "Configuration loaded from %s", filepath);
    return config;
}

// Get configuration value
const char* config_get(config_t *config, const char *key) {
    if (!config || !key) return NULL;
    
    config_entry_t *entry = config->entries;
    while (entry) {
        if (strcmp(entry->key, key) == 0) {
            return entry->value;
        }
        entry = entry->next;
    }
    
    return NULL;
}

// Get configuration value with default
const char* config_get_default(config_t *config, const char *key, const char *default_value) {
    const char *value = config_get(config, key);
    return value ? value : default_value;
}

// Get integer value
int config_get_int(config_t *config, const char *key, int default_value) {
    const char *value = config_get(config, key);
    if (!value) return default_value;
    
    char *endptr;
    int result = strtol(value, &endptr, 10);
    
    if (endptr == value) return default_value;
    return result;
}

// Get double value
double config_get_double(config_t *config, const char *key, double default_value) {
    const char *value = config_get(config, key);
    if (!value) return default_value;
    
    char *endptr;
    double result = strtod(value, &endptr);
    
    if (endptr == value) return default_value;
    return result;
}

// Get boolean value
bool config_get_bool(config_t *config, const char *key, bool default_value) {
    const char *value = config_get(config, key);
    if (!value) return default_value;
    
    if (strcasecmp(value, "true") == 0 || 
        strcasecmp(value, "yes") == 0 || 
        strcasecmp(value, "on") == 0 ||
        strcasecmp(value, "1") == 0) {
        return true;
    }
    
    if (strcasecmp(value, "false") == 0 || 
        strcasecmp(value, "no") == 0 || 
        strcasecmp(value, "off") == 0 ||
        strcasecmp(value, "0") == 0) {
        return false;
    }
    
    return default_value;
}

// Set configuration value
void config_set(config_t *config, const char *key, const char *value) {
    if (!config || !key || !value) return;
    
    config_entry_t *entry = config->entries;
    while (entry) {
        if (strcmp(entry->key, key) == 0) {
            strncpy(entry->value, value, sizeof(entry->value) - 1);
            return;
        }
        entry = entry->next;
    }
    
    // Add new entry
    entry = calloc(1, sizeof(config_entry_t));
    strncpy(entry->key, key, sizeof(entry->key) - 1);
    strncpy(entry->value, value, sizeof(entry->value) - 1);
    entry->next = config->entries;
    config->entries = entry;
}

// Save configuration to file
int config_save(config_t *config) {
    if (!config) return -1;
    
    FILE *fp = fopen(config->filepath, "w");
    if (!fp) {
        LOG_ERROR("CONFIG", "Cannot save config to %s: %s", 
                  config->filepath, strerror(errno));
        return -1;
    }
    
    fprintf(fp, "# FreeSWITCH Call Generator Configuration\n");
    fprintf(fp, "# Generated automatically - Edit with care\n\n");
    
    // Group entries by section
    char last_section[MAX_KEY_LENGTH] = "";
    
    config_entry_t *entry = config->entries;
    while (entry) {
        char section[MAX_KEY_LENGTH] = "";
        char key[MAX_KEY_LENGTH] = "";
        
        // Extract section from key
        char *dot = strchr(entry->key, '.');
        if (dot) {
            size_t section_len = dot - entry->key;
            strncpy(section, entry->key, section_len);
            section[section_len] = '\0';
            strncpy(key, dot + 1, sizeof(key) - 1);
        } else {
            strncpy(key, entry->key, sizeof(key) - 1);
        }
        
        // Write section header if changed
        if (strcmp(section, last_section) != 0) {
            if (strlen(section) > 0) {
                fprintf(fp, "\n[%s]\n", section);
            }
            strncpy(last_section, section, sizeof(last_section) - 1);
        }
        
        // Write key-value
        fprintf(fp, "%s = %s\n", key, entry->value);
        
        entry = entry->next;
    }
    
    fclose(fp);
    LOG_INFO("CONFIG", "Configuration saved to %s", config->filepath);
    return 0;
}

// Create default configuration file
void config_create_default(const char *filepath) {
    // Ensure directory exists
    char dir[256];
    strncpy(dir, filepath, sizeof(dir) - 1);
    char *last_slash = strrchr(dir, '/');
    if (last_slash) {
        *last_slash = '\0';
        char cmd[512];
        snprintf(cmd, sizeof(cmd), "mkdir -p %s", dir);
        system(cmd);
    }
    
    FILE *fp = fopen(filepath, "w");
    if (!fp) return;
    
    fprintf(fp, "# FreeSWITCH Call Generator Configuration File\n");
    fprintf(fp, "# Default configuration - Modify as needed\n\n");
    
    fprintf(fp, "[database]\n");
    fprintf(fp, "host = localhost\n");
    fprintf(fp, "port = 5432\n");
    fprintf(fp, "dbname = callgen_db\n");
    fprintf(fp, "user = callgen\n");
    fprintf(fp, "password = callgen123\n");
    fprintf(fp, "# Use environment variable DB_PASSWORD to override\n\n");
    
    fprintf(fp, "[freeswitch]\n");
    fprintf(fp, "host = localhost\n");
    fprintf(fp, "port = 8021\n");
    fprintf(fp, "password = ClueCon\n");
    fprintf(fp, "sofia_profile = external\n");
    fprintf(fp, "log_path = /var/log/freeswitch/freeswitch.log\n\n");
    
    fprintf(fp, "[logging]\n");
    fprintf(fp, "directory = /var/log/callgen\n");
    fprintf(fp, "level = INFO\n");
    fprintf(fp, "# Levels: TRACE, DEBUG, INFO, WARN, ERROR, FATAL\n");
    fprintf(fp, "max_size_mb = 100\n");
    fprintf(fp, "rotate_on_size = true\n");
    fprintf(fp, "enable_tcpdump = false\n");
    fprintf(fp, "tcpdump_interface = any\n");
    fprintf(fp, "tcpdump_filter = port 5060 or portrange 10000-20000\n\n");
    
    fprintf(fp, "[generator]\n");
    fprintf(fp, "default_profile = default\n");
    fprintf(fp, "pid_file = /var/run/callgen.pid\n");
    fprintf(fp, "stats_interval = 60\n");
    fprintf(fp, "enable_autopilot = false\n\n");
    
    fprintf(fp, "[defaults]\n");
    fprintf(fp, "acd_min = 180\n");
    fprintf(fp, "acd_max = 480\n");
    fprintf(fp, "asr_percentage = 50\n");
    fprintf(fp, "min_calls = 0\n");
    fprintf(fp, "max_calls = 500\n");
    fprintf(fp, "increase_rate = 10\n");
    fprintf(fp, "decrease_rate = 5\n");
    fprintf(fp, "country = US\n");
    fprintf(fp, "carrier = Default\n\n");
    
    fprintf(fp, "[security]\n");
    fprintf(fp, "enable_sql_protection = true\n");
    fprintf(fp, "max_login_attempts = 5\n");
    fprintf(fp, "session_timeout = 3600\n\n");
    
    fclose(fp);
    LOG_INFO("CONFIG", "Created default configuration file: %s", filepath);
}

// Free configuration
void config_free(config_t *config) {
    if (!config) return;
    
    config_entry_t *entry = config->entries;
    while (entry) {
        config_entry_t *next = entry->next;
        free(entry);
        entry = next;
    }
    
    free(config);
}
