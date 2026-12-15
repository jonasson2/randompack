// -*- C -*-
// TimeDistributions.c: time distributions (ns/value), double and float.

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "getopt.h"

#include "TimeUtil.h"
#include "Util.h"
#include "randompack.h"
#include "randompack_config.h"
#include "printX.h"

static void print_engines(void) {
  int n = 0;
  int elen = 0;
  int dlen = 0;
  if (!randompack_engines(0, 0, &n, &elen, &dlen) || n <= 0 || elen <= 0 ||
      dlen <= 0) {
    printf("  (no engines available)\n");
    return;
  }
  char *names = malloc((size_t)n*(size_t)elen);
  char *descs = malloc((size_t)n*(size_t)dlen);
  if (!names || !descs) {
    free(names);
    free(descs);
    printf("  (allocation failed)\n");
    return;
  }
  if (!randompack_engines(names, descs, &n, &elen, &dlen)) {
    free(names);
    free(descs);
    printf("  (engine listing unavailable)\n");
    return;
  }
  int width = elen - 1;
  for (int i = 0; i < n; i++) {
    printf("  %-*s  %s\n", width, names + i*elen, descs + i*dlen);
  }
  free(names);
  free(descs);
}

static void print_help(void) {
  printf("TimeDistributions — time distributions (ns/value), double and float\n");
  printf("Usage: TimeDistributions [options]\n\n");
  printf("Options:\n");
  printf("  -h            Show this help message\n");
  printf("  -e engine     RNG engine (default x256++simd)\n");
  printf("  -t seconds    Benchmark time per distribution (default 0.2)\n");
  printf("  -w seconds    CPU warmup time before timing (default 0.1)\n");
  printf("  -c chunk      Chunk size (values per call, default 4096)\n");
  printf("  -s seed       Fixed RNG seed (default random seed per distribution)\n");
  printf("  -d digits     Decimal places for ns output (default 2)\n");
  printf("  -b            Use Randompack's bit-exact mode\n\n");
  printf("Engines:\n");
  print_engines();
  printf("\nNotes:\n");
  printf("  Parameters are fixed to representative values.\n");
}

static bool get_options(int argc, char **argv, char **engine, double *bench_time,
                        double *warmup_time, int *chunk, int *seed,
                        bool *have_seed, int *digits, bool *bitexact,
                        bool *help) {
  opterr = 0;
  optind = 1;
  int opt;
  *engine = "x256++simd";
  *bench_time = 0.2;
  *warmup_time = 0.1;
  *chunk = 4096;
  *seed = 0;
  *have_seed = false;
  *digits = 2;
  *bitexact = false;
  *help = false;
  while ((opt = getopt(argc, argv, "he:t:w:c:s:d:b")) != -1) {
    switch (opt) {
      case 'h':
        *help = true;
        return true;
      case 'e':
        *engine = optarg;
        break;
      case 't':
        *bench_time = atof(optarg);
        if (*bench_time <= 0)
          return false;
        break;
      case 'w':
        *warmup_time = atof(optarg);
        if (*warmup_time < 0)
          return false;
        break;
      case 'c':
        *chunk = atoi(optarg);
        if (*chunk <= 0)
          return false;
        break;
      case 's':
        *seed = atoi(optarg);
        *have_seed = true;
        break;
      case 'd':
        *digits = atoi(optarg);
        if (*digits < 0)
          return false;
        break;
      case 'b':
        *bitexact = true;
        break;
      default:
        return false;
    }
  }
  if (optind < argc)
    return false;
  return true;
}

typedef double (*distribution_timer)(int chunk, double bench_time, double params[3],
                                     randompack_rng *rng);

typedef struct {
  char *name;
  distribution_timer time_double;
  distribution_timer time_float;
  double params[3];
} dist_spec;

static volatile double last_draw;

// Specialize the timing loop so each iteration calls the sampler directly.
#define DEFINE_TIMER(type, name, sample)                                          \
static double bench_##name(int chunk, double bench_time, double params[3],        \
                          randompack_rng *rng) {                                  \
  type *buf;                                                                      \
  type p1 = params[0], p2 = params[1], p3 = params[2];                            \
  (void)p1; (void)p2; (void)p3;                                                   \
  size_t len = chunk;                                                             \
  TEST_ALLOC(buf, len);                                                           \
  int reps = maxi(1, 1000000/chunk);                                              \
  int64_t calls = 0;                                                              \
  uint64_t start = clock_nsec();                                                  \
  uint64_t deadline = start + (uint64_t)(bench_time*1e9);                         \
  uint64_t end;                                                                   \
  do {                                                                            \
    for (int i = 0; i < reps; i++)                                                \
      ASSERT(sample);                                                             \
    calls += reps;                                                                \
    end = clock_nsec();                                                           \
  } while (end < deadline);                                                       \
  last_draw = buf[len-1];                                                         \
  FREE(buf);                                                                      \
  return (end-start)/((double)calls*chunk);                                       \
}

