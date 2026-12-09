# Language Interfaces

Interfaces to the Randompack C library have been written in Fortran, Python, R,
and Julia. In addition the main header file, randompack.h, contains an `extern
"C"` guard allowing use from C++. The language interfaces are in the following
subdirectories:

    fortran
    python
    r-package
    Randompack.jl
    
The file DEVELOPMENT.md contains information on these interfaces: how to set
them up for local use, build them and install them, how to run tests and
benchmarks, and how to create new releases on PyPI, CRAN, Julia General
Registry, and conda-forge.

## Cross-Language Benchmarks

These benchmark programs and scripts compare Randompack and its language 
interfaces with other libraries and built-in random facilities:

    BENCHMARK                               LIBRARY
    benchmark/TimeDistCpp.cpp               C++ standard library
    benchmark/TimeDistMKL.c                 oneMKL VSL library
    python/examples/TimeDist.py             NumPy continuous distributions
    python/examples/TimeIntegers.py         NumPy discrete sampling
    r-package/inst/examples/TimeDist.R      R random-numbers, R base and dqrng
    Randompack.jl/examples/TimeDist.jl      Julia Random continuous distributions
    Randompack.jl/examples/TimeIntegers.jl  Julia Random discrete sampling
    
(the first two need compilation/building via meson).

## Cross-platform consistency

With `bitexact` enabled, draws from all supported distributions agree bit for
bit across platforms and language interfaces. Use the same engine, seed,
generator options, distribution parameters, and sequence of calls, including
the number of draws per call.

In the default mode, draws from U(0,1), N(0,1), Exp(1), and the discrete
distributions also agree bit for bit. Other univariate distributions typically
agree to within a few units in the last place.

For multivariate normal draws, use the same covariance matrix, mean, and
number of vectors per call. Python, R, and Julia return one vector per row
and use the draw order of the C library's `'N'` layout, also the Fortran
default. Python uses the C library's `'R'` layout to store each row contiguously.
