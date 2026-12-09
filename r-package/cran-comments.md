## Submission

This is an update from CRAN version 0.1.10 to 0.1.12. The generator's
`bitexact` option now covers multivariate normal draws for full-rank and
singular covariance matrices.

## R CMD check results

The source tarball was built with R 4.6.2. All checks used the tarball with SHA-256
`22975210acfaf9699004705939a8f96a2458c4be9f305050a79a3ce7810bf7c7`.

- macOS 15.7.4 (arm64), R 4.5.2. Both `R CMD check` and
  `R CMD check --as-cran` passed with 0 errors, 0 warnings, and 0 notes.
- Ubuntu 26.04.1 (x86-64), R-devel (2026-12-04 r91029).
  `R CMD check --as-cran` passed with 0 errors, 0 warnings, and 0 notes.
- Ubuntu 26.04.1 (x86-64), R 4.6.2. `R CMD check --as-cran` reported
  0 errors, 0 warnings, and 1 note for `-Wdate-time`,
  `-Werror=format-security`, and `-Wformat` in the Rocker image's
  default R compiler flags. Repeating the check with `CFLAGS=-g -O2`
  gave 0 errors, 0 warnings, and 0 notes.
- Windows R-release and R-devel checks are pending.

## Reverse dependencies

Both CRAN reverse dependencies passed `R CMD check` with the candidate
installed on macOS arm64 (R 4.5.2), with 0 errors, 0 warnings, and 0 notes.

- varmapack 0.2.0 (Imports and LinkingTo), 334 test expectations passed.
- mcmcsae 0.8.2 (Suggests), 1,040 test expectations passed. Its optional
  randompack generator also matched direct draws in six distributions.
