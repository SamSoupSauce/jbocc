#ifndef LOJBAN_SEGMENT_H
#define LOJBAN_SEGMENT_H

/*
 * Declarative file-scoped platform segmentation (RFC-010 §6).
 *
 * Canonical Lojban:   pagbu kampu | pagbu x64 | pagbu [arm32, arm64]
 * English (-il en):   segment any | segment x64 | segment [arm32, arm64]
 *
 * Every file implicitly starts in `segment any` (active = 1).
 * Scalar matches the current compilation target by equality; array matches
 * by membership. Nonmatching bodies are skipped before semantic analysis,
 * code generation, and dependency resolution.
 */

void segment_reset(void);
int segment_is_active(void);
int segment_is_stmt(const char *line);
const char *segment_stmt(const char *line, const char *target);

#endif
