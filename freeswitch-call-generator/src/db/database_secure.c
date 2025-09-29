// src/db/database_secure.c - FIXED VERSION
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <libpq-fe.h>
#include "db/database.h"
#include "utils/logger_enhanced.h"
#include "utils/config.h"

// CONSISTENT DATABASE NAME
#define DEFAULT_DB_NAME "callgen_db"
#define DEFAULT_DB_HOST "localhost"
#define DEFAULT_DB_PORT "5432"
#define DEFAULT_DB_USER "callgen"
#define DEFAULT_DB_PASS "callgen123"

struct database {
    PGconn *conn;
    config_t *config;
    char db_name[64];
    char connection_string[512];
    int reconnect_attempts;
    time_t last_reconnect;
};

// Build connection string from config or environment with consistency
static char* build_connection_string(config_t *config, char *buffer, size_t buffer_size) {
    // Check environment variables first (highest priority)
    const char *env_host = getenv("CALLGEN_DB_HOST");
    const char *env_port = getenv("CALLGEN_DB_PORT");
    const char *env_db = getenv("CALLGEN_DB_NAME");
    const char *env_user = getenv("CALLGEN_DB_USER");
    const char *env_pass = getenv("CALLGEN_DB_PASSWORD");
    
    // Use config as fallback, then defaults
    const char *host = env_host ? env_host : 
                       config ? config_get_default(config, "database.host", DEFAULT_DB_HOST) : 
                       DEFAULT_DB_HOST;
    
    const char *port = env_port ? env_port : 
                       config ? config_get_default(config, "database.port", DEFAULT_DB_PORT) : 
                       DEFAULT_DB_PORT;
    
    const char *dbname = env_db ? env_db : 
                         config ? config_get_default(config, "database.dbname", DEFAULT_DB_NAME) : 
                         DEFAULT_DB_NAME;
    
    const char *user = env_user ? env_user : 
                       config ? config_get_default(config, "database.user", DEFAULT_DB_USER) : 
                       DEFAULT_DB_USER;
    
    const char *password = env_pass ? env_pass : 
                           config ? config_get_default(config, "database.password", DEFAULT_DB_PASS) : 
                           DEFAULT_DB_PASS;
    
    snprintf(buffer, buffer_size,
             "host=%s port=%s dbname=%s user=%s password=%s connect_timeout=10",
             host, port, dbname, user, password);
    
    LOG_DEBUG("DB", "Connection string built for database: %s@%s:%s/%s", 
              user, host, port, dbname);
    
    return buffer;
}

// Verify database connection is alive
static bool db_connection_alive(database_t *db) {
    if (!db || !db->conn) return false;
    
    if (PQstatus(db->conn) != CONNECTION_OK) {
        return false;
    }
    
    // Send a simple query to verify connection
    PGresult *res = PQexec(db->conn, "SELECT 1");
    if (PQresultStatus(res) == PGRES_TUPLES_OK) {
        PQclear(res);
        return true;
    }
    
    PQclear(res);
    return false;
}

// Attempt to reconnect to database
static bool db_reconnect(database_t *db) {
    if (!db) return false;
    
    time_t now = time(NULL);
    
    // Rate limit reconnection attempts (max once per 5 seconds)
    if (now - db->last_reconnect < 5) {
        return false;
    }
    
    db->last_reconnect = now;
    db->reconnect_attempts++;
    
    LOG_WARN("DB", "Attempting to reconnect to database (attempt %d)...", 
             db->reconnect_attempts);
    
    // Close existing connection if any
    if (db->conn) {
        PQfinish(db->conn);
        db->conn = NULL;
    }
    
    // Reconnect using stored connection string
    db->conn = PQconnectdb(db->connection_string);
    
    if (PQstatus(db->conn) == CONNECTION_OK) {
        PQsetClientEncoding(db->conn, "UTF8");
        db->reconnect_attempts = 0;
        LOG_INFO("DB", "Successfully reconnected to database");
        return true;
    }
    
    LOG_ERROR("DB", "Reconnection failed: %s", PQerrorMessage(db->conn));
    return false;
}

