-- Enhanced schema with proper relationships

-- Providers table
CREATE TABLE IF NOT EXISTS providers (
    id SERIAL PRIMARY KEY,
    uuid VARCHAR(128) UNIQUE NOT NULL,
    name VARCHAR(128) UNIQUE NOT NULL,
    host VARCHAR(256) NOT NULL,
    port INTEGER DEFAULT 5060,
    auth_type VARCHAR(32) DEFAULT 'ip',
    auth_data TEXT,
    codecs VARCHAR(256) DEFAULT 'PCMU,PCMA,G729',
    transport VARCHAR(32) DEFAULT 'udp',
    capacity INTEGER DEFAULT 1000,
    current_calls INTEGER DEFAULT 0,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Call parameters with provider relationships
CREATE TABLE IF NOT EXISTS call_parameters (
    id SERIAL PRIMARY KEY,
    profile_name VARCHAR(128) UNIQUE NOT NULL,
    acd_min INTEGER DEFAULT 180,
    acd_max INTEGER DEFAULT 480,
    asr_percentage DECIMAL(5,2) DEFAULT 50.0,
    min_simultaneous_calls INTEGER DEFAULT 0,
    max_simultaneous_calls INTEGER DEFAULT 500,
    increase_rate INTEGER DEFAULT 10,
    decrease_rate INTEGER DEFAULT 5,
    autopilot_enabled BOOLEAN DEFAULT false,
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Enhanced call source data with provider linkage
CREATE TABLE IF NOT EXISTS call_source_data (
    id SERIAL PRIMARY KEY,
    ani VARCHAR(64) NOT NULL,
    dnis VARCHAR(64) NOT NULL,
    country VARCHAR(32) DEFAULT 'US',
    carrier VARCHAR(128),
    provider_id INTEGER REFERENCES providers(id),
    route_profile VARCHAR(128),
    weight INTEGER DEFAULT 100,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Call routes linking profiles, sources, and providers
CREATE TABLE IF NOT EXISTS call_routes (
    id SERIAL PRIMARY KEY,
    profile_id INTEGER REFERENCES call_parameters(id),
    source_data_id INTEGER REFERENCES call_source_data(id),
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    priority INTEGER DEFAULT 1,
    weight INTEGER DEFAULT 100,
    codec_preference VARCHAR(256),
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Generated calls with full tracking
CREATE TABLE IF NOT EXISTS generated_calls (
    id SERIAL PRIMARY KEY,
    call_uuid VARCHAR(128) UNIQUE NOT NULL,
    ani VARCHAR(64) NOT NULL,
    dnis VARCHAR(64) NOT NULL,
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    route_id INTEGER REFERENCES call_routes(id),
    status VARCHAR(32) DEFAULT 'initiated',
    asr_decision BOOLEAN DEFAULT false,
    duration_seconds INTEGER DEFAULT 0,
    codec_used VARCHAR(32),
    initiated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    answered_at TIMESTAMP,
    ended_at TIMESTAMP
);

-- Indexes for performance
CREATE INDEX idx_routes_profile ON call_routes(profile_id, active);
CREATE INDEX idx_source_provider ON call_source_data(provider_id, active);
CREATE INDEX idx_calls_uuid ON generated_calls(call_uuid);
CREATE INDEX idx_calls_status ON generated_calls(status, initiated_at);
