#ifndef JBO_PKG_MANIFEST_H
#define JBO_PKG_MANIFEST_H

#include <stddef.h>

/*
 * Internal Package Manager & Build System (Ticket 0011, v0.9.0).
 * Coordinates: <sitename>/<provider>/<package>[@<branch>[#<checkout>]]
 * `version` is free-form decoration only; branch + checkout select code.
 * Manifest:    jbo.package.json
 * Lockfile:    jbo.lock
 */

enum {
    JBO_PKG_MAX_DEPS     = 64,
    JBO_PKG_MAX_OUTPUTS  = 32,
    JBO_PKG_MAX_SOURCES  = 256,
    JBO_PKG_MAX_ITEMS    = 32
};

typedef enum {
    JBO_OUT_PROGRAM = 0,
    JBO_OUT_LIBRARY,
    JBO_OUT_SCRIPT,
    JBO_OUT_SHELL
} JboOutputType;

typedef struct {
    char coord[256];     /* <site>/<provider>/<pkg> */
    char branch[128];    /* git branch (defaults to "main") */
    char checkout[64];   /* git commit SHA / ref (empty = latest on branch) */
    char version[64];    /* free-form decorative label only */
} JboPkgDep;

typedef struct {
    char name[64];
    JboOutputType type;
    char sources[JBO_PKG_MAX_SOURCES][256];
    size_t nsources;
    char command[512];
    char jbo_deps[JBO_PKG_MAX_ITEMS][256];
    size_t njbo_deps;
    char c_libs[JBO_PKG_MAX_ITEMS][64];
    size_t nc_libs;
    char include_dirs[JBO_PKG_MAX_ITEMS][256];
    size_t ninclude_dirs;
    char c_flags[JBO_PKG_MAX_ITEMS][128];
    size_t nc_flags;
    char link_flags[JBO_PKG_MAX_ITEMS][128];
    size_t nlink_flags;
} JboPkgOutput;

typedef struct {
    char name[64];
    char author[128];
    char version[64];    /* free-form decoration only */
    char description[256];
    char root_dir[512];
    JboPkgDep deps[JBO_PKG_MAX_DEPS];
    size_t ndeps;
    JboPkgOutput outputs[JBO_PKG_MAX_OUTPUTS];
    size_t noutputs;
    char warnings[4][256];
    size_t nwarnings;
} JboPkgManifest;

/* Validation helpers */
int jbo_pkg_is_valid_slug(const char *s);
int jbo_pkg_is_valid_version(const char *s);
int jbo_pkg_looks_like_email(const char *s);
int jbo_pkg_parse_coord(const char *raw, char *out_site, size_t s_cap,
                        char *out_provider, size_t p_cap,
                        char *out_pkg, size_t k_cap,
                        char *out_branch, size_t b_cap,
                        char *out_checkout, size_t c_cap);
int jbo_pkg_parse_output_type(const char *s, JboOutputType *out_type);
const char *jbo_pkg_output_type_name(JboOutputType t);

/* Manifest load & strict validation */
int jbo_pkg_load_manifest(const char *manifest_path,
                          JboPkgManifest *out,
                          char *err_buf, size_t err_cap);

/* Fetching & lockfile */
int jbo_pkg_cache_dir(char *out, size_t cap);
int jbo_pkg_fetch_dep(const char *coord, const char *branch, const char *checkout,
                      const char *repo_url_override,
                      char *out_local_dir, size_t dir_cap,
                      char *out_commit, size_t commit_cap,
                      char *err_buf, size_t err_cap);
int jbo_pkg_write_lock(const char *lock_path, const JboPkgManifest *m);

/* Scaffolding & CLI entrypoints */
int jbo_pkg_cmd_init(const char *dir);
int jbo_pkg_cmd_validate(const char *manifest_path);
int jbo_pkg_cmd_fetch(const char *manifest_path);
int jbo_pkg_cmd_build(const char *manifest_path, const char *target_name,
                      int allow_shell, const char *jbocc_exe);
int jbo_pkg_cmd_run(const char *manifest_path, const char *target_name,
                    int allow_shell, const char *jbocc_exe);

/* Source-level statement helper: require <sitename>/<provider>/<package>[@n.n.n] */
int jbo_pkg_is_require_stmt(const char *line);
int jbo_pkg_extract_require_coord(const char *line, char *out_coord, size_t cap);

#endif /* JBO_PKG_MANIFEST_H */
