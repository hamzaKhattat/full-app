// src/generator/call_generator_fixed.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "generator/call_generator.h"
#include "db/database.h"
#include "utils/logger_enhanced.h"

#define AUDIO_DIR "/usr/share/freeswitch/sounds/callgen"
#define LUA_SCRIPTS_DIR "/etc/freeswitch/scripts"
#define GATEWAY_DIR "/etc/freeswitch/sip_profiles/external"

// Audio file structure
typedef struct {
    char name[128];
    char path[256];
    int duration;
    bool loop_enabled;
} audio_file_t;

// Provider XML generator with dynamic UUID
void generate_provider_xml(const char *provider_name, const char *host, int port, 
                           const char *auth_type, const char *username, 
                           const char *password, const char *codecs) {
    // Generate unique provider UUID
    char provider_uuid[128];
    snprintf(provider_uuid, sizeof(provider_uuid), "callgen_provider_%s_%ld", 
             provider_name, time(NULL));
    
    // Create gateway XML file
    char xml_path[512];
    snprintf(xml_path, sizeof(xml_path), "%s/%s.xml", GATEWAY_DIR, provider_uuid);
    
    FILE *fp = fopen(xml_path, "w");
    if (!fp) {
        LOG_ERROR("GENERATOR", "Cannot create gateway XML: %s", xml_path);
        return;
    }
    
    fprintf(fp, "<include>\n");
    fprintf(fp, "  <gateway name=\"%s\">\n", provider_uuid);
    fprintf(fp, "    <!-- Provider: %s -->\n", provider_name);
    fprintf(fp, "    <param name=\"realm\" value=\"%s\"/>\n", host);
    fprintf(fp, "    <param name=\"from-domain\" value=\"%s\"/>\n", host);
    fprintf(fp, "    <param name=\"proxy\" value=\"%s\"/>\n", host);
    fprintf(fp, "    <param name=\"sip-port\" value=\"%d\"/>\n", port);
    fprintf(fp, "    <param name=\"register\" value=\"false\"/>\n");
    fprintf(fp, "    <param name=\"caller-id-in-from\" value=\"true\"/>\n");
    fprintf(fp, "    <param name=\"context\" value=\"public\"/>\n");
    fprintf(fp, "    <param name=\"codec-prefs\" value=\"%s\"/>\n", 
            codecs ? codecs : "PCMU,PCMA,G729");
    
    if (strcmp(auth_type, "userpass") == 0 && username && password) {
        fprintf(fp, "    <param name=\"username\" value=\"%s\"/>\n", username);
        fprintf(fp, "    <param name=\"password\" value=\"%s\"/>\n", password);
        fprintf(fp, "    <param name=\"register\" value=\"true\"/>\n");
    }
    
    fprintf(fp, "    <param name=\"ping\" value=\"30\"/>\n");
    fprintf(fp, "    <param name=\"retry-seconds\" value=\"30\"/>\n");
    fprintf(fp, "    <param name=\"expire-seconds\" value=\"3600\"/>\n");
    fprintf(fp, "  </gateway>\n");
    fprintf(fp, "</include>\n");
    
    fclose(fp);
    
    LOG_INFO("GENERATOR", "Created gateway XML: %s -> %s", provider_uuid, xml_path);
    
    // Update database with UUID
    database_t *db = db_init(NULL);
    if (db) {
        char query[512];
        snprintf(query, sizeof(query),
                "UPDATE providers SET uuid = '%s' WHERE name = '%s'",
                provider_uuid, provider_name);
        db_query(db, query);
        db_close(db);
    }
    
    // Reload FreeSWITCH profile
    system("fs_cli -x 'sofia profile external rescan' > /dev/null 2>&1");
}

