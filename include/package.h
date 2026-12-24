#ifndef LOJBAN_PACKAGE_H
#define LOJBAN_PACKAGE_H

#include <stddef.h>

enum { MAX_PACKAGE_LEN = 128, MAX_USES = 64 };

const char *package_current(void);
int package_is_stmt(const char *line);
const char *package_stmt(const char *line);
int package_qualify(const char *norm_dotted, char *out, size_t cap);
int package_resolve(const char *norm_dotted,
                    int (*exists)(const char *candidate, void *ctx),
                    void *ctx,
                    char *out, size_t cap);
typedef struct PackageScope PackageScope;
PackageScope *package_push(void);
void package_pop(PackageScope *scope);
void package_reset(void);

#endif
