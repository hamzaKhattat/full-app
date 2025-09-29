// src/utils/logger_enhanced.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <errno.h>
#include "utils/logger_enhanced.h"

#define MAX_LOG_SIZE 104857600  // 100MB
#define LOG_BUFFER_SIZE 4096
#define PCAP_COMMAND_SIZE 512

typedef struct {
    FILE *main_log;
    FILE *call_log;
    FILE *sip_log;
    FILE *error_log;
    char log_dir[256];
    pthread_mutex_t mutex;
    log_level_t level;
    bool tcpdump_enabled;
    pid_t tcpdump_pid;
    char pcap_file[256];
} logger_context_t;

static logger_context_t g_logger = {0};

// ANSI color codes for terminal output
#define COLOR_RESET   "\033[0m"
#define COLOR_RED     "\033[31m"
#define COLOR_GREEN   "\033[32m"
#define COLOR_YELLOW  "\033[33m"
#define COLOR_BLUE    "\033[34m"
#define COLOR_MAGENTA "\033[35m"
#define COLOR_CYAN    "\033[36m"

static const char* level_strings[] = {
    "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
};

static const char* level_colors[] = {
    COLOR_CYAN, COLOR_BLUE, COLOR_GREEN, COLOR_YELLOW, COLOR_RED, COLOR_MAGENTA
};

// Rotate log file if it exceeds max size
static void rotate_log(FILE **log_file, const char *base_name) {
    if (!log_file || !*log_file) return;
    
    // Check file size
    long size = ftell(*log_file);
    if (size < MAX_LOG_SIZE) return;
    
    fclose(*log_file);
    
    // Rotate files
    char old_name[512], new_name[512];
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    
    snprintf(old_name, sizeof(old_name), "%s/%s.log", g_logger.log_dir, base_name);
    snprintf(new_name, sizeof(new_name), "%s/%s_%04d%02d%02d_%02d%02d%02d.log",
             g_logger.log_dir, base_name,
             tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
             tm->tm_hour, tm->tm_min, tm->tm_sec);
    
    rename(old_name, new_name);
    
    // Compress old log
    char compress_cmd[1024];
    snprintf(compress_cmd, sizeof(compress_cmd), "gzip %s &", new_name);
    system(compress_cmd);
    
    // Open new log file
    *log_file = fopen(old_name, "a");
}

// Initialize logger
int logger_init(const char *log_directory, log_level_t level) {
    pthread_mutex_init(&g_logger.mutex, NULL);
    g_logger.level = level;
    
    // Create log directory if it doesn't exist
    strncpy(g_logger.log_dir, log_directory ? log_directory : "/var/log/callgen", 
            sizeof(g_logger.log_dir) - 1);
    
    if (mkdir(g_logger.log_dir, 0755) != 0 && errno != EEXIST) {
        fprintf(stderr, "Failed to create log directory: %s\n", strerror(errno));
        return -1;
    }
    
    // Open log files
    char filepath[512];
    
    snprintf(filepath, sizeof(filepath), "%s/main.log", g_logger.log_dir);
    g_logger.main_log = fopen(filepath, "a");
    
    snprintf(filepath, sizeof(filepath), "%s/calls.log", g_logger.log_dir);
    g_logger.call_log = fopen(filepath, "a");
    
    snprintf(filepath, sizeof(filepath), "%s/sip.log", g_logger.log_dir);
    g_logger.sip_log = fopen(filepath, "a");
    
    snprintf(filepath, sizeof(filepath), "%s/error.log", g_logger.log_dir);
    g_logger.error_log = fopen(filepath, "a");
    
    if (!g_logger.main_log || !g_logger.call_log || 
        !g_logger.sip_log || !g_logger.error_log) {
        fprintf(stderr, "Failed to open log files\n");
        return -1;
    }
    
    // Set line buffering for real-time logs
    setvbuf(g_logger.main_log, NULL, _IOLBF, 0);
    setvbuf(g_logger.call_log, NULL, _IOLBF, 0);
    setvbuf(g_logger.sip_log, NULL, _IOLBF, 0);
    setvbuf(g_logger.error_log, NULL, _IOLBF, 0);
    
    logger_write(LOG_INFO, "SYSTEM", "Logger initialized - Level: %s, Directory: %s",
                 level_strings[level], g_logger.log_dir);
    
    return 0;
}

