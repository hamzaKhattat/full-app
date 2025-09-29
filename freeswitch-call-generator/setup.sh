#!/bin/bash

echo "Setting up FreeSWITCH Call Generator..."

# Install dependencies
apt-get update
apt-get install -y postgresql-client-15 libpq-dev build-essential uuid-dev

# Create PostgreSQL user and database
sudo -u postgres psql << SQL
CREATE USER callgen WITH PASSWORD 'callgen123';
CREATE DATABASE call_generator_db OWNER callgen;
GRANT ALL PRIVILEGES ON DATABASE call_generator_db TO callgen;
SQL

# Initialize database schema
psql -h localhost -U callgen -d call_generator_db < scripts/schema.sql

# Build the project
make clean
make
make install

# Create necessary directories
mkdir -p /var/log/callgen
mkdir -p /opt/freeswitch-call-generator/data/reports

# Set up FreeSWITCH dialplan for call generator
cat > /etc/freeswitch/dialplan/public/call_generator.xml << 'XML'
<include>
  <context name="public">
    <extension name="call_generator">
      <condition field="destination_number" expression="^(\d+)$">
        <action application="set" data="call_source=generator"/>
        <action application="lua" data="call_generator.lua validate ${sip_gateway}"/>
        <action application="bridge" data="sofia/gateway/${sip_gateway}/$1"/>
      </condition>
    </extension>
  </context>
</include>
XML

# Reload FreeSWITCH
fs_cli -x "reloadxml"
fs_cli -x "reload mod_lua"

echo "Setup complete!"
echo ""
echo "Usage examples:"
echo "  # Add providers"
echo "  callgen provider add --provider-a server_a --host 10.0.0.1 --port 5060 --codecs PCMU,PCMA,G729"
echo "  callgen provider add --provider-a server_b --host 10.0.0.2 --port 5060"
echo ""
echo "  # Load number pairs from CSV"
echo "  callgen load-csv --csv-file numbers.csv --country US --carrier Verizon"
echo ""
echo "  # Configure parameters"
echo "  callgen parameters --profile production --acd-min 180 --acd-max 480 --asr 55.5"
echo ""
echo "  # Set schedule"
echo "  callgen schedule --profile production --schedule-day weekday --schedule-start 08:00 --schedule-end 20:00"
echo "  callgen schedule --profile production --schedule-day weekend --schedule-start 10:00 --schedule-end 18:00"
echo ""
echo "  # Start generation"
echo "  callgen start --profile production --provider-a server_a --provider-b server_b --autopilot on"
echo ""
echo "  # Generate report"
echo "  callgen report --start-date 2024-01-01 --end-date 2024-01-31"
