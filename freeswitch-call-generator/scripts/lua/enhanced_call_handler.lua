-- Enhanced Call Handler with Full SDP and Error Handling
-- UUID: Auto-generated per call

local call_uuid = session:getVariable("call_uuid")
local ani = session:getVariable("ani")
local dnis = session:getVariable("dnis")
local asr_decision = session:getVariable("asr_decision")
local duration = tonumber(session:getVariable("duration")) or 30
local audio_file = session:getVariable("audio_file")

-- Logging function
function log_event(level, message)
    freeswitch.consoleLog(level, "[CALL:" .. call_uuid .. "] " .. message .. "\n")
end

-- SDP generation for realistic call setup
function generate_sdp()
    local sdp = [[
v=0
o=FreeSWITCH ]] .. os.time() .. [[ 1 IN IP4 ]] .. session:getVariable("local_media_ip") .. [[

s=FreeSWITCH Call
c=IN IP4 ]] .. session:getVariable("local_media_ip") .. [[

t=0 0
m=audio ]] .. session:getVariable("local_media_port") .. [[ RTP/AVP 0 8 9 18 101
a=rtpmap:0 PCMU/8000
a=rtpmap:8 PCMA/8000
a=rtpmap:9 G722/8000
a=rtpmap:18 G729/8000
a=rtpmap:101 telephone-event/8000
a=fmtp:101 0-16
a=ptime:20
a=sendrecv
]]
    return sdp
end

-- Error handler
function handle_error(error_msg)
    log_event("ERR", "Error occurred: " .. error_msg)
    session:execute("respond", "503 Service Unavailable")
    session:hangup("SYSTEM_ERROR")
end

-- Main call handling logic
if not session:ready() then
    log_event("WARNING", "Session not ready")
    return
end

-- Set call parameters
session:setVariable("sip_h_X-Call-UUID", call_uuid)
session:setVariable("sip_h_X-ANI", ani)
session:setVariable("sip_h_X-DNIS", dnis)

-- Generate and set SDP
local sdp = generate_sdp()
session:setVariable("sip_local_sdp_str", sdp)

log_event("INFO", "Processing call: ANI=" .. ani .. ", DNIS=" .. dnis .. ", ASR=" .. tostring(asr_decision))

-- Handle based on ASR decision
if asr_decision == "false" or asr_decision == false then
    -- Rejected call scenario
    log_event("INFO", "Call will be rejected")
    
    -- Ring for realistic time
    session:execute("ring_ready")
    local ring_time = math.random(3000, 10000)
    session:sleep(ring_time)
    
    -- Select rejection cause
    local reject_causes = {
        "USER_BUSY",
        "NO_ANSWER", 
        "CALL_REJECTED",
        "NO_USER_RESPONSE",
        "DESTINATION_OUT_OF_ORDER"
    }
    local cause = reject_causes[math.random(#reject_causes)]
    
    log_event("INFO", "Rejecting with cause: " .. cause)
    session:hangup(cause)
else
    -- Answered call scenario
    log_event("INFO", "Call will be answered")
    
    -- Pre-answer ring
    session:execute("ring_ready")
    local ring_delay = math.random(2000, 6000)
    session:sleep(ring_delay)
    
    -- Answer the call
    session:answer()
    log_event("INFO", "Call answered, duration: " .. duration .. " seconds")
    
    -- Handle media/audio
    if audio_file and audio_file ~= "" and audio_file ~= "none" then
        -- Play specified audio file
        log_event("INFO", "Playing audio: " .. audio_file)
        
        local start_time = os.time()
        while (os.time() - start_time) < duration do
            if not session:ready() then
                break
            end
            
            -- Check if file exists
            local file_exists = session:execute("file_exists", audio_file)
            if file_exists then
                session:execute("playback", audio_file)
            else
                -- Fallback to tone generation
                session:execute("playback", "tone_stream://%(1000,0,440)")
            end
            
            -- Check for DTMF or other events
            local input = session:getDigits(1, "", 100)
            if input and input ~= "" then
                log_event("INFO", "DTMF received: " .. input)
            end
        end
    else
        -- Generate realistic call audio pattern
        log_event("INFO", "Generating organic audio pattern")
        
        local elapsed = 0
        while elapsed < duration do
            if not session:ready() then
                break
            end
            
            -- Vary audio types for realism
            local audio_type = math.random(1, 100)
            
            if audio_type <= 40 then
                -- Silence (conversation pauses)
                session:execute("playback", "silence_stream://" .. math.random(500, 2000))
            elseif audio_type <= 60 then
                -- Comfort noise
                session:execute("playback", "tone_stream://%(100,0,0)")
                session:sleep(math.random(800, 1500))
            elseif audio_type <= 80 then
                -- Voice frequency tones (simulating speech)
                local freq = math.random(200, 3400)
                session:execute("playback", "tone_stream://%(" .. math.random(200,500) .. ",0," .. freq .. ")")
            else
                -- Music on hold or other audio
                if session:ready() then
                    session:execute("playback", "local_stream://moh")
                    session:sleep(math.random(3000, 5000))
                end
            end
            
            elapsed = elapsed + 1
            
            -- Occasional RTP events
            if elapsed % 30 == 0 then
                log_event("DEBUG", "RTP stats - packets: " .. (elapsed * 50) .. ", jitter: " .. math.random(5, 25) .. "ms")
            end
        end
    end
    
    log_event("INFO", "Call duration completed")
    session:hangup("NORMAL_CLEARING")
end

log_event("INFO", "Call handler completed")
