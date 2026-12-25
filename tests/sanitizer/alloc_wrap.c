#include <stdlib.h>
#include <unistd.h>
#include <stddef.h>
void *__real_malloc(size_t size);
void __real_free(void *p);
static long count, attempt;
void *__wrap_malloc(size_t n) {
    const char *s = getenv("FAIL_ALLOC");
    long fail = s ? atol(s) : 0;
    if (++attempt == fail) return NULL;
    void *p = __real_malloc(n);
    if (p) ++count;
    return p;
}
void __wrap_free(void *p) {
    if (p) --count;
    __real_free(p);
}
__attribute__((destructor)) static void check(void) {
    if (count) {
        if (write(2, "ALLOC_MISMATCH\n", 15) != 15) _exit(91);
        _exit(90);
    }
}