// Start tcpdump capture
int logger_start_tcpdump(const char *interface, const char *filter) {
    if (g_logger.tcpdump_enabled) return 0;
    
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    
    snprintf(g_logger.pcap_file, sizeof(g_logger.pcap_file),
             "%s/capture_%04d%02d%02d_%02d%02d%02d.pcap",
             g_logger.log_dir,
             tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
             tm->tm_hour, tm->tm_min, tm->tm_sec);
    
    // Build tcpdump command
    char command[PCAP_COMMAND_SIZE];
    snprintf(command, sizeof(command),
             "tcpdump -i %s -w %s -s 0 %s 2>/dev/null &",
             interface ? interface : "any",
             g_logger.pcap_file,
             filter ? filter : "port 5060 or portrange 10000-20000");
    
    // Start tcpdump
    system(command);
    
    // Get PID of tcpdump
    FILE *fp = popen("pgrep -n tcpdump", "r");
    if (fp) {
        char pid_str[32];
        if (fgets(pid_str, sizeof(pid_str), fp)) {
            g_logger.tcpdump_pid = atoi(pid_str);
            g_logger.tcpdump_enabled = true;
        }
        pclose(fp);
    }
    
    logger_write(LOG_INFO, "TCPDUMP", "Started packet capture: %s (PID: %d)",
                 g_logger.pcap_file, g_logger.tcpdump_pid);
    
    return g_logger.tcpdump_enabled ? 0 : -1;
}

// Stop tcpdump capture
void logger_stop_tcpdump(void) {
    if (!g_logger.tcpdump_enabled) return;
    
    if (g_logger.tcpdump_pid > 0) {
        char command[256];
        snprintf(command, sizeof(command), "kill %d 2>/dev/null", g_logger.tcpdump_pid);
        system(command);
    }
    
    g_logger.tcpdump_enabled = false;
    g_logger.tcpdump_pid = 0;
    
    logger_write(LOG_INFO, "TCPDUMP", "Stopped packet capture: %s", g_logger.pcap_file);
}

// Parse and log FreeSWITCH log file
void logger_parse_freeswitch(void) {
    const char *fs_log = "/var/log/freeswitch/freeswitch.log";
    static long last_position = 0;
    
    FILE *fp = fopen(fs_log, "r");
    if (!fp) return;
    
    // Seek to last read position
    fseek(fp, last_position, SEEK_SET);
    
    char line[2048];
    while (fgets(line, sizeof(line), fp)) {
        // Parse FreeSWITCH log line
        if (strstr(line, "NOTICE")) {
            logger_write(LOG_INFO, "FS", "%s", line);
        } else if (strstr(line, "WARNING")) {
            logger_write(LOG_WARN, "FS", "%s", line);
        } else if (strstr(line, "ERR")) {
            logger_write(LOG_ERROR, "FS", "%s", line);
        } else if (strstr(line, "sofia") || strstr(line, "SIP")) {
            // Log SIP-related messages
            pthread_mutex_lock(&g_logger.mutex);
            if (g_logger.sip_log) {
                fprintf(g_logger.sip_log, "%s", line);
            }
            pthread_mutex_unlock(&g_logger.mutex);
        }
    }
    
    // Save current position
    last_position = ftell(fp);
    fclose(fp);
}

