/* The errors of the mathematical functions that count with SSE2 (pow_pentium4, floor_pentium4): asks _matherr, sets errno, puts the result in its place. Those that count on the x87 have fpexcept.c for it.
   Written from the library's instructions. The names are those of the library, but for the macros. */
#include <math.h>
#include <errno.h>

/* Numbers by their bits, the lower half of a double first; of each, but for BIG, the positive and the negative. Nothing here uses them;
   we guess that the source had them for the functions of float and long double, which are switched off in this library. */
static const unsigned int INF[4] = { 0x00000000, 0x7ff00000, 0x00000000, 0xfff00000 };
static const unsigned int BIG[4] = { 0x00000000, 0x7fe00000, 0x00000000, 0x00200000 };  /* 2 to the power 1023, 2 to the power -1021 */
static const unsigned int ZERO[4] = { 0x00000000, 0x00000000, 0x00000000, 0x80000000 };
static const unsigned int INF_32[2] = { 0x7f800000, 0xff800000 };       /* the same for float */
static const unsigned int NAN_32[2] = { 0x7fc00000, 0xffc00000 };
static const unsigned int ZERO_32[2] = { 0x00000000, 0x80000000 };
static const float libm_largef[2] = { 1.0e30f, -1.0e30f };
static const float libm_smallf[2] = { 1.0e-30f, -1.0e-30f };
static const double libm_small[2] = { 1.0e-300, -1.0e-300 };

int(__cdecl *_pmatherr)(struct _exception *exc) = _matherr;

/* What went wrong, in which function. The library's own list has 182 of them (its records for the debugger have it whole): the same again for long double (logl_zero ...) and for float (logf_zero ...), and for
   more functions. That is where the gaps come from; here are those that this file knows. */
typedef enum {
    log_zero = 2, log_negative = 3,
    log10_zero = 8, log10_negative = 9,
    exp_overflow = 14, exp_underflow = 15,
    pow_overflow = 24, pow_underflow = 25, pow_zero_to_zero = 26, pow_zero_to_negative = 27, pow_neg_to_non_integer = 28, pow_nan_to_zero = 29,
    exp2_overflow = 161, exp2_underflow = 162,
    exp10_overflow = 166,
    log2_zero = 170, log2_negative = 171,
    log_nan = 1000, log10_nan = 1001, exp_nan = 1002, atan_nan = 1003, ceil_nan = 1004, floor_nan = 1005, pow_nan = 1006, modf_nan = 1007
} error_types;

/* arg1, arg2, retval: where the arguments and the result stand; all are doubles here. The caller has put a result there already (infinite, no number, 0 ...); _matherr may change it.
   Raises no exception, because the SSE2 routines are only used while all are switched off (NEEDS_SSE2, crtmath.inc) */
void __cdecl __libm_error_support(void *arg1, void *arg2, void *retval, error_types input_tag)
{
    struct _exception exc;
    char unused[8];                             /* STAND-IN: nothing uses it. The library's function guards its stack (/GS), and our compiler does that only for a function that has an array of characters among its
                                                   variables, of 5 bytes or more; struct _exception has none. So the original must have had something of this kind, our conclusion. What it was the bytes do
                                                   not say: with 5, 8 or 100 bytes they are the same */

/* Each case is written out whole; the compiler joins the ends that are alike. */
#define ARG1 (*(double *)arg1)
#define ARG2 (*(double *)arg2)
#define RETVAL (*(double *)retval)
#define ASK_MATHERR (exc.arg1 = ARG1, exc.arg2 = ARG2, exc.retval = RETVAL, _pmatherr(&exc))
#define TELL(kind, function, number) \
    exc.type = kind; \
    exc.name = function; \
    if (!ASK_MATHERR) \
        errno = number; \
    RETVAL = exc.retval; \
    break
#define TELL_QUIETLY(kind, function)            /* no error for errno */ \
    exc.type = kind; \
    exc.name = function; \
    ASK_MATHERR; \
    RETVAL = exc.retval; \
    break
#define TELL_NAN(function)                      /* the argument was no number, and that is the result */ \
    RETVAL = ARG1; \
    TELL(_DOMAIN, function, EDOM)

    switch (input_tag) {
    case log_zero:                      TELL(_SING, "log", ERANGE);
    case log2_zero:                     TELL(_SING, "log2", ERANGE);
    case log10_zero:                    TELL(_SING, "log10", ERANGE);
    case log_negative:                  TELL(_DOMAIN, "log", EDOM);
    case log2_negative:                 TELL(_DOMAIN, "log2", EDOM);
    case log10_negative:                TELL(_DOMAIN, "log10", EDOM);
    case exp_overflow:                  TELL(_OVERFLOW, "exp", ERANGE);
    case exp2_overflow:                 TELL(_OVERFLOW, "exp2", ERANGE);
    case exp10_overflow:                TELL(_OVERFLOW, "exp10", ERANGE);
    case exp_underflow:                 TELL_QUIETLY(_UNDERFLOW, "exp");
    case exp2_underflow:                TELL(_UNDERFLOW, "exp2", ERANGE);
    case pow_overflow:                  TELL(_OVERFLOW, "pow", ERANGE);
    case pow_underflow:                 TELL_QUIETLY(_UNDERFLOW, "pow");
    case pow_zero_to_zero:
        RETVAL = 1.0;
        break;
    case pow_zero_to_negative:          TELL(_SING, "pow", ERANGE);
    case pow_neg_to_non_integer:        TELL(_DOMAIN, "pow", EDOM);
    case pow_nan_to_zero:               TELL_NAN("pow");
    case pow_nan:                       TELL(_DOMAIN, "pow", EDOM);     /* the only one here that keeps the caller's result: with two arguments it is not said which one is no number (our guess) */
    case log_nan:                       TELL_NAN("log");
    case log10_nan:                     TELL_NAN("log10");
    case exp_nan:                       TELL_NAN("exp");
    case atan_nan:                      TELL_NAN("atan");
    case ceil_nan:                      TELL_NAN("ceil");
    case floor_nan:                     TELL_NAN("floor");
    case modf_nan:                      TELL_NAN("modf");
    }
}
