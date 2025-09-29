-- Call Generator Database Schema for PostgreSQL 15
-- Fixed syntax for PostgreSQL compatibility

-- Providers table (maintaining compatibility with existing router)
CREATE TABLE IF NOT EXISTS providers (
    id SERIAL PRIMARY KEY,
    uuid VARCHAR(64) UNIQUE,
    name VARCHAR(256) NOT NULL,
    host VARCHAR(256) NOT NULL,
    port INTEGER DEFAULT 5060,
    role VARCHAR(32) DEFAULT 'endpoint',
    auth_type VARCHAR(32) DEFAULT 'ip',
    auth_data VARCHAR(512),
    transport VARCHAR(16) DEFAULT 'udp',
    codecs VARCHAR(256) DEFAULT 'PCMU,PCMA,G729',
    capacity INTEGER DEFAULT 100,
    current_calls INTEGER DEFAULT 0,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Call source data (ANI/DNIS pairs)
CREATE TABLE IF NOT EXISTS call_source_data (
    id SERIAL PRIMARY KEY,
    ani VARCHAR(64) NOT NULL,
    dnis VARCHAR(64) NOT NULL,
    country VARCHAR(32),
    carrier VARCHAR(128),
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

CREATE INDEX IF NOT EXISTS idx_source_ani ON call_source_data(ani);
CREATE INDEX IF NOT EXISTS idx_source_dnis ON call_source_data(dnis);

-- Statistical parameters configuration
CREATE TABLE IF NOT EXISTS call_parameters (
    id SERIAL PRIMARY KEY,
    profile_name VARCHAR(128) UNIQUE NOT NULL,
    acd_min INTEGER DEFAULT 180,
    acd_max INTEGER DEFAULT 480,
    asr_percentage DECIMAL(5,2) DEFAULT 50.00,
    min_simultaneous_calls INTEGER DEFAULT 0,
    max_simultaneous_calls INTEGER DEFAULT 500,
    increase_rate INTEGER DEFAULT 10,
    decrease_rate INTEGER DEFAULT 5,
    autopilot_enabled BOOLEAN DEFAULT false,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Schedule configuration
CREATE TABLE IF NOT EXISTS call_schedules (
    id SERIAL PRIMARY KEY,
    profile_id INTEGER REFERENCES call_parameters(id),
    day_type VARCHAR(32) CHECK (day_type IN ('weekday', 'weekend', 'monday', 'tuesday', 'wednesday', 'thursday', 'friday', 'saturday', 'sunday')),
    start_time TIME NOT NULL,
    end_time TIME NOT NULL,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Generated calls tracking
CREATE TABLE IF NOT EXISTS generated_calls (
    id SERIAL PRIMARY KEY,
    call_uuid VARCHAR(64) UNIQUE,
    ani VARCHAR(64) NOT NULL,
    dnis VARCHAR(64) NOT NULL,
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    status VARCHAR(32) CHECK (status IN ('initiated', 'ringing', 'answered', 'rejected', 'failed', 'completed')),
    duration_seconds INTEGER DEFAULT 0,
    initiated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    answered_at TIMESTAMP NULL,
    ended_at TIMESTAMP NULL,
    asr_decision BOOLEAN DEFAULT false
);

CREATE INDEX IF NOT EXISTS idx_call_status ON generated_calls(status);
CREATE INDEX IF NOT EXISTS idx_call_initiated ON generated_calls(initiated_at);

-- Call validation records (Module 2 requirement)
CREATE TABLE IF NOT EXISTS call_validations (
    id SERIAL PRIMARY KEY,
    call_uuid VARCHAR(64),
    validation_type VARCHAR(32) CHECK (validation_type IN ('originated', 'ringing', 'answered', 'hungup')),
    server_a_status VARCHAR(32),
    server_b_status VARCHAR(32),
    status_match BOOLEAN,
    validated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Real-time statistics
CREATE TABLE IF NOT EXISTS call_statistics (
    id SERIAL PRIMARY KEY,
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    active_calls INTEGER DEFAULT 0,
    total_calls_hour INTEGER DEFAULT 0,
    answered_calls_hour INTEGER DEFAULT 0,
    rejected_calls_hour INTEGER DEFAULT 0,
    avg_duration_seconds DECIMAL(10,2),
    asr_actual DECIMAL(5,2)
);

CREATE INDEX IF NOT EXISTS idx_stats_timestamp ON call_statistics(timestamp);

-- CDR for reporting
CREATE TABLE IF NOT EXISTS cdrs (
    id SERIAL PRIMARY KEY,
    call_uuid VARCHAR(64),
    ani VARCHAR(64),
    dnis VARCHAR(64),
    start_time TIMESTAMP,
    answer_time TIMESTAMP,
    end_time TIMESTAMP,
    duration INTEGER,
    billsec INTEGER,
    disposition VARCHAR(32),
    provider_a VARCHAR(128),
    provider_b VARCHAR(128)
);

CREATE INDEX IF NOT EXISTS idx_cdr_start ON cdrs(start_time);
CREATE INDEX IF NOT EXISTS idx_cdr_ani ON cdrs(ani);
CREATE INDEX IF NOT EXISTS idx_cdr_dnis ON cdrs(dnis);

-- Create update trigger for updated_at
CREATE OR REPLACE FUNCTION update_updated_at_column()
RETURNS TRIGGER AS $$
BEGIN
    NEW.updated_at = CURRENT_TIMESTAMP;
    RETURN NEW;
END;
$$ language 'plpgsql';

CREATE TRIGGER update_call_parameters_updated_at BEFORE UPDATE
    ON call_parameters FOR EACH ROW EXECUTE FUNCTION update_updated_at_column();