// Main logging function
void logger_write(log_level_t level, const char *module, const char *format, ...) {
    if (level < g_logger.level) return;
    
    pthread_mutex_lock(&g_logger.mutex);
    
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    
    char timestamp[64];
    snprintf(timestamp, sizeof(timestamp), "%04d-%02d-%02d %02d:%02d:%02d",
             tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
             tm->tm_hour, tm->tm_min, tm->tm_sec);
    
    va_list args;
    char message[LOG_BUFFER_SIZE];
    
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    
    // Write to appropriate log files
    FILE *target = g_logger.main_log;
    
    if (level >= LOG_ERROR && g_logger.error_log) {
        fprintf(g_logger.error_log, "[%s] [%s] [%s] %s\n",
                timestamp, level_strings[level], module, message);
    }
    
    if (target) {
        fprintf(target, "[%s] [%s] [%s] %s\n",
                timestamp, level_strings[level], module, message);
        
        // Also print to console with colors
        fprintf(stdout, "%s[%s] [%s] [%s] %s%s\n",
                level_colors[level], timestamp, level_strings[level], 
                module, message, COLOR_RESET);
    }
    
    // Check for rotation
    rotate_log(&g_logger.main_log, "main");
    rotate_log(&g_logger.error_log, "error");
    
    pthread_mutex_unlock(&g_logger.mutex);
}

// Log call event
void logger_log_call(const char *call_uuid, const char *event, 
                     const char *ani, const char *dnis,
                     const char *details) {
    pthread_mutex_lock(&g_logger.mutex);
    
    if (g_logger.call_log) {
        time_t now = time(NULL);
        struct tm *tm = localtime(&now);
        
        fprintf(g_logger.call_log, 
                "[%04d-%02d-%02d %02d:%02d:%02d] UUID:%s EVENT:%s ANI:%s DNIS:%s %s\n",
                tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                tm->tm_hour, tm->tm_min, tm->tm_sec,
                call_uuid, event, ani, dnis, details ? details : "");
        
        fflush(g_logger.call_log);
    }
    
    rotate_log(&g_logger.call_log, "calls");
    
    pthread_mutex_unlock(&g_logger.mutex);
}

// Log SIP message
void logger_log_sip(const char *direction, const char *method, 
                    const char *from, const char *to, 
                    const char *call_id, const char *content) {
    pthread_mutex_lock(&g_logger.mutex);
    
    if (g_logger.sip_log) {
        time_t now = time(NULL);
        struct tm *tm = localtime(&now);
        
        fprintf(g_logger.sip_log,
                "\n=== %s SIP %s ===\n"
                "Time: %04d-%02d-%02d %02d:%02d:%02d\n"
                "From: %s\n"
                "To: %s\n"
                "Call-ID: %s\n",
                direction, method,
                tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                tm->tm_hour, tm->tm_min, tm->tm_sec,
                from, to, call_id);
        
        if (content) {
            fprintf(g_logger.sip_log, "Content:\n%s\n", content);
        }
        
        fprintf(g_logger.sip_log, "=================\n");
        fflush(g_logger.sip_log);
    }
    
    rotate_log(&g_logger.sip_log, "sip");
    
    pthread_mutex_unlock(&g_logger.mutex);
}

// Get current PCAP file
const char* logger_get_pcap_file(void) {
    return g_logger.tcpdump_enabled ? g_logger.pcap_file : NULL;
}

// Cleanup
void logger_cleanup(void) {
    logger_stop_tcpdump();
    
    pthread_mutex_lock(&g_logger.mutex);
    
    if (g_logger.main_log) fclose(g_logger.main_log);
    if (g_logger.call_log) fclose(g_logger.call_log);
    if (g_logger.sip_log) fclose(g_logger.sip_log);
    if (g_logger.error_log) fclose(g_logger.error_log);
    
    pthread_mutex_unlock(&g_logger.mutex);
    pthread_mutex_destroy(&g_logger.mutex);
}

// Monitor thread for continuous FreeSWITCH log parsing
void* logger_monitor_thread(void *arg) {
    while (1) {
        logger_parse_freeswitch();
        sleep(1);  // Check every second
    }
    return NULL;
}
