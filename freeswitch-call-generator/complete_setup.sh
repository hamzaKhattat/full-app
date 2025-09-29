#!/bin/bash
# fixed_setup.sh - Setup without postgres password requirement

set -e

echo "=== FreeSWITCH Call Generator - Fixed Setup ==="
echo "================================================"

# Check if running as root
if [ "$EUID" -ne 0 ]; then 
   echo "Please run as root"
   exit 1
fi

# 1. Setup database using sudo without password
echo "Setting up database..."

# Method 1: Try using sudo -u postgres (no password needed)
sudo -u postgres psql << EOF 2>/dev/null || true
DROP DATABASE IF EXISTS call_generator_db;
DROP DATABASE IF EXISTS callgen_db;
CREATE DATABASE callgen_db;
\c callgen_db
EOF

# Create user and grant permissions
sudo -u postgres psql << EOF 2>/dev/null || true
CREATE USER callgen WITH PASSWORD 'callgen123';
ALTER USER callgen CREATEDB;
GRANT ALL PRIVILEGES ON DATABASE callgen_db TO callgen;
ALTER DATABASE callgen_db OWNER TO callgen;
EOF

# Alternative: If above fails, try with peer authentication
if [ $? -ne 0 ]; then
    echo "Trying alternative database setup..."
    
    # Update pg_hba.conf to allow local connections
    PG_VERSION=$(sudo -u postgres psql -t -c "SELECT version();" | grep -oP '\d+\.\d+' | head -1 | cut -d. -f1)
    PG_HBA="/etc/postgresql/$PG_VERSION/main/pg_hba.conf"
    
    if [ -f "$PG_HBA" ]; then
        # Backup original
        cp $PG_HBA ${PG_HBA}.backup
        
        # Add local connection for callgen user
        echo "local   callgen_db      callgen                                 md5" >> $PG_HBA
        echo "host    callgen_db      callgen         127.0.0.1/32            md5" >> $PG_HBA
        
        # Reload PostgreSQL
        systemctl reload postgresql
    fi
fi

# 2. Create database schema directly as callgen user
echo "Creating database schema..."

export PGPASSWORD='callgen123'

# Create database if not exists
createdb -U callgen -h localhost callgen_db 2>/dev/null || true

# Create schema
psql -U callgen -h localhost -d callgen_db << 'SQL'
-- Drop old tables if they exist
DROP TABLE IF EXISTS call_routes CASCADE;
DROP TABLE IF EXISTS call_schedules CASCADE;
DROP TABLE IF EXISTS call_statistics CASCADE;
DROP TABLE IF EXISTS generated_calls CASCADE;
DROP TABLE IF EXISTS call_source_data CASCADE;
DROP TABLE IF EXISTS call_parameters CASCADE;
DROP TABLE IF EXISTS providers CASCADE;

