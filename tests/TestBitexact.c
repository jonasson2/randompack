// -*- C -*-
// Tests for reproducible distribution draws and the bitexact setting
#include <float.h>
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "test_util.h"
#include "test_cdfs.h"
#include "xCheck.h"
#include "randompack_internal.h"
#include "BlasGateway.h"

static uint64_t digest_word(uint64_t hash, uint64_t bits) {
  return (hash ^ bits)*UINT64_C(1099511628211);
}

static uint64_t digest_doubles(double A[], int n) {
  uint64_t hash = UINT64_C(14695981039346656037);
  for (int i = 0; i < n; i++) {
    uint64_t bits;
    memcpy(&bits, A + i, sizeof(bits));
    hash = digest_word(hash, bits);
  }
  return hash;
}

static uint64_t digest_rng_tail(uint64_t hash, randompack_rng *rng) {
  uint8_t raw[8];
  check_success(randompack_raw(raw, sizeof(raw), rng), rng);
  for (int i = 0; i < LEN(raw); i++) hash = digest_word(hash, raw[i]);
  return hash;
}

static void check_bitexact_draws(void) {
  // Reference digests from Clang with contraction disabled and x256++simd seed 123.
  // Each digest covers the ordered sample bits followed by eight RNG bytes.
  struct {
    char *name;
    bool (*draw)(double[], size_t, double, double, randompack_rng *);
    bool (*drawf)(float[], size_t, float, float, randompack_rng *);
    float p1, p2;
    uint64_t expected, expectedf;
  } cases[] = {
    {"unif", randompack_unif, randompack_uniff, -2.5f, 3.75f,
      0x2f33f2f8b3151cf7, 0x784c9917b7020225},
    {"normal", randompack_normal, randompack_normalf, 1.25f, 2.5f,
      0x490e5b16530f28b3, 0x368836d6eb2ebd88},
    {"lognormal", randompack_lognormal, randompack_lognormalf, 1.25f, 2.5f,
      0x636cf9cb221765c4, 0x59429f61d802fe97},
    {"gamma shape < 1", randompack_gamma, randompack_gammaf, 0.5f, 2.25f,
      0x63ce52d92cacbefc, 0xf98f21f2c7ec1a4f},
    {"gamma shape > 1", randompack_gamma, randompack_gammaf, 2.75f, 1.875f,
      0xb4aecd59e69d8467, 0x2d3307a485cf3e47},
    {"weibull", randompack_weibull, randompack_weibullf, 1.75f, 2.5f,
      0x599bfeaeef7ba8d3, 0xa8ca87c47ec766b0}
  };
  int n = 8195;
  double *x;
  float *xf;
  TEST_ALLOC(x, n);
  TEST_ALLOC(xf, n);
  randompack_rng *rng = create_seeded_rng("x256++simd", 123);
  check_success(randompack_bitexact(rng, true), rng);
  for (int k = 0; k < LEN(cases); k++) {
    float p1 = cases[k].p1, p2 = cases[k].p2;
    check_success(randompack_seed(123, 0, 0, rng), rng);
    check_success(cases[k].draw(x, n, p1, p2, rng), rng);
    uint64_t hash = digest_rng_tail(digest_doubles(x, n), rng);
    xCheckMsg2(hash == cases[k].expected, cases[k].name, "double");
    check_success(randompack_seed(123, 0, 0, rng), rng);
    check_success(cases[k].drawf(xf, n, p1, p2, rng), rng);
    hash = UINT64_C(14695981039346656037);
    for (int i = 0; i < n; i++) {
      uint32_t bits;
      memcpy(&bits, xf + i, sizeof(bits));
      hash = digest_word(hash, bits);
    }
    hash = digest_rng_tail(hash, rng);
    xCheckMsg2(hash == cases[k].expectedf, cases[k].name, "float");
  }
  randompack_free(rng);
  FREE(xf);
  FREE(x);
}

