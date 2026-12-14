test_that("randompack_rng creates a working RNG", {
  rng <- randompack_rng("pcg64")
  expect_true(is.list(rng) || is.environment(rng))
})

test_that("engines returns a data frame", {
  engines <- randompack_engines()
  expect_true(is.data.frame(engines))
  expect_true(all(c("engine", "description") %in% names(engines)))
})

test_that("serialize and deserialize restore RNG state and sampling options", {
  rng1 <- randompack_rng("pcg64", bitexact = TRUE, full_mantissa = TRUE)
  rng1$seed(555)
  rng1$unif(10)
  state <- rng1$serialize()
  rng2 <- randompack_rng("pcg64")
  rng2$deserialize(state)
  expect_identical(rng1$unif(100), rng2$unif(100))
  expect_identical(rng1$lognormal(100), rng2$lognormal(100))
})

test_that("duplicate creates independent RNG with identical initial state", {
  rng1 <- randompack_rng("pcg64")
  rng2 <- rng1$duplicate()
  expect_identical(rng1$unif(5), rng2$unif(5))
  rng1$unif(1)
  expect_false(identical(rng1$unif(5), rng2$unif(5)))
})
