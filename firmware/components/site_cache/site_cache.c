#include "site_cache.h"
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#define alloc(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#else
#define alloc(n) malloc(n)
#endif

static void drop(site_cache *s, resource *e) {
  s->used -= e->len;
  free(e->bytes);
  *e = (resource){0};
}

static bool current(site_cache *s, request_token t, const char *key) {
  return t.slot == s && s->origin[0] && t.generation == s->generation && key &&
         *key && strlen(key) < CACHE_KEY;
}

void site_close(site_cache *s) {
  if (s->generation != UINT64_MAX)
    ++s->generation;
  memset(s->origin, 0, sizeof s->origin);
  for (int i = 0; i < CACHE_ENTRIES; i++)
    drop(s, &s->entries[i]);
  s->limit = 0;
  s->clock = 0;
}

request_token site_begin(site_cache *s, const char *origin, size_t limit) {
  if (!origin || !*origin || strlen(origin) >= CACHE_ORIGIN || !limit ||
      s->generation >= UINT64_MAX - 1) {
    site_close(s);
    return (request_token){0};
  }
  if (strcmp(s->origin, origin) || s->limit != limit) {
    site_close(s);
    strcpy(s->origin, origin);
    s->limit = limit;
  } else
    ++s->generation;
  return (request_token){s, s->generation};
}

void site_forget(site_cache *s, request_token t, const char *key) {
  if (!current(s, t, key))
    return;
  for (int i = 0; i < CACHE_ENTRIES; i++)
    if (!strcmp(s->entries[i].key, key))
      drop(s, &s->entries[i]);
}

const unsigned char *site_get(site_cache *s, request_token t, const char *key,
                              uint64_t now, size_t *len) {
  *len = 0;
  if (!current(s, t, key))
    return NULL;
  for (int i = 0; i < CACHE_ENTRIES; i++) {
    resource *e = &s->entries[i];
    if (strcmp(e->key, key))
      continue;
    if (now >= e->until) {
      drop(s, e);
      return NULL;
    }
    e->last = ++s->clock;
    *len = e->len;
    return e->bytes;
  }
  return NULL;
}

// Input data and key must not alias borrowed storage. Caller retains the input.
bool site_put(site_cache *s, request_token t, const char *key, const void *data,
              size_t n, uint64_t now, uint64_t until) {
  if (!current(s, t, key))
    return false;
  site_forget(s, t, key);
  if (!data || !n || n > s->limit || until <= now)
    return false;
  resource *dest = NULL;
  while (!dest || n > s->limit - s->used) {
    resource *oldest = NULL;
    for (int i = 0; i < CACHE_ENTRIES; i++) {
      resource *e = &s->entries[i];
      if (e->bytes && e->until <= now)
        drop(s, e);
      if (!e->bytes)
        dest = e;
      else if (!oldest || e->last < oldest->last)
        oldest = e;
    }
    if (dest && n <= s->limit - s->used)
      break;
    if (!oldest)
      return false;
    drop(s, oldest);
    dest = oldest;
  }
  dest->bytes = alloc(n);
  if (!dest->bytes)
    return false;
  memcpy(dest->bytes, data, n);
  strcpy(dest->key, key);
  dest->len = n;
  dest->until = until;
  dest->last = ++s->clock;
  s->used += n;
  return true;
}
