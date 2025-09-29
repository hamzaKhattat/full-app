#!/bin/bash

echo "Completing FreeSWITCH Call Generator Setup..."

# Apply database schema
psql -U callgen -d call_generator_db < /opt/freeswitch-call-generator/scripts/schema_enhanced.sql

# Compile the project
cd /opt/freeswitch-call-generator
make clean
make all
make install

# Install systemd service
cp configs/callgen.service /etc/systemd/system/
systemctl daemon-reload

# Create FreeSWITCH dialplan
cat > /etc/freeswitch/dialplan/public/01_callgen.xml << 'FSXML'
<include>
  <context name="public">
    <extension name="callgen_handler">
      <condition field="destination_number" expression="^(\d+)$">
        <action application="lua" data="handle_call.lua"/>
      </condition>
    </extension>
  </context>
</include>
FSXML

# Reload FreeSWITCH
fs_cli -x "reloadxml"
fs_cli -x "reload mod_lua"

echo "Setup complete! Usage examples:"
echo ""
echo "1. Add provider:"
echo "   callgen provider add --provider-a provider1 --host 192.168.1.100 --port 5060 --codecs PCMU,PCMA"
echo ""
echo "2. Create profile:"
echo "   callgen start --profile test --acd-min 180 --acd-max 300 --asr 65 --max-calls 100"
echo ""
echo "3. Load CSV with providers:"
echo "   callgen load-csv --csv-file /opt/freeswitch-call-generator/data/csv/example.csv \\"
echo "                    --profile test --provider-a provider1 --provider-b provider2"
echo ""
echo "4. Check status:"
echo "   callgen status"
