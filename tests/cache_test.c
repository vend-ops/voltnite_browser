#include "site_cache.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void) {
  site_cache a = {0}, b = {0};
  size_t n;
  for (int i = 0; i < 1000; i++) {
    request_token t = site_begin(&a, "https://a.test", 6);
    request_token u = site_begin(&b, "https://a.test", 6);
    assert(site_put(&a, t, "logo", "abc", 3, 0, 5));
    assert(site_put(&b, u, "logo", "xyz", 3, 0, 10));
    assert(!site_put(&b, t, "logo", "old", 3, 0, 10));
    request_token p = site_begin(&a, "https://a.test", 6);
    assert(!site_put(&a, t, "logo", "old", 3, 1, 10));
    const unsigned char *v = site_get(&a, p, "logo", 1, &n);
    assert(v && n == 3 && !memcmp(v, "abc", 3));
    assert(site_put(&a, p, "style", "css", 3, 1, 5));
    assert(site_get(&a, p, "logo", 2, &n));
    assert(site_put(&a, p, "img", "123", 3, 2, 10));
    assert(!site_get(&a, p, "style", 2, &n));
    assert(!site_get(&a, p, "logo", 5, &n));
    assert(!site_put(&a, p, "tooBig", "1234567", 7, 0, 5));
    site_forget(&a, p, "img");
    assert(!a.used);
    assert(site_put(&a, p, "x", "ok", 2, 1, 10));
    request_token q = site_begin(&a, "https://b.test", 6);
    assert(!a.used && !site_get(&a, q, "x", 2, &n));
    assert(!site_put(&a, p, "x", "old", 3, 2, 10));
    assert(site_put(&a, q, "x", "ok", 2, 1, 10));
    site_close(&a);
    assert(!a.used && !a.origin[0]);
    assert(!site_put(&a, q, "x", "old", 3, 2, 10));
    request_token fresh = site_begin(&a, "https://b.test", 6);
    assert(!site_put(&a, q, "x", "old", 3, 2, 10));
    assert(!site_get(&a, fresh, "x", 2, &n));
    site_close(&a);
    site_close(&a);
    v = site_get(&b, u, "logo", 1, &n);
    assert(v && n == 3 && !memcmp(v, "xyz", 3));
    site_close(&b);
  }
  printf("PASS: 1000 cache cycles, metadata %zu bytes per host slot\n",
         sizeof a);
}
