// -*- C -*-
// TestMvn.c — unit tests for randompack_mvn and multivariate normal logic

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <inttypes.h>
#include <string.h>

#include "xCheck.h"
#include "randompack.h"
#include "randompack_config.h"
#include "test_matrix_util.h"
#include "BlasGateway.h"
#include "test_util.h"    // create_seeded_rng, check_rng_clean, check_success, check_failure,
                         // mean/var helpers, almostEqual/almostZero, etc.
#include "printX.h"

extern int TESTVERBOSITY;

static void msg(char *message) {
  if (TESTVERBOSITY < 2) {
    (void)message;
    return;
  }
  printMsg("");
  printMsgUpper(message);
}

#if !defined(RANDOMPACK_BUILTIN_BLAS)
static void test_range(int m, int n, double A[], int k, double Y[]) {
  // True iff every column of the k × m Y is in the range of the m × n A
  double *B, *X, *R;
  int info;

  if (TESTVERBOSITY >= 4) {
    print3I("m, n, k", m, n, k);
    printM("A", A, m, n);
    printM("Y", Y, k, m);
  }

  TEST_ALLOC(B, n*n);
  TEST_ALLOC(X, n*k);
  TEST_ALLOC(R, m*k);

  syrk("Lower", "T", n, m, 1.0, A, m, 1.0, B, n);        // B := A'A
  gemm("T", "T", n, k, m, 1.0, A, m, Y, k, 0.0, X, n);   // X := A'Y'
  posv("Lower", n, k, B, n, X, n, &info);                // Solve (A'A)X = A'Y
  xCheck(info == 0);
  gemm("N", "N", m, k, n, 1.0, A, m, X, n, 0.0, R, m);   // R := AX

  if (TESTVERBOSITY >= 4) {
    printM("R", R, m, k);
    printM("Y", Y, k, m);
  }

  subtracttranspose(m, k, Y, k, R, m);
  xCheck(almostZero(R, m*k));

  FREE(R);
  FREE(X);
  FREE(B);
}
#endif

static void stdevs(double Sig[], double stds[], int n, int N) {
  for (int k=0, kk=0; k<n; k++, kk+=(n+1)) {
    stds[k] = sqrt(Sig[kk]/N);
  }
}

static bool ok8sig(double x[], double sig[], int n) {
  // return true iff |x[k]| ≤ 8·sig for all k
  for (int k=0; k<n; k++) {
    if (fabs(x[k]) > 8*sig[k]) return false;
  }
  return true;
}

static void check_cov(char *transp, int N, double Sig[], double X[],
                      randompack_rng *rng) {
  double C[16], Sms[4], Smsstd[4], Cmc[6], Cmcstd[6];
  int k, kk, ii, ij, jj;
  int ldX = (transp[0] == 'N') ? N : 4;

  bool ok = randompack_mvn(transp, 0, Sig, 4, N, X, ldX, 0, rng);
  check_success(ok, rng);

  if (transp[0] == 'N')
    cov("N", N, 4, X, C);
  else
    cov("T", 4, N, X, C);

  for (k=0; k<4; k++) {
    kk = k*5;
    Sms[k] = fabs(C[kk] - Sig[kk]);
    Smsstd[k] = Sig[kk]*sqrt(2.0/(N-1));
  }
  xCheck(ok8sig(Sms, Smsstd, 4));

  k = 0;
  for (int i=0; i<4; i++) {
    for (int j=0; j<i; j++) {
      ii = i + 4*i;
      ij = i + 4*j;
      jj = j + 4*j;
      Cmc[k] = fabs(C[ij] - Sig[ij]);
      Cmcstd[k] = sqrt((Sig[ii]*Sig[jj] + Sig[ij]*Sig[ij])/(N-1));
      k++;
    }
  }
  if (TESTVERBOSITY >= 3) {
    printV("Cmc", Cmc, 6);
    printV("Cmcstd", Cmcstd, 6);
  }
  xCheck(ok8sig(Cmc, Cmcstd, 6));
}

