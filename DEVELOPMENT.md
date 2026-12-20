
TABLE OF CONTENTS
-----------------
- [C-library](#c-library)
- [Julia](#julia)
- [Python](#python)
- [R-library](#r-library)
- [Releasing Randompack and building wheels](RELEASING.md)
- [Normal testing](#normal-testing)
- [Benchmarking](#benchmarking)
- [Extra Testing](#extra-testing)
- [TestU01](#testu01)
- [PractRand](#practrand)

## C-LIBRARY

Install C, C++ and Fortran compilers, pkg-config, Meson 1.3 or later and Ninja.
See [README.md](README.md#building-from-sources) for ordinary installation.
Run development commands from the repository root. The setup script recreates
the named build directory and sets the install prefix to the local `install/`.

For a fresh checkout use the `build` commands below. The debug build is optional.

### Meson setup:
    scripts/meson-setup.sh build                       # optimized (default buildtype)
    scripts/meson-setup.sh debug --buildtype=debug     # debug-enabled
    CC=<C-compiler> scripts/meson-setup.sh <builddir>  # optional compiler override

### Build:
    ninja -C build
    ninja -C debug

### Test:
    meson test -C build --print-errorlogs
    meson test -C debug --print-errorlogs

`meson test` runs the bit-exact checks automatically. The `Bitexact` row in
the C test output covers both univariate and multivariate draws. The `Mvn`
tests check the multivariate normal API, array layouts, and sample statistics.
The bit-exact reference values are in
[tests/TestBitexact.c](tests/TestBitexact.c).

Use a separate build directory for each compiler. The README gives the
[test commands and results](README.md#testing-bit-exactness).

### Install:
    meson install -C build      # used for Julia and Fortran
                                # (copies library to ./install)
    PKG_CONFIG_PATH="$PWD/install/lib/pkgconfig" \
      pkg-config --modversion randompack
    build/examples/RunRandom    # simple example program

## ALL SUBPROJECTS
    scripts/build-all.sh        # build and install C, Fortran and R, sync Python

For version changes, release checks and publication, see [RELEASING.md](RELEASING.md).

## JULIA

Use 64-bit Julia 1.10 or later. For development tests, build the C library
first. These commands work even when the required Randompack_jll has yet to
reach General. Skip project instantiation in that case.

    ninja -C build
    unset RANDOMPACK_LIB
    scripts/test-julia.sh

For interactive use, run `meson install -C build` after C changes and restart
Julia. The wrapper checks `RANDOMPACK_LIB`, then the local install, then the JLL.

    julia --project=Randompack.jl -e 'using Randompack; println(Randompack.engines())'

Once the required JLL is available, install project dependencies for examples
and benchmarks.

    julia --project=Randompack.jl -e 'using Pkg; Pkg.instantiate()'
    julia --project=Randompack.jl Randompack.jl/examples/TimeDist.jl

## PYTHON

Use Python 3.10 or later. Choose one environment and keep it active while
building and testing. Repeat the editable install after changing package metadata.

### First time setup with venv
    python3 -m venv .venv
    . .venv/bin/activate
    python -m pip install meson-python meson ninja cython pytest numpy
    python -m pip install -e python --no-build-isolation

### First time setup with conda
    cd <project-root>
    conda create -n randompack-dev python
    conda activate randompack-dev
    conda install meson meson-python ninja cython pytest numpy
    pip install -e python --no-build-isolation

### First time setup with uv
    cd <project-root>
    uv venv
    source .venv/bin/activate
    uv pip install meson-python meson ninja cython pytest numpy
    uv pip install -e python --no-build-isolation

### Build with clang:
    CC=clang pip install -e python --no-build-isolation
    or:
    CC=clang uv pip install -e python --no-build-isolation

### After change to C library:
    cd <project-root>
    source .venv/bin/activate (not needed with conda)
    scripts/syncpy.sh
    restart python (keeping the same environment)
    Then
       >>> import randompack
    will automatically rebuild the module after changes to C/Cython sources.

The Python package normally builds its bundled C library. For an external
build, set `-Dexternal_randompack=true` and point `PKG_CONFIG_PATH` at
Randompack 0.1.12 or later.

### Python C API interoperability
    Companion Python extensions can accept a `randompack.Rng` object and use it
    as the random number generator for C-level computations. This is how, for
    example, a simulation package can let users seed one Randompack generator
    and pass it into another package's Python API.

    Selected Randompack functions are available through the private, versioned
    capsule:

        randompack._core._C_API

    Its function table is declared in:

        python/randompack/include/randompack_python_api.h

    Fields are append-only within API version 1. Companion extensions use this
    table rather than linking to a separate Randompack library.

    An individual `Rng` provides the private method:

        rng.__randompack_capsule__()

    It returns a borrowed PyCapsule containing the underlying `randompack_rng *`.
    The capsule name used internally is:

        randompack.randompack_rng

    A consuming Cython extension should call `PyCapsule_GetPointer` with that
    name and cast the result to `randompack_rng *`. Ownership remains with the
    Python `Rng` object, so the consuming package must not free the pointer and
    must keep the `Rng` object alive while using it. If no user RNG is supplied,
    the consuming package should create and free a temporary RNG through the
    function table.

## R-LIBRARY

Use R 4 or later with a writable package library. Install R6 and testthat
for the tests and a LaTeX distribution for the PDF manual in `R CMD check`.
Regenerating the documentation also requires devtools and Pandoc.

    Rscript -e 'install.packages(c("R6", "testthat"), repos="https://cloud.r-project.org")'
    Rscript -e 'install.packages("devtools", repos="https://cloud.r-project.org")'

Edit shared sources in `src/` and refresh the copies with `scripts/syncR.sh`.
The R-specific files `init.c`, `randompack_R.c` and `Makevars.in` are
maintained in `r-package/src/`.

### Build:
    cd <project-root>                  # enter project root
    scripts/syncR.sh                   # copy C sources from src to r-package/src
    R CMD INSTALL --preclean r-package # create R library
    = do this both first-time and 
      after changes to C library; 
      then restart R

### Use:
    R                                  # start R
    > library(randompack)              # load into session

## NORMAL TESTING

Set up the Meson build, editable Python installation, R dependencies and
Julia as described above. Install Git and rsync for the release script tests.
Run from the repository root with `RANDOMPACK_LIB` unset.

    scripts/test-all.sh -q             # quick checks before committing
    scripts/test-all.sh                # standard checks
    scripts/test-all.sh -c             # comprehensive checks

All three modes run the same Fortran, Python and Julia tests. Quick mode
uses smaller C samples, runs R's testthat suite locally and starts Julia
with minimal compilation. Standard and comprehensive modes run
`R CMD build` and `R CMD check` under `build/r-check` and use normal Julia
compilation. Comprehensive mode increases the C statistical sample sizes
twentyfold and also tests the small-buffer build when enabled.
It also runs the standard C suite with AddressSanitizer and
UndefinedBehaviorSanitizer in a separate build under `build/sanitizers`.
This requires a compiler with both sanitizers and their runtime libraries.

The script uses the active Python environment or the checkout's `.venv`
when available. After changing C sources, run `scripts/syncpy.sh` and
`scripts/syncR.sh` before testing.

### Individual tests

    meson test -C build --print-errorlogs  # run Meson tests for C and Fortran
    build/tests/RunTests -v            # run C tests in verbose mode
    build/tests/RunTests -h            # show help for test runner
    build/tests/RunFortranTests        # Run only the Fortran tests

    cd <project-root>
    source .venv/bin/activate          # or activate the conda environment
    python -m pytest -q python/tests   # quiet testing of the Python Randompack
    python -m pytest python/tests      # verbose testing
    python tests/test_release.py       # offline release script tests

    cd <project-root>
    R CMD build r-package              # build library in randompack_<version>.tar.gz 
    R CMD check randompack_*.tar.gz    # comprehensive CRAN-style full package check
    .                                  # replace * with actual version if > 1 .tar.gz file
    cd r-package                       # enter the package folder
    R                                  # start R
    > testthat::test_local()           # run quick testthat tests

    cd <project-root>
    scripts/test-julia.sh              # run all Julia tests with minimal compilation
    scripts/test-julia.sh --full       # use normal Julia compilation

The Julia script runs the same tests with either compilation setting.
It uses `--compile=min -O0` by default and prefers the shared library in
`build/src`. Set `RANDOMPACK_LIB` to an absolute path to override it.

The Python, R, Julia and Fortran tests compare bit-exact multivariate normal
samples and the next eight bytes from the generator with the reference in
`tests/TestBitexact.c`. They also check a rank-two covariance for which fusing
a multiply and an add changes the result.

## BENCHMARKING
    cd <project-root>/build/examples   # enter build folder
    TimeDistributions                  # benchmark distributions with C randompack
    TimeDistFortran                    # = distributions with Fortran randompack
    TimeEngines                        # = engines with C bitstream samples
    TimeIntegers                       # = integer sampling with C

    cd <project-root>
    export JULIA_PROJECT=Randompack.jl          # if not set in .zshrc/.bashrc
    Rscript r-package/inst/examples/TimeDist.R  # compare R-randompack with base-R and Dqrng
    julia Randompack.jl/examples/TimeDist.jl    # compare Julia randompack with the built-in
    python python/examples/TimeDist.py          # compare Python-randompack with numpy.random

    build/benchmark/TimeDistributions -h       # display short help
    .                                           # the other benchmark programs also accept -h

    build/benchmark/TimeMvn -d 64 -n 1024      # full-rank covariance
    build/benchmark/TimeMvn -d 64 -n 1024 -l R # Python's row-major layout
    build/benchmark/TimeMvn -d 64 -r 32 -n 1024 -l N  # rank-deficient covariance

`TimeMvn` times covariance factorization, sampling with a saved factor, and the
two operations together. Each run reports one measurement in microseconds per
call for each operation in default and bit-exact modes. Repeat the program to
estimate variability. For comparisons, use the same release build, engine,
output layout, and number of BLAS threads.

## EXTRA TESTING
    scripts/run-test-variants.sh  # Run built-in BLAS, no128, and nosimd variants

The built-in BLAS variant also checks that the bundled BLAS and LAPACK routines
are not exported from the shared library.

### TestU01:
    In some folder:
    wget http://simul.iro.umontreal.ca/testu01/TestU01.zip  # Download official TestU01
    unzip TestU01.zip                                       # = unzip it
    cd TestU01-1.2.3                                        # = and install it 
    ./configure --prefix=<prefix>                           # E.g. $HOME/lib
    make -j                                                 #
    make install                                            #
    meson setup -C build -Dbuildtype=release \              #
        -DTestU01=<prefix>                                  # or edit meson_config.txt
    cd build/examples                                       #
    TestU01Driver -h                                        # help
    TestU01Driver -c                                        # Crush (minutes)
    TestU01Driver -b                                        # BigCrush (hours)
    TestU01PIT -h                                           # help
    TestU01PIT -c                                           # PIT test normal with Crush

### PractRand:
    [This only works on x86_64 Linux]
    cd to <project-root>/misc
    Download from https://sourceforge.net/projects/pracrand/files
    unzip and enter PractRand folder
    g++ -O3 -std=c++11 -pthread -Iinclude src/*.cpp src/RNGs/*.cpp src/RNGs/other/*.cpp 
      tools/RNG_test.cpp -o ../../build/examples/RNG_test
    cd <project-root>/build/examples

    RawStream | Rng_test stdin64           # default engine, runs "forever"
    RawStream -e x128+ | Rng_test stdin64  # x128+ fails fast
    RawStream -h                           # help
    Rng_test -h                            # help