// Initialize database connection with automatic retry
database_t* db_init(const char *connection_string) {
    database_t *db = calloc(1, sizeof(database_t));
    if (!db) {
        LOG_ERROR("DB", "Failed to allocate memory for database structure");
        return NULL;
    }
    
    // Load configuration
    db->config = config_load(NULL);
    
    // Use provided connection string or build from config
    if (connection_string && strlen(connection_string) > 0) {
        strncpy(db->connection_string, connection_string, sizeof(db->connection_string) - 1);
        
        // Extract database name from connection string
        const char *dbname_start = strstr(connection_string, "dbname=");
        if (dbname_start) {
            dbname_start += 7; // Skip "dbname="
            const char *dbname_end = strchr(dbname_start, ' ');
            size_t len = dbname_end ? (dbname_end - dbname_start) : strlen(dbname_start);
            if (len < sizeof(db->db_name)) {
                strncpy(db->db_name, dbname_start, len);
                db->db_name[len] = '\0';
            }
        }
    } else {
        build_connection_string(db->config, db->connection_string, sizeof(db->connection_string));
        strncpy(db->db_name, DEFAULT_DB_NAME, sizeof(db->db_name) - 1);
    }
    
    LOG_INFO("DB", "Connecting to database '%s'...", db->db_name);
    
    // Attempt connection with retries
    int max_retries = 3;
    for (int i = 0; i <= max_retries; i++) {
        db->conn = PQconnectdb(db->connection_string);
        
        if (PQstatus(db->conn) == CONNECTION_OK) {
            break;
        }
        
        LOG_ERROR("DB", "Connection attempt %d failed: %s", i + 1, PQerrorMessage(db->conn));
        
        if (i < max_retries) {
            PQfinish(db->conn);
            db->conn = NULL;
            sleep(2); // Wait before retry
        }
    }
    
    if (PQstatus(db->conn) != CONNECTION_OK) {
        LOG_ERROR("DB", "Failed to connect to database after %d attempts", max_retries + 1);
        PQfinish(db->conn);
        config_free(db->config);
        free(db);
        return NULL;
    }
    
    // Set client encoding
    PQsetClientEncoding(db->conn, "UTF8");
    
    // Set statement timeout for safety (30 seconds)
    PQexec(db->conn, "SET statement_timeout = 30000");
    
    LOG_INFO("DB", "Successfully connected to database '%s'", db->db_name);
    
    // Log connection info
    LOG_DEBUG("DB", "Server version: %d", PQserverVersion(db->conn));
    LOG_DEBUG("DB", "Protocol version: %d", PQprotocolVersion(db->conn));
    
    return db;
}

// Close database connection
void db_close(database_t *db) {
    if (!db) return;
    
    if (db->conn) {
        PQfinish(db->conn);
        LOG_INFO("DB", "Database connection to '%s' closed", db->db_name);
    }
    
    if (db->config) {
        config_free(db->config);
    }
    
    free(db);
}

// Execute query with parameters (prepared statement) with retry logic
PGresult* db_exec_params(database_t *db, const char *query, 
                         int nParams, const char * const *paramValues) {
    if (!db || !query) return NULL;
    
    // Check connection health and reconnect if needed
    if (!db_connection_alive(db)) {
        LOG_WARN("DB", "Connection lost, attempting to reconnect...");
        if (!db_reconnect(db)) {
            LOG_ERROR("DB", "Failed to reconnect to database");
            return NULL;
        }
    }
    
    LOG_DEBUG("DB", "Executing parameterized query with %d parameters", nParams);
    
    PGresult *res = PQexecParams(db->conn, query, nParams, NULL, 
                                 paramValues, NULL, NULL, 0);
    
    ExecStatusType status = PQresultStatus(res);
    
    if (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK) {
        const char *error_msg = PQerrorMessage(db->conn);
        LOG_ERROR("DB", "Query failed: %s", error_msg);
        
        // Check if it's a connection error and retry
        if (strstr(error_msg, "connection") || strstr(error_msg, "server closed")) {
            PQclear(res);
            
            if (db_reconnect(db)) {
                // Retry the query once after reconnection
                res = PQexecParams(db->conn, query, nParams, NULL, 
                                  paramValues, NULL, NULL, 0);
                status = PQresultStatus(res);
                
                if (status == PGRES_TUPLES_OK || status == PGRES_COMMAND_OK) {
                    LOG_INFO("DB", "Query succeeded after reconnection");
                    return res;
                }
            }
        }
        
        PQclear(res);
        return NULL;
    }
    
    return res;
}

