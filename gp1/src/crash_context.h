#ifndef GP_CRASH_CONTEXT_H
#define GP_CRASH_CONTEXT_H
#include <stddef.h>
/* Main engine thread publishes bounded, preformatted diagnostics in normal
 * execution. Signal handlers only copy lock-free atomics, never guest memory. */
void gp_crash_context_graphics(const char *text);
void gp_crash_context_state(const char *text);
void gp_crash_context_event(const char *text);
void gp_crash_context_failure(const char *text);
size_t gp_crash_context_copy(char *out,size_t capacity);
#endif
