// include/utils/config.h
#ifndef CONFIG_H
#define CONFIG_H

#include <stdbool.h>

typedef struct config config_t;

// Load configuration from file
config_t* config_load(const char *filepath);

// Get configuration values
const char* config_get(config_t *config, const char *key);
const char* config_get_default(config_t *config, const char *key, const char *default_value);
int config_get_int(config_t *config, const char *key, int default_value);
double config_get_double(config_t *config, const char *key, double default_value);
bool config_get_bool(config_t *config, const char *key, bool default_value);

// Set configuration value
void config_set(config_t *config, const char *key, const char *value);

// Save configuration to file
int config_save(config_t *config);

// Create default configuration file
void config_create_default(const char *filepath);

// Free configuration
void config_free(config_t *config);

// Build database connection string from config
char* config_build_db_connection(config_t *config);

#endif // CONFIG_H
