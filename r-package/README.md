
# randompack

This package provides R bindings to the C library Randompack, which also
has interfaces for Julia, Fortran, and Python. Its random number
generators include `xoshiro256++`, `xoshiro256**`, PCG64 DXSM, sfc64,
ranlux++, Philox, and ChaCha20. The interface provides random bytes,
bounded integer draws, permutations, and sampling without replacement.
Its 14 continuous distributions include uniform, normal, exponential,
beta, gamma, skew-normal, and multivariate normal.

The default engine, xoshiro256++, uses SIMD instructions for bulk
generation. In benchmarks of uniform, normal, and exponential draws, it
typically runs 3–10 times faster than base R and about 1.5 times faster
than dqrng.

For implementation details and benchmarks, see the [project
README](https://github.com/jonasson2/randompack). Instructions for
building and testing the R interface are in the [developer
guide](https://github.com/jonasson2/randompack/blob/main/DEVELOPMENT.md).
For instructions on publishing a new version, see the [release
guide](https://github.com/jonasson2/randompack/blob/main/RELEASING.md).

## Cross-platform consistency

With `randompack_rng(bitexact = TRUE)`, draws from all supported
distributions agree bit for bit across platforms. Use the same engine,
seed, generator options, distribution parameters, and sequence of calls,
including the number of draws per call.

In the default mode, draws from U(0,1), N(0,1), Exp(1), and the integer
distributions also agree bit for bit. Other univariate distributions
typically agree to within a few units in the last place. Multivariate
normal draws agree up to rounding error, even when the covariance matrix
is singular or nearly singular.

## Usage

### Installation, setup, and seeding

``` r
install.packages("randompack")       # From CRAN
library(randompack)

rng <- randompack_rng()              # default engine (x256++simd)
rng <- randompack_rng("pcg64")       # specified engine; rng is randomized by default
randompack_engines()                 # list available engines
rng$seed(123)                        # deterministic seed
rng$seed(123, spawn_key = c(1, 2))   # independent substreams
rng$randomize()                      # seed from system entropy
rng2 <- rng$duplicate()              # identical independent copy
```

### Continuous distributions

``` r
x <- rng$unif(100)            # 100 draws from U(0,1)
y <- rng$unif(100, 2, 5)      # 100 draws from U(2,5)
s <- rng$unif(1)              # scalar draw
z <- rng$normal(5)            # 5 standard normal draws
t <- rng$normal(5, 2, 3)      # 5 normal draws, mean 2, standard deviation 3
u <- rng$beta(50, 2, 5)       # 50 draws from the Beta(2,5) distribution
```

### Discrete distributions

``` r
x <- rng$int(100, 1, 6)       # integers in [1,6]
p <- rng$perm(10)             # permutation of 1:10
s <- rng$sample(20, 5)        # 5-element sample from 1:20
b <- rng$raw(1000)            # raw vector of 1000 bytes
```

### Multivariate normal

For `n` draws in `d` dimensions, the result is an `n` by `d` matrix with
one draw per row. R, Python, Julia, and the default Fortran layout use
the same draw order.

``` r
rng <- randompack_rng("x256++simd", bitexact = TRUE)
rng$seed(123)
Sigma <- matrix(c(1.0, 0.2, 0.2, 2.0), 2, 2)
X <- rng$mvn(100, Sigma)                        # zero mean
Y <- rng$mvn(50, Sigma, mu = c(1.0, 2.0))       # specified mean
```

### State control and serialization

``` r
rngc <- randompack_rng("chacha20")
rngp <- randompack_rng("philox")
rngq <- randompack_rng("pcg64")
rngr <- randompack_rng("ranlux++")
rngs <- randompack_rng("sfc64")
rngw <- randompack_rng("cwg128")
rngx <- randompack_rng("x256**")
rngy <- randompack_rng("x256**")
rngz <- randompack_rng("squares")

rngq$pcg64_set_inc(c(3, 0, 5, 0))              # change PCG stream increment
rngq$advance(2^16)                             # advance pcg64 by 2^16 steps
rngq$advance(c(2^16, 0, 0, 0))                 # same delta in 32-bit words
rngq$jump(16)                                  # also advances by 2^16 steps
rngr$jump(32)                                  # jump ranlux++ state by 2^32 steps
rngx$jump(128)                                 # jump x256** state by 2^128 steps
rngc$chacha_set_nonce(c(7, 11, 13))            # change ChaCha20 nonce
rngw$cwg128_set_weyl(c(3, 0, 5, 0))            # change CWG128 Weyl increment
rngs$set_state(c(1, 0, 2, 0, 3, 0, 17, 0))     # set full sfc64 state
rngs$sfc64_set_abc(c(7, 0, 11, 0, 13, 0))      # update only a, b, c
rngp$set_state(c(1, 0, 2, 0, 3, 0, 4, 0, 0, 0, 0, 0)) # set full Philox state
rngp$philox_set_key(c(4, 0, 6, 0))             # set Philox key
rngz$set_state(c(3, 0, 0, 0))                  # set full Squares state
rngz$squares_set_key(c(4, 0))                  # set Squares key
rngx$set_state(c(1, 0, 2, 0, 3, 0, 4, 0))      # general state setter

state <- rngx$serialize()                      # copy engine state of rngx
rngy$deserialize(state)                        # and put in rngy (engines must match)

rng <- randompack_rng(bitexact = TRUE)           # use bit-exact mode
rng <- randompack_rng("philox", bitexact = TRUE) # bitexact with specified engine
rng <- randompack_rng(full_mantissa = TRUE)      # enable full 53-bit mantissa (52-bit default)
```
