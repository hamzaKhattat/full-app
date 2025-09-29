#!/bin/bash

echo "Integrating all enhancements..."

# Compile everything
cd /opt/freeswitch-call-generator
make clean
make all

# Update database
psql -U callgen -d callgen_db -f scripts/schema_complete.sql

# Restart service if running
if systemctl is-active --quiet callgen; then
    systemctl restart callgen
    echo "Service restarted with enhancements"
fi

echo "Integration complete!"
echo ""
echo "Test the enhancements:"
echo "  callgen start --profile enhanced --autopilot on"
echo "  callgen status"
echo ""
echo "View autopilot performance:"
echo "  psql -U callgen -d callgen_db -c 'SELECT * FROM autopilot_log ORDER BY timestamp DESC LIMIT 10;'"
