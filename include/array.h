#ifndef LOJBAN_ARRAY_H
#define LOJBAN_ARRAY_H

#include <stddef.h>
#include <stdint.h>

enum ArrayType { ARR_NUM = 0, ARR_STR = 1, ARR_BOOL = 2 };

enum { MAX_ARRAYS = 128, MAX_ARRAY_LEN = 4096, MAX_ARRAY_STR = 128 };
enum { TY_ARRAY_BASE = 200 };

int array_exists(const char *name);
int array_get_type(const char *name);
int array_get_elem_kind(const char *name);
size_t array_get_len(const char *name);
uint64_t array_get_ptr(const char *name);
size_t array_get_cap(const char *name);
int array_create_anon(int elem_kind, size_t len, char *out_name, size_t cap);
const char *array_extend(const char *dst_name, const char *src_name, size_t *out_len);
const char *array_get_elem_num(const char *name, size_t idx, double *out_num, int *out_kind);
const char *array_sized_method(const char *name, const char *method,
                               const double *args, size_t nargs,
                               double *out_num, int *out_kind);
const char *array_decl(const char *line, size_t depth);
const char *array_assign(const char *name, const char *idx_expr, const char *val_expr, size_t depth);
const char *array_read(const char *name, const char *idx_expr, size_t depth,
                       int *out_type, double *out_num, const char **out_str);
const char *array_len_stmt(const char *name, size_t *out_len);
int array_is_stmt(const char *line);
const char *array_stmt(const char *line, size_t depth);

#endif
