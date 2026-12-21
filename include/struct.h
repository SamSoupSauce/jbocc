#ifndef LOJBAN_STRUCT_H
#define LOJBAN_STRUCT_H

#include <stddef.h>

enum { TY_STRUCT_BASE = 100 };

void struct_init(void);
int in_struct(void);
int struct_is_stmt(const char *line);
const char *struct_stmt(const char *line, size_t depth);
const char *struct_get_field(const char *inst, const char *field,
                             int *out_kind, double *out_num, const char **out_str);

int struct_find_def_by_raw(const char *raw_dotted);
int struct_inst_def(const char *inst_name);
int struct_is_lerfu(const char *inst_name);
int struct_lerfu_def_id(void);
int struct_get_lerfu_str(const char *inst_name, char *out, size_t cap);
const char *struct_lerfu_method(const char *inst_name, const char *method,
                                const double *args, size_t nargs,
                                double *out_num, int *out_kind);
int struct_get_templates(int def_id, const int **out, size_t *count);
const char *struct_bind_alias(const char *alias_name, const char *target_inst);
void struct_unbind_alias(const char *alias_name);
const char *struct_alias_inst(const char *alias_name, const char *src_inst);
void struct_drop_inst(const char *name);
const char *struct_copy_inst(const char *dst_name, const char *src_name);
const char *struct_rebind(const char *lhs_name, const char *rhs_name, size_t depth);
const char *struct_bind_lerfu_ptr(const char *lhs_name, unsigned long long ptr, size_t depth);
int struct_get_refcount(const char *inst_name);
void struct_scope_leave(size_t level);
size_t struct_clean_def(int def_id);
size_t struct_free_inst(const char *inst_name);
unsigned long long struct_get_ptr(const char *inst_name);
size_t struct_type_live(int def_id);

#endif
