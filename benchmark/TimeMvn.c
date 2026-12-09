// Time the MVN API with and without reusing its covariance factor.
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "getopt.h"
#include "randompack.h"
#include "randompack_config.h"
#include "TimeUtil.h"
#include "Util.h"

typedef enum { FACTOR, REUSE, DRAW } mvn_operation;

typedef struct {
  int d, n, rank;
  char *layout, *engine;
  double seconds;
  double *Sigma, *L, *X, *mu;
} mvn_benchmark;

static void usage(FILE *out) {
  fprintf(out, "Usage: TimeMvn [-d dimension] [-n vectors] [-r rank] [-l N|T|R]\n"
    "               [-e engine] [-t seconds] [-h]\n"
    "Defaults: dimension 64, 1024 vectors per call, full rank, layout T,\n"
    "          engine x256++simd, 0.15 seconds per measurement.\n"
    "Reports median times over three measurements and the bitexact/default ratio.\n");
}

static int positive_int(char *s) {
  char *end;
  errno = 0;
  long value = strtol(s, &end, 10);
  if (errno || *end || value < 1 || value > INT_MAX) return 0;
  return (int)value;
}

static void set_inputs(mvn_benchmark *b) {
  int d = b->d, rank = b->rank;
  bool singular = rank < d;
  for (int j = 0; j < d; j++) {
    b->mu[j] = (j%5 - 2)*0.125;
    for (int i = 0; i < d; i++) {
      // A zero first coordinate forces the pivoted path for singular cases.
      // Duplicate coordinates of an equicorrelated rank-by-rank covariance.
      double value = 0;
      if (!singular || (i > 0 && j > 0)) {
        int ri = singular ? (i - 1)%rank : i;
        int rj = singular ? (j - 1)%rank : j;
        value = ri == rj ? 1 : 0.25;
      }
      b->Sigma[i + j*d] = value;
    }
  }
}

static bool mvn_call(mvn_benchmark *b, mvn_operation op, randompack_rng *rng) {
  int ldX = b->layout[0] == 'N' ? b->n : b->d;
  if (op == FACTOR) {
    return randompack_mvn(b->layout, 0, b->Sigma, b->d, 0, 0, 0, b->L, rng);
  }
  return randompack_mvn(b->layout, b->mu, op == DRAW ? b->Sigma : 0,
    b->d, b->n, b->X, ldX, b->L, rng);
}

static double time_mvn(mvn_benchmark *b, mvn_operation op, randompack_rng *rng) {
  uint64_t start = clock_nsec();
  if (!mvn_call(b, op, rng)) return -1;
  uint64_t warmup = clock_nsec() - start;
  int batch = (int)(200000/(warmup + 1));
  batch = mini(maxi(batch, 1), 128);
  uint64_t calls = 0, elapsed;
  start = clock_nsec();
  do {
    for (int i = 0; i < batch; i++) {
      if (!mvn_call(b, op, rng)) return -1;
    }
    calls += batch;
    elapsed = clock_nsec() - start;
  } while (elapsed < b->seconds*1e9);
  return elapsed/(1000.0*calls);
}

static double median(double a[]) {
  return fmax(fmin(a[0], a[1]), fmin(fmax(a[0], a[1]), a[2]));
}

static bool benchmark(mvn_benchmark *b, randompack_rng *rng) {
  char *names[] = {"Factor only", "Draw using factor", "Factor and draw"};
  printf("dimension %d, rank %d, %d vectors/call, layout %s, engine %s, seed 123\n",
    b->d, b->rank, b->n, b->layout, b->engine);
  printf("%-19s %12s %12s %12s\n", "us/call", "default", "bitexact", "ratio");
  warmup_cpu(0.1);
  for (int op = FACTOR; op <= DRAW; op++) {
    double times[2][3];
    for (int trial = 0; trial < 3; trial++) {
      for (int m = 0; m < 2; m++) {
        int exact = (trial + m)%2;
        if (!randompack_bitexact(rng, exact != 0)) return false;
        if (op == REUSE && !mvn_call(b, FACTOR, rng)) return false;
        if (!randompack_seed(123, 0, 0, rng)) return false;
        times[exact][trial] = time_mvn(b, op, rng);
        if (times[exact][trial] < 0) return false;
      }
    }
    double fast = median(times[0]), exact = median(times[1]);
    printf("%-19s %12.3f %12.3f %11.2fx\n", names[op], fast, exact, exact/fast);
  }
  return true;
}

int main(int argc, char **argv) {
  mvn_benchmark b = {.d = 64, .n = 1024, .layout = "T",
    .engine = "x256++simd", .seconds = 0.15};
  int opt;
  while ((opt = getopt(argc, argv, "hd:n:r:l:e:t:")) != -1) {
    char *end;
    switch (opt) {
      case 'h': usage(stdout); return 0;
      case 'd': b.d = positive_int(optarg); break;
      case 'n': b.n = positive_int(optarg); break;
      case 'r':
        b.rank = positive_int(optarg);
        if (!b.rank) goto bad_options;
        break;
      case 'l': b.layout = optarg; break;
      case 'e': b.engine = optarg; break;
      case 't':
        b.seconds = strtod(optarg, &end);
        if (*end || !isfinite(b.seconds) || b.seconds <= 0) goto bad_options;
        break;
      default: goto bad_options;
    }
  }
  if (!b.rank) b.rank = b.d;
  if (optind < argc || b.d < 1 || b.n < 1 || b.rank > b.d
      || b.d > INT_MAX/b.d || b.n > INT_MAX/b.d
      || !strchr("NTR", b.layout[0]) || !b.layout[0] || b.layout[1]) goto bad_options;
  bool ok = false;
  randompack_rng *rng = randompack_create(b.engine);
  if (!rng || randompack_last_error(rng)) goto finish;
  if (!ALLOC(b.Sigma, b.d*b.d) || !ALLOC(b.L, b.d*b.d) || !ALLOC(b.mu, b.d)
      || !ALLOC(b.X, (size_t)b.d*b.n)) goto finish;
  set_inputs(&b);
  ok = benchmark(&b, rng);
 finish:
  if (!ok) {
    char *error = rng ? randompack_last_error(rng) : 0;
    fprintf(stderr, "TimeMvn: %s\n", error ? error : "allocation failed");
  }
  FREE(b.Sigma);
  FREE(b.L);
  FREE(b.mu);
  FREE(b.X);
  if (rng) randompack_free(rng);
  return ok ? 0 : 1;
 bad_options:
  usage(stderr);
  return 1;
}
