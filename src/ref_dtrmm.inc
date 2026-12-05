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
          x[k] = z*L[k + k*d];
          for (int i = k + 1; i < d; i++) x[i] += z*L[i + k*d];
        }
      }
    }
  }
  else {
    // X := X*L^T, with one row per sample.
    for (int k = d - 1; k >= 0; k--) {
      double *x = X + (size_t)k*ldX;
      for (int j = k + 1; j < d; j++) {
        double a = L[j + k*d];
        if (a != 0) {
          double *y = X + (size_t)j*ldX;
          for (size_t i = 0; i < len; i++) y[i] += a*x[i];
        }
      }
      double a = L[k + k*d];
      if (a != 1) {
        for (size_t i = 0; i < len; i++) x[i] *= a;
      }
    }
  }
}
#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(pop)
#elif defined(__GNUC__)
#pragma GCC pop_options
#endif
