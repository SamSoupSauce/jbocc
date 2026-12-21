#ifndef LOJBAN_LANG_H
#define LOJBAN_LANG_H

/* Select input token language: NULL/"jbo" (default), "en" (built-in), or path to .json file. */
const char *lang_select(const char *spec);
int lang_is_default(void);
/* Rewrite already-lowercased, comment-stripped source text into canonical Lojban tokens.
   Caller must free() the returned buffer. Returns NULL on OOM. */
char *lang_rewrite_source(const char *input);

#endif
