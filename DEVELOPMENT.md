
TABLE OF CONTENTS
-----------------
- [C-library](#c-library)
- [Julia](#julia)
- [Python](#python)
- [R-library](#r-library)
- [Build wheels](#build-wheels)
- [Normal testing](#normal-testing)
- [Benchmarking](#benchmarking)
- [Extra Testing](#extra-testing)
- [TestU01](#testu01)
- [PractRand](#practrand)

## C-LIBRARY

For ordinary installation, see [README.md](README.md). The setup script below
is for Randompack development: it recreates the build directory and installs
under the checkout-local `install/` prefix.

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
    scripts/set_version.sh      # sets version number across language interfaces
    = does not update packaging/build_tarballs.jl; do that manually for Yggdrasil
    build-all.sh                # rebuilds all language interfaces

## JULIA
### First time setup:
    cd Randompack.jl           # the Julia package folder
    rm Manifest.toml           # needed e.g. after changing Julia version
    export JULIA_PROJECT=.     # use environment defined by ./Project.toml
    julia                      # run Julia
    julia> ] instantiate       # install project dependencies (once per Julia version) (1)

### After change to C library:
    Make sure to run "meson install -C build" and restart Julia

### Use:
    export JULIA_PROJECT=.     # needed in a new shell (2)
    julia examples/TimeDist.jl # run timing program
    julia                      # run julia
    julia> using Randompack    # load into current session

    TO UPDATE JULIA
    juliaup add 1.13           # install Julia version 1.13
    juliaup default 1.13       # and make it default (3)

    Notes:
    (1) ] enters pkg> prompt; <backspace> to go back to julia> prompt
    (2) alternatively, set JULIA_PROJECT in .bashrc/.zshrc with absolute path
    (3) or run Julia with julia +1.13

## PYTHON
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

From the repository root, after setting up the Meson build, the editable
Python installation and the R and Julia test dependencies, run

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

    cd <project-root>
    R CMD build r-package              # build library in randompack_<version>.tar.gz 
    R CMD check randompack_*.tar.gz    # comprehensive CRAN-style full package check
    .                                  # replace * with actual version if > 1 .tar.gz file
    cd r-package                       # enter the package folder
    R                                  # start R
    > install.packages("testthat")     # first time only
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

## JULIA RELEASE
Commit the C release and tag it `vX.Y.Z` before building the Julia binary.
Push the commit and tag so BinaryBuilder can fetch that revision.
Set `version` in `packaging/build_tarballs.jl` to the release number. The
local recipe resolves the tag to its commit and builds the C library from
that source.

For the Yggdrasil pull request, copy the recipe to `R/Randompack/build_tarballs.jl`.
Replace the local tag lookup with the literal 40-character commit printed by
`git rev-parse 'vX.Y.Z^{commit}'` in the Randompack checkout. Run BinaryBuilder
for the target platforms and submit the pinned recipe to Yggdrasil.

After the matching `Randompack_jll` is available, instantiate the Julia project
in a clean checkout, run `Pkg.test()` against the packaged binary, and register
the wrapper with JuliaRegistrator. The minimum JLL version in `[compat]` must
provide the C functionality used by the wrapper.

## PYTHON PIPY
    Create release-tool environment:
    python3 -m venv /tmp/randompack-release-tools
    /tmp/randompack-release-tools/bin/python -m pip install -U pip build twine

    Create wheels:
    Bump version with set_version.sh
    commit, push, and tag randompack
    scripts/wheel-build.sh             # trigger github Actions
    gh run list                        # monitor runs
    gh run view <RUN-ID> --log-failed  # view failed log
    gh run delete <RUN-ID>             # delete run
    .                                  # wait for the actions to complete successfully
    The [tool.cibuildwheel.windows] settings in python/pyproject.toml pass
    Meson's --vsenv option so Windows wheels use MSVC rather than an accidental
    MinGW compiler found on the GitHub Actions PATH.
    cd python/
    /tmp/randompack-release-tools/bin/python -m build -s  # build sdist in dist/
    cd ..
    scripts/wheel-download.sh          # download wheels from GH Actions into python/dist/

    Upload to TestPyPI:
    /tmp/randompack-release-tools/bin/python -m twine upload --repository testpypi dist/*
    .                                                       # verify on TestPyPI
    python -m venv /tmp/rp-test                             # - using a fresh venv
    source /tmp/rp-test/bin/activate                        # 
    pip install \                                           # try out the new TestPyPI version 
      --index-url https://test.pypi.org/simple \            #
      --extra-index-url https://pypi.org/simple \           #
      randompack                                            #
    python -c "import randompack; print(randompack.Rng())"  #
    deactivate                                              # exit the venv

    Upload to PyPI:
    /tmp/randompack-release-tools/bin/python -m twine upload dist/*  # real upload
    pip install randompack          # try it out
    open https://randompack.readthedocs.io/  # verify docs show this version

    More wheel commands:
    gh workflow list
    gh workflow run xxx.yml  # trigger wheel building
    gh run watch
    gh run list --json databaseId --jq '.[].databaseId'  # just the ids, use in foreach...

## CRAN SUBMISSION
    scripts/syncR.sh

    From r-package:
    R -e "devtools::document()"            # Creates man docs
    R -e "devtools::build_readme()"        # Creates README.md from README.Rmd

    From project root:
    R CMD build r-package
    R CMD check randompack_*.tar.gz
    R CMD check --as-cran randompack_*.gz  # complete checking
                                           # edit cran-comments.md with results

    Run Windows checks from r-package. Win-builder emails the maintainer the results.
    R -e "devtools::check_win_devel()"     # upload to win-builder for R-devel
    R -e "devtools::check_win_release()"   # upload to win-builder for R-release

## CONDA-FORGE
    When the version is bumped and a version tag pushed, a pull request (PR) is
    usually created within a few hours on:
       https://github.com/conda-forge/randompack-feedstock. 
    If it doesn't appear:
       edit recipe/meta.yaml on that page:
       version: x.y.z
       sha256: <new-sha>
    GitHub should guide one into opening a PR (perhaps one needs to choose:
    "Create a new branch for this commit and start a pull request") After the PR
    is created automatic testing of Randompack is carried out. If all the tests
    pass the changes the PR is "merged" either automatically or be a conda-forge
    maintainer, and following that the new release will be automatically
    installed on conda-forge.
    #
    To obtain the new sha use:
       curl -L -o randompack-0.1.6.tar.gz \
       https://github.com/jonasson2/randompack/archive/refs/tags/v0.1.6.tar.gz
    shasum -a 256 randompack-0.1.6.tar.gz

DEBIAN:
  1. work in:
     - /home/jonasson/randompack-debian-clean
  2. if needed, regenerate the upstream tarball from origin/main:

     rm -f ../randompack_0.1.5.orig.tar.xz
     git archive --format=tar --prefix=randompack-0.1.5/ origin/main | \
       xz -T0 > ../randompack_0.1.5.orig.tar.xz
  3. build binary package:

     DEB_BUILD_OPTIONS=nocheck dpkg-buildpackage -us -uc -b
  4. build source package:

     dpkg-buildpackage -S -us -uc
  5. lint source upload:

     lintian --profile debian ../randompack_0.1.5-1_source.changes
