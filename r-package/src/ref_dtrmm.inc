// The two lower-triangular products used by MVN, in reference DTRMM order.
// Each multiply and add rounds separately, including in the package builds.
#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on, push)
#elif defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif
#if defined(_MSC_VER) && !defined(__clang__)
#pragma fp_contract(off)
#endif
static inline void rp_ref_dtrmm(bool trans, int d, size_t len, double L[], double X[],
  int ldX) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
  if (trans) {
    // X := L*X, with one column per sample.
    for (size_t j = 0; j < len; j++) {
      double *x = X + j*ldX;
      for (int k = d - 1; k >= 0; k--) {
        double z = x[k];
        if (z != 0) {
          double *l = L + (size_t)k*d;
          x[k] = z*l[k];
          for (int i = k + 1; i < d; i++) x[i] += z*l[i];
        }
      }
    }
  }
  else {
    // X := X*L^T, with one row per sample.
    for (int k = d - 1; k >= 0; k--) {
      double *x = X + (size_t)k*ldX, *l = L + (size_t)k*d;
      for (int j = k + 1; j < d; j++) {
        double a = l[j];
        if (a != 0) {
          double *y = X + (size_t)j*ldX;
          for (size_t i = 0; i < len; i++) y[i] += a*x[i];
        }
      }
      double a = l[k];
      if (a != 1) {
        for (size_t i = 0; i < len; i++) x[i] *= a;
      }
    }
  }
}

enum { RP_MVN_ROW_BLOCK = 32 };

// The 'N' triangular product, for a block of samples in row-major output.
static inline void rp_ref_dtrmm_row_block(int d, int n, double L[], double Z[],
  double X[], int ldX, int count) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
  double sum[RP_MVN_ROW_BLOCK];
  for (int j = 0; j < d; j++) {
    double a = L[j + (size_t)j*d];
    double *z = Z + (size_t)j*n;
    for (int i = 0; i < count; i++) sum[i] = z[i]*a;
    for (int k = j - 1; k >= 0; k--) {
      a = L[j + (size_t)k*d];
      if (a != 0) {
        z = Z + (size_t)k*n;
        for (int i = 0; i < count; i++) sum[i] += a*z[i];
      }
    }
    for (int i = 0; i < count; i++) X[(size_t)i*ldX + j] = sum[i];
  }
}

static inline void rp_ref_dtrmm_rows(int d, int n, double L[], double Z[], double X[],
  int ldX) {
  int i = 0;
  for (; i <= n - RP_MVN_ROW_BLOCK; i += RP_MVN_ROW_BLOCK) {
    rp_ref_dtrmm_row_block(d, n, L, Z + i, X + (size_t)i*ldX, ldX, RP_MVN_ROW_BLOCK);
  }
  if (i < n) rp_ref_dtrmm_row_block(d, n, L, Z + i, X + (size_t)i*ldX, ldX, n - i);
}
#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(pop)
#elif defined(__GNUC__)
#pragma GCC pop_options
#endif
