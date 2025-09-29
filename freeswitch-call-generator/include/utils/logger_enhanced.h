// include/utils/logger_enhanced.h
#ifndef LOGGER_ENHANCED_H
#define LOGGER_ENHANCED_H

#include <stdbool.h>

// Log levels
typedef enum {
    LOG_TRACE = 0,
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL
} log_level_t;

// Initialize logger system
int logger_init(const char *log_directory, log_level_t level);

// Main logging function
void logger_write(log_level_t level, const char *module, const char *format, ...);

// Call-specific logging
void logger_log_call(const char *call_uuid, const char *event, 
                     const char *ani, const char *dnis,
                     const char *details);

// SIP message logging
void logger_log_sip(const char *direction, const char *method, 
                    const char *from, const char *to, 
                    const char *call_id, const char *content);

// Packet capture
int logger_start_tcpdump(const char *interface, const char *filter);
void logger_stop_tcpdump(void);
const char* logger_get_pcap_file(void);

// FreeSWITCH log parsing
void logger_parse_freeswitch(void);

// Monitor thread
void* logger_monitor_thread(void *arg);

// Cleanup
void logger_cleanup(void);

// Convenience macros with module tracking
#define LOG_TRACE(module, fmt, ...) logger_write(LOG_TRACE, module, fmt, ##__VA_ARGS__)
#define LOG_DEBUG(module, fmt, ...) logger_write(LOG_DEBUG, module, fmt, ##__VA_ARGS__)
#define LOG_INFO(module, fmt, ...) logger_write(LOG_INFO, module, fmt, ##__VA_ARGS__)
#define LOG_WARN(module, fmt, ...) logger_write(LOG_WARN, module, fmt, ##__VA_ARGS__)
#define LOG_ERROR(module, fmt, ...) logger_write(LOG_ERROR, module, fmt, ##__VA_ARGS__)
#define LOG_FATAL(module, fmt, ...) logger_write(LOG_FATAL, module, fmt, ##__VA_ARGS__)

// Call event types for structured logging
#define CALL_EVENT_INITIATED  "INITIATED"
#define CALL_EVENT_RINGING    "RINGING"
#define CALL_EVENT_ANSWERED   "ANSWERED"
#define CALL_EVENT_REJECTED   "REJECTED"
#define CALL_EVENT_COMPLETED  "COMPLETED"
#define CALL_EVENT_FAILED     "FAILED"
#define CALL_EVENT_TIMEOUT    "TIMEOUT"

#endif // LOGGER_ENHANCED_H
