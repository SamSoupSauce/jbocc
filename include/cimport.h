#ifndef LOJBAN_CIMPORT_H
#define LOJBAN_CIMPORT_H

/* Parse a C header (using libclang when JBOCC_HAS_LIBCLANG is defined, or the
   built-in prototype parser otherwise), emit <out_prefix>.jbo wrapper, and
   optionally compile c_sources[] into <out_prefix>.a using cc + ar. */
int cimport_bind(const char *header_path,
                 const char **c_sources, int nsources,
                 const char *out_prefix);

#endif