static void test_randnm(double Sig[], int rank) {
  if (rank == 4) msg("Positive definite sigma");
  if (rank < 4)  msg("Positive semidefinite sigma");

  int N = 10000, N1 = 10, N2 = 5;
  double mu[4] = {5, 10, 15, 20};
  double *X, *X1, *X2, *X3, LSig[16], S[16];
  double means[4], meanstd_N[4];
  bool ok;

  TEST_ALLOC(X,  N*4);
  TEST_ALLOC(X1, N1*4);
  TEST_ALLOC(X2, N1*4);
  TEST_ALLOC(X3, N1*4);

  if (TESTVERBOSITY >= 3) printM("Sig", Sig, 4, 4);

  stdevs(Sig, meanstd_N, 4, N); // Stddev of means

  msg("Check that singular Sig gives singular LSig");
  randompack_rng *rng = create_seeded_rng("x256++", 9);
  check_rng_clean(rng);
  ok = randompack_mvn("N", mu, Sig, 4, N1, X1, N1, LSig, rng);
  check_success(ok, rng);
  if (rank == 4) xCheck(LSig[15] > 0.0);
  else          xCheck(fabs(LSig[15]) < 1e-12);
  randompack_free(rng);

  msg("Check LSig·LSig' = Sig");
  laset("Upper", 4, 4, 0.0, 0.0, S, 4);
  syrk("Lower", "N", 4, 4, 1.0, LSig, 4, 0.0, S, 4);   // S := LSig*LSig'
  if (TESTVERBOSITY >= 3) printM("S", S, 4, 4);
  xCheck(almostEqual(Sig, S, 16));

  msg("Reuse LSig (Sig=0)");
  rng = create_seeded_rng("x256++", 9);
  check_rng_clean(rng);
  ok = randompack_mvn("N", mu, 0, 4, N1, X2, N1, LSig, rng);
  check_success(ok, rng);
  xCheck(almostEqual(X1, X2, N1*4));
  randompack_free(rng);

  msg("Check setting seed to same value");
  rng = create_seeded_rng("x256++", 9);
  check_rng_clean(rng);
  ok = randompack_mvn("N", mu, Sig, 4, N1, X3, N1, 0, rng);
  check_success(ok, rng);
  xCheck(almostEqual(X2, X3, N1*4));
  randompack_free(rng);

  msg("Check that X is in the range of LSig");
  rng = create_seeded_rng("x256++", 0);
  check_rng_clean(rng);
  ok = randompack_mvn("N", 0, Sig, 4, N2, X, N2, LSig, rng);
  check_success(ok, rng);
#if !defined(RANDOMPACK_BUILTIN_BLAS)
  test_range(4, rank, LSig, N2, X);
#endif
  randompack_free(rng);

  msg("Check correct means with specified mu");
  rng = create_seeded_rng("x256++", 9);
  check_rng_clean(rng);
  ok = randompack_mvn("N", mu, 0, 4, N, X, N, LSig, rng);
  check_success(ok, rng);
  meanmat("N", N, 4, X, N, means);
  axpy(4, -1.0, mu, 1, means, 1);
  xCheck(ok8sig(means, meanstd_N, 4));
  randompack_free(rng);

  msg("Check correct means with specified mu (transp='T')");
  rng = create_seeded_rng("x256++", 9);
  check_rng_clean(rng);
  ok = randompack_mvn("T", mu, 0, 4, N, X, 4, LSig, rng);
  check_success(ok, rng);
  meanmat("T", 4, N, X, 4, means);
  axpy(4, -1.0, mu, 1, means, 1);
  xCheck(ok8sig(means, meanstd_N, 4));
  randompack_free(rng);

  msg("Check correct means with mu=0");
  rng = create_seeded_rng("x256++", 0);
  check_rng_clean(rng);
  ok = randompack_mvn("N", 0, Sig, 4, N, X, N, LSig, rng);
  check_success(ok, rng);
  meanmat("N", N, 4, X, N, means);
  xCheck(ok8sig(means, meanstd_N, 4));

  msg("Sample covariance");
  check_cov("N", N, Sig, X, rng);
  check_cov("T", N, Sig, X, rng);
  randompack_free(rng);

  FREE(X);
  FREE(X1);
  FREE(X2);
  FREE(X3);
}

static void test_multivariate_normal(void) {
  double Sig[16];
  double Lnonsing[16] = {
    1, 2, 3, 2,
    0, 2, 1, 1,
    0, 0, 2, 0,
    0, 0, 0, 1
  };
  double Lsing[16] = {
    1, 2, 3, 2,
    0, 2, 1, 1,
    0, 0, 0, 0,
    0, 0, 0, 0
  };

  laset("Upper", 4, 4, 0.0, 0.0, Sig, 4);
  syrk("Lower", "N", 4, 4, 1.0, Lnonsing, 4, 0.0, Sig, 4);
  test_randnm(Sig, 4);

  laset("Upper", 4, 4, 0.0, 0.0, Sig, 4);
  syrk("Lower", "N", 4, 4, 1.0, Lsing, 4, 0.0, Sig, 4);
  test_randnm(Sig, 2);
}