// Digests from the original bulk routines, called with length one.
// Alternate distributions to check that they consume the same stream.
static void test_single_draws(void) {
  uint64_t expected[] = {0x89da9971b2dc4801, 0x9c0749a11efe7e27};
  for (int full = 0; full < 2; full++) {
    randompack_rng *rng = create_seeded_rng("x256++simd", 123);
    check_success(randompack_bitexact(rng, true), rng);
    check_success(randompack_full_mantissa(rng, full), rng);
    uint64_t hash = UINT64_C(14695981039346656037);
    for (int i = 0; i < 8192; i++) {
      double x;
      uint64_t bits;
      if (i%2) check_success(randompack_norm(&x, 1, rng), rng);
      else check_success(randompack_u01(&x, 1, rng), rng);
      memcpy(&bits, &x, sizeof(bits));
      hash = digest_word(hash, bits);
    }
    xCheck(digest_rng_tail(hash, rng) == expected[full]);
    randompack_free(rng);
  }
}

static void test_float_normal_rejection(void) {
  // The second word is a tiny normal candidate accepted by the integer squeeze.
  // The floating-point test rejects it. The first word forces gamma to retry.
  uint32_t words[] = {0xf00001ff, 0x00000201, 0xfffffa00, 2, 0x13579bdf, 0x02468ace};
  randompack_rng *rng = create_seeded_rng("x256++", 123);
  check_success(randompack_bitexact(rng, true), rng);
  for (int avx512 = 0; avx512 < 2; avx512++) {
    // Only the rejection dispatch uses this flag here. Neither path uses AVX-512
    // instructions with the scalar x256++ engine and these parameters.
    rng->cpu_has_avx512 = avx512 != 0;
    rng->buf_word = rng->buf_byte = 0;
    memcpy(rng->buf.u32, words + 1, sizeof(words) - sizeof(*words));
    float x;
    uint32_t next;
    check_success(randompack_normf(&x, 1, rng), rng);
    xCheck(x == 0x1.b8d0bep-26f);
    check_success(randompack_uint32(&next, 1, 0, rng), rng);
    xCheck(next == words[3]);
    rng->buf_word = rng->buf_byte = 0;
    memcpy(rng->buf.u32, words, sizeof(words));
    check_success(randompack_gammaf(&x, 1, 1, 1, rng), rng);
    xCheck(x == 0x1.555554p-1f);
    check_success(randompack_uint32(&next, 1, 0, rng), rng);
    xCheck(next == words[4]);
  }
  randompack_free(rng);
}

