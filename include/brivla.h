#pragma once
/* A brivla is a predicate word. A selbri can contain multiple words. */
enum BrivlaClass { GISMU, LUJVO, FUHIVLA };
enum Predicate {
    PRAMI, PENDO, NELCI, CITKA,
    DUNDA, ZVATI, PONSE, DJUNO, ZGANA, TAVLA,
    BASE
};
extern const char *verbs[BASE];
enum {
    POSITIVE = BASE + BASE * BASE,
    POLARITY_STRIDE = POSITIVE,
    SCALE_STRIDE = 2 * POSITIVE,
    CONV_STRIDE = 4 * SCALE_STRIDE,
    RELATIONS = 4 * CONV_STRIDE
};