// Check that ldX is honoured by randompack_mvn for both transp='N' and 'T'
// by drawing the same d×n matrix into two layouts with different leading dimensions.
static void test_mvn_ldx(void) {
  int d = 3, n = 2;
  double Sig[9] = {1,0,0, 0,1,0, 0,0,1};
  double mu[3] = {10, 20, 30};
  double X1[6];
  double Xbig[16];
  double X2[6];

  for (int t=0; t<2; t++) {
    char transp[2] = { t ? 'T' : 'N', 0 };
    int row = t ? d : n;
    int col = t ? n : d;
    int ld_big = row + 2; // padded ldX

    int nbig = ld_big*col;
    for (int i=0; i<16; i++) Xbig[i] = -999;

    randompack_rng *r1 = create_seeded_rng("x256++", 123);
    randompack_rng *r2 = create_seeded_rng("x256++", 123);
    check_rng_clean(r1);
    check_rng_clean(r2);

    bool ok = randompack_mvn(transp, 0, Sig, d, n, X1, row, 0, r1);
    check_success(ok, r1);
    ok = randompack_mvn(transp, 0, Sig, d, n, Xbig, ld_big, 0, r2);
    check_success(ok, r2);

    // Extract leading block from Xbig into contiguous X2 (ld = row)
    for (int j=0; j<col; j++)
      for (int i=0; i<row; i++)
        X2[i + j*row] = Xbig[i + j*ld_big];

    xCheck(almostEqual(X1, X2, row*col));
    for (int j=0; j<col; j++)
      for (int i=row; i<ld_big; i++)
        xCheck(Xbig[i + j*ld_big] == -999);
    for (int i=0; i<16; i++) Xbig[i] = -999;
    randompack_seed(123, 0, 0, r1);
    randompack_seed(123, 0, 0, r2);
    ok = randompack_mvn(transp, mu, Sig, d, n, X1, row, 0, r1);
    check_success(ok, r1);
    ok = randompack_mvn(transp, mu, Sig, d, n, Xbig, ld_big, 0, r2);
    check_success(ok, r2);
    for (int j=0; j<col; j++)
      for (int i=0; i<row; i++)
        X2[i + j*row] = Xbig[i + j*ld_big];
    xCheck(almostEqual(X1, X2, row*col));
    for (int j=0; j<col; j++)
      for (int i=row; i<ld_big; i++)
        xCheck(Xbig[i + j*ld_big] == -999);
    for (int i=nbig; i<16; i++) xCheck(Xbig[i] == -999);

    randompack_free(r1);
    randompack_free(r2);
  }
}

static void check_rank_one_support(char *transp, int ldX) {
  int d = 3, n = 4;
  double Sig[9] = {
    1, 1, 1,
    1, 1, 1,
    1, 1, 1
  };
  double mu[3] = {1, 2, 3};
  double X[24];
  for (int i=0; i<24; i++) X[i] = -999;
  randompack_rng *rng = create_seeded_rng("x256++", 77);
  bool ok = randompack_mvn(transp, mu, Sig, d, n, X, ldX, 0, rng);
  check_success(ok, rng);
  for (int j=0; j<n; j++) {
    double *x = transp[0] == 'T' ? X + j*ldX : X + j;
    int inc = transp[0] == 'T' ? 1 : ldX;
    double z0 = x[0*inc] - mu[0];
    double z1 = x[1*inc] - mu[1];
    double z2 = x[2*inc] - mu[2];
    xCheck(fabs(z0 - z1) < 1e-12);
    xCheck(fabs(z0 - z2) < 1e-12);
  }
  randompack_free(rng);
}

static void test_mvn_singular_psd_support(void) {
  check_rank_one_support("N", 4);
  check_rank_one_support("T", 5);
}

