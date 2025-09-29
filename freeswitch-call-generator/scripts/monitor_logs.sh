#!/bin/bash
# /opt/freeswitch-call-generator/scripts/monitor_logs.sh
# Comprehensive Call Generator Log Monitor and Analysis Tool

# Color codes for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
MAGENTA='\033[0;35m'
CYAN='\033[0;36m'
WHITE='\033[1;37m'
NC='\033[0m' # No Color

# Configuration
LOG_DIR="/var/log/callgen"
FS_LOG="/var/log/freeswitch/freeswitch.log"
PCAP_DIR="/var/log/callgen"
REFRESH_INTERVAL=2

# Function to display header
display_header() {
    clear
    echo -e "${CYAN}╔════════════════════════════════════════════════════════════════════╗${NC}"
    echo -e "${CYAN}║${WHITE}     FreeSWITCH Call Generator - Real-time Log Monitor v1.0        ${CYAN}║${NC}"
    echo -e "${CYAN}╚════════════════════════════════════════════════════════════════════╝${NC}"
    echo ""
}

# Function to display call statistics
display_stats() {
    echo -e "${YELLOW}📊 Call Statistics:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    # Query database for stats
    psql -U callgen -d call_generator_db -t -c "
        SELECT 
            'Active Calls: ' || COUNT(*) FILTER (WHERE status IN ('initiated', 'ringing', 'answered'))
        FROM generated_calls
        WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour'
    " 2>/dev/null | sed 's/^[ \t]*//'
    
    psql -U callgen -d call_generator_db -t -c "
        SELECT 
            'Hourly Total: ' || COUNT(*) || 
            ' | Answered: ' || COUNT(*) FILTER (WHERE status = 'completed') ||
            ' | Rejected: ' || COUNT(*) FILTER (WHERE status = 'rejected')
        FROM generated_calls
        WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour'
    " 2>/dev/null | sed 's/^[ \t]*//'
    
    psql -U callgen -d call_generator_db -t -c "
        SELECT 
            'ASR: ' || ROUND(100.0 * COUNT(*) FILTER (WHERE status = 'completed') / 
            NULLIF(COUNT(*), 0), 1) || '%' ||
            ' | Avg Duration: ' || ROUND(AVG(duration_seconds) FILTER (WHERE duration_seconds > 0), 1) || 's'
        FROM generated_calls
        WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '1 hour'
    " 2>/dev/null | sed 's/^[ \t]*//'
    
    echo ""
}

# Function to display recent calls
display_recent_calls() {
    echo -e "${GREEN}📞 Recent Calls:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    if [ -f "$LOG_DIR/calls.log" ]; then
        tail -n 5 "$LOG_DIR/calls.log" | while IFS= read -r line; do
            if echo "$line" | grep -q "ANSWERED"; then
                echo -e "${GREEN}✓${NC} $line"
            elif echo "$line" | grep -q "REJECTED"; then
                echo -e "${RED}✗${NC} $line"
            elif echo "$line" | grep -q "INITIATED"; then
                echo -e "${BLUE}→${NC} $line"
            else
                echo "  $line"
            fi
        done
    else
        echo "No call logs available"
    fi
    echo ""
}

# Function to display SIP messages
display_sip_messages() {
    echo -e "${MAGENTA}🔄 Recent SIP Messages:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    if [ -f "$LOG_DIR/sip.log" ]; then
        # Extract last 3 SIP messages
        tail -n 20 "$LOG_DIR/sip.log" | grep -E "=== (INCOMING|OUTGOING)" | tail -n 3 | while IFS= read -r line; do
            if echo "$line" | grep -q "OUTGOING"; then
                echo -e "${BLUE}↑${NC} $line"
            else
                echo -e "${GREEN}↓${NC} $line"
            fi
        done
    else
        echo "No SIP logs available"
    fi
    echo ""
}

