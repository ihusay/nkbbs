# Local Telnet build. Keep all objects out of the historical source tree.
include src/sources.mk
.DEFAULT_GOAL := all
CC = gcc
BUILD := build/normal
PORT ?= 12345
BIND ?= 127.0.0.1
# Data directory of the site to install, update, start or stop.
SITE ?= run
CPPFLAGS += -Iinclude -DLINUX -DTERMIOS -DNKBBS_LOCAL -DNKBBS_TELNET \
            -DSHOW_IDLE_TIME -DWITHOUT_CHROOT -DBACKUP_RANGE_DELETE
CFLAGS ?= -O1 -g
# Real sizes for arrays that end a struct, so include/bounded.h can use them.
COMMON := -fno-strict-aliasing -fstrict-flex-arrays=3 -MMD -MP
LEGACY := -std=gnu89 -fcommon -Werror=int-conversion -Werror=int-to-pointer-cast \
          -Werror=pointer-to-int-cast
MODERN := -std=gnu17 -Wall -Wextra -Werror=implicit-function-declaration \
          -Werror=incompatible-pointer-types -Werror=int-conversion -Werror=return-type
LDLIBS := -luuid -l:libtinfo.so.6 -ldl -lm
ifeq ($(SANITIZE),1)
BUILD := build/sanitize
COMMON += -fsanitize=address,undefined -fno-omit-frame-pointer
LDFLAGS += -fsanitize=address,undefined
endif

LIBFILES := string html mmdecode fileio
OBJECTS := $(addprefix $(BUILD)/,$(CFILE:.c=.o) $(addprefix lib-,$(addsuffix .o,$(LIBFILES))))
CORE := bounded command login_guard record_io menu_cache telnet_input local_cache
MODULES := $(addprefix $(BUILD)/,$(addsuffix .o,$(CORE)))
BBS := $(BUILD)/bbsd
GUEST := $(BUILD)/guest
.PHONY: all configure clean install update start stop restart status run connect
all: $(BBS) $(GUEST)
configure:
	@printf '%s\n' '#include <uuid/uuid.h>' 'extern int tgetent(char *, const char *);' \
	    'int main(void) { uuid_t u; uuid_generate(u); return tgetent(0, "vt100"); }' | \
	    $(CC) -x c -o /dev/null - $(LDLIBS) || \
	    { echo 'Check gcc, libc6-dev, uuid-dev and libtinfo6.' >&2; exit 1; }
	@echo 'Linux Telnet build ready. Run make -j8 then make install.'

$(BUILD):
	mkdir -p $@

$(BUILD)/lib-%.o: lib/libBBS/%.c linux.mk | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(COMMON) $(LEGACY) -c $< -o $@
$(BUILD)/%.o: src/%.c linux.mk | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(COMMON) $(LEGACY) -c $< -o $@
$(MODULES) $(BUILD)/guest.o: $(BUILD)/%.o: src/%.c linux.mk | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(COMMON) $(MODERN) -c $< -o $@
$(BBS): $(OBJECTS) $(MODULES)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)
$(GUEST): $(BUILD)/guest.o
	$(CC) $(LDFLAGS) -o $@ $^

install update: all
	sh local.sh $@ $(SITE) $(BUILD)
start stop status run:
	sh local.sh $@ $(SITE) $(BUILD) $(PORT) $(BIND)
restart:
	$(MAKE) stop
	$(MAKE) start
clean:
	rm -rf build/normal build/sanitize

-include $(wildcard $(BUILD)/*.d)

.PHONY: test test-unit test-integration test-sanitize
test: test-unit test-integration
test-unit: $(BUILD)/test-records $(BUILD)/test-guard
	$(BUILD)/test-records
	$(BUILD)/test-guard
$(BUILD)/test-records: tests/unit/records.c $(BUILD)/record_io.o
$(BUILD)/test-guard: tests/unit/guard.c $(BUILD)/login_guard.o $(BUILD)/command.o
$(BUILD)/test-records $(BUILD)/test-guard:
	$(CC) $(CPPFLAGS) $(CFLAGS) $(COMMON) $(MODERN) $(LDFLAGS) -o $@ $< $(filter %.o,$^)
test-integration: all
	python3 tests/telnet.py $(BUILD)
test-sanitize:
	ASAN_OPTIONS=detect_leaks=0:abort_on_error=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 $(MAKE) SANITIZE=1 test
