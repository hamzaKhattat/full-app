#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <libpq-fe.h>
#include "db/database.h"

struct database {
    PGconn *conn;
};

database_t* db_init(const char *connection_string) {
    database_t *db = calloc(1, sizeof(database_t));
    if (!db) return NULL;
    
    if (!connection_string) {
        connection_string = "host=localhost dbname=callgen_db user=callgen password=callgen123";
    }
    
    db->conn = PQconnectdb(connection_string);
    
    if (PQstatus(db->conn) != CONNECTION_OK) {
        fprintf(stderr, "Database connection failed: %s\n", PQerrorMessage(db->conn));
        PQfinish(db->conn);
        free(db);
        return NULL;
    }
    
    return db;
}

void db_close(database_t *db) {
    if (!db) return;
    if (db->conn) PQfinish(db->conn);
    free(db);
}

db_result_t* db_query(database_t *db, const char *query) {
    if (!db || !query) return NULL;
    
    PGresult *res = PQexec(db->conn, query);
    
    if (PQresultStatus(res) != PGRES_TUPLES_OK && 
        PQresultStatus(res) != PGRES_COMMAND_OK) {
        fprintf(stderr, "Query failed: %s\n", PQerrorMessage(db->conn));
        PQclear(res);
        return NULL;
    }
    
    int num_rows = PQntuples(res);
    int num_cols = PQnfields(res);
    
    if (PQresultStatus(res) == PGRES_COMMAND_OK || num_rows == 0 || num_cols == 0) {
        PQclear(res);
        return NULL;
    }
    
    db_result_t *result = calloc(1, sizeof(db_result_t));
    result->num_rows = num_rows;
    result->num_cols = num_cols;
    result->data = calloc(num_rows * num_cols, sizeof(char*));
    
    for (int i = 0; i < num_rows; i++) {
        for (int j = 0; j < num_cols; j++) {
            result->data[i * num_cols + j] = strdup(PQgetvalue(res, i, j));
        }
    }
    
    PQclear(res);
    return result;
}

void db_free_result(db_result_t *result) {
    if (!result) return;
    
    for (int i = 0; i < result->num_rows * result->num_cols; i++) {
        free(result->data[i]);
    }
    
    free(result->data);
    free(result);
}

const char* db_get_value(db_result_t *result, int row, int col) {
    if (!result || row >= result->num_rows || col >= result->num_cols) {
        return "";
    }
    return result->data[row * result->num_cols + col];
}