# Function to monitor tcpdump
display_tcpdump_status() {
    echo -e "${CYAN}🔍 Packet Capture Status:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    if pgrep tcpdump > /dev/null; then
        TCPDUMP_PID=$(pgrep -n tcpdump)
        PCAP_FILE=$(ls -t $PCAP_DIR/*.pcap 2>/dev/null | head -n1)
        
        if [ -n "$PCAP_FILE" ]; then
            PCAP_SIZE=$(du -h "$PCAP_FILE" | cut -f1)
            echo -e "${GREEN}● Active${NC} - PID: $TCPDUMP_PID | File: $(basename $PCAP_FILE) | Size: $PCAP_SIZE"
            
            # Show packet count
            PACKET_COUNT=$(tcpdump -r "$PCAP_FILE" 2>/dev/null | wc -l)
            echo "  Packets captured: $PACKET_COUNT"
        fi
    else
        echo -e "${RED}● Inactive${NC} - No packet capture running"
    fi
    echo ""
}

# Function to display FreeSWITCH errors
display_fs_errors() {
    echo -e "${RED}⚠️  FreeSWITCH Errors (Last 5):${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    if [ -f "$FS_LOG" ]; then
        grep -E "(ERR|CRIT)" "$FS_LOG" | tail -n 5 | while IFS= read -r line; do
            # Truncate long lines
            if [ ${#line} -gt 100 ]; then
                echo "${line:0:97}..."
            else
                echo "$line"
            fi
        done
    else
        echo "FreeSWITCH log not found"
    fi
    echo ""
}

# Function to show active providers
display_providers() {
    echo -e "${YELLOW}🔌 Active Providers:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    psql -U callgen -d call_generator_db -t -c "
        SELECT name || ': ' || host || ':' || port || 
               ' [Calls: ' || current_calls || '/' || capacity || ']' ||
               CASE WHEN active THEN ' ✓' ELSE ' ✗' END
        FROM providers 
        WHERE active = true
        LIMIT 5
    " 2>/dev/null | sed 's/^[ \t]*//'
    echo ""
}

# Function to analyze call patterns
analyze_patterns() {
    echo -e "${WHITE}📈 Call Pattern Analysis:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    # Hourly distribution
    echo "Hourly distribution (last 24h):"
    psql -U callgen -d call_generator_db -t -c "
        SELECT 
            EXTRACT(HOUR FROM initiated_at) || ':00' AS hour,
            REPEAT('█', COUNT(*)::int / 10) AS graph,
            COUNT(*) AS calls
        FROM generated_calls
        WHERE initiated_at >= CURRENT_TIMESTAMP - INTERVAL '24 hours'
        GROUP BY EXTRACT(HOUR FROM initiated_at)
        ORDER BY EXTRACT(HOUR FROM initiated_at)
        LIMIT 6
    " 2>/dev/null | while IFS='|' read -r hour graph count; do
        printf "  %5s %s %s\n" "$hour" "$graph" "$count"
    done
    echo ""
}

# Function to monitor system resources
display_system_resources() {
    echo -e "${CYAN}💻 System Resources:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    # CPU usage
    CPU_USAGE=$(top -bn1 | grep "Cpu(s)" | awk '{print $2}' | cut -d'%' -f1)
    echo -n "CPU: "
    if (( $(echo "$CPU_USAGE > 80" | bc -l) )); then
        echo -e "${RED}${CPU_USAGE}%${NC}"
    elif (( $(echo "$CPU_USAGE > 50" | bc -l) )); then
        echo -e "${YELLOW}${CPU_USAGE}%${NC}"
    else
        echo -e "${GREEN}${CPU_USAGE}%${NC}"
    fi
    
    # Memory usage
    MEM_USAGE=$(free | grep Mem | awk '{print int($3/$2 * 100)}')
    echo -n "Memory: "
    if [ $MEM_USAGE -gt 80 ]; then
        echo -e "${RED}${MEM_USAGE}%${NC}"
    elif [ $MEM_USAGE -gt 50 ]; then
        echo -e "${YELLOW}${MEM_USAGE}%${NC}"
    else
        echo -e "${GREEN}${MEM_USAGE}%${NC}"
    fi
    
    # Disk usage for log directory
    DISK_USAGE=$(df -h $LOG_DIR | tail -1 | awk '{print $5}' | cut -d'%' -f1)
    echo -n "Disk (logs): "
    if [ $DISK_USAGE -gt 80 ]; then
        echo -e "${RED}${DISK_USAGE}%${NC}"
    elif [ $DISK_USAGE -gt 50 ]; then
        echo -e "${YELLOW}${DISK_USAGE}%${NC}"
    else
        echo -e "${GREEN}${DISK_USAGE}%${NC}"
    fi
    
    # FreeSWITCH process
    if pgrep freeswitch > /dev/null; then
        echo -e "FreeSWITCH: ${GREEN}● Running${NC}"
    else
        echo -e "FreeSWITCH: ${RED}● Stopped${NC}"
    fi
    
    # Call generator daemon
    if [ -f "/var/run/callgen.pid" ] && kill -0 $(cat /var/run/callgen.pid) 2>/dev/null; then
        echo -e "CallGen Daemon: ${GREEN}● Running${NC}"
    else
        echo -e "CallGen Daemon: ${RED}● Stopped${NC}"
    fi
    echo ""
}

# Function to tail multiple logs
tail_logs() {
    echo -e "${WHITE}📜 Live Log Stream:${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    # Use multitail if available
    if command -v multitail &> /dev/null; then
        multitail -s 2 \
            -t "Main Log" "$LOG_DIR/main.log" \
            -t "Call Log" "$LOG_DIR/calls.log" \
            -t "SIP Log" "$LOG_DIR/sip.log" \
            -t "Error Log" "$LOG_DIR/error.log"
    else
        # Fallback to tail
        tail -f "$LOG_DIR/main.log" "$LOG_DIR/calls.log" 2>/dev/null &
        TAIL_PID=$!
        sleep $REFRESH_INTERVAL
        kill $TAIL_PID 2>/dev/null
    fi
}

# Main monitoring loop
main_loop() {
    while true; do
        display_header
        display_stats
        display_recent_calls
        display_providers
        display_sip_messages
        display_tcpdump_status
        display_fs_errors
        analyze_patterns
        display_system_resources
        
        echo -e "${WHITE}═══════════════════════════════════════════════════════════════════${NC}"
        echo -e "Press ${YELLOW}[Q]${NC} to quit, ${YELLOW}[L]${NC} for live logs, ${YELLOW}[P]${NC} to analyze PCAP"
        echo -e "Refreshing in $REFRESH_INTERVAL seconds..."
        
        # Check for user input
        read -t $REFRESH_INTERVAL -n 1 key
        
        case $key in
            q|Q)
                echo ""
                echo "Exiting monitor..."
                exit 0
                ;;
            l|L)
                tail_logs
                ;;
            p|P)
                analyze_pcap
                ;;
        esac
    done
}