static void test_mvn_bad_args(void) {
  randompack_rng *rng = create_seeded_rng("x256++", 1);
  check_rng_clean(rng);

  int d = 3, n = 2;
  double Sig[9] = {1,0,0, 0,1,0, 0,0,1};
  double mu[3] = {1, 2, 3};
  double X[6];
  double L[9];

  bool ok;

  // Neither Sig nor L provided
  ok = randompack_mvn("N", mu, 0, d, n, X, d, 0, rng);
  check_failure(ok, rng);

  // transp not starting with 'N' or 'T'
  ok = randompack_mvn("Q", mu, Sig, d, n, X, d, 0, rng);
  check_failure(ok, rng);

  // transp is an empty string
  ok = randompack_mvn("", mu, Sig, d, n, X, d, 0, rng);
  check_failure(ok, rng);

  // transp is a null pointer
  ok = randompack_mvn(0, mu, Sig, d, n, X, d, 0, rng);
  check_failure(ok, rng);

  // Non-positive dimension d
  ok = randompack_mvn("N", mu, Sig, 0, n, X, d, 0, rng);
  check_failure(ok, rng);

  // Negative sample count n
  size_t bad_n = SIZE_MAX;
  ok = randompack_mvn("N", mu, Sig, d, bad_n, X, d, 0, rng);
  check_failure(ok, rng);

  // X is null but n > 0
  ok = randompack_mvn("N", mu, Sig, d, n, 0, d, 0, rng);
  check_failure(ok, rng);

  // ldX <= 0 when X is non-null
  ok = randompack_mvn("N", mu, Sig, d, n, X, 0, 0, rng);
  check_failure(ok, rng);

  // ldX too small: must be rejected (prevents out-of-bounds writes)
  ok = randompack_mvn("N", mu, Sig, d, n, X, n - 1, 0, rng);
  check_failure(ok, rng);
  ok = randompack_mvn("T", mu, Sig, d, n, X, d - 1, 0, rng);
  check_failure(ok, rng);

  // Sanity check: valid calls must still succeed after failures
  ok = randompack_mvn("N", mu, Sig, d, n, X, d, L, rng);
  check_success(ok, rng);
  ok = randompack_mvn("T", mu, Sig, d, n, X, d, 0, rng);
  check_success(ok, rng);

  randompack_free(rng);
}

static void check_mvn_bits(double x, uint64_t expected, bool trans, int sample, int dim) {
  uint64_t actual;
  memcpy(&actual, &x, sizeof(actual));
  if (actual != expected) {
    char message[160];
    snprintf(message, sizeof(message), "MVN %c [%d,%d] expected %016" PRIx64
      ", got %016" PRIx64, trans ? 'T' : 'N', sample, dim, expected, actual);
    xCheckMsg(false, message);
  }
}

static void test_ref_trmm(void) {
  double L[] = {1, 0x1.ffffffcp-1, -0.5, NAN, 1, 0.25, NAN, NAN, 2};
  double input[2][3] = {{0x1.0000002p+0, -1, 3}, {0, 2, -4}};
  // Strict reference DTRMM. In the first sample, a fused update gives -2^-54
  // instead of zero in coordinate 1.
  uint64_t expected[2][3] = {
    {0x3ff0000002000000, 0, 0x4014ffffffc00000},
    {0, 0x4000000000000000, 0xc01e000000000000}
  };
  for (int t = 0; t < 2; t++) {
    int rows = t ? 3 : 2, cols = t ? 2 : 3;
    int ldX = rows + 2;
    double X[12];
    for (int i = 0; i < LEN(X); i++) X[i] = -999;
    for (int i = 0; i < 2; i++) {
      for (int j = 0; j < 3; j++) X[t ? i*ldX + j : j*ldX + i] = input[i][j];
    }
    rp_ref_dtrmm(t != 0, 3, 2, L, X, ldX);
    for (int i = 0; i < 2; i++) {
      for (int j = 0; j < 3; j++)
        check_mvn_bits(X[t ? i*ldX + j : j*ldX + i], expected[i][j], t != 0, i, j);
    }
    for (int j = 0; j < cols; j++) {
      for (int i = rows; i < ldX; i++) xCheck(X[j*ldX + i] == -999);
    }
  }
  double L1 = 2, X1 = -3;
  rp_ref_dtrmm(true, 1, 1, &L1, &X1, 1);
  xCheck(X1 == -6);
  rp_ref_dtrmm(false, 1, 1, &L1, &X1, 1);
  xCheck(X1 == -12);
}

