# Randompack Fortran Interface

This package provides Fortran bindings to the C library Randompack, which also has
interfaces for R, Python, and Julia. Its random number generators include
`xoshiro256++`, `xoshiro256**`, PCG64 DXSM, sfc64, ranlux++, Philox, and ChaCha20.
The interface provides raw 32-bit and 64-bit integer draws, bounded integers,
permutations, and sampling without replacement. Its 14 continuous distributions
include uniform, normal, exponential, beta, gamma, skew-normal, and multivariate normal.

The default engine, xoshiro256++, uses SIMD instructions for bulk generation.
The [Fortran benchmark](examples/TimeDistFortran.f90) measures time per draw
in single and double precision.

For implementation details and benchmarks, see the
[project README](https://github.com/jonasson2/randompack). Instructions for
building and testing the Fortran interface are in the
[developer guide](https://github.com/jonasson2/randompack/blob/main/DEVELOPMENT.md).
For instructions on publishing a new version, see the
[release guide](https://github.com/jonasson2/randompack/blob/main/RELEASING.md).

## Cross-platform consistency

With `call rng%create(bitexact=.true.)`, draws from all supported distributions
agree bit for bit across platforms. Use the same engine, seed, generator
options, distribution parameters, and sequence of calls, including the number
of draws per call.

In the default mode, draws from U(0,1), N(0,1), Exp(1), and the integer
distributions also agree bit for bit. Other univariate distributions typically
agree to within a few units in the last place. Multivariate normal draws agree
up to rounding error, even when the covariance matrix is singular or nearly
singular.

## Installation

### Building from source

From the project root, configure and build a release version with Meson and
Ninja. The following commands install it under `/usr/local`.

```sh
meson setup build --buildtype=release --prefix=/usr/local --libdir=lib
meson compile -C build
sudo meson install -C build
```

For a user-local installation, choose a prefix when configuring the build
and add its `pkg-config` directory to the search path.

```sh
meson setup build-local --buildtype=release --prefix="$HOME/.local" --libdir=lib
meson compile -C build-local
meson install -C build-local
export PKG_CONFIG_PATH="$HOME/.local/lib/pkgconfig${PKG_CONFIG_PATH:+:$PKG_CONFIG_PATH}"
```

### Installing from conda-forge

To install the library, the Fortran interface source, and `pkg-config` in
the active conda environment, run

```sh
conda install -c conda-forge librandompack pkg-config
```

### Compiling a Fortran program

Both installation methods provide `randompack.f90`. Compile it with your
program using the same Fortran compiler for both files. For example, with
GNU Fortran and a program named `myprog.f90`, use

```sh
gfortran -o myprog "$(pkg-config --variable=includedir randompack)/randompack/randompack.f90" \
    myprog.f90 $(pkg-config --libs randompack)
```

Use your Fortran compiler in place of `gfortran` if you build with `ifx`,
`nvfortran`, or `flang`.

## Usage

### Setup and seeding

Each call to `rng%create` initializes a new generator. Use `rng%seed` to
reproduce a sequence or supply a spawn key to select an independent substream.

```fortran
program demo_randompack
  use randompack
  implicit none
  character(len=:), allocatable :: names(:), desc(:)
  type(randompack_rng) :: rng, rng2
  double precision :: x(100)
  call rng%create()                         ! default engine (x256++simd)
  call rng%create('pcg64')                  ! specified engine; randomized
  call engines(names, desc)                 ! list available engines
  call rng%seed(123)                        ! deterministic seed
  call rng%seed(123, [1, 2])                ! independent substreams
  call rng%randomize()                      ! seed from system entropy
  call rng%duplicate(rng2)                  ! identical independent copy
  call rng%unif(x)                          ! simple draw into x
end program
```

### Continuous distributions

```fortran
program demo_continuous
  use randompack
  implicit none
  type(randompack_rng) :: rng
  double precision :: x(100), y(100), s(1), z(5), t(5), u(50)
  real :: v(5)
  call rng%create()
  call rng%unif(x)              ! 100 float64 draws from U(0,1)
  call rng%unif(y, 2d0, 5d0)    ! 100 draws from U(2,5)
  call rng%unif(s)              ! one draw in s(1)
  call rng%normal(z)            ! 5 standard normal draws
  call rng%normal(t, 2d0, 3d0)  ! 5 normal draws, mean 2, standard deviation 3
  call rng%beta(u, 2d0, 5d0)    ! 50 draws from the Beta(2,5) distribution
  call rng%normal(v)            ! single precision
  call rng%unif(x)              ! use shape and data type of x
end program
```

### Discrete distributions

```fortran
program demo_discrete
  use, intrinsic :: iso_c_binding, only: c_int32_t, c_int64_t
  use randompack
  implicit none
  type(randompack_rng) :: rng
  integer(c_int32_t) :: i32(100), p32(10), s32(5), raw32(1000)
  integer(c_int64_t) :: i64(100), raw64(1000)
  call rng%create()
  call rng%int(i32, 1, 6)  ! integers in [1,6] (inclusive)
  call rng%int(i64, 1, 6)  ! 64-bit integers in [1,6]
  call rng%perm(p32)       ! permutation of 1...10
  call rng%sample(s32, 20) ! 5-element sample from 1...20 (without replacement)
  call rng%raw(raw32)      ! raw 32-bit bitstream values
  call rng%raw(raw64)      ! raw 64-bit bitstream values
end program
```

### Multivariate normal

For `n` draws in `d` dimensions, the default layout (`trans='N'`) fills
`X(n,d)` with one draw per row, in the same draw order as R, Python, and
Julia. With `trans='T'`, the output is `X(d,n)`, one draw per column, and
the generator uses a different draw order. Supply a double-precision
output matrix or array section, a `d` by `d` covariance matrix, and an optional mean vector
of length `d`.

```fortran
program demo_mvn
  use randompack
  implicit none
  type(randompack_rng) :: rng
  double precision :: Sigma(2,2), X(100,2), Y(50,2), Z(2,50), mu(2)
  Sigma = reshape([1d0, 0.2d0, 0.2d0, 2d0], [2,2])
  mu = [1d0, 2d0]
  call rng%create('x256++simd', bitexact=.true.)
  call rng%seed(123)
  call rng%mvn(X, Sigma)                ! zero mean
  call rng%mvn(Y, Sigma, mu)            ! specified mean
  call rng%mvn(Z, Sigma, mu, trans='T') ! one draw per column
end program
```

### State control and serialization

```fortran
program demo_state
  use, intrinsic :: iso_c_binding, only: c_int8_t, i64 => c_int64_t
  use randompack
  implicit none
  integer(c_int8_t), allocatable :: state(:)
  type(randompack_rng) :: rng, rngc, rngp, rngq, rngr
  type(randompack_rng) :: rngs, rngx, rngy, rngz
  call rngc%create('chacha20')
  call rngp%create('philox')
  call rngq%create('pcg64')
  call rngr%create('ranlux++')
  call rngs%create('sfc64')
  call rngx%create('x256**')
  call rngy%create('x256**')
  call rngz%create('squares')

  call rngq%pcg64_set_inc([3_i64, 5_i64])      ! change PCG stream increment
  call rngq%advance(2**16)                     ! advance pcg64 by 2^16 steps
  call rngq%advance([2_i64**16, 0_i64])        ! same delta as two 64-bit words
  call rngq%jump(16)                           ! also advances by 2^16 steps
  call rngr%jump(32)                           ! jump ranlux++ state by 2^32 steps
  call rngx%jump(128)                          ! jump x256** state by 2^128 steps
  call rngc%chacha_set_nonce([7, 11, 13])      ! change ChaCha20 nonce
  call rngs%sfc64_set_abc([7_i64, 11_i64, 13_i64]) ! change a, b, c
  call rngp%philox_set_key([4_i64, 6_i64])     ! change Philox key
  call rngz%squares_set_key(4)                 ! change Squares key
  call rngx%set_state([1, 2, 3, 4])            ! general state setter

  call rngx%serialize(state)            ! copy engine state of rngx
  call rngy%deserialize(state)          ! and put in rngy (engines must match)

  call rng%create(bitexact=.true.)            ! use bit-exact mode
  call rng%create('philox', bitexact=.true.)  ! bit-exact mode with a specified engine
  call rng%create(full_mantissa=.true.)       ! enable full 53-bit mantissa
                                              ! (52-bit is default)
end program
```

### Errors

On failure, the Fortran interface raises `error stop` with the underlying error
message from the C library when available. `rng%last_error()` returns the most
recent C-side error string for the current RNG instance.

## Notes on types

The univariate continuous distributions accept rank-1 and rank-2 output
arrays of either default `real` or `double precision`. For a single draw,
pass an array of length one.

The integer API is also generic. `rng%int` dispatches to either 32-bit or 64-bit
integer draws depending on the output array type. `rng%perm` and `rng%sample`
also support both 32-bit and 64-bit integer output vectors, and they return
1-based indices. `rng%raw` fills 32-bit or 64-bit integer arrays with raw random
bitstream values.

The seed and optional spawn key may use either 32-bit or 64-bit integers.
Use the same integer kind for both. The seed and each element of the spawn
key must fit in a signed 32-bit integer.
