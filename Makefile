# The Telnet server can also be built from bbssrc/.
.PHONY: all configure install update start stop restart status run test test-unit test-integration test-sanitize clean
all configure install update start stop restart status run test test-unit test-integration test-sanitize clean:
	+$(MAKE) -C bbssrc $@
