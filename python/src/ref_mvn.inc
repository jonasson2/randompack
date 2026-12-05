// MVN subsets of reference BLAS and LAPACK. See blas.f and rp_dpstrf.c.
#include <float.h>
#include <math.h>

#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(precise, on, push)
#elif defined(__GNUC__)
#pragma GCC push_options
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif
#if defined(_MSC_VER) && !defined(__clang__)
#pragma fp_contract(off)
#endif

// C := alpha*A*op(B) plus C when add is true.
static inline void rp_ref_dgemm(bool transb, size_t m, size_t n, int k, double alpha,
  double A[], size_t lda, double B[], size_t ldb, double C[], size_t ldc, bool add) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
  for (size_t j = 0; j < n; j++) {
    double *c = C + j*ldc;
    if (!add) {
      for (size_t i = 0; i < m; i++) c[i] = 0;
    }
    for (int l = 0; l < k; l++) {
      double t = alpha*B[transb ? j + l*ldb : l + j*ldb];
      double *a = A + l*lda;
      for (size_t i = 0; i < m; i++) c[i] += t*a[i];
    }
  }
}

// B := B*inv(L^T), L lower triangular with a nonunit diagonal.
static inline void rp_ref_dtrsm(int m, int n, double L[], size_t ldl, double B[],
  size_t ldb) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
  for (int k = 0; k < n; k++) {
    double *b = B + k*ldb;
    double inv = 1/L[k + k*ldl];
    for (int i = 0; i < m; i++) b[i] *= inv;
    for (int j = k + 1; j < n; j++) {
      double a = L[j + k*ldl];
      if (a != 0) {
        double *c = B + j*ldb;
        for (int i = 0; i < m; i++) c[i] -= a*b[i];
      }
    }
  }
}

// C := C - A*A^T, updating only the lower triangle.
static inline void rp_ref_dsyrk(int n, int k, double A[], size_t lda, double C[],
  size_t ldc) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
  for (int j = 0; j < n; j++) {
    double *c = C + j*ldc;
    for (int l = 0; l < k; l++) {
      double *a = A + l*lda;
      if (a[j] != 0) {
        double t = -a[j];
        for (int i = j; i < n; i++) c[i] += t*a[i];
      }
    }
  }
}

// Recursive lower Cholesky. A positive return locates the failing pivot, starting at 1.
static inline int rp_ref_dpotrf2(int n, double A[], size_t lda) {
  if (n == 0) return 0;
  if (n == 1) {
    if (!(A[0] > 0)) return 1;
    A[0] = sqrt(A[0]);
    return 0;
  }
  int n1 = n/2, n2 = n - n1;
  int info = rp_ref_dpotrf2(n1, A, lda);
  if (info) return info;
  double *A21 = A + n1;
  double *A22 = A21 + n1*lda;
  rp_ref_dtrsm(n2, n1, A, lda, A21, lda);
  rp_ref_dsyrk(n2, n1, A21, lda, A22, lda);
  info = rp_ref_dpotrf2(n2, A22, lda);
  return info ? n1 + info : 0;
}

// ILAENV in the bundled reference returns 64 for DPOTRF.
enum { RP_CHOL_BLOCK = 64 };

static inline int rp_ref_dpotrf(int n, double A[], size_t lda) {
  if (n <= RP_CHOL_BLOCK) return rp_ref_dpotrf2(n, A, lda);
  for (int j = 0; j < n;) {
    int jb = mini(RP_CHOL_BLOCK, n - j);
    double *panel = A + j;
    double *diag = panel + j*lda;
    rp_ref_dsyrk(jb, j, panel, lda, diag, lda);
    int info = rp_ref_dpotrf2(jb, diag, lda);
    if (info) return j + info;
    if (j + jb < n) {
      int rows = n - j - jb;
      rp_ref_dgemm(true, rows, jb, j, -1, panel + jb, lda, panel, lda,
        diag + jb, lda, true);
      rp_ref_dtrsm(rows, jb, diag, lda, diag + jb, lda);
    }
    j += jb;
  }
  return 0;
}

// y := y - A*x, with a possibly strided x and a contiguous y.
static inline void rp_ref_dgemv(int m, int n, double A[], size_t lda, double x[],
  size_t incx, double y[]) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
  for (int j = 0; j < n; j++) {
    double t = -x[j*incx];
    double *a = A + j*lda;
    for (int i = 0; i < m; i++) y[i] += t*a[i];
  }
}

static inline void rp_ref_dscal(int n, double alpha, double x[]) {
  for (int i = 0; i < n; i++) x[i] *= alpha;
}

// Lower pivoted Cholesky. Return the rank and zero-based permutation.
// A block spanning the matrix follows the unblocked DPSTF2 arithmetic.
static inline int rp_ref_dpstrf(int n, double a[], int lda, int piv[], double tol,
  double work[]) {
#if defined(__clang__)
#pragma clang fp contract(off)
#endif
#define A(i,j) a[(i) + (size_t)(j)*lda]
  if (n == 0) return 0;
  int pvt = 0;
  double ajj = A(0, 0);
  for (int i = 0; i < n; i++) {
    piv[i] = i;
    if (A(i, i) > ajj) {
      pvt = i;
      ajj = A(i, i);
    }
  }
  if (!(ajj > 0)) return 0;
  double stop = tol < 0 ? n*(DBL_EPSILON/2)*ajj : tol;
  for (int k = 0; k < n;) {
    int end = k + mini(RP_CHOL_BLOCK, n - k);
    for (int i = k; i < n; i++) work[i] = 0;
    for (int j = k; j < end; j++) {
      for (int i = j; i < n; i++) {
        if (j > k) work[i] += A(i, j-1)*A(i, j-1);
        work[n+i] = A(i, i) - work[i];
      }
      if (j > 0) {
        pvt = j;
        ajj = work[n+j];
        for (int i = j + 1; i < n; i++) {
          if (work[n+i] > ajj) {
            pvt = i;
            ajj = work[n+i];
          }
        }
        if (!(ajj > stop)) {
          A(j, j) = ajj;
          return j;
        }
      }
      if (j != pvt) {
        A(pvt, pvt) = A(j, j);
        swap(j, &A(j, 0), lda, &A(pvt, 0), lda);
        if (pvt < n - 1) swap(n - pvt - 1, &A(pvt+1, j), 1, &A(pvt+1, pvt), 1);
        swap(pvt - j - 1, &A(j+1, j), 1, &A(pvt, j+1), lda);
        double w = work[j];
        work[j] = work[pvt];
        work[pvt] = w;
        int p = piv[j];
        piv[j] = piv[pvt];
        piv[pvt] = p;
      }
      ajj = sqrt(ajj);
      A(j, j) = ajj;
      if (j < n - 1) {
        int rows = n - j - 1;
        rp_ref_dgemv(rows, j - k, &A(j+1, k), lda, &A(j, k), lda, &A(j+1, j));
        rp_ref_dscal(rows, 1/ajj, &A(j+1, j));
      }
    }
    if (end < n) {
      rp_ref_dsyrk(n - end, end - k, &A(end, k), lda, &A(end, end), lda);
    }
    k = end;
  }
#undef A
  return n;
}

#if defined(__clang__) || defined(_MSC_VER)
#pragma float_control(pop)
#elif defined(__GNUC__)
#pragma GCC pop_options
#endif
