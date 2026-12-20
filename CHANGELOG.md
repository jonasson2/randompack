# Changelog

## [Unreleased]

- The release guide and scripts now cover registry and PR checks, resumable
  version updates, tagged wheel builds and protected Python and R checksums.
- Python release checks compare all files with TestPyPI and PyPI, identify
  missing uploads and test fresh installs from source and both indexes.
- Source synchronization now detects changes even when file sizes and
  timestamps match.

## [0.1.13] - 2026-12-16

- Fix undefined shifts of negative exponents in the exponential functions
  used for bit-exact lognormal draws.

## [0.1.12] - 2026-12-16

- In bit-exact mode, multivariate normal draws are now bit-identical across
  platforms and language interfaces for both nonsingular and singular
  covariance matrices. This requires the same generator settings, seed,
  inputs and sequence of calls, including the draw order and number of
  vectors per call.
- In default mode, multivariate normal draws are now reproducible across
  platforms to within rounding error even for singular or nearly singular
  covariance matrices. Randompack now uses its own Cholesky routines in
  both modes to obtain the same factor and rank across platforms. In default
  mode it still uses optimized BLAS for the final multiplication when the
  dimension exceeds six. For a fixed seed, both the multivariate normal
  draws and subsequent draws may differ from those in earlier versions.
- Change Python's `Rng.mvn` to use the same draw order as R, Julia, and the
  default Fortran interface. The new C layout `'R'` writes each sample
  directly into a contiguous Python row. With a fixed seed,
  both the MVN samples and subsequent draws can differ from earlier Python
  releases.
- Fix multivariate normal draws into strided Fortran array sections and
  requests for zero draws in R, Julia, and Fortran.
- Fix bit-exactness discrepancies in bundled Python and R builds, in builds
  with NVIDIA's C compiler (`nvc`), and in the single-precision normal
  rejection step on AVX-512 systems. Single- and double-precision uniform
  draws over arbitrary intervals now agree in bit-exact mode across builds
  with and without FMA support.
- Preserve the bit-exact and full-mantissa settings when saving RNG state.
  States saved by earlier releases still load with the receiving RNG's settings.
  Earlier releases cannot load states saved by 0.1.12.
- Add two public C functions, `randompack_version()` to report the loaded
  library's version and `randompack_check_covariance()` to check covariance
  matrices for symmetry and finite entries.
- The Python and Julia MVN input checks now reject asymmetric and nonfinite
  covariance matrices.
- Optimize the C, Fortran and Julia interfaces for small batches. This speeds
  up single uniform and standard normal draws in C and Fortran and uniform,
  normal and gamma draws in Julia.
- Reduce call overhead in the R interface, in part by moving the RNG pointer
  lookup into C. Small batches of univariate continuous draws are now about
  twice as fast as in the previous version.
- Reduce call overhead in the Python interface for small batches of univariate
  continuous draws. In benchmarks with batches of 1 and 16, uniform and normal
  draws are now about twice as fast as in the previous version when returning
  a new array and 3–4 times as fast when filling a preallocated array with
  `out=`.
- Improve the benchmarking programs. The new C program `TimeMvn` times
  multivariate normal draws. Python's `TimeDist.py` now accepts `-o` to
  time draws into preallocated arrays.

## [0.1.11] - 2026-08-27

- Rename the conda-forge C and Fortran library output from `randompacklib` to
  `librandompack`, matching the installed library filename and conventional
  conda-forge library-package naming.
- Document the `librandompack` conda-forge installation command for the C and
  Fortran interfaces.
- Make Windows Python-wheel builds explicitly use the MSVC environment.

## [0.1.10] - 2026-08-23

- Prevent the bundled reference BLAS and LAPACK routines from being exported
  from shared libraries and Python extensions, avoiding symbol interposition
  in applications that use another BLAS implementation.
- Add export regression checks for standalone and Python built-in-BLAS builds.
- Remove unused SIMD helper implementations and associated compiler warnings.
- Clarify standalone-library installation and library-directory guidance.

## [0.1.9] - 2026-07-30

- Add a versioned Python C API capsule for companion extension modules.
- Ship the C API function-table declaration in Python wheels.
- Build Linux ARM64 wheels for all supported Python versions.
- Require Python 3.10 or later.
- Make clean Python release builds exclude local environments and old wheels.

## [0.1.8] - 2026-07-22

Availability: in preparation.

- Improve C README rendering and examples.
- Add Python, Julia, and R examples for threaded/substream usage.
- Fix unbound Python `Rng` method calls to raise `TypeError` instead of crashing.
- Add a Fortran intrinsic timing benchmark.
- Update Python development setup notes.
- Fix README typos.

## [0.1.7] - 2026-05-11

Availability: tagged on GitHub; submitted to conda-forge.

Note: this entry was added after the 0.1.7 tag and summarizes the release
retroactively.

- Add Python RNG capsule interoperability for companion extension modules.
- Expose the public C version as `0.1.7`.
- Update conda-forge staged-recipes submission to the 0.1.7 release.

## [0.1.6] - 2026-05-04

Availability: tagged on GitHub.

- Fix `randompack_mvn` for singular positive semidefinite covariance matrices.
- Fix `randompack_mvn` mean handling for `transpose='T'` with padded leading
  dimensions.
- Add regression tests for singular multivariate normal draws and padded
  `ldX` layouts.
- Add TagBot workflow for Julia package registration.

## [0.1.5] - 2026-04-26

Availability: tagged on GitHub.

- Speed up normal draws on Windows.
- Fix Windows compiler warnings and portability issues for MSVC, clang, and icx.
- Prepare Julia/Yggdrasil packaging for Randompack_jll submission.

## [0.1.4] - 2026-04-23

Availability: tagged on GitHub; not yet uploaded to PyPI or CRAN.

- Packaging and documentation updates to support conda-forge submission.
- Cleanup and simplification of the Fortran interface sources and Meson build
  integration.
- Added Fortran support for `perm`, `sample`, and `mvn`.
- Updated the Fortran README.md to match the Python/R/Julia readme files.

## [0.1.3] - 2026-04-22

Availability: accepted by CRAN; not uploaded to PyPI.

- Technical release focused on CRAN submission rather than new user-facing
  functionality.
- Harmonized RNG control APIs across bindings, including constructor-level
  `full_mantissa` support and the move from `pcg64_advance` to `advance`.
- Refined state-control support and tests across the Python, R, Julia, and
  Fortran interfaces.
- Updated and aligned the Python, R, and Julia README files to match the
  revised cross-language APIs and examples.
- Updated R build configuration, package metadata, and documentation for CRAN.

## [0.1.2] - 2026-04-21

Availability: PyPI.

- Substantial update to the core library and Python bindings.
- Expanded engine and stream-control support, including `ranlux++`, jump
  support, and additional engine-specific state/key/nonce/increment controls.
- Improved low-level portability and performance infrastructure with broader
  SIMD handling and revised BLAS/LAPACK support.
- Extended examples, benchmarks, and documentation, including broader coverage
  of state management and supported distributions.

## [0.1.1] - 2026-02-23

Availability: PyPI.

- Initial public Python release of Randompack.
- Python bindings for the C core library with multiple RNG engines, integer and
  continuous distributions, and reproducible cross-platform streams.