static void check_mvn_bits(double x, uint64_t expected, char layout, int sample, int dim) {
  uint64_t actual;
  memcpy(&actual, &x, sizeof(actual));
  if (actual != expected) {
    char message[160];
    snprintf(message, sizeof(message), "MVN %c [%d,%d] expected %016" PRIx64
      ", got %016" PRIx64, layout, sample, dim, expected, actual);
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
        check_mvn_bits(X[t ? i*ldX + j : j*ldX + i], expected[i][j], t ? 'T' : 'N',
          i, j);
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
  char *layouts[] = {"N", "T", "R"};
  for (int t = 0; t < LEN(layouts); t++) {
    int rows = t ? 3 : 4, cols = t ? 4 : 3;
    int ldX = rows + 2;
    for (int mean = 0; mean < 2; mean++) {
      double X[20];
      for (int i = 0; i < LEN(X); i++) X[i] = -999;
      randompack_rng *rng = create_seeded_rng("x256++", 123);
      check_success(randompack_bitexact(rng, true), rng);
      check_success(randompack_mvn(layouts[t], mean ? mu : 0, 0,
        3, 4, X, ldX, L, rng), rng);
      for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 3; j++)
          check_mvn_bits(X[t ? i*ldX + j : j*ldX + i], expected[t == 1][mean][i][j],
            layouts[t][0], i, j);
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

static void test_mvn_row_blocks(void) {
  enum { n = 67, d = 3 };
  double L[] = {1, 0x1.ffffffcp-1, -0.5, NAN, 1, 0.25, NAN, NAN, 2};
  double columns[n*d], rows[n*d];
  uint8_t expected[8], raw[8];
  randompack_rng *rng = create_seeded_rng("x256++simd", 123);
  check_success(randompack_bitexact(rng, true), rng);
  check_success(randompack_mvn("N", 0, 0, d, n, columns, n, L, rng), rng);
  check_success(randompack_raw(expected, sizeof(expected), rng), rng);
  check_success(randompack_seed(123, 0, 0, rng), rng);
  check_success(randompack_mvn("R", 0, 0, d, n, rows, d, L, rng), rng);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < d; j++)
      xCheck(memcmp(rows + i*d + j, columns + j*n + i, sizeof(*rows)) == 0);
  }
  check_success(randompack_raw(raw, sizeof(raw), rng), rng);
  xCheck(memcmp(raw, expected, sizeof(raw)) == 0);
  randompack_free(rng);
}

static uint64_t ref_matrix_digest(double A[], int n, int lda) {
  for (int j = 0; j < n; j++) {
    for (int i = 0; i < lda; i++) {
      if (i < j || i >= n) xCheck(A[i + j*lda] == -999);
    }
  }
  return digest_doubles(A, n*lda);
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
      hash = digest_word(hash, piv[i]);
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
    double *Sig, *L, *reuse, *mu, *X, *row_samples;
    TEST_ALLOC(Sig, d*d);
    TEST_ALLOC(L, d*d);
    TEST_ALLOC(reuse, d*d);
    TEST_ALLOC(mu, d);
    TEST_ALLOC(X, (d + 2)*(n + 2));
    TEST_ALLOC(row_samples, (d + 2)*n);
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
    xCheck(digest_doubles(reuse, d*d) == cases[c].factor);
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
        xCheck(digest_doubles(X, ldX*cols) == cases[c].draws[t]);
        for (int j = 0; j < cols; j++) {
          for (int i = rows; i < ldX; i++) xCheck(X[i + j*ldX] == -999);
        }
        uint8_t raw[8];
        check_success(randompack_raw(raw, sizeof(raw), rng), rng);
        xCheck(memcmp(raw, cases[c].raw[t], sizeof(raw)) == 0);
        if (t == 0) {
          int stride = d + 2;
          for (int i = 0; i < stride*n; i++) row_samples[i] = -999;
          check_success(randompack_seed(123, 0, 0, rng), rng);
          check_success(randompack_mvn("R", mu, mode == 2 ? 0 : Sig, d, n, row_samples,
            stride, mode == 2 ? reuse : mode == 1 ? 0 : L, rng), rng);
          for (int i = 0; i < n; i++) {
            for (int j = 0; j < d; j++)
              xCheck(memcmp(row_samples + i*stride + j, X + j*ldX + i, sizeof(*X)) == 0);
            xCheck(row_samples[i*stride + d] == -999);
            xCheck(row_samples[i*stride + d + 1] == -999);
          }
          check_success(randompack_raw(raw, sizeof(raw), rng), rng);
          xCheck(memcmp(raw, cases[c].raw[0], sizeof(raw)) == 0);
        }
      }
    }
    FREE(row_samples);
    FREE(X);
    FREE(mu);
    FREE(reuse);
    FREE(L);
    FREE(Sig);
  }
  randompack_free(rng);
}

static void check_unif(randompack_rng *rng, char *engine) {
  int n = N_STAT_SLOW;
  double *x, *u;
  TEST_ALLOC(x, n);
  TEST_ALLOC(u, n);
  bool ok = randompack_unif(x, n, 0, 1, rng);
  check_success(ok, rng);
  for (int i = 0; i < n; i++) u[i] = x[i];
  check_u01_distribution(u, n, "unif(0,1)", engine);
  FREE(x);
  FREE(u);
}

