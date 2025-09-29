-- Complete schema with all enhancements

-- Add validation columns to generated_calls
ALTER TABLE generated_calls ADD COLUMN IF NOT EXISTS validation_status VARCHAR(50);
ALTER TABLE generated_calls ADD COLUMN IF NOT EXISTS validation_error TEXT;
ALTER TABLE generated_calls ADD COLUMN IF NOT EXISTS remote_state VARCHAR(50);
ALTER TABLE generated_calls ADD COLUMN IF NOT EXISTS local_state VARCHAR(50);

-- Autopilot log table
CREATE TABLE IF NOT EXISTS autopilot_log (
    id SERIAL PRIMARY KEY,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    performance_score DECIMAL(5,2),
    current_asr DECIMAL(5,2),
    target_asr DECIMAL(5,2),
    current_calls INTEGER,
    target_calls INTEGER,
    adjustments TEXT,
    profile_id INTEGER REFERENCES call_parameters(id)
);

-- Traffic pattern history
CREATE TABLE IF NOT EXISTS traffic_patterns (
    id SERIAL PRIMARY KEY,
    hour INTEGER NOT NULL,
    day_of_week INTEGER NOT NULL,
    avg_calls DECIMAL(10,2),
    avg_asr DECIMAL(5,2),
    avg_duration INTEGER,
    sample_count INTEGER DEFAULT 1,
    last_updated TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Validation metrics
CREATE TABLE IF NOT EXISTS validation_metrics (
    id SERIAL PRIMARY KEY,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    total_validated INTEGER,
    validation_failures INTEGER,
    state_mismatches INTEGER,
    timeout_failures INTEGER,
    success_rate DECIMAL(5,2)
);

-- Performance baselines for autopilot learning
CREATE TABLE IF NOT EXISTS performance_baselines (
    id SERIAL PRIMARY KEY,
    profile_id INTEGER REFERENCES call_parameters(id),
    time_segment VARCHAR(50), -- 'morning', 'afternoon', 'evening', 'night'
    day_type VARCHAR(20), -- 'weekday', 'weekend'
    optimal_asr DECIMAL(5,2),
    optimal_acd_min INTEGER,
    optimal_acd_max INTEGER,
    optimal_call_rate INTEGER,
    confidence_score DECIMAL(5,2),
    last_updated TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Indexes for performance
CREATE INDEX IF NOT EXISTS idx_autopilot_timestamp ON autopilot_log(timestamp);
CREATE INDEX IF NOT EXISTS idx_traffic_patterns_hour_day ON traffic_patterns(hour, day_of_week);
CREATE INDEX IF NOT EXISTS idx_validation_metrics_timestamp ON validation_metrics(timestamp);
CREATE INDEX IF NOT EXISTS idx_calls_validation_status ON generated_calls(validation_status);

-- Add audio file column if not exists
ALTER TABLE generated_calls ADD COLUMN IF NOT EXISTS audio_file VARCHAR(255);
ALTER TABLE call_parameters ADD COLUMN IF NOT EXISTS audio_file VARCHAR(255);
ALTER TABLE call_parameters ADD COLUMN IF NOT EXISTS audio_loop BOOLEAN DEFAULT TRUE;
