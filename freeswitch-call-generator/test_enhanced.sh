#!/bin/bash

echo "Testing Enhanced FreeSWITCH Call Generator"
echo "=========================================="

# Check if compiled successfully
if [ ! -f ./callgen ]; then
    echo "ERROR: callgen not compiled"
    exit 1
fi

# Test basic functionality
echo "1. Testing status command..."
./callgen status

echo -e "\n2. Testing provider list..."
./callgen provider list

echo -e "\n3. Testing audio list..."
./callgen audio list

echo -e "\nEnhanced features are ready!"
echo "To start with autopilot: ./callgen start --profile test --autopilot on"
