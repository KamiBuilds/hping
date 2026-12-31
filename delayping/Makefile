CFLAGS ?= -O2 -Wall -Wextra -std=c11
delayping: delayping.c
	$(CC) $(CFLAGS) $< -o $@
.PHONY: check clean
check: delayping test.c
	$(CC) $(CFLAGS) -UNDEBUG test.c -o test-probe
	./test-probe
	./delayping --help
	@rc=0; ./delayping --target 127.0.0.1 --count 0 2>/dev/null || rc=$$?; test $$rc = 2
clean:
	rm -f delayping test-probe
