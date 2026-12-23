CACHE=firmware/components/site_cache
.PHONY: test
test:
	$(CC) -std=c11 -Wall -Wextra -Werror $(CFLAGS) -I$(CACHE) tests/cache_test.c $(CACHE)/site_cache.c -o tests/cache_test
	./tests/cache_test
