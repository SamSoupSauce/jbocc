#pragma once
/* A brivla is a predicate word. A selbri can contain multiple words. */
enum BrivlaClass { GISMU, LUJVO, FUHIVLA };
enum Predicate { PRAMI, PENDO, NELCI, CITKA, BASE };
extern const char *verbs[BASE];
enum { POSITIVE = BASE + BASE * BASE, RELATIONS = 2 * POSITIVE };
