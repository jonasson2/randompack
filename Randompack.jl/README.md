# Randompack.jl

This package provides Julia bindings to the C library Randompack, which also has
interfaces for R, Fortran, and Python. Its random number generators include
`xoshiro256++`, `xoshiro256**`, PCG64 DXSM, sfc64, ranlux++, Philox, and ChaCha20.
The library provides full-range and bounded integer draws, permutations, and
sampling without replacement. Its 14 continuous distributions include uniform,
normal, exponential, beta, gamma, skew-normal, and multivariate normal.

The default engine, xoshiro256++, uses SIMD instructions for bulk generation.
Its performance matches or exceeds that of Julia’s built-in random number
generator in bulk benchmarks.

For implementation details and benchmarks, see the
[project README](https://github.com/jonasson2/randompack). Instructions for
building and testing the Julia interface are in the
[developer guide](https://github.com/jonasson2/randompack/blob/main/DEVELOPMENT.md).
For instructions on publishing a new version, see the
[release guide](https://github.com/jonasson2/randompack/blob/main/RELEASING.md).

## Cross-platform consistency

With `rng_create(bitexact=true)`, draws from all supported distributions
agree bit for bit across platforms. Use the same engine, seed, generator
options, distribution parameters, and sequence of calls, including the number
of draws per call.

In the default mode, draws from U(0,1), N(0,1), Exp(1), and the integer
distributions also agree bit for bit. Other univariate distributions typically
agree to within a few units in the last place. Multivariate normal draws agree
up to rounding error, even when the covariance matrix is singular or nearly
singular.

## Usage

### Installation, setup, and seeding
```julia
] add Randompack   # add to active environment (run once per environment)
using Randompack   # load package into session

rng = rng_create()                    # default engine (x256++simd)
rng = rng_create("pcg64")             # specified engine; rng is randomized by default
Randompack.engines()                  # list available engines
rng_seed!(rng, 123)                   # deterministic seed
rng_seed!(rng, 123; spawn_key=[1, 2]) # independent substreams
Randompack.randomize!(rng)            # seed from system entropy
rng2 = Randompack.duplicate(rng)      # identical independent copy
```

### Continuous distributions
```julia
x = random_unif(rng, 100)                 # 100 draws from U(0,1)
y = random_unif(rng, 100; a=2, b=5)       # 100 draws from U(2,5)
s = random_unif(rng)                      # scalar draw
z = random_normal(rng, 5)                 # 5 standard normal draws
t = random_normal(rng, 5; mu=2, sigma=3)  # 5 normal draws, mean 2, standard deviation 3
u = random_beta(rng, 50; a=2, b=5)        # 50 draws from the Beta(2,5) distribution
v = random_normal(rng, Float32, 5)        # single precision
random_unif!(rng, x)                      # use shape and data type of x
```

### Discrete distributions
```julia
x = random_int(rng, 1:6, 100)      # integers in [1,6] (inclusive)
p = random_perm(rng, 10)           # permutation of 1:10
s = random_sample(rng, 20, 5)      # 5-element sample from 1:20 (without replacement)
```

### Multivariate normal

For `n` draws in `d` dimensions, the result is an `n` by `d` matrix with
one draw per row.
R, Python, Julia, and the default Fortran layout use the same draw order.

```julia
rng = rng_create("x256++simd"; bitexact=true)
rng_seed!(rng, 123)
Sigma = [1.0 0.2; 0.2 2.0]
X = random_mvn(rng, 100, Sigma)                  # zero mean
Y = random_mvn(rng, 50, Sigma; mu=[1.0, 2.0])    # specified mean
Z = zeros(100, 2)                                # 2 columns
random_mvn!(rng, Z, Sigma)                       # fill the existing matrix
```

### State control and serialization
```julia
rngc = rng_create("chacha20")
rngp = rng_create("philox")
rngq = rng_create("pcg64")
rngr = rng_create("ranlux++")
rngs = rng_create("sfc64")
rngw = rng_create("cwg128")
rngx = rng_create("x256**")
rngz = rng_create("squares")
rngy = rng_create("x256**")

Randompack.pcg64_set_inc!(rngq, [3, 5])       # change PCG stream increment     
Randompack.advance!(rngq, 2^16)               # advance pcg64 by 2^16 steps
Randompack.advance!(rngq, [2^16, 0])          #	also advances by 2^16 steps     
Randompack.jump!(rngq, 16)                    # and also advances by 2^16 steps 
Randompack.jump!(rngr, 32)                    # jump ranlux++ by 2^32 steps     
Randompack.jump!(rngx, 128)                   # jump x256** by 2^128 steps      
Randompack.chacha_set_nonce!(rngc, [7,11,13]) # change nonce (each entry < 2^32)
Randompack.cwg128_set_weyl!(rngw, [3,5])      # change CWG128 Weyl increment    
Randompack.sfc64_set_abc!(rngs, [7,11,13])    # change a, b, c                  
Randompack.philox_set_key!(rngp, [4,6])       # change Philox key               
Randompack.squares_set_key!(rngz, 4)          # change squares key              
Randompack.set_state!(rngx, [1,2,3,4])        # general state setter            

state = Randompack.serialize(rngx)     # copy engine state of rngx
Randompack.deserialize!(rngy, state)   # and put in rngy (engines must match)

rng = rng_create(bitexact=true)           # use bit-exact mode
rng = rng_create("philox"; bitexact=true) # bitexact with specified engine
rng = rng_create(full_mantissa=true)      # enable full 53-bit mantissa
                                          # (52-bit is default)           
```
