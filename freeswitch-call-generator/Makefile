CC = gcc
CFLAGS = -Wall -O2 -I/opt/freeswitch-call-generator/include -I/usr/include/postgresql -D_GNU_SOURCE
LDFLAGS = -lpq -lpthread -lm
PROJECT_ROOT = /opt/freeswitch-call-generator

# Source files
CLI_SRCS = src/cli/cli.c
DB_SRCS = src/db/database_secure.c
LOGGER_SRCS = src/utils/logger_enhanced.c
CONFIG_SRCS = src/utils/config.c
GENERATOR_SRCS = src/generator/call_generator_enhanced.c
PROGRESS_SRCS = src/generator/call_progress.c
PATTERN_SRCS = src/patterns/organic_traffic.c
VALIDATOR_SRCS = src/validator/call_validator.c
AUTOPILOT_SRCS = src/autopilot/autopilot.c
DAEMON_SRCS = src/generator/callgen_daemon.c

# Object files
CLI_OBJS = $(CLI_SRCS:.c=.o)
DB_OBJS = $(DB_SRCS:.c=.o)
LOGGER_OBJS = $(LOGGER_SRCS:.c=.o)
CONFIG_OBJS = $(CONFIG_SRCS:.c=.o)
GENERATOR_OBJS = $(GENERATOR_SRCS:.c=.o)
PROGRESS_OBJS = $(PROGRESS_SRCS:.c=.o)
PATTERN_OBJS = $(PATTERN_SRCS:.c=.o)
VALIDATOR_OBJS = $(VALIDATOR_SRCS:.c=.o)
AUTOPILOT_OBJS = $(AUTOPILOT_SRCS:.c=.o)
DAEMON_OBJS = $(DAEMON_SRCS:.c=.o)

# All object files except daemon
ALL_OBJS = $(CLI_OBJS) $(DB_OBJS) $(LOGGER_OBJS) $(CONFIG_OBJS) $(GENERATOR_OBJS) \
           $(PROGRESS_OBJS) $(PATTERN_OBJS) $(VALIDATOR_OBJS) $(AUTOPILOT_OBJS)

# Targets
all: callgen callgen-daemon

callgen: $(ALL_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

callgen-daemon: $(DAEMON_OBJS) $(DB_OBJS) $(LOGGER_OBJS) $(CONFIG_OBJS) \
                $(GENERATOR_OBJS) $(PROGRESS_OBJS) $(PATTERN_OBJS) \
                $(VALIDATOR_OBJS) $(AUTOPILOT_OBJS)
	$(CC) $^ -o $@ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

install: all
	@mkdir -p $(PROJECT_ROOT)/bin
	@cp callgen callgen-daemon $(PROJECT_ROOT)/bin/
	@ln -sf $(PROJECT_ROOT)/bin/callgen /usr/local/bin/callgen 2>/dev/null || true
	@echo "✓ Installation complete"

clean:
	rm -f src/*/*.o callgen callgen-daemon

.PHONY: all clean install
