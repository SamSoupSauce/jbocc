#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "pkg_manifest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define popen _popen
#define pclose _pclose
static int setenv(const char *k, const char *v, int overwrite) { (void)overwrite; return _putenv_s(k, v); }
#endif

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        abort(); \
    } \
} while (0)

static void write_file_str(const char *path, const char *content) {
    FILE *f = fopen(path, "w");
    CHECK(f != NULL);
    fputs(content, f);
    fclose(f);
}

int main(void) {
    /* 1. Slug validation */
    CHECK(jbo_pkg_is_valid_slug("widgets") == 1);
    CHECK(jbo_pkg_is_valid_slug("my-cool-pkg-2") == 1);
    CHECK(jbo_pkg_is_valid_slug("BadUpper") == 0);
    CHECK(jbo_pkg_is_valid_slug("under_score") == 0);
    CHECK(jbo_pkg_is_valid_slug("-leading") == 0);
    CHECK(jbo_pkg_is_valid_slug("trailing-") == 0);
    CHECK(jbo_pkg_is_valid_slug("double--hyphen") == 0);

    /* 2. Strict n.n.n version validation */
    CHECK(jbo_pkg_is_valid_version("0.9.0") == 1);
    CHECK(jbo_pkg_is_valid_version("12.3.45") == 1);
    CHECK(jbo_pkg_is_valid_version("v1.0.0") == 0);
    CHECK(jbo_pkg_is_valid_version("1.0") == 0);
    CHECK(jbo_pkg_is_valid_version("1.0.0-alpha") == 0);
    CHECK(jbo_pkg_is_valid_version("1.0.0+build") == 0);
    CHECK(jbo_pkg_is_valid_version("latest") == 0);

    /* 3. Email heuristic (warning only) */
    CHECK(jbo_pkg_looks_like_email("dev@example.com") == 1);
    CHECK(jbo_pkg_looks_like_email("Jane Doe") == 0);

    /* 4. Package coordinate & require statement parsing (branch + checkout) */
    char site[64], prov[64], pkg[64], br[64], co[64], coord[256];
    CHECK(jbo_pkg_parse_coord("github.com/example-org/widgets", site, sizeof site, prov, sizeof prov, pkg, sizeof pkg, br, sizeof br, co, sizeof co) == 1);
    CHECK(!strcmp(site, "github.com") && !strcmp(prov, "example-org") && !strcmp(pkg, "widgets") && !strcmp(br, "main") && co[0] == 0);
    CHECK(jbo_pkg_parse_coord("github.com/example-org/widgets@dev", site, sizeof site, prov, sizeof prov, pkg, sizeof pkg, br, sizeof br, co, sizeof co) == 1);
    CHECK(!strcmp(br, "dev") && co[0] == 0);
    CHECK(jbo_pkg_parse_coord("github.com/example-org/widgets@dev#abc1234", site, sizeof site, prov, sizeof prov, pkg, sizeof pkg, br, sizeof br, co, sizeof co) == 1);
    CHECK(!strcmp(br, "dev") && !strcmp(co, "abc1234"));
    CHECK(jbo_pkg_parse_coord("not-a-coord", site, sizeof site, prov, sizeof prov, pkg, sizeof pkg, br, sizeof br, co, sizeof co) == 0);

    CHECK(jbo_pkg_is_require_stmt("require github.com/example-org/widgets") == 1);
    CHECK(jbo_pkg_extract_require_coord("require github.com/example-org/widgets@dev#abc1234.", coord, sizeof coord) == 1);
    CHECK(!strcmp(coord, "github.com/example-org/widgets@dev#abc1234"));

    /* 5. Manifest loading, validation, warning, and rejection cases */
    char base_buf[256];
#ifdef _WIN32
    const char *tmp = getenv("TEMP");
    if (!tmp) tmp = ".";
    snprintf(base_buf, sizeof base_buf, "%s\\jbocc_pkg_test", tmp);
    const char *base = base_buf;
    char cmd[1024];
    snprintf(cmd, sizeof cmd,
             "rmdir /s /q \"%s\" 2>nul & mkdir \"%s\" \"%s\\src\" \"%s\\empty\" \"%s\\cache\" \"%s\\work\" \"%s\\bare.git\"",
             base, base, base, base, base, base, base);
#else
    snprintf(base_buf, sizeof base_buf, "/tmp/jbocc_pkg_test");
    const char *base = base_buf;
    char cmd[512];
    snprintf(cmd, sizeof cmd, "rm -rf %s && mkdir -p %s/src %s/empty %s/cache %s/work %s/bare.git",
             base, base, base, base, base, base);
#endif
    fprintf(stderr, "step: mkdir %s\n", base); fflush(stderr);
    CHECK(system(cmd) == 0);
    fprintf(stderr, "step: mkdir ok\n"); fflush(stderr);
    char p_buf[320];
    snprintf(p_buf, sizeof p_buf, "%s/src/main.jbo", base);
    fprintf(stderr, "step: write main.jbo\n"); fflush(stderr);
    write_file_str(p_buf, "cusku lu \"hi\" li'u.\n");

    JboPkgManifest *mp = calloc(1, sizeof *mp); CHECK(mp != NULL);
    char err[256];

    fprintf(stderr, "step: load valid.json\n"); fflush(stderr);
    /* Valid manifest: free-form decorative version, non-email author warning, object dep */
    snprintf(p_buf, sizeof p_buf, "%s/valid.json", base); write_file_str(p_buf,
        "{\n"
        "  \"name\": \"demo-app\",\n"
        "  \"author\": \"Not An Email\",\n"
        "  \"version\": \"v0.9.0-whatever-label\",\n"
        "  \"dependencies\": { \"github.com/example-org/widgets\": { \"branch\": \"dev\", \"version\": \"decorative\" } },\n"
        "  \"outputs\": [\n"
        "    { \"name\": \"demo-app\", \"type\": \"program\", \"sources\": [\"src/main.jbo\"], \"c_libs\": [\"m\"] },\n"
        "    { \"name\": \"demo-lib\", \"type\": \"library\", \"sources\": [\"src\"] },\n"
        "    { \"name\": \"run-it\",   \"type\": \"script\",  \"sources\": [\"src/main.jbo\"] },\n"
        "    { \"name\": \"gen\",      \"type\": \"shell\",   \"command\": \"echo ok\" }\n"
        "  ]\n"
        "}\n");
    CHECK((snprintf(p_buf, sizeof p_buf, "%s/valid.json", base), jbo_pkg_load_manifest(p_buf, mp, err, sizeof err)) == 1);
    CHECK(mp->noutputs == 4 && mp->ndeps == 1 && mp->nwarnings == 1);
    CHECK(!strcmp(mp->deps[0].branch, "dev") && mp->deps[0].checkout[0] == 0);

    /* Manifest without version at all is allowed (version is decoration only) */
    snprintf(p_buf, sizeof p_buf, "%s/no_ver.json", base); write_file_str(p_buf,
        "{\"name\":\"ok\",\"author\":\"a@b.com\",\"outputs\":[{\"name\":\"s\",\"type\":\"shell\",\"command\":\"echo x\"}]}");
    CHECK((snprintf(p_buf, sizeof p_buf, "%s/no_ver.json", base), jbo_pkg_load_manifest(p_buf, mp, err, sizeof err)) == 1);

    /* Reject bad slug */
    snprintf(p_buf, sizeof p_buf, "%s/bad_name.json", base); write_file_str(p_buf,
        "{\"name\":\"Bad_Name\",\"author\":\"a@b.com\",\"version\":\"0.9.0\",\"outputs\":[{\"name\":\"s\",\"type\":\"shell\",\"command\":\"echo x\"}]}");
    CHECK((snprintf(p_buf, sizeof p_buf, "%s/bad_name.json", base), jbo_pkg_load_manifest(p_buf, mp, err, sizeof err)) == 0);

    /* Reject empty directory in sources */
    snprintf(p_buf, sizeof p_buf, "%s/empty_dir.json", base); write_file_str(p_buf,
        "{\"name\":\"ok\",\"author\":\"a@b.com\",\"version\":\"0.9.0\",\"outputs\":[{\"name\":\"p\",\"type\":\"program\",\"sources\":[\"empty\"]}]}");
    CHECK((snprintf(p_buf, sizeof p_buf, "%s/empty_dir.json", base), jbo_pkg_load_manifest(p_buf, mp, err, sizeof err)) == 0);

    /* Reject missing source file */
    snprintf(p_buf, sizeof p_buf, "%s/missing_src.json", base); write_file_str(p_buf,
        "{\"name\":\"ok\",\"author\":\"a@b.com\",\"version\":\"0.9.0\",\"outputs\":[{\"name\":\"p\",\"type\":\"program\",\"sources\":[\"nope.jbo\"]}]}");
    CHECK((snprintf(p_buf, sizeof p_buf, "%s/missing_src.json", base), jbo_pkg_load_manifest(p_buf, mp, err, sizeof err)) == 0);

    /* Reject unknown output type */
    snprintf(p_buf, sizeof p_buf, "%s/bad_type.json", base); write_file_str(p_buf,
        "{\"name\":\"ok\",\"author\":\"a@b.com\",\"version\":\"0.9.0\",\"outputs\":[{\"name\":\"p\",\"type\":\"wasm\",\"sources\":[\"src/main.jbo\"]}]}");
    CHECK((snprintf(p_buf, sizeof p_buf, "%s/bad_type.json", base), jbo_pkg_load_manifest(p_buf, mp, err, sizeof err)) == 0);

    /* 6. Offline git clone + branch/checkout + ancestry check + jbo.lock */
    int git_rc = system("command -v git >/dev/null 2>&1");
    if (git_rc == 0) {
#ifndef _WIN32
        /* Permit the test's intentionally bare fixture.  Newer Git releases
           may default safe.bareRepository to "explicit", which rejects bare
           repositories discovered outside a GIT_DIR/GIT_WORK_TREE setting. */
        setenv("GIT_CONFIG_COUNT", "1", 1);
        setenv("GIT_CONFIG_KEY_0", "safe.bareRepository", 1);
        setenv("GIT_CONFIG_VALUE_0", "all", 1);
#endif
#ifndef _WIN32
        setenv("JBO_PKG_CACHE", "/tmp/jbocc_pkg_test/cache", 1);
        CHECK(system("git init --bare /tmp/jbocc_pkg_test/bare.git >/dev/null 2>&1 && git -C /tmp/jbocc_pkg_test/bare.git symbolic-ref HEAD refs/heads/main") == 0);
        CHECK(system("git init /tmp/jbocc_pkg_test/work >/dev/null 2>&1") == 0);
        snprintf(p_buf, sizeof p_buf, "%s/work/jbo.package.json", base); write_file_str(p_buf,
            "{\"name\":\"sample-lib\",\"author\":\"dev@jbo.org\",\"version\":\"anything\",\"outputs\":[{\"name\":\"s\",\"type\":\"shell\",\"command\":\"echo dep\"}]}");
        CHECK(system("cd /tmp/jbocc_pkg_test/work && git config user.email t@t.com && git config user.name t && git add . && git commit -m c1 >/dev/null 2>&1 && git remote add origin file:///tmp/jbocc_pkg_test/bare.git && git push -u origin HEAD:main >/dev/null 2>&1") == 0);

        char c1_sha[64] = {0};
        FILE *pp = popen("git -C /tmp/jbocc_pkg_test/work rev-parse HEAD", "r");
        CHECK(pp && fgets(c1_sha, sizeof c1_sha, pp));
        pclose(pp);
        size_t sl = strlen(c1_sha);
        while (sl && (c1_sha[sl-1] == '\n' || c1_sha[sl-1] == '\r')) c1_sha[--sl] = 0;

        /* Second commit on main */
        snprintf(p_buf, sizeof p_buf, "%s/work/extra.txt", base); write_file_str(p_buf, "v2\n");
        CHECK(system("cd /tmp/jbocc_pkg_test/work && git add . && git commit -m c2 >/dev/null 2>&1 && git push origin HEAD:main >/dev/null 2>&1") == 0);

        /* Fetch default main latest */
        char local_dir[512], sha[64];
        CHECK(jbo_pkg_fetch_dep("github.com/jbo-org/sample-lib", "main", "",
                                "file:///tmp/jbocc_pkg_test/bare.git",
                                local_dir, sizeof local_dir, sha, sizeof sha,
                                err, sizeof err) == 1);
        CHECK(strlen(sha) >= 7 && strcmp(sha, c1_sha) != 0);

        /* Fetch explicit earlier commit on main */
        CHECK(jbo_pkg_fetch_dep("github.com/jbo-org/sample-lib", "main", c1_sha,
                                "file:///tmp/jbocc_pkg_test/bare.git",
                                local_dir, sizeof local_dir, sha, sizeof sha,
                                err, sizeof err) == 1);
        CHECK(!strcmp(sha, c1_sha));

        /* Reject bogus checkout not on branch */
        CHECK(jbo_pkg_fetch_dep("github.com/jbo-org/sample-lib", "main", "0000000000000000000000000000000000000000",
                                "file:///tmp/jbocc_pkg_test/bare.git",
                                local_dir, sizeof local_dir, sha, sizeof sha,
                                err, sizeof err) == 0);

        CHECK(jbo_pkg_write_lock("/tmp/jbocc_pkg_test/jbo.lock", mp) == 1);
#endif
    }

#ifdef _WIN32
    snprintf(cmd, sizeof cmd, "rmdir /s /q \"%s\" 2>nul", base);
    CHECK(system(cmd) == 0);
#else
    CHECK(system("rm -rf /tmp/jbocc_pkg_test") == 0);
#endif
    printf("test_pkg PASSED\n");
    return 0;
}