static void check_exp2(randompack_rng *rng, char *engine) {
  int n = N_STAT_SLOW;
  double *x, *u;
  TEST_ALLOC(x, n);
  TEST_ALLOC(u, n);
  bool ok = randompack_exp(x, n, 2, rng);
  check_success(ok, rng);
  for (int i = 0; i < n; i++) {
    double xi = x[i];
    u[i] = test_cdf_exp(xi, 2);
  }
  check_u01_distribution(u, n, "exp(2)", engine);
  FREE(x);
  FREE(u);
}

static void check_lognormal(randompack_rng *rng, char *engine) {
  int n = N_STAT_SLOW;
  double *x, *u;
  TEST_ALLOC(x, n);
  TEST_ALLOC(u, n);
  bool ok = randompack_lognormal(x, n, 2, 3, rng);
  check_success(ok, rng);
  for (int i = 0; i < n; i++) {
    double xi = x[i];
    if (xi <= 0) u[i] = 0;
    else u[i] = test_cdf_lognormal(xi, 2, 3);
  }
  check_u01_distribution(u, n, "lognormal(2,3)", engine);
  FREE(x);
  FREE(u);
}

static void check_weibull(randompack_rng *rng, char *engine) {
  int n = N_STAT_SLOW;
  double *x, *u;
  TEST_ALLOC(x, n);
  TEST_ALLOC(u, n);
  bool ok = randompack_weibull(x, n, 2, 3, rng);
  check_success(ok, rng);
  for (int i = 0; i < n; i++) {
    double xi = x[i];
    if (xi <= 0) u[i] = 0;
    else u[i] = test_cdf_weibull(xi, 2, 3);
  }
  check_u01_distribution(u, n, "weibull(2,3)", engine);
  FREE(x);
  FREE(u);
}

static void check_config_persists(char *engine) {
  randompack_rng *rng = create_seeded_rng(engine, 123);
  bool ok = randompack_bitexact(rng, true);
  check_success(ok, rng);
  ok = randompack_full_mantissa(rng, true);
  check_success(ok, rng);
  ok = randompack_seed(456, 0, 0, rng);
  check_success(ok, rng);
  xCheck(rng->bitexact);
  xCheck(rng->usefullmantissa);
  ok = randompack_randomize(rng);
  check_success(ok, rng);
  xCheck(rng->bitexact);
  xCheck(rng->usefullmantissa);
  randompack_free(rng);
}

void TestBitexact(void) {
  check_bitexact_draws();
  test_single_draws();
  test_float_normal_rejection();
  test_ref_trmm();
  // Expected factor and permutation digests from reference Fortran BLAS and DPOTRF,
  // and the existing rp_dpstrf, built with contraction disabled.
  test_ref_cholesky();
  test_ref_pivoted_cholesky();
  test_ref_gemm();
  test_mvn_bitexact();
  test_mvn_row_blocks();
  test_mvn_covariance_bitexact();
  char *engines[] = {"x256++simd", "pcg64"};
  for (int i = 0; i < LEN(engines); i++) {
    char *engine = engines[i];
    check_config_persists(engine);
    randompack_rng *rng = create_seeded_rng(engine, 123);
    bool ok = randompack_bitexact(rng, false);
    check_success(ok, rng);
    check_unif(rng, engine);
    check_exp2(rng, engine);
    check_lognormal(rng, engine);
    check_weibull(rng, engine);
    randompack_free(rng);
  }
}

void TestBitexactx(char *engine) {
  char *e = engine;
  randompack_rng *rng = create_seeded_rng(e, 123);
  bool ok = randompack_bitexact(rng, false);
  check_success(ok, rng);
  check_unif(rng, e);
  check_exp2(rng, e);
  check_lognormal(rng, e);
  check_weibull(rng, e);
  randompack_free(rng);
}
