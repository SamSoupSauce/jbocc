#pragma once
/* SE exchanges x1 with x2, x3, x4 or x5 respectively. */
enum SE { SE_SE, SE_TE, SE_VE, SE_XE, SE_COUNT };
static const char *conversion[] = {"se","te","ve","xe"};
/* NAhE: affirmative, other than, neutral midpoint, opposite. */
enum NAhE { JEhA, NAhE_OTHER, NOhE, TOhE, SCALE_COUNT };
static const char *scalar[] = {"je'a","na'e","no'e","to'e"};
/* NA: contradictory negation or affirmation of the bridi. */
enum NA { NA_NEGATE, JAhA, NA_COUNT };
static const char *polarity[] = {"na","ja'a"};
