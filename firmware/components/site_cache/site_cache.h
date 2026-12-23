#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// One owner task. One zero-initialized instance per tab slot. Never reset the
// generation on slot reuse. Store already-vetted resources only.
#define CACHE_ENTRIES 12
#define CACHE_KEY 256
#define CACHE_ORIGIN 128
typedef struct {
  char key[CACHE_KEY];
  uint64_t until, last;
  size_t len;
  unsigned char *bytes;
} resource;
typedef struct {
  char origin[CACHE_ORIGIN];
  uint64_t generation, clock;
  size_t used, limit;
  resource entries[CACHE_ENTRIES];
} site_cache;
typedef struct {
  const site_cache *slot;
  uint64_t generation;
} request_token;

// Caller supplies a canonical HTTPS origin and a collision-free variant key.
// Begin advances the document generation even for same-origin navigation.
// A zero token indicates rejection. Dead tokens can neither read nor write.
request_token site_begin(site_cache *s, const char *origin, size_t limit);
void site_close(site_cache *s);
bool site_put(site_cache *s, request_token t, const char *key, const void *data,
              size_t n, uint64_t now, uint64_t until);
// Returned slice is borrowed only until the next cache operation.
const unsigned char *site_get(site_cache *s, request_token t, const char *key,
                              uint64_t now, size_t *len);
void site_forget(site_cache *s, request_token t, const char *key);
