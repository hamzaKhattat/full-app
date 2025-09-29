#ifndef DATABASE_H
#define DATABASE_H

#include <libpq-fe.h>

typedef struct database database_t;

typedef struct {
    int num_rows;
    int num_cols;
    char **data;
} db_result_t;

database_t* db_init(const char *connection_string);
void db_close(database_t *db);
db_result_t* db_query(database_t *db, const char *query);
void db_free_result(db_result_t *result);
const char* db_get_value(db_result_t *result, int row, int col);
PGresult* db_exec_params(database_t *db, const char *query, int nParams, const char * const *paramValues);
char* db_escape_string(database_t *db, const char *str);
const char* db_get_name(database_t *db);

#endif
