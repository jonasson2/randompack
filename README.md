# Randompack [https://github.com/jonasson2/randompack]

## Introduction

Randompack is a library for random number generation written in C. It is
intended to be robust, portable, fast, and easy to use, while placing emphasis
on correctness and reproducibility. The library provides a range of
distributions, including raw bit-streams, bounded and interval-based integers,
permutations and sampling without replacement, uniform and normal variates, and
several other commonly used continuous distributions. All distribution
algorithms are implemented directly from their original or standard published
descriptions, with care taken to avoid undocumented shortcuts or ad-hoc
modifications.

The generators include several members of Vigna and Blackman’s xor family,
O’Neill’s PCG64, the Philox generator by Salmon and Moraes, and Bernstein’s
ChaCha20. Randompack follows the published reference definitions and provides
its own MIT-licensed implementation of Sibidanov’s ranlux++ generator, whose
original implementation is GNU-licensed. The test suite includes unit tests,
distributional checks, and comparisons with upstream implementations and known
reference streams.

Randompack is designed for high-performance bulk generation. It uses buffering
and inlining in tight, low-overhead inner loops, minimizing per-sample overhead
when drawing large numbers of variates (currently using an internal buffer of
144 64-bit words, i.e. 1152 bytes). The library is thread-safe, released under
the MIT licence, and built using the Meson build system with Ninja as the
default backend. The C11 core is intended to build cleanly on all major
platforms and to serve both as a reliable standalone library and as a common
foundation for language bindings.

The public header file `randompack.h` serves as a compact reference for the C
API: all user-facing functions are declared there, with comments describing the
role of each parameter.

## More information

### Scientific publication

