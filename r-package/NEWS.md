# randompack (development version)

* Fix undefined shifts of negative exponents in the exponential functions
  used for bit-exact lognormal draws.

# randompack 0.1.12

* `rng$mvn()` now produces bit-exact draws for full-rank and singular
  covariance matrices when the generator is created with
  `randompack_rng(bitexact = TRUE)`. To reproduce draws across platforms,
  use the same generator settings, seed, inputs, and number of rows per call.
* With the same inputs, default multivariate normal draws are now repeatable
  across platforms within floating-point rounding tolerance for singular and
  nearly singular covariance matrices.
* Requesting zero multivariate normal draws returns a matrix with zero rows
  and leaves the generator at the same position in the stream.
* Reduce call overhead for continuous draws. Small univariate batches are
  about twice as fast in benchmarks, with additional savings from moving the
  RNG pointer lookup into C.
* Builds with NVIDIA's C compiler disable fused multiply-add operations in
  the bundled C library to preserve bit-exact results.