static void test_mvn_bitexact(void) {
  double L[] = {1, 0x1.ffffffcp-1, -0.5, NAN, 1, 0.25, NAN, NAN, 2};
  double mu[] = {0.5, -2, 1.25};
  // x256++ seed 123, randompack_norm per storage column, then bundled Fortran
  // DTRMM and DAXPY compiled with gfortran 15.2, -O3 -ffp-contract=off
  // -fno-unsafe-math-optimizations. Indexed by layout, mean, sample, coordinate.
  uint64_t expected[2][2][4][3] = {
    {
      {{0x3fee342197303e01, 0xbfe60a2ce308923a, 0xc002c06c9feed66f},
       {0xc002194a3ffb4dc8, 0xc002177a3133ecba, 0x3fe34fc3d0182bec},
       {0x3fee1c5ec8f73884, 0xbff1c566cf563734, 0xbff471378ac629cb},
       {0x3ff15dfef13cf9da, 0x3ff94e538cfdc93d, 0xbff8bc0f4c58d17d}},
      {{0x3ff71a10cb981f00, 0xc005828b38c2248e, 0xbff180d93fddacde},
       {0xbffc32947ff69b90, 0xc0110bbd1899f65d, 0x3ffda7e1e80c15f6},
       {0x3ff70e2f647b9c42, 0xc008e2b367ab1b9a, 0xbf9c4de2b18a72c0},
       {0x3ff95dfef13cf9da, 0xbfdac6b1cc08db0c, 0xbfd2f03d316345f4}}
    },
    {
      {{0x3fee342197303e01, 0xbff51883b641bea9, 0x3feb0562865b0440},
       {0x3ff15dfef13cf9da, 0xbfe18250984fd810, 0xbfee5f122ab7ceac},
       {0xc00069cb18f806c5, 0xbff8e3418fe90b83, 0xbfd4189b2b40a520},
       {0xbfd0e4a0bc62a76a, 0xbfda4f15525ec3e2, 0xbff083382d2aae7c}},
      {{0x3ff71a10cb981f00, 0xc00a8c41db20df54, 0x4000c158a196c110},
       {0x3ff95dfef13cf9da, 0xc00460942613f604, 0x3fd341dbaa9062a8},
       {0xbff8d39631f00d8a, 0xc00c71a0c7f485c2, 0x3fedf3b26a5fad70},
       {0x3fce36be873ab12c, 0xc00349e2aa4bd87c, 0x3fcbe63e96aa8c20}}
    }
  };
  uint8_t expected_raw[] = {0x75, 0x34, 0xa5, 0x50, 0x8d, 0x55, 0xb1, 0x25};
  for (int t = 0; t < 2; t++) {
    int rows = t ? 3 : 4, cols = t ? 4 : 3;
    int ldX = rows + 2;
    for (int mean = 0; mean < 2; mean++) {
      double X[20];
      for (int i = 0; i < LEN(X); i++) X[i] = -999;
      randompack_rng *rng = create_seeded_rng("x256++", 123);
      check_success(randompack_bitexact(rng, true), rng);
      check_success(randompack_mvn(t ? "T" : "N", mean ? mu : 0, 0,
        3, 4, X, ldX, L, rng), rng);
      for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 3; j++)
          check_mvn_bits(X[t ? i*ldX + j : j*ldX + i], expected[t][mean][i][j],
            t != 0, i, j);
      }
      for (int j = 0; j < cols; j++) {
        for (int i = rows; i < ldX; i++) xCheck(X[j*ldX + i] == -999);
      }
      uint8_t raw[8];
      check_success(randompack_raw(raw, sizeof(raw), rng), rng);
      xCheck(memcmp(raw, expected_raw, sizeof(raw)) == 0);
      randompack_free(rng);
    }
  }
}

static uint64_t mvn_digest(double A[], int n) {
  uint64_t hash = UINT64_C(14695981039346656037);
  for (int i = 0; i < n; i++) {
    uint64_t bits;
    memcpy(&bits, A + i, sizeof(bits));
    hash = (hash ^ bits)*UINT64_C(1099511628211);
  }
  return hash;
}

static uint64_t ref_matrix_digest(double A[], int n, int lda) {
  for (int j = 0; j < n; j++) {
    for (int i = 0; i < lda; i++) {
      if (i < j || i >= n) xCheck(A[i + j*lda] == -999);
    }
  }
  return mvn_digest(A, n*lda);
}

static double ref_cov(int n, int i, int j) {
  if (i < j) return ref_cov(n, j, i);
  if (i == j) return n*0.5 + 1 + (i%5)*0x1p-4;
  return ((i*13 + j*7)%31 - 15)*0x1p-5;
}

