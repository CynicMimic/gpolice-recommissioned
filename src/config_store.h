#ifndef GP_CONFIG_STORE_H
#define GP_CONFIG_STORE_H
#include "config.h"

/* Replace only named values in the current file. Preserve comments, formatting
 * and unrelated external edits. If a touched value differs from expected,
 * reject the whole operation. Zero changes performs no write. On success out
 * is the merged config; on failure it and the file remain unchanged. */
typedef int (*GPConfigCheck)(const GPConfig *,char *,size_t);
int gp_config_store_checked(const char *path,const GPConfig *expected,const GPConfigChange *changes,
                            size_t count,GPConfig *out,GPConfigCheck check,char *error,size_t size);
int gp_config_store(const char *path,const GPConfig *expected,
                    const GPConfigChange *changes,size_t count,GPConfig *out,
                    char *error,size_t error_size);
#endif