// Generate call-specific Lua script with audio support
void generate_call_lua_script(const char *call_uuid, const char *ani, const char *dnis,
                              bool answer, int duration, const char *audio_file) {
    char lua_path[512];
    snprintf(lua_path, sizeof(lua_path), "%s/call_%s.lua", LUA_SCRIPTS_DIR, call_uuid);
    
    FILE *fp = fopen(lua_path, "w");
    if (!fp) {
        LOG_ERROR("GENERATOR", "Cannot create Lua script: %s", lua_path);
        return;
    }
    
    fprintf(fp, "-- Auto-generated call script for UUID: %s\n", call_uuid);
    fprintf(fp, "-- ANI: %s, DNIS: %s\n\n", ani, dnis);
    
    fprintf(fp, "session:setVariable(\"call_uuid\", \"%s\")\n", call_uuid);
    fprintf(fp, "session:setVariable(\"ani\", \"%s\")\n", ani);
    fprintf(fp, "session:setVariable(\"dnis\", \"%s\")\n", dnis);
    fprintf(fp, "\n");
    
    if (!answer) {
        // Reject call scenario
        fprintf(fp, "-- Call will be rejected\n");
        fprintf(fp, "session:execute(\"ring_ready\")\n");
        fprintf(fp, "session:sleep(%d)\n", 3000 + (rand() % 5000));
        
        int reject_cause = rand() % 4;
        const char *causes[] = {"USER_BUSY", "NO_ANSWER", "CALL_REJECTED", "NORMAL_CLEARING"};
        fprintf(fp, "session:hangup(\"%s\")\n", causes[reject_cause]);
    } else {
        // Answer call scenario
        fprintf(fp, "-- Call will be answered\n");
        fprintf(fp, "session:execute(\"ring_ready\")\n");
        fprintf(fp, "session:sleep(%d)\n", 2000 + (rand() % 4000));
        fprintf(fp, "session:answer()\n\n");
        
        if (audio_file && strlen(audio_file) > 0) {
            // Play specified audio file
            fprintf(fp, "-- Playing audio file: %s\n", audio_file);
            fprintf(fp, "local audio_file = \"%s\"\n", audio_file);
            fprintf(fp, "local duration = %d\n", duration);
            fprintf(fp, "local start_time = os.time()\n\n");
            
            fprintf(fp, "while (os.time() - start_time) < duration do\n");
            fprintf(fp, "    if not session:ready() then break end\n");
            fprintf(fp, "    session:execute(\"playback\", audio_file)\n");
            fprintf(fp, "end\n\n");
        } else {
            // Default behavior - play tones or silence
            fprintf(fp, "-- Playing default audio (tones)\n");
            fprintf(fp, "local duration = %d\n", duration);
            fprintf(fp, "local elapsed = 0\n\n");
            
            fprintf(fp, "while elapsed < duration do\n");
            fprintf(fp, "    if not session:ready() then break end\n");
            fprintf(fp, "    \n");
            fprintf(fp, "    local audio_type = math.random(1, 3)\n");
            fprintf(fp, "    if audio_type == 1 then\n");
            fprintf(fp, "        -- Comfort noise\n");
            fprintf(fp, "        session:execute(\"playback\", \"silence_stream://1000\")\n");
            fprintf(fp, "    elseif audio_type == 2 then\n");
            fprintf(fp, "        -- Tone\n");
            fprintf(fp, "        session:execute(\"playback\", \"tone_stream://%(1000,0,440)\")\n");
            fprintf(fp, "    else\n");
            fprintf(fp, "        -- Music on hold\n");
            fprintf(fp, "        session:execute(\"playback\", \"local_stream://moh\")\n");
            fprintf(fp, "    end\n");
            fprintf(fp, "    \n");
            fprintf(fp, "    elapsed = elapsed + 1\n");
            fprintf(fp, "    session:sleep(1000)\n");
            fprintf(fp, "end\n\n");
        }
        
        fprintf(fp, "session:hangup(\"NORMAL_CLEARING\")\n");
    }
    
    fclose(fp);
    LOG_DEBUG("GENERATOR", "Created Lua script: %s", lua_path);
}