# Function to analyze PCAP file
analyze_pcap() {
    clear
    echo -e "${CYAN}PCAP Analysis${NC}"
    echo -e "═══════════════════════════════════════════════════════════════════"
    
    PCAP_FILE=$(ls -t $PCAP_DIR/*.pcap 2>/dev/null | head -n1)
    
    if [ -z "$PCAP_FILE" ]; then
        echo "No PCAP file found"
        read -p "Press Enter to continue..."
        return
    fi
    
    echo "Analyzing: $(basename $PCAP_FILE)"
    echo ""
    
    # SIP statistics
    echo "SIP Methods:"
    tshark -r "$PCAP_FILE" -Y sip -T fields -e sip.Method 2>/dev/null | \
        sort | uniq -c | sort -rn | head -10
    
    echo ""
    echo "Top Talkers:"
    tshark -r "$PCAP_FILE" -T fields -e ip.src -e ip.dst 2>/dev/null | \
        awk '{print $1; print $2}' | sort | uniq -c | sort -rn | head -10
    
    echo ""
    echo "RTP Streams:"
    tshark -r "$PCAP_FILE" -q -z rtp,streams 2>/dev/null | head -20
    
    read -p "Press Enter to continue..."
}

# Check dependencies
check_dependencies() {
    local missing_deps=()
    
    for cmd in psql tcpdump tshark; do
        if ! command -v $cmd &> /dev/null; then
            missing_deps+=($cmd)
        fi
    done
    
    if [ ${#missing_deps[@]} -ne 0 ]; then
        echo -e "${YELLOW}Warning: Missing optional dependencies: ${missing_deps[*]}${NC}"
        echo "Some features may not be available."
        sleep 3
    fi
}

# Main execution
check_dependencies
main_loop