static void test_ref_cholesky(void) {
  int dims[] = {3, 63, 64, 65, 129, 65};
  uint64_t expected[] = {
    0x12bb9e4df023a7f1, 0xcb4e5c6a2785c943, 0xad569e3ba61a1e38,
    0x99a0cfc43f663ce1, 0x61b741817980cb34, 0x17ef540e526acbb7
  };
  for (int c = 0; c < LEN(dims); c++) {
    int n = dims[c], lda = n + 2;
    bool singular = c == LEN(dims) - 1;
    double *A;
    TEST_ALLOC(A, n*lda);
    for (int j = 0; j < n; j++) {
      for (int i = 0; i < lda; i++) {
        double value = -999;
        if (i >= j && i < n) {
          if (singular) value = i == j && i < n - 1;
          else value = ref_cov(n, i, j);
        }
        A[i + j*lda] = value;
      }
    }
    xCheck(rp_ref_dpotrf(n, A, lda) == (singular ? n : 0));
    xCheck(ref_matrix_digest(A, n, lda) == expected[c]);
    if (!singular) {
      for (int j = 0; j < n; j++) {
        for (int i = j; i < n; i++) {
          double value = 0;
          for (int k = 0; k <= j; k++) value += A[i + k*lda]*A[j + k*lda];
          double target = ref_cov(n, i, j);
          xCheck(fabs(value - target) <= n*DBL_EPSILON*fmax(1, fabs(target)));
        }
      }
    }
    FREE(A);
  }
}

static double ref_basis(int r, int i, int k) {
  i %= r;
  if (i == k) return 1 + (i%3)*0x1p-3;
  return ((i*3 + k*5)%9 - 4)*0x1p-7;
}

static double ref_pivot_cov(int r, int i, int j) {
  if (r >= 0) {
    double value = 0;
    for (int k = 0; k < r; k++) value += ref_basis(r, i, k)*ref_basis(r, j, k);
    return value;
  }
  double diag[] = {2, 2, 0x1p-40, 0x1p-41};
  return i == j ? diag[i] : 0;
}

static void test_ref_pivoted_cholesky(void) {
  int dims[] = {5, 67, 3, 4, 4};
  int basis_sizes[] = {2, 65, 0, -1, -1};
  int ranks[] = {2, 65, 0, 3, 4};
  double tol[] = {1e-12, 1e-12, 0, 0x3p-42, -1};
  uint64_t expected[] = {
    0xfef25a473e20826c, 0xb8df6c0144a7552d, 0x5274e9b1c7b3c36a,
    0x144c33829fa974b3, 0x335ce2ccdb9a65a0
  };
  for (int c = 0; c < LEN(dims); c++) {
    int n = dims[c], lda = n + 2, r = basis_sizes[c];
    double *A, *work;
    int *piv;
    TEST_ALLOC(A, n*lda);
    TEST_ALLOC(work, 2*n);
    TEST_ALLOC(piv, n);
    for (int j = 0; j < n; j++) {
      for (int i = 0; i < lda; i++) {
        A[i + j*lda] = i >= j && i < n ? ref_pivot_cov(r, i, j) : -999;
      }
    }
    int rank = rp_ref_dpstrf(n, A, lda, piv, tol[c], work);
    xCheck(rank == ranks[c]);
    uint64_t hash = ref_matrix_digest(A, n, lda);
    for (int i = 0; i < n; i++) {
      xCheck(piv[i] >= 0 && piv[i] < n);
      hash = (hash ^ piv[i])*UINT64_C(1099511628211);
    }
    xCheck(hash == expected[c]);
    for (int j = 0; j < n; j++) {
      for (int i = j; i < n; i++) {
        double value = 0;
        for (int k = 0; k < mini(j + 1, rank); k++) value += A[i + k*lda]*A[j + k*lda];
        xCheck(fabs(value - ref_pivot_cov(r, piv[i], piv[j])) < 1e-12);
      }
    }
    FREE(A);
    FREE(work);
    FREE(piv);
  }
}