// Enhanced call generation with audio support
int generate_call_with_audio(database_t *db, const char *ani, const char *dnis,
                             int provider_id, bool answer, int duration,
                             const char *audio_file) {
    // Generate unique call UUID
    char call_uuid[128];
    snprintf(call_uuid, sizeof(call_uuid), "%ld_%d_%d", 
             time(NULL), getpid(), rand() % 10000);
    
    // Get provider details
    char query[1024];
    snprintf(query, sizeof(query),
            "SELECT uuid, host, port FROM providers WHERE id = %d",
            provider_id);
    
    db_result_t *result = db_query(db, query);
    if (!result || result->num_rows == 0) {
        LOG_ERROR("GENERATOR", "Provider not found: %d", provider_id);
        if (result) db_free_result(result);
        return -1;
    }
    
    const char *provider_uuid = db_get_value(result, 0, 0);
    const char *host = db_get_value(result, 0, 1);
    const char *port = db_get_value(result, 0, 2);
    
    // Insert call record
    snprintf(query, sizeof(query),
            "INSERT INTO generated_calls (call_uuid, ani, dnis, provider_b_id, "
            "status, asr_decision, duration_seconds, audio_file) "
            "VALUES ('%s', '%s', '%s', %d, 'initiated', %s, %d, '%s')",
            call_uuid, ani, dnis, provider_id,
            answer ? "true" : "false", duration,
            audio_file ? audio_file : "");
    
    db_query(db, query);
    
    // Generate Lua script for this call
    generate_call_lua_script(call_uuid, ani, dnis, answer, duration, audio_file);
    
    // Build FreeSWITCH originate command
    char fs_command[2048];
    snprintf(fs_command, sizeof(fs_command),
            "originate {origination_uuid=%s,"
            "origination_caller_id_number=%s,"
            "origination_caller_id_name='CallGen',"
            "sip_h_X-Call-UUID=%s,"
            "sip_h_X-Audio-File=%s,"
            "ignore_early_media=true,"
            "call_timeout=60}"
            "sofia/gateway/%s/%s "
            "&lua(call_%s.lua)",
            call_uuid, ani, call_uuid,
            audio_file ? audio_file : "none",
            provider_uuid, dnis,
            call_uuid);
    
    // Execute command
    char system_cmd[2560];
    snprintf(system_cmd, sizeof(system_cmd), 
            "fs_cli -x \"%s\" > /dev/null 2>&1 &", fs_command);
    system(system_cmd);
    
    LOG_INFO("GENERATOR", "Call initiated: %s -> %s via %s (UUID: %s, Audio: %s)",
            ani, dnis, provider_uuid, call_uuid,
            audio_file ? audio_file : "default");
    
    db_free_result(result);
    
    // Clean up old Lua scripts (older than 1 hour)
    system("find /etc/freeswitch/scripts -name 'call_*.lua' -mmin +60 -delete 2>/dev/null");
    
    return 0;
}

// Initialize audio files
void initialize_audio_files(void) {
    struct stat st;
    
    // Create audio directory if it doesn't exist
    if (stat(AUDIO_DIR, &st) == -1) {
        mkdir(AUDIO_DIR, 0755);
    }
    
    // Generate sample audio files using sox if available
    if (system("which sox > /dev/null 2>&1") == 0) {
        LOG_INFO("GENERATOR", "Generating audio files...");
        
        // Comfort noise (30 seconds)
        char cmd[512];
        snprintf(cmd, sizeof(cmd),
                "sox -n -r 8000 -c 1 %s/comfort_noise.wav "
                "synth 30 whitenoise gain -40", AUDIO_DIR);
        system(cmd);
        
        // Music tone (60 seconds)
        snprintf(cmd, sizeof(cmd),
                "sox -n -r 8000 -c 1 %s/music_tone.wav "
                "synth 60 sine 440 sine 554 sine 659 gain -10", AUDIO_DIR);
        system(cmd);
        
        // Voice simulation (30 seconds)
        snprintf(cmd, sizeof(cmd),
                "sox -n -r 8000 -c 1 %s/voice_sim.wav "
                "synth 30 brownnoise tremolo 5 40 gain -20", AUDIO_DIR);
        system(cmd);
        
        // Busy tone
        snprintf(cmd, sizeof(cmd),
                "sox -n -r 8000 -c 1 %s/busy.wav "
                "synth 5 sine 480 sine 620 remix - fade 0 5 0 repeat 5", AUDIO_DIR);
        system(cmd);
        
        // Ring tone
        snprintf(cmd, sizeof(cmd),
                "sox -n -r 8000 -c 1 %s/ring.wav "
                "synth 2 sine 440 sine 480 pad 0 4 repeat 3", AUDIO_DIR);
        system(cmd);
        
        LOG_INFO("GENERATOR", "Audio files generated in %s", AUDIO_DIR);
    } else {
        LOG_WARN("GENERATOR", "Sox not installed - using built-in FreeSWITCH sounds");
    }
}

// List available audio files
void list_audio_files(void) {
    printf("\nAvailable Audio Files:\n");
    printf("======================\n");
    
    // List files in audio directory
    char cmd[256];
    snprintf(cmd, sizeof(cmd), "ls -1 %s/*.wav 2>/dev/null", AUDIO_DIR);
    
    FILE *fp = popen(cmd, "r");
    if (fp) {
        char line[256];
        int count = 0;
        while (fgets(line, sizeof(line), fp)) {
            line[strcspn(line, "\n")] = 0;
            printf("  %d. %s\n", ++count, strrchr(line, '/') + 1);
        }
        pclose(fp);
        
        if (count == 0) {
            printf("  No audio files found. Run 'callgen audio generate' to create them.\n");
        }
    }
    
    printf("\nBuilt-in Options:\n");
    printf("  - silence_stream://[duration]\n");
    printf("  - tone_stream://%(duration,pause,frequency)\n");
    printf("  - local_stream://moh\n");
    printf("  - file:///path/to/file.wav\n");
}
