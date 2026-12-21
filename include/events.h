#ifndef LOJBAN_EVENTS_H
#define LOJBAN_EVENTS_H

#include <stddef.h>

/*
 * Native typed event handling (JB-OCC-EVENT-001):
 *   fasnu/event <name> [sepi/expects <p> du/is <t> (e|je/and <p> du/is <t>)*]
 *   ca/when <name> [cpacu/receives <p> (e|je/and <p>)*] gasnu/does ... fanmo ca/end when
 *   mrilu/emit <name> [be/with <v> (e|je/and <v>)*] [denpa/deferred]
 *   mrilu .drain
 */

void event_reset(void);
int in_event_handler(void);
int event_is_stmt(const char *line);
const char *event_stmt(const char *line, size_t depth);
void event_scope_leave(size_t level);
const char *event_drain(size_t depth);

#endif
