# randompack

This package provides Python bindings to the C library Randompack, which also has
interfaces for Julia, R, and Fortran. Its random number generators include
`xoshiro256++`, `xoshiro256**`, PCG64 DXSM, sfc64, ranlux++, Philox, and ChaCha20.
The library provides full-range and bounded integer draws, permutations, and
sampling without replacement. Its 14 continuous distributions include uniform,
normal, exponential, beta, gamma, skew-normal, and multivariate normal.

The default engine, xoshiro256++, uses SIMD instructions for bulk generation.
In benchmarks of uniform, normal, and exponential draws, it typically runs
3–6 times faster than NumPy.

The [Python API reference](https://randompack.readthedocs.io/) documents the package.
For implementation details and benchmarks, see the
[project README](https://github.com/jonasson2/randompack). Instructions for
building and testing the Python interface are in the
[developer guide](https://github.com/jonasson2/randompack/blob/main/DEVELOPMENT.md).
For instructions on publishing a new version, see the
[release guide](https://github.com/jonasson2/randompack/blob/main/RELEASING.md).

## Cross-platform consistency

With `randompack.Rng(bitexact=True)`, draws from all supported distributions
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
```sh
pip install randompack
```

```python
import numpy as np
import randompack

rng = randompack.Rng()          # default engine (x256++simd)
rng = randompack.Rng("pcg64")   # specified engine; rng is randomized by default
randompack.engines()            # list available engines
rng.seed(123)                   # deterministic seed
rng.seed(123, spawn_key=[1, 2]) # independent substreams
rng.randomize()                 # seed from system entropy
rng2 = rng.duplicate()          # identical independent copy
```

### Continuous distributions
```python
x = rng.unif(100)                   # 100 float64 draws from U(0,1)
y = rng.unif(100, a=2, b=5)         # 100 draws from U(2,5)
s = rng.unif()                      # scalar draw
z = rng.normal(5)                   # 5 standard normal draws
t = rng.normal(5, mu=2, sigma=3)    # 5 normal draws, mean 2, standard deviation 3
u = rng.beta(50, a=2, b=5)          # 50 draws from the Beta(2,5) distribution
v = rng.normal(5, dtype=np.float32) # single precision
rng.unif(out=x)                     # use shape and data type of x
```

### Discrete distributions
```python
x = rng.int(1, 6, size=100)         # integers in [1,6] (inclusive)
p = rng.perm(10)                    # permutation of 0...9
s = rng.sample(20, 5)               # 5-element sample from 0...19 (without replacement)
b = rng.raw(1000)                   # bytes object with 1000 elements
```

### Multivariate normal

For `n` draws in `d` dimensions, the result has shape `(n, d)`. Each row
is one draw, with its coordinates contiguous in memory.
R, Python, Julia, and the default Fortran layout use the same draw order.

```python
rng = randompack.Rng("x256++simd", bitexact=True)
rng.seed(123)
Sigma = np.array([[1.0, 0.2], [0.2, 2.0]])
X = rng.mvn(100, Sigma)                          # zero mean
Y = rng.mvn(50, Sigma, mu=np.array([1.0, 2.0]))  # specified mean
Z = np.zeros((100, 2))                           # 2 columns
rng.mvn(Sigma=Sigma, out=Z)                      # fill the existing array
```

### State control and serialization
```python
rngc = randompack.Rng("chacha20")
rngp = randompack.Rng("philox")
rngq = randompack.Rng("pcg64")
rngr = randompack.Rng("ranlux++")
rngs = randompack.Rng("sfc64")
rngw = randompack.Rng("cwg128")
rngx = randompack.Rng("x256**")
rngy = randompack.Rng("x256**")
rngz = randompack.Rng("squares")

rngq.pcg64_set_inc([3, 5])         # change PCG stream increment
rngq.advance(2**16)                # advance pcg64 by 2^16 steps (< 2^128 ok)
rngq.advance([2**16, 0])           # also advances by 2^16 steps
rngq.jump(16)                      # and also advances by 2^16 steps
rngr.jump(32)                      # jump ranlux++ state by 2^32 steps
rngx.jump(128)                     # jump x256** state by 2^128 steps
rngc.chacha_set_nonce([7, 11, 13]) # change ChaCha20 nonce, each entry < 2^32
rngw.cwg128_set_weyl([3, 5])       # change CWG128 Weyl increment
rngs.sfc64_set_abc([7, 11, 13])    # change a, b, c
rngp.philox_set_key([4,6])         # change Philox key
rngz.squares_set_key(4)            # change squares key
rngx.set_state(state=[1,2,3,4])    # general state setter

state = rngx.serialize()           # copy engine state of rngx
rngy.deserialize(state)            # and put in rngy (engines must match)

rng = randompack.Rng(bitexact=True)            # use bit-exact mode
rng = randompack.Rng("philox", bitexact=True)  # bitexact with specified engine
rng = randompack.Rng(full_mantissa=True)       # enable full 53-bit mantissa
                                               # (52-bit is default)
```