#define DEFINE_TIMERS(name, ...)                                                  \
  DEFINE_TIMER(double, name, randompack_##name(buf, len, __VA_ARGS__))            \
  DEFINE_TIMER(float, name##f, randompack_##name##f(buf, len, __VA_ARGS__))

DEFINE_TIMERS(u01, rng)
DEFINE_TIMERS(unif, p1, p2, rng)
DEFINE_TIMERS(norm, rng)
DEFINE_TIMERS(normal, p1, p2, rng)
DEFINE_TIMERS(exp, p1, rng)
DEFINE_TIMERS(lognormal, p1, p2, rng)
DEFINE_TIMERS(skew_normal, p1, p2, p3, rng)
DEFINE_TIMERS(gumbel, p1, p2, rng)
DEFINE_TIMERS(pareto, p1, p2, rng)
DEFINE_TIMERS(gamma, p1, p2, rng)
DEFINE_TIMERS(beta, p1, p2, rng)
DEFINE_TIMERS(chi2, p1, rng)
DEFINE_TIMERS(t, p1, rng)
DEFINE_TIMERS(f, p1, p2, rng)
DEFINE_TIMERS(weibull, p1, p2, rng)

#undef DEFINE_TIMERS
#undef DEFINE_TIMER

static void set_seed(randompack_rng *rng, int seed, bool have_seed, bool bitexact) {
  bool ok;
  if (have_seed)
    ok = randompack_seed(seed, 0, 0, rng);
  else
    ok = randompack_randomize(rng);
  ASSERT(ok);
  if (bitexact) {
    ok = randompack_bitexact(rng, true);
    ASSERT(ok);
  }
}

int main(int argc, char **argv) {
  char *engine;
  double bench_time;
  double warmup_time;
  int chunk, seed, digits;
  bool have_seed;
  bool bitexact;
  bool help;
  if (!get_options(argc, argv, &engine, &bench_time, &warmup_time, &chunk,
      &seed, &have_seed, &digits, &bitexact, &help) || help) {
    print_help();
    return help ? 0 : 1;
  }
  randompack_rng *rngd = randompack_create(engine);
  randompack_rng *rngf = randompack_create(engine);
  randompack_rng *rngd_fast = bitexact ? randompack_create(engine) : 0;
  if (!rngd || !rngf || (bitexact && !rngd_fast)) {
    fprintf(stderr, "randompack_create failed: %s\n", engine);
    if (rngd)
      randompack_free(rngd);
    if (rngf)
      randompack_free(rngf);
    if (rngd_fast)
      randompack_free(rngd_fast);
    return 1;
  }
  if (bitexact) {
    if (!randompack_bitexact(rngd, true) ||
        !randompack_bitexact(rngf, true)) {
      fprintf(stderr, "randompack_bitexact failed\n");
      randompack_free(rngd);
      randompack_free(rngf);
      randompack_free(rngd_fast);
      return 1;
    }
  }
  warmup_cpu(warmup_time);
#define DIST(name, label, ...) { label, bench_##name, bench_##name##f, { __VA_ARGS__ } }
  dist_spec dists[] = {
    DIST(u01,         "u01",               0),
    DIST(unif,        "unif(2,5)",         2, 5),
    DIST(norm,        "norm",              0),
    DIST(normal,      "normal(2,3)",       2, 3),
    DIST(exp,         "exp(1)",            1),
    DIST(exp,         "exp(2)",            2),
    DIST(lognormal,   "lognormal(0,1)",    0, 1),
    DIST(skew_normal, "skew-normal(0,1,5)", 0, 1, 5),
    DIST(gumbel,      "gumbel(0,1)",       0, 1),
    DIST(pareto,      "pareto(1,2)",       1, 2),
    DIST(gamma,       "gamma(2,3)",        2, 3),
    DIST(gamma,       "gamma(0.5,2)",      0.5, 2),
    DIST(beta,        "beta(2,5)",         2, 5),
    DIST(chi2,        "chi2(5)",           5),
    DIST(t,           "t(10)",             10),
    DIST(f,           "F(5,10)",           5, 10),
    DIST(weibull,     "weibull(2,3)",      2, 3),
    DIST(weibull,     "weibull(3,4)",      3, 4),
  };
#undef DIST
  printf("engine:           %s\n", engine);
  printf("time per value:   ns/value\n");
  printf("warmup_time:      %.3f s\n", warmup_time);
  printf("bench_time:       %.3f s per distribution\n", bench_time);
  printf("chunk:            %d\n\n", chunk);
  if (bitexact)
    printf("%-18s %8s %8s %7s %8s\n",
      "Distribution", "bitexact", "fast", "ratio", "float");
  else
    printf("%-18s %8s %8s\n", "Distribution", "double", "float");
  for (int i = 0; i < LEN(dists); i++) {
    dist_spec *dist = &dists[i];
    set_seed(rngd, seed, have_seed, bitexact);
    set_seed(rngf, seed, have_seed, bitexact);
    double nsd = dist->time_double(chunk, bench_time, dist->params, rngd);
    double nsf = dist->time_float(chunk, bench_time, dist->params, rngf);
    double nsd_fast = 0;
    if (bitexact) {
      set_seed(rngd_fast, seed, have_seed, false);
      nsd_fast = dist->time_double(chunk, bench_time, dist->params, rngd_fast);
    }
    printf("%-18s", dist->name);
    if (bitexact)
      printf(" %8.*f %8.*f %7.2f %8.*f\n",
        digits, nsd, digits, nsd_fast, nsd_fast > 0 ? nsd/nsd_fast : 0,
        digits, nsf);
    else
      printf(" %8.*f %8.*f\n", digits, nsd, digits, nsf);
  }
  randompack_free(rngd);
  randompack_free(rngf);
  if (rngd_fast)
    randompack_free(rngd_fast);
  return 0;
}
