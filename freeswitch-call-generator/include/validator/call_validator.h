// include/validator/call_validator.h
#ifndef CALL_VALIDATOR_H
#define CALL_VALIDATOR_H

#include <stdbool.h>
#include "db/database.h"
#include "common/call_state.h"  // Use common definition

// Validator functions
int validator_init(database_t *db);
void validator_add_call(const char *call_uuid, call_state_t initial_state);
void validator_update_state(const char *call_uuid, call_state_t new_state);
void validator_cleanup(void);
void validator_shutdown(void);

// Query functions - removed from public interface (now static in .c file)
// call_state_t query_remote_state(const char *call_uuid, const char *remote_server);

#endif // CALL_VALIDATOR_H
