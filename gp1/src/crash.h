#ifndef GP_CRASH_H
#define GP_CRASH_H

/* Install before runtime/SDL initialization, on the main thread. Diagnostics
 * always go to stderr; the launcher may also pass a private GP_CRASH_FD and
 * GP_BUILD_SHA256. Returns -1 with errno set if setup fails. */
int gp_crash_install(void);
void gp_crash_exit_status(int status);

#endif
