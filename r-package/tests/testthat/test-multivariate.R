test_that("mvn returns an n by d matrix", {
  rng <- randompack_rng("pcg64")
  Sigma <- diag(2)
  x <- rng$mvn(5, Sigma)
  expect_true(is.matrix(x))
  expect_equal(dim(x), c(5, 2))
  expect_true(all(is.finite(x)))
})

test_that("mvn accepts a mean vector", {
  rng <- randompack_rng("pcg64")
  Sigma <- diag(3)
  x <- rng$mvn(4, Sigma, mu = c(1, 2, 3))
  expect_true(is.matrix(x))
  expect_equal(dim(x), c(4, 3))
  expect_true(all(is.finite(x)))
})

test_that("mvn accepts mu = NULL", {
  rng <- randompack_rng("pcg64")
  Sigma <- diag(2)
  x <- rng$mvn(3, Sigma, mu = NULL)
  expect_true(is.matrix(x))
  expect_equal(dim(x), c(3, 2))
  expect_true(all(is.finite(x)))
})

test_that("mvn validates Sigma shape and symmetry", {
  rng <- randompack_rng("pcg64")
  Sigma_ns <- matrix(1, 2, 3)
  expect_error(rng$mvn(2, Sigma_ns))
  Sigma_as <- matrix(c(1, 2, 3, 4), 2, 2)
  expect_error(rng$mvn(2, Sigma_as))
})

test_that("mvn validates mu length", {
  rng <- randompack_rng("pcg64")
  Sigma <- diag(2)
  expect_error(rng$mvn(2, Sigma, mu = c(1, 2, 3)))
})

test_that("mvn rejects invalid covariance entries before drawing", {
  rng <- randompack_rng()
  ref <- rng$duplicate()
  for (n in c(0, 4)) {
    s <- diag(2)
    s[2, 1] <- 1e-15
    expect_error(rng$mvn(n, s), "Sigma must be symmetric")
    s[1, 1] <- -Inf
    expect_error(rng$mvn(n, s), "Sigma must be finite")
    for (v in c(NaN, NA_real_)) {
      s[1, 2] <- v
      expect_error(rng$mvn(n, s), "Sigma must not contain NA")
    }
  }
  expect_identical(rng$raw(8), ref$raw(8))
})

test_that("mvn draws the standard normals one column at a time in both modes", {
  for (bitexact in c(FALSE, TRUE)) {
    for (n in c(1L, 1003L)) {
      rng <- randompack_rng("x256++simd", bitexact = bitexact)
      rng$seed(123)
      ref <- rng$duplicate()
      expected <- cbind(ref$normal(n), ref$normal(n))
      expect_identical(rng$mvn(n, diag(2)), expected)
      expect_identical(rng$raw(8), ref$raw(8))
    }
  }
})

test_that("bit-exact mvn matches the C reference and subsequent bytes", {
  # C 'N' reference with nonzero mean from tests/TestBitexact.c.
  L <- rbind(c(1, 0, 0), c(0x1.ffffffcp-1, 1, 0), c(-0.5, 0.25, 2))
  expected <- rbind(
    c(0x1.71a10cb981f00p+0, -0x1.5828b38c2248ep+1, -0x1.180d93fddacdep+0),
    c(-0x1.c32947ff69b90p+0, -0x1.10bbd1899f65dp+2, 0x1.da7e1e80c15f6p+0),
    c(0x1.70e2f647b9c42p+0, -0x1.8e2b367ab1b9ap+1, -0x1.c4de2b18a72c0p-6),
    c(0x1.95dfef13cf9dap+0, -0x1.ac6b1cc08db0cp-2, -0x1.2f03d316345f4p-2)
  )
  rng <- randompack_rng("x256++", bitexact = TRUE)
  rng$seed(123)
  x <- rng$mvn(4, tcrossprod(L), mu = c(0.5, -2, 1.25))
  expect_identical(writeBin(as.double(x), raw()), writeBin(as.double(expected), raw()))
  expect_identical(rng$raw(8), as.raw(c(0x75, 0x34, 0xa5, 0x50, 0x8d, 0x55, 0xb1, 0x25)))
})

test_that("an empty mvn draw preserves the RNG state", {
  rng <- randompack_rng(bitexact = TRUE)
  rng$seed(123)
  ref <- rng$duplicate()
  expect_identical(dim(rng$mvn(0, diag(2))), c(0L, 2L))
  expect_identical(rng$raw(8), ref$raw(8))
  expect_error(rng$mvn(2^31, diag(2)), "dimension limit")
})

test_that("bit-exact mvn rounds products separately for a rank-two covariance", {
  # Pivoting recovers these two factor columns. The second coordinate
  # detects a fused multiply-add even when the RNG advances identically.
  L <- rbind(c(0, 0), c(0.75, 0.625), c(2, 0), c(0, 1))
  n <- 31L
  rng <- randompack_rng("x256++simd", bitexact = TRUE)
  rng$seed(123)
  ref <- rng$duplicate()
  z <- matrix(ref$normal(2*n), n, 2)
  expected <- cbind(0, 0.75*z[, 1] + 0.625*z[, 2], 2*z[, 1], z[, 2])
  x <- rng$mvn(n, tcrossprod(L))
  expect_identical(writeBin(as.double(x), raw()), writeBin(as.double(expected), raw()))
  expect_identical(rng$raw(8), ref$raw(8))
})