A manuscript about Randompack has been submitted to ACM Transactions on Mathematical
Software (TOMS). The manuscript is also available on arXiv: Kristján Jónasson (2026),
["Randompack: Cross-Platform Reproducible Random Number Generation and Distribution
Sampling"](https://arxiv.org/abs/2605.05099), arXiv:2605.05099.

### Interfaces in the GitHub repository

Interfaces for C, Fortran, R, Python, and Julia have been written; see
[`INTERFACES.md`](https://github.com/jonasson2/randompack/blob/main/INTERFACES.md) in
the project GitHub repository for details. For further development of Randompack, see
[`DEVELOPMENT.md`](https://github.com/jonasson2/randompack/blob/main/DEVELOPMENT.md),
and for release procedures see [`RELEASING.md`](https://github.com/jonasson2/randompack/blob/main/RELEASING.md).

## Distributions

Any supported distribution can be used with any supported generator. The
univariate continuous distributions are available in single and double precision.

- raw random bit streams (uint8, uint16, uint32, and uint64)
- bounded unsigned integers
- signed integers uniform on an interval
- random permutations
- sampling without replacement
- continuous uniform
- normal (standard and general)
- skew-normal
- lognormal
- exponential
- gamma
- beta
- chi-square
- Student’s t
- F
- Weibull
- Gumbel
- Pareto
- multivariate normal (double precision only)

## Random number generators

Randompack offers several underlying random number generators, referred to as
*engines*. ChaCha20 is provided as a cryptographically secure generator. Philox
and squares64 are counter-based generators, while the remaining engines are
state-based. When selecting an engine the names are case-insensitive. In the
following table W denotes the number of 64-bit state words.

| Engine      | W || Description |
| :--- |:---:| --- | :---                                     |
| `x256++simd`| 4 || xoshiro256++, SIMD accelerated           |
| `sfc64simd` | 4 || sfc64, SIMD accelerated                  |
| `x256++`    | 4 || xoshiro256++ (Vigna and Blackman, 2018)  |
| `x256**`    | 4 || xoshiro256** (Vigna and Blackman, 2018)  |
| `x128+`     | 2 || xorshift128+ (Vigna, 2014)               |
| `xoro++`    | 2 || xoroshiro128++ (Vigna and Blackman, 2016)|
| `pcg64`     | 4 || PCG64 DXSM (O’Neill, 2014)               |
| `sfc64`     | 4 || sfc64 (Chris Doty-Humphrey, 2010)        |
| `squares`   | 2 || squares64 (Widynski, 2021)               |
| `philox`    | 6 || Philox-4×64 (Salmon and Moraes, 2011)    |
| `cwg128`    | 5 || cwg128 (Działa, 2022)                    |
| `ranlux++`  | 9 || ranlux++ (Sibidanov, 2017)               |
| `chacha20`  | 6 || ChaCha20 (Bernstein, 2008)               |

## Support functions

A small set of support functions is provided to

- create and free generator instances
- report the last error condition
- initialize generators from a seed
- enable or disable full mantissas for double-precision draws
- enable or disable bit-exact sampling
- set generator state explicitly
- serialize and deserialize generator state

Seeding uses a high-quality seed expansion mechanism with Melissa O'Neill's
seed_seq_fe128, also adopted by NumPy to initialize its random number
generators. The mechanism supports reproducible construction of independent
substreams via optional spawn keys.

For all engines an alternative way of creating independent streams exists:
with jumps for the xor-family and ranlux++, and with setting the key of
the counter based generators squares and philox, the $(a,b,c)$ state of
sfc64, the increment of pcg64 and cwg128, and the nonce of chacha20.
State serialization supports checkpointing and allows simulations
to be stopped and restarted exactly.

Note that for Philox and squares, users should not change the counter while the
generator is in use (via randompack_set_state), contrary to the case when they
are used as pure counter-based generators. Randompack advances their counters
internally as it fills its buffers.

## Cross-platform consistency

With `randompack_bitexact(rng, true)`, draws from all supported distributions
agree bit for bit across platforms. Use the same engine, seed, generator
options, distribution parameters, and sequence of calls, including the number
of draws per call.

In the default mode, draws from U(0,1), N(0,1), Exp(1), and the integer
distributions also agree bit for bit. Other univariate distributions typically
agree to within a few units in the last place. Multivariate normal draws agree
up to rounding error, even when the covariance matrix is singular or nearly
singular. For the cross-platform test results, see
[Testing bit-exactness](#testing-bit-exactness).

## Verification

Correctness of the underlying random number generators is a central design goal
of Randompack. For most engines, the raw bit-stream output is verified directly
against independent reference implementations from authoritative upstream
sources or widely used mainstream libraries.

Philox is verified against the Random123 reference implementation, ChaCha20
against the official RFC 8439 test vectors, PCG64 against NumPy, and
xoshiro256++ and xoshiro256** against Rust’s standard implementation. For
engines where no widely accepted reference streams are readily available
(xorshift128+, xoroshiro128++, cwg128, sfc64, and squares64), verification
relies on careful implementation of the published algorithms together with
the distributional checks described under [Testing](#testing).

## SIMD support

The two SIMD (single-instruction multiple-data) accelerated engines use the
SIMD instruction sets of modern CPUs, AVX2, AVX-512 and NEON, to speed up
execution. Eight independent RNG streams are advanced in parallel. On NEON (e.g.
Apple M-series) processors vector instructions provide two lanes, and each lane
uses instruction-level parallelism (ILP) via loop unrolling to give four
independent execution chains. On x86-64 processors with AVX2, four SIMD lanes
with two chains are used, and on AVX-512 eight lanes. On other processors
eight-way loop unrolling is used to advance the eight streams.

## Installation

### Building from sources

Building Randompack requires Meson, Ninja, C and Fortran compilers, and
`pkg-config`. Clone the source and enter its directory:

```sh
    git clone https://github.com/jonasson2/randompack.git
    cd randompack
```

Choose either a system-wide or user-local installation before configuring the
build. For source installations, specifying `--libdir=lib` is recommended to
ensure consistent library paths across platforms. The commands below use this
setting. Without an explicit `libdir`, Meson may choose a platform-specific
multiarch directory.

For a system-wide installation, configure, build, test, and install with:

```sh
    meson setup build --buildtype=release --prefix=/usr/local --libdir=lib
    ninja -C build
    meson test -C build
    sudo meson install -C build
```
For a user-local installation that does not require `sudo`, use `~/.local`:

```sh
    meson setup build --buildtype=release --prefix="$HOME/.local" --libdir=lib
    ninja -C build
    meson test -C build
    meson install -C build
```

Make the user-local installation visible to `pkg-config` in the current shell:

```sh
    export PKG_CONFIG_PATH="$HOME/.local/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
```

This export sets `PKG_CONFIG_PATH` if it is undefined, or prepends the new
directory to it if it exists. Add the export to the appropriate shell startup
file if the user-local installation should be available in future shells. No
such setting is normally needed for a system-wide installation. In either case,
verify the installed version and inspect the compiler and linker flags with:

```sh
    pkg-config --modversion randompack
    pkg-config --cflags --libs randompack
```

Other projects can then use `pkg-config` to compile and link against Randompack,
for example:

```sh
    cc -o myprog myprog.c $(pkg-config --cflags --libs randompack)
```

### Installing from conda-forge

To install the library and headers in the active conda environment, run

```sh
    conda install -c conda-forge librandompack
```

The installation prefix is available in `$CONDA_PREFIX`. To compile and link
a C program, install `pkg-config` in the same environment and use it to obtain
the compiler and linker flags.

```sh
    conda install -c conda-forge pkg-config
    cc -o myprog myprog.c $(pkg-config --cflags --libs randompack)
```

## Testing

The C tests in the repository's `tests/` folder cover API behavior,
reproducibility, and the statistical properties of the samples. They check,
for example, that

- zero-length buffers are handled correctly
- invalid inputs return an error
- the same seed produces identical output
- different seeds produce different outputs
- drawn variates are contained in each distribution's support
- the frequency of each bit in bit streams is statistically balanced
- counts across all values of bounded and interval integer draws are balanced
- for continuous distributions, applying the probability integral transform
  gives uniform samples whose bin counts, mean, variance, skewness, and
  kurtosis pass statistical tests
  
The Meson option `build_tests` defaults to true. The test framework
supports increasing the size of generated test vectors (currently ranging from
`2e4` to `5e5`) for more comprehensive, longer-running test suites.

The standard, comprehensive, and quick suites can be run as follows.

```sh
    meson test -C build
    meson test -C build --suite comprehensive
    meson test -C build --suite quick
```

For full coverage, run the comprehensive suite on x86-64 Linux (both AVX2 and
AVX-512), ARM64 macOS and Linux, and Windows. On one platform, also test the
built-in BLAS and the fallback code for machines without SIMD or 128-bit
multiplication. The following script builds and tests each variant in its own
directory.

```sh
    scripts/run-test-variants.sh
```

### Testing bit-exactness

The C tests compare draws from a fixed seed with the same reference results
on each platform. For uniform, normal, lognormal, gamma, and Weibull draws,
they compare checksums in both single and double precision. For multivariate
normal draws, they check the covariance factor and the samples in all three
layouts using both full-rank and singular covariance matrices. The tests
expect the same samples in layouts `'N'` (column-major) and `'R'` (row-major).
Layout `'T'` follows a different draw order. Both the univariate and
multivariate tests check the next eight bytes from the generator to verify
how far the stream advanced.

These checks run automatically in the standard suite and appear under
`Bitexact` in the test output. The comprehensive suite repeats them with an
eight-word buffer when `build_buf8_tests` is enabled (the default).

To repeat the comparison, use the same Randompack revision on each platform
and a separate release build directory for each compiler. The following
example runs both suites with GCC.

```sh
    CC=gcc meson setup build-gcc --buildtype=release
    meson test -C build-gcc --print-errorlogs
    meson test -C build-gcc --setup comprehensive --suite comprehensive --print-errorlogs
```

Include Clang, Intel `icx`, NVIDIA `nvc`, and MSVC where available. Meson adds
`-Mnofma` for `nvc` to prevent the compiler from fusing multiply-add operations.
On systems with an installed BLAS, run the tests with both `-Dblas=system`
and `-Dblas=builtin`.

#### Verified configurations

The univariate tests and the multivariate normal tests for layouts `'N'` and
`'T'` passed with each compiler listed below.

| Platform | Compilers |
| --- | --- |
| macOS, Apple Silicon (ARM64) | Apple Clang 17.0.0, GCC 15.2.0 |
| macOS, x86-64 under Rosetta | Apple Clang 17.0.0 |
| Ubuntu 24.04, NVIDIA DGX Spark (ARM64) | GCC 13.3.0, Clang 18.1.3, NVIDIA `nvc` 26.3 |
| Ubuntu 24.04, Intel Core i5-1335U (x86-64) | GCC 14.3.0, Clang 18.1.8, Intel `icx` 2026.2.1 |
| Rocky Linux 8.5, Intel Xeon Platinum 8358 (x86-64) | GCC 14.3.0, Clang 17.0.6, Intel `icx` 2025.3.0, NVIDIA `nvc` 23.7 |

The row-major tests also passed with Apple Clang and GCC on Apple Silicon,
Apple Clang under Rosetta, and NVIDIA `nvc` on the DGX Spark.
The Apple Clang build on ARM64 macOS passed the comprehensive suite,
including the eight-word buffer tests. Testing with MSVC on Windows is pending.

## Timing

Randompack includes a small set of benchmarking programs in the repository's
`benchmark/` folder, intended to measure raw generator throughput and per-value
distribution costs. All benchmarks are implemented as standalone C programs
with a small number of command-line options; details are available via the `-h`
option.

- `TimeEngines` measures the throughput of each random number generator in
  ns/draw and MB/s by repeatedly drawing blocks of 4096 `uint64` values.
- `TimeDistributions` reports time per generated value (in ns) for each
  univariate continuous distribution in double and float, using the default engine
  (`xoshiro256++`) and bulk draws of 4096-word blocks.
- `TimeIntegers` reports time per generated value (in ns) for bulk draws of
  selected integer distributions.
- `TimeMvn` compares multivariate normal sampling times in default and
  bit-exact modes, both with and without reusing the covariance factor.

There are also timing programs for other random-generation libraries but many 
of these are tied to the language interface benchmarks. They are described in
INTERFACES.md in the GitHub repository.

## External statistical validation

Two external statistical validation suites are supported. These may be used to
check the raw bit streams generated by randompack's engines.

- TestU01 (L'Ecuyer and Simard 2007) via `TestU01Driver`
- PractRand (Doty-Humphrey 2013) via `RawStream`

To run TestU01, install it under a prefix such as `$HOME/testu01`, then configure
and build Randompack with:

```sh
    meson setup build-testu01 --buildtype=release \
      -DTestU01_prefix="$HOME/testu01"
    ninja -C build-testu01
    build-testu01/examples/TestU01Driver -h
```

`TestU01Driver -c` runs Crush and `TestU01Driver -b` runs BigCrush. The build
also provides `TestU01PIT` for testing transformed distribution output.

## C API overview by example

Additional C example programs are provided in the repository's `examples/`
folder.

For readability, the short examples below omit error checking; a later example
shows usage with error checking.

### Minimal example: N(0,1), automatically randomized rng, default engine
```c
    #include <stdio.h>
    #include <randompack/randompack.h>

    int main(void) {
      randompack_rng *rng = randompack_create(0);
      double x[5];
      randompack_norm(x, 5, rng);
      for (int i = 0; i < 5; i++) printf("%g\n", x[i]);
      randompack_free(rng);
      return 0;
    }
```
### N(3,2), PCG64 engine, seeded with 42
```c
    #include <stdio.h>
    #include <randompack/randompack.h>

    int main(void) {
      randompack_rng *rng = randompack_create("pcg64");
      randompack_seed(42, 0, 0, rng);
      double x[5];
      randompack_normal(x, 5, 3.0, 2.0, rng);
      for (int i = 0; i < 5; i++) printf("%g\n", x[i]);
      randompack_free(rng);
      return 0;
    }
```
### Secondary distributions
```c
    #include <stdio.h>
    #include <randompack/randompack.h>

    int main(void) {
      randompack_rng *rng = randompack_create(0);
      randompack_seed(7, 0, 0, rng);
      double x[5];
      randompack_chi2(x, 5, 5, rng);
      randompack_weibull(x, 5, 2, 3, rng);
      randompack_skew_normal(x, 5, 0, 1, 1, rng);
      randompack_free(rng);
      return 0;
    }
```
### Integer range example
```c
    #include <stdio.h>
    #include <randompack/randompack.h>

    int main(void) {
      randompack_rng *rng = randompack_create(0);
      randompack_seed(7, 0, 0, rng);
      int xi[5];
      long long xl[5];
      randompack_int(xi, 5, -3, 8, rng);
      randompack_long_long(xl, 5, -10, 10, rng);
      for (int i = 0; i < 5; i++)
        printf("%d %lld\n", xi[i], xl[i]);
      randompack_free(rng);
      return 0;
    }
```
### Raw bitstream example
```c
    #include <stdio.h>
    #include <randompack/randompack.h>

    int main(void) {
      randompack_rng *rng = randompack_create(0);
      long long xi[2];
      unsigned char xb[1];
      randompack_raw(xi, sizeof(xi), rng);
      randompack_raw(xb, sizeof(xb), rng);
      printf("%lld %lld %u\n", xi[0], xi[1], (unsigned)xb[0]);
      randompack_free(rng);
      return 0;
    }
```
### State control and serialization
```c
    #include <stdio.h>
    #include <stdlib.h>
    #include <stdint.h>
    #include <randompack/randompack.h>

    int main(void) {
      randompack_rng *rngq = randompack_create("pcg64");
      randompack_rng *rngr = randompack_create("ranlux++");
      randompack_rng *rngx = randompack_create("x256**");
      randompack_rng *rngy = randompack_create("x256**");
      randompack_rng *rng = randompack_create(0);
      uint64_t inc[2] = {3, 5};
      uint64_t delta[2] = {1ULL << 16, 0};
      uint64_t state[4] = {1, 2, 3, 4};
      uint8_t *buf;
      int len = 0;
      randompack_pcg64_set_inc(inc, rngq);
      randompack_advance(delta, rngq);
      randompack_jump(16, rngq);
      randompack_jump(32, rngr);
      randompack_jump(128, rngx);
      randompack_set_state(state, 4, rngx);
      randompack_serialize(0, &len, rngx);
      buf = malloc(sizeof(buf[0])*len);
      randompack_serialize(buf, &len, rngx);
      randompack_deserialize(buf, len, rngy);
      randompack_bitexact(rng, true);
      randompack_full_mantissa(rng, true);
      free(buf);
      randompack_free(rng);
      randompack_free(rngy);
      randompack_free(rngx);
      randompack_free(rngr);
      randompack_free(rngq);
      return 0;
    }
```

### Example with full error checking
```c
    #include <stdio.h>
    #include <randompack/randompack.h>

    int main(void) {
      bool ok;
      double x[10];
      randompack_rng *rng = 0;
      rng = randompack_create("x256++");
      if (!rng) {
        fprintf(stderr, "rng creation failed\n");
        return 1;
      }
      ok = randompack_seed(12345, 0, 0, rng);
      if (!ok) goto end;
      ok = randompack_norm(x, 10, rng);
      if (!ok) goto end;
      for (int i = 0; i < 10; i++) printf("% .17g\n", x[i]);

    end:
      char *msg = randompack_last_error(rng);
      if (msg)
        fprintf(stderr, "randompack error: %s\n", msg);
      randompack_free(rng);
      return msg ? 1 : 0;
    }
```
### Threads example demonstrating spawn key seeding
Each thread uses the same base seed and its thread ID as a spawn key,
giving it an independent, reproducible substream. This example uses POSIX
threads. See `examples/MpiThreadExample.c` for another use of spawn keys.
```c
    // Simple pthread example.
    // Launch M threads. Each thread derives an independent RNG stream from a
    // common seed via a spawn key and computes max(U(0,1)) over N draws.

    #include <stdint.h>
    #include <stdio.h>
    #include <pthread.h>

    #include <randompack/randompack.h>

    enum { M = 10, N = 100000 };
    static int seed = 42;

    typedef struct {
      int stream_id;
      double result;
    } job;

    static void *worker(void *arg) {
      job *j = arg;
      randompack_rng *rng = randompack_create(0);
      if (!rng) return 0;
      uint32_t spawn_key[1];
      spawn_key[0] = j->stream_id;
      if (!randompack_seed(seed, spawn_key, 1, rng)) {
        randompack_free(rng);
        return 0;
      }
      double m = 0;
      for (int i = 0; i < N; i++) {
        double u;
        randompack_u01(&u, 1, rng);
        if (u > m) m = u;
      }
      j->result = m;
      randompack_free(rng);
      return 0;
    }

    int main(void) {
      pthread_t th[M];
      job jobs[M];
      for (int i = 0; i < M; i++) {
        jobs[i].stream_id = i;
        jobs[i].result = 0;
        pthread_create(&th[i], 0, worker, &jobs[i]);
      }
      for (int i = 0; i < M; i++)
        pthread_join(th[i], 0);
      for (int i = 0; i < M; i++)
        printf("stream %d: max = %.6f\n", i, jobs[i].result);
      return 0;
    }
```