static void test_ref_gemm(void) {
  double A[] = {1, 2, -999, 0x1.0000002p+0, -0.25, -999};
  double Bn[] = {-1, 0x1.ffffffcp-1, -999, 1, 0.25, -999, 0, -2, -999};
  double Bt[] = {-1, 1, 0, -999, 0x1.ffffffcp-1, 0.25, -2, -999};
  double expected[][2] = {{0, -0x1.1ffffffcp+1}, {0x1.4000000800000p+0, 1.9375},
    {-0x1.0000002p+1, 0.5}};
  for (int t = 0; t < 2; t++) {
    double C[] = {3, 3, -999, -999, 3, 3, -999, -999, 3, 3, -999, -999};
    rp_ref_dgemm(t != 0, 2, 3, 2, 1, A, 3, t ? Bt : Bn, t ? 4 : 3, C, 4, false);
    for (int j = 0; j < 3; j++) {
      for (int i = 0; i < 2; i++) xCheck(C[i + j*4] == expected[j][i]);
      for (int i = 2; i < 4; i++) xCheck(C[i + j*4] == -999);
    }
  }
}

static void test_mvn_covariance_bitexact(void) {
  // Strict Fortran DPOTRF, DTRMM, DGEMM and DAXPY, and rp_dpstrf linked to
  // strict Fortran BLAS. Draw normals with x256++ seed 123 in storage order.
  struct {
    int d, width;
    uint64_t factor, draws[2];
    uint8_t raw[2][8];
  } cases[] = {
    {65, 65, 0x0737278ab9439f39, {0x92d0e9a9907c433b, 0x5910ed2ec66ae42d},
      {{0x02, 0xf1, 0xfc, 0xd8, 0x90, 0x7d, 0x20, 0x9d},
       {0xa0, 0x68, 0xff, 0xbf, 0xd6, 0xe7, 0xab, 0x4e}}},
    {67, 65, 0x5cabeb84a9f17f32, {0x7154a24f209ba0a2, 0x2435b674a5f3c460},
      {{0xa0, 0x68, 0xff, 0xbf, 0xd6, 0xe7, 0xab, 0x4e},
       {0xa0, 0x68, 0xff, 0xbf, 0xd6, 0xe7, 0xab, 0x4e}}},
    {2, 2, 0x7b94195d3b453622, {0xf9123c63c48ccbf9, 0x68594a4ba1c901b5},
      {{0x12, 0xfa, 0x69, 0xd8, 0xd8, 0xaf, 0x41, 0x9f},
       {0x12, 0xfa, 0x69, 0xd8, 0xd8, 0xaf, 0x41, 0x9f}}}
  };
  double near_singular[] = {0x1.bc332c75503a0p+15, 0x1.806d4393d60d5p+16,
    0x1.4cb26eba32b5bp+17};
  int n = 19;
  randompack_rng *rng = create_seeded_rng("x256++", 123);
  check_success(randompack_bitexact(rng, true), rng);
  for (int c = 0; c < LEN(cases); c++) {
    int d = cases[c].d, width = cases[c].width;
    double *Sig, *L, *reuse, *mu, *X;
    TEST_ALLOC(Sig, d*d);
    TEST_ALLOC(L, d*d);
    TEST_ALLOC(reuse, d*d);
    TEST_ALLOC(mu, d);
    TEST_ALLOC(X, (d + 2)*(n + 2));
    for (int j = 0; j < d; j++) {
      mu[j] = (j%7 - 3)*0.125;
      for (int i = 0; i < d; i++) {
        double value = NAN;
        if (i >= j) {
          if (c == 0) value = ref_cov(d, i, j);
          else if (c == 1) value = j == 0 ? 0 : ref_pivot_cov(width, i - 1, j - 1);
          // Ordinary Cholesky fails, but pivoting gives a full-width dense factor.
          else value = near_singular[i+j];
        }
        Sig[i + j*d] = value;
        reuse[i + j*d] = -999;
      }
    }
    uint8_t before[8], after[8];
    check_success(randompack_seed(123, 0, 0, rng), rng);
    check_success(randompack_raw(before, sizeof(before), rng), rng);
    check_success(randompack_seed(123, 0, 0, rng), rng);
    check_success(randompack_mvn("N", 0, Sig, d, 0, 0, 0, reuse, rng), rng);
    check_success(randompack_raw(after, sizeof(after), rng), rng);
    xCheck(memcmp(before, after, sizeof(before)) == 0);
    xCheck(mvn_digest(reuse, d*d) == cases[c].factor);
    for (int j = 0; j < d; j++) {
      for (int i = j; i < d; i++) {
        double value = 0;
        for (int k = 0; k < width; k++) value += reuse[i + k*d]*reuse[j + k*d];
        double target = Sig[i + j*d];
        xCheck(fabs(value - target) <= 100*DBL_EPSILON*fmax(1, fabs(target)));
      }
    }
    for (int t = 0; t < 2; t++) {
      char *layout = t ? "T" : "N";
      int rows = t ? d : n, cols = t ? n : d;
      int ldX = rows + 2;
      // Draw from Sig with and without returning L, then draw using the saved factor.
      for (int mode = 0; mode < 3; mode++) {
        for (int i = 0; i < ldX*cols; i++) X[i] = -999;
        check_success(randompack_seed(123, 0, 0, rng), rng);
        check_success(randompack_mvn(layout, mu, mode == 2 ? 0 : Sig, d, n, X, ldX,
          mode == 2 ? reuse : mode == 1 ? 0 : L, rng), rng);
        if (mode == 0) xCheck(memcmp(L, reuse, d*d*sizeof(*L)) == 0);
        xCheck(mvn_digest(X, ldX*cols) == cases[c].draws[t]);
        for (int j = 0; j < cols; j++) {
          for (int i = rows; i < ldX; i++) xCheck(X[i + j*ldX] == -999);
        }
        uint8_t raw[8];
        check_success(randompack_raw(raw, sizeof(raw), rng), rng);
        xCheck(memcmp(raw, cases[c].raw[t], sizeof(raw)) == 0);
      }
    }
    FREE(X);
    FREE(mu);
    FREE(reuse);
    FREE(L);
    FREE(Sig);
  }
  randompack_free(rng);
}

