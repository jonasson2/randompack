## Submission

This is an update from CRAN version 0.1.10 to 0.1.12. The generator's
`bitexact` option now covers multivariate normal draws for full-rank and
singular covariance matrices.

## R CMD check results

The source tarball was built with R 4.5.2. The checks below use the candidate
with SHA-256
`4760e6efb007c19451fcf41f721356d8ada471a9c34c62951562daff289b3686`.

- macOS 15.7.4 (arm64), R 4.5.2: `R CMD check --as-cran` passed
  with 0 errors, 0 warnings, and 0 notes. HTML validation used HTML Tidy 5.
- Windows R-release 4.6.2 (win-builder): 0 errors, 0 warnings, and 0 notes.
- Windows R-devel (2026-12-14 r91093, win-builder): 0 errors, 0 warnings,
  and 0 notes. Both Windows checks used the identical tarball and returned
  Status: OK on 16 December 2026.

## Reverse dependencies

Both CRAN reverse dependencies passed `R CMD check` with the candidate
installed on macOS arm64 (R 4.5.2), with 0 errors, 0 warnings, and 0 notes.

- varmapack 0.2.0 (Imports and LinkingTo), 334 test expectations passed.
- mcmcsae 0.8.2 (Suggests), 1,040 test expectations passed.