-- Providers table with UUID
CREATE TABLE providers (
    id SERIAL PRIMARY KEY,
    uuid VARCHAR(128) UNIQUE,
    name VARCHAR(100) UNIQUE NOT NULL,
    host VARCHAR(255) NOT NULL,
    port INTEGER DEFAULT 5060,
    auth_type VARCHAR(20) DEFAULT 'ip',
    auth_username VARCHAR(100),
    auth_password VARCHAR(255),
    codecs VARCHAR(255) DEFAULT 'PCMU,PCMA',
    current_calls INTEGER DEFAULT 0,
    capacity INTEGER DEFAULT 1000,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Call parameters with audio support
CREATE TABLE call_parameters (
    id SERIAL PRIMARY KEY,
    profile_name VARCHAR(100) UNIQUE NOT NULL,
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
    audio_file VARCHAR(255),
    audio_loop BOOLEAN DEFAULT true,
    active BOOLEAN DEFAULT false,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    updated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Source data table
CREATE TABLE call_source_data (
    id SERIAL PRIMARY KEY,
    ani VARCHAR(32) NOT NULL,
    dnis VARCHAR(32) NOT NULL,
    country VARCHAR(10) DEFAULT 'US',
    carrier VARCHAR(100),
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    UNIQUE(ani, dnis)
);

-- Generated calls with audio tracking
CREATE TABLE generated_calls (
    id SERIAL PRIMARY KEY,
    call_uuid VARCHAR(128) UNIQUE NOT NULL,
    ani VARCHAR(32) NOT NULL,
    dnis VARCHAR(32) NOT NULL,
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    route_id INTEGER,
    status VARCHAR(50) DEFAULT 'initiated',
    asr_decision BOOLEAN,
    duration_seconds INTEGER DEFAULT 0,
    audio_file VARCHAR(255),
    initiated_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    answered_at TIMESTAMP,
    ended_at TIMESTAMP,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Statistics table
CREATE TABLE call_statistics (
    id SERIAL PRIMARY KEY,
    active_calls INTEGER DEFAULT 0,
    total_calls_hour INTEGER DEFAULT 0,
    answered_calls_hour INTEGER DEFAULT 0,
    rejected_calls_hour INTEGER DEFAULT 0,
    avg_duration_seconds DECIMAL(10,2),
    asr_actual DECIMAL(5,2),
    timestamp TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Schedules table
CREATE TABLE call_schedules (
    id SERIAL PRIMARY KEY,
    profile_id INTEGER REFERENCES call_parameters(id),
    day_type VARCHAR(20),
    start_time TIME,
    end_time TIME,
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Routes table
CREATE TABLE call_routes (
    id SERIAL PRIMARY KEY,
    profile_id INTEGER REFERENCES call_parameters(id),
    source_data_id INTEGER REFERENCES call_source_data(id),
    provider_a_id INTEGER REFERENCES providers(id),
    provider_b_id INTEGER REFERENCES providers(id),
    priority INTEGER DEFAULT 10,
    weight INTEGER DEFAULT 100,
    codec_preference VARCHAR(255),
    active BOOLEAN DEFAULT true,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP
);

-- Create indexes
CREATE INDEX idx_providers_active ON providers(active);
CREATE INDEX idx_calls_status ON generated_calls(status);
CREATE INDEX idx_calls_uuid ON generated_calls(call_uuid);
CREATE INDEX idx_source_active ON call_source_data(active);

-- Show tables
\dt
SQL

unset PGPASSWORD

echo "Database setup complete."

# 3. Create directories
echo "Creating directories..."
mkdir -p /opt/freeswitch-call-generator/{bin,data,logs,scripts}
mkdir -p /opt/freeswitch-call-generator/data/{csv,reports,audio}
mkdir -p /var/log/callgen
mkdir -p /etc/callgen
mkdir -p /etc/freeswitch/sip_profiles/external
mkdir -p /etc/freeswitch/scripts
mkdir -p /usr/share/freeswitch/sounds/callgen

# 4. Fix database references in code
echo "Fixing database references..."
find /opt/freeswitch-call-generator/src -name "*.c" -exec sed -i 's/call_generator_db/callgen_db/g' {} \;

# 5. Create configuration file
cat > /etc/callgen/config.ini << 'EOF'
[database]
host = localhost
port = 5432
dbname = callgen_db
user = callgen
password = callgen123

[freeswitch]
host = localhost
port = 8021
password = ClueCon
sofia_profile = external

[logging]
directory = /var/log/callgen
level = INFO
max_size_mb = 100
rotate_on_size = true

[generator]
default_profile = default
pid_file = /var/run/callgen.pid

[audio]
directory = /usr/share/freeswitch/sounds/callgen
default_file = tone_stream://%(1000,0,440)
loop_enabled = true
EOF

# 6. Create test data
echo "Creating test data..."
cat > /opt/freeswitch-call-generator/data/csv/test_numbers.csv << 'EOF'
ANI,DNIS
19543004835,1001
19543004836,1002
19543004837,1003
19543004838,1004
19543004839,1005
12125551001,2001
12125551002,3001
12125551003,4001
EOF

# 7. Build the project
echo "Building project..."
cd /opt/freeswitch-call-generator

# Update Makefile to use callgen_db
sed -i 's/call_generator_db/callgen_db/g' Makefile

# Build
make clean 2>/dev/null || true
make all 2>/dev/null || true

# If make fails, compile manually
if [ ! -f "callgen" ]; then
    echo "Compiling manually..."
    gcc -o callgen \
        src/cli/cli.c \
        src/db/database_pg.c \
        src/utils/logger.c \
        -I./include \
        -I/usr/include/postgresql \
        -lpq -lpthread -lm
    
    gcc -o callgen-daemon \
        src/generator/callgen_daemon.c \
        src/db/database_pg.c \
        src/utils/logger.c \
        -I./include \
        -I/usr/include/postgresql \
        -lpq -lpthread -lm
fi

# Copy binaries
cp callgen /opt/freeswitch-call-generator/bin/ 2>/dev/null || true
cp callgen-daemon /opt/freeswitch-call-generator/bin/ 2>/dev/null || true

# 8. Create quick test script
cat > /usr/local/bin/test-callgen << 'SCRIPT'
#!/bin/bash
echo "=== Call Generator Test ==="

# Test database connection
export PGPASSWORD='callgen123'
if psql -U callgen -h localhost -d callgen_db -c "SELECT 1;" > /dev/null 2>&1; then
    echo "✓ Database connection OK"
else
    echo "✗ Database connection FAILED"
    exit 1
fi

# Test CLI
if /opt/freeswitch-call-generator/bin/callgen status > /dev/null 2>&1; then
    echo "✓ CLI working"
else
    echo "✗ CLI not working"
fi

# Add test provider
echo "Adding test provider..."
/opt/freeswitch-call-generator/bin/callgen provider add \
    --provider-a "Test-Asterisk" \
    --host "10.0.0.3" \
    --port 5060 \
    --codecs "PCMU,PCMA"

# List providers
echo ""
echo "Providers:"
/opt/freeswitch-call-generator/bin/callgen provider list

echo ""
echo "Test complete!"
SCRIPT
chmod +x /usr/local/bin/test-callgen

# 9. Create symlinks
ln -sf /opt/freeswitch-call-generator/bin/callgen /usr/local/bin/callgen 2>/dev/null || true
ln -sf /opt/freeswitch-call-generator/scripts/monitor_logs.sh /usr/local/bin/callgen-monitor 2>/dev/null || true

# 10. Set permissions
chmod -R 755 /opt/freeswitch-call-generator
chmod 755 /var/log/callgen

echo ""
echo "=================================================="
echo "Setup Complete!"
echo "=================================================="
echo ""
echo "Database: callgen_db"
echo "User: callgen / callgen123"
echo ""
echo "Test the setup:"
echo "  test-callgen"
echo ""
echo "Manual database test:"
echo "  psql -U callgen -h localhost -d callgen_db -c '\dt'"
echo "  (password: callgen123)"
echo ""
echo "Add provider:"
echo "  callgen provider add --provider-a Asterisk-B --host 10.0.0.3 --port 5060"
echo ""
echo "Load numbers:"
echo "  callgen load-csv --csv-file /opt/freeswitch-call-generator/data/csv/test_numbers.csv"
echo ""
echo "Start generation:"
echo "  callgen start --profile test --provider-b Asterisk-B"
echo ""
echo "=================================================="
