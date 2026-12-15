# R/randompack_continuous.R

# Univariate native routines read the pointer from the RNG object.
methods_continuous <- list(
  unif = function(len, a = 0, b = 1) {
    .Call(randompack_unif_R, self, len, a, b)
  },

  normal = function(len, mu = 0, sigma = 1) {
    .Call(randompack_normal_R, self, len, mu, sigma)
  },

  skew_normal = function(len, mu = 0, sigma = 1, alpha) {
    .Call(randompack_skew_normal_R, self, len, mu, sigma, alpha)
  },

  lognormal = function(len, mu = 0, sigma = 1) {
    .Call(randompack_lognormal_R, self, len, mu, sigma)
  },

  gumbel = function(len, mu = 0, beta = 1) {
    .Call(randompack_gumbel_R, self, len, mu, beta)
  },

  pareto = function(len, xm, alpha) {
    .Call(randompack_pareto_R, self, len, xm, alpha)
  },

  exp = function(len, scale = 1) {
    .Call(randompack_exp_R, self, len, scale)
  },

  gamma = function(len, shape, scale = 1) {
    .Call(randompack_gamma_R, self, len, shape, scale)
  },

  chi2 = function(len, nu) {
    .Call(randompack_chi2_R, self, len, nu)
  },

  beta = function(len, a, b) {
    .Call(randompack_beta_R, self, len, a, b)
  },

  t = function(len, nu) {
    .Call(randompack_t_R, self, len, nu)
  },

  f = function(len, nu1, nu2) {
    .Call(randompack_f_R, self, len, nu1, nu2)
  },

  weibull = function(len, shape, scale = 1) {
    .Call(randompack_weibull_R, self, len, shape, scale)
  },

  mvn = function(n, Sigma, mu = NULL) {
    ptr <- .subset2(self, "ptr")
    if (is.null(ptr)) stop("RNG is not initialized")
    if (!is.numeric(n) || length(n) != 1L || is.na(n) || !is.finite(n))
      stop("n must be a finite numeric scalar")
    if (n < 0 || n != floor(n)) stop("n must be a non-negative integer")
    if (n > .Machine$integer.max) stop("n exceeds the matrix dimension limit")
    n <- as.integer(n)
    if (is.null(Sigma)) stop("Sigma must not be NULL")
    if (!is.matrix(Sigma) || !is.numeric(Sigma))
      stop("Sigma must be a numeric matrix")
    d <- nrow(Sigma)
    if (d <= 0L || ncol(Sigma) != d)
      stop("Sigma must be a non-empty square matrix")
    if (!is.double(Sigma)) storage.mode(Sigma) <- "double"
    error <- .Call(randompack_check_covariance_R, Sigma)
    if (!is.null(error)) {
      if (anyNA(Sigma)) stop("Sigma must not contain NA")
      stop(error)
    }
    if (!is.null(mu)) {
      if (!is.numeric(mu)) stop("mu must be a numeric vector")
      mu <- as.numeric(mu)
      if (length(mu) != d) stop("mu length must match Sigma")
      if (anyNA(mu)) stop("mu must not contain NA")
      if (!all(is.finite(mu))) stop("mu must be finite")
    }
    if (n == 0L) return(matrix(numeric(), nrow = 0L, ncol = d))
    .Call(randompack_mvn_R, ptr, n, Sigma, mu)
  }
)
