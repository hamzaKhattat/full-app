// include/common/call_state.h
#ifndef CALL_STATE_H
#define CALL_STATE_H

// Common call state enumeration used by both validator and progress modules
typedef enum {
    CALL_STATE_UNKNOWN = -1,
    CALL_STATE_INITIATED = 0,
    CALL_STATE_RINGING,
    CALL_STATE_ANSWERED,
    CALL_STATE_REJECTED,
    CALL_STATE_COMPLETED,
    CALL_STATE_FAILED,
    CALL_STATE_TIMEOUT
} call_state_t;

#endif // CALL_STATE_H