// Legacy query function with connection recovery
db_result_t* db_query(database_t *db, const char *query) {
    if (!db || !query) return NULL;
    
    // Check connection health and reconnect if needed
    if (!db_connection_alive(db)) {
        LOG_WARN("DB", "Connection lost, attempting to reconnect...");
        if (!db_reconnect(db)) {
            LOG_ERROR("DB", "Failed to reconnect to database");
            return NULL;
        }
    }
    
    // Check if SQL protection is enabled
    if (db->config && config_get_bool(db->config, "security.enable_sql_protection", true)) {
        // Basic SQL injection detection
        if (strstr(query, "--") || strstr(query, "/*") || strstr(query, "*/") ||
            strstr(query, "';") || strstr(query, "\";")) {
            LOG_WARN("DB", "Potential SQL injection detected, query blocked");
            return NULL;
        }
    }
    
    LOG_DEBUG("DB", "Executing query on database '%s'", db->db_name);
    
    PGresult *res = PQexec(db->conn, query);
    ExecStatusType status = PQresultStatus(res);
    
    // Handle connection errors with retry
    if (status != PGRES_TUPLES_OK && status != PGRES_COMMAND_OK) {
        const char *error_msg = PQerrorMessage(db->conn);
        LOG_ERROR("DB", "Query failed: %s", error_msg);
        
        // Check if it's a connection error
        if (strstr(error_msg, "connection") || strstr(error_msg, "server closed")) {
            PQclear(res);
            
            if (db_reconnect(db)) {
                // Retry the query once after reconnection
                res = PQexec(db->conn, query);
                status = PQresultStatus(res);
                
                if (status == PGRES_TUPLES_OK || status == PGRES_COMMAND_OK) {
                    LOG_INFO("DB", "Query succeeded after reconnection");
                } else {
                    PQclear(res);
                    return NULL;
                }
            } else {
                return NULL;
            }
        } else {
            PQclear(res);
            return NULL;
        }
    }
    
    int num_rows = PQntuples(res);
    int num_cols = PQnfields(res);
    
    if (status == PGRES_COMMAND_OK || num_rows == 0 || num_cols == 0) {
        PQclear(res);
        return NULL;
    }
    
    db_result_t *result = calloc(1, sizeof(db_result_t));
    if (!result) {
        PQclear(res);
        LOG_ERROR("DB", "Failed to allocate memory for result");
        return NULL;
    }
    
    result->num_rows = num_rows;
    result->num_cols = num_cols;
    result->data = calloc(num_rows * num_cols, sizeof(char*));
    
    if (!result->data) {
        free(result);
        PQclear(res);
        LOG_ERROR("DB", "Failed to allocate memory for result data");
        return NULL;
    }
    
    for (int i = 0; i < num_rows; i++) {
        for (int j = 0; j < num_cols; j++) {
            const char *value = PQgetvalue(res, i, j);
            if (PQgetisnull(res, i, j)) {
                result->data[i * num_cols + j] = strdup("");
            } else {
                result->data[i * num_cols + j] = strdup(value ? value : "");
            }
        }
    }
    
    PQclear(res);
    return result;
}

// Escape string for SQL
char* db_escape_string(database_t *db, const char *str) {
    if (!db || !str) return NULL;
    
    size_t len = strlen(str);
    char *escaped = malloc(len * 2 + 1);
    
    if (!escaped) {
        LOG_ERROR("DB", "Failed to allocate memory for escaped string");
        return NULL;
    }
    
    int error = 0;
    PQescapeStringConn(db->conn, escaped, str, len, &error);
    
    if (error) {
        LOG_ERROR("DB", "String escape failed");
        free(escaped);
        return NULL;
    }
    
    return escaped;
}

// Get database name
const char* db_get_name(database_t *db) {
    return db ? db->db_name : NULL;
}

// Free result set
void db_free_result(db_result_t *result) {
    if (!result) return;
    
    if (result->data) {
        for (int i = 0; i < result->num_rows * result->num_cols; i++) {
            free(result->data[i]);
        }
        free(result->data);
    }
    
    free(result);
}

// Get value from result set with NULL handling
const char* db_get_value(db_result_t *result, int row, int col) {
    if (!result || row >= result->num_rows || col >= result->num_cols || row < 0 || col < 0) {
        return "";
    }
    
    const char *value = result->data[row * result->num_cols + col];
    return value ? value : "";
}
