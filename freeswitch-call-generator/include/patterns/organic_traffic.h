#ifndef ORGANIC_TRAFFIC_H
#define ORGANIC_TRAFFIC_H

#include <time.h>
#include <stdbool.h>

typedef struct {
    int min_calls;
    int max_calls;
    bool enable_seasonal;
    bool enable_weekly;
    double smoothing_factor;
    
    // Historical data for learning
    double *hourly_averages;
    double *daily_averages;
    int history_days;
} traffic_pattern_t;

// Core functions
traffic_pattern_t* traffic_pattern_create(void);
void traffic_pattern_destroy(traffic_pattern_t *pattern);
double get_organic_traffic_level(struct tm *time_info, traffic_pattern_t *pattern);
int calculate_target_calls(traffic_pattern_t *pattern);
int generate_organic_duration(int min_seconds, int max_seconds);
double gaussian_random(double mean, double stddev);

#endif
