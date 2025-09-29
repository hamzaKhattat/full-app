#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "patterns/organic_traffic.h"

#define PI 3.14159265358979323846

// Multi-peak Gaussian mixture model for realistic daily traffic
typedef struct {
    double mean;     // Peak hour (0-24)
    double stddev;   // Spread of peak
    double amplitude; // Peak height
} traffic_peak_t;

// Define realistic traffic peaks for different day types
static traffic_peak_t weekday_peaks[] = {
    {9.0, 1.5, 0.7},   // Morning peak
    {13.0, 1.0, 0.5},  // Lunch peak
    {17.5, 2.0, 1.0},  // Evening peak
    {21.0, 1.5, 0.4}   // Night peak
};

static traffic_peak_t weekend_peaks[] = {
    {11.0, 2.0, 0.6},  // Late morning
    {15.0, 2.5, 0.8},  // Afternoon
    {20.0, 2.0, 0.7}   // Evening
};

// Box-Muller transform for Gaussian random numbers
double gaussian_random(double mean, double stddev) {
    static int has_spare = 0;
    static double spare;
    
    if (has_spare) {
        has_spare = 0;
        return spare * stddev + mean;
    }
    
    has_spare = 1;
    double u = ((double)rand() / RAND_MAX) * 2.0 - 1.0;
    double v = ((double)rand() / RAND_MAX) * 2.0 - 1.0;
    double mag = u * u + v * v;
    
    while (mag >= 1.0 || mag == 0.0) {
        u = ((double)rand() / RAND_MAX) * 2.0 - 1.0;
        v = ((double)rand() / RAND_MAX) * 2.0 - 1.0;
        mag = u * u + v * v;
    }
    
    double z0 = u * sqrt(-2.0 * log(mag) / mag);
    spare = v * sqrt(-2.0 * log(mag) / mag);
    
    return z0 * stddev + mean;
}

// Calculate Gaussian probability density
double gaussian_pdf(double x, double mean, double stddev) {
    double exponent = -0.5 * pow((x - mean) / stddev, 2);
    return exp(exponent) / (stddev * sqrt(2 * PI));
}

// Get organic traffic level for given time
double get_organic_traffic_level(struct tm *time_info, traffic_pattern_t *pattern) {
    double hour = time_info->tm_hour + time_info->tm_min / 60.0;
    double base_level = 0.0;
    
    // Determine peaks based on day type
    traffic_peak_t *peaks;
    int num_peaks;
    
    if (time_info->tm_wday == 0 || time_info->tm_wday == 6) {
        peaks = weekend_peaks;
        num_peaks = sizeof(weekend_peaks) / sizeof(traffic_peak_t);
    } else {
        peaks = weekday_peaks;
        num_peaks = sizeof(weekday_peaks) / sizeof(traffic_peak_t);
    }
    
    // Calculate base traffic from Gaussian mixture
    for (int i = 0; i < num_peaks; i++) {
        base_level += peaks[i].amplitude * 
                     gaussian_pdf(hour, peaks[i].mean, peaks[i].stddev);
    }
    
    // Add micro-variations
    double micro_variation = gaussian_random(0, 0.05);
    base_level *= (1.0 + micro_variation);
    
    // Add seasonal factors
    double seasonal_factor = 1.0;
    if (pattern->enable_seasonal) {
        int day_of_year = time_info->tm_yday;
        // Summer peak, winter trough
        seasonal_factor = 1.0 + 0.2 * sin(2 * PI * day_of_year / 365.0 - PI/2);
    }
    
    // Add weekly pattern
    double weekly_factor = 1.0;
    if (pattern->enable_weekly) {
        // Monday low, Wednesday-Thursday high
        double day_weights[] = {0.6, 0.8, 0.9, 1.0, 1.0, 0.9, 0.7}; // Sun-Sat
        weekly_factor = day_weights[time_info->tm_wday];
    }
    
    // Combine all factors
    double final_level = base_level * seasonal_factor * weekly_factor;
    
    // Add random bursts (5% chance)
    if ((rand() % 100) < 5) {
        final_level *= 1.0 + gaussian_random(0.3, 0.1);
    }
    
    // Ensure bounds
    if (final_level < 0.0) final_level = 0.0;
    if (final_level > 1.0) final_level = 1.0;
    
    return final_level;
}

// Calculate target number of calls based on pattern
int calculate_target_calls(traffic_pattern_t *pattern) {
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    
    double traffic_level = get_organic_traffic_level(tm, pattern);
    
    // Apply to call range
    int target = pattern->min_calls + 
                (int)((pattern->max_calls - pattern->min_calls) * traffic_level);
    
    // Add jitter
    int jitter = (int)gaussian_random(0, pattern->max_calls * 0.02);
    target += jitter;
    
    // Ensure bounds
    if (target < pattern->min_calls) target = pattern->min_calls;
    if (target > pattern->max_calls) target = pattern->max_calls;
    
    return target;
}

// Generate organic call duration
int generate_organic_duration(int min_seconds, int max_seconds) {
    // Use log-normal distribution for more realistic durations
    double log_min = log(min_seconds);
    double log_max = log(max_seconds);
    double log_mean = (log_min + log_max) / 2.0;
    double log_stddev = (log_max - log_min) / 4.0;
    
    double log_duration = gaussian_random(log_mean, log_stddev);
    int duration = (int)exp(log_duration);
    
    // Add small variations
    duration += (rand() % 10) - 5;
    
    if (duration < min_seconds) duration = min_seconds;
    if (duration > max_seconds) duration = max_seconds;
    
    return duration;
}

// Initialize traffic pattern
traffic_pattern_t* traffic_pattern_create(void) {
    traffic_pattern_t *pattern = calloc(1, sizeof(traffic_pattern_t));
    if (!pattern) return NULL;
    
    pattern->min_calls = 0;
    pattern->max_calls = 500;
    pattern->enable_seasonal = true;
    pattern->enable_weekly = true;
    pattern->smoothing_factor = 0.1;
    
    return pattern;
}

void traffic_pattern_destroy(traffic_pattern_t *pattern) {
    free(pattern);
}
