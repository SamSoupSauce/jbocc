#ifndef LOJBAN_TYPES_H
#define LOJBAN_TYPES_H

typedef enum {
    TY_I8 = 0,
    TY_I16,
    TY_I32,
    TY_I64,
    TY_U8,
    TY_U16,
    TY_U32,
    TY_U64,
    TY_F32,
    TY_F64,
    TY_BOOL,
    TY_STR,
    TY_VOID,
    TY_ANY,
    TY_TYPE,
    TY_COUNT
} TypeKind;

int type_parse(const char *word);
const char *type_name(int kind);
int type_is_numeric(int kind);
int type_is_primitive(int kind);
int type_is_int(int kind);
int type_is_signed(int kind);
const char *type_check_and_cast(int kind, double in, int in_bool, double *out);

#endif