static void test_mvn_zero_and_signed_factors(void) {
  int d = 3, n = 4, ldX = 5;
  double zero[9] = {0}, signed_L[] = {-2, 1, 0.5, 0, 0, 0, 0, 0, 0};
  double mu[] = {0.5, -2, -0.0};
  randompack_rng *rng = create_seeded_rng("x256++", 123);
  randompack_rng *ref = create_seeded_rng("x256++", 123);
  for (int exact = 0; exact < 2; exact++) {
    check_success(randompack_bitexact(rng, exact != 0), rng);
    check_success(randompack_bitexact(ref, exact != 0), ref);
    for (int t = 0; t < 2; t++) {
      char *layout = t ? "T" : "N";
      int rows = t ? d : n, cols = t ? n : d;
      double L[9];
      for (int mode = 0; mode < 3; mode++) {
        double X[20], z[4];
        for (int i = 0; i < LEN(X); i++) X[i] = -999;
        check_success(randompack_seed(123, 0, 0, rng), rng);
        check_success(randompack_seed(123, 0, 0, ref), ref);
        uint8_t raw[8], expected[8];
        // Start off the 64-bit boundary to catch unintended RNG realignment.
        check_success(randompack_raw(raw, 1, rng), rng);
        check_success(randompack_raw(expected, 1, ref), ref);
        check_success(randompack_mvn(layout, mode == 1 ? mu : 0, mode == 0 ? zero : 0,
          d, n, X, ldX, mode == 2 ? signed_L : L, rng), rng);
        if (mode == 0) xCheck(memcmp(L, zero, sizeof(L)) == 0);
        if (mode == 2) check_success(randompack_norm(z, n, ref), ref);
        for (int i = 0; i < n; i++) {
          for (int j = 0; j < d; j++) {
            double value = mode == 2 ? signed_L[j]*z[i] : mode == 1 ? mu[j] : 0;
            double x = X[t ? i*ldX + j : j*ldX + i];
            xCheck(x == value);
            if (mode == 1) xCheck(signbit(x) == signbit(value));
          }
        }
        for (int j = 0; j < cols; j++) {
          for (int i = rows; i < ldX; i++) xCheck(X[i + j*ldX] == -999);
        }
        check_success(randompack_raw(raw, sizeof(raw), rng), rng);
        check_success(randompack_raw(expected, sizeof(expected), ref), ref);
        xCheck(memcmp(raw, expected, sizeof(raw)) == 0);
      }
    }
  }
  randompack_free(ref);
  randompack_free(rng);
}

void TestMvn(void) {
  test_ref_trmm();
  // Expected factor and permutation digests from reference Fortran BLAS and DPOTRF,
  // and the existing rp_dpstrf, built with contraction disabled.
  test_ref_cholesky();
  test_ref_pivoted_cholesky();
  test_ref_gemm();
  test_mvn_bitexact();
  test_mvn_covariance_bitexact();
  test_mvn_zero_and_signed_factors();
  test_mvn_bad_args();
  test_multivariate_normal();
  test_mvn_ldx();
  test_mvn_singular_psd_support();
}
