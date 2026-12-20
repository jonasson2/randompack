## Submission

This update from 0.1.12 to 0.1.13 fixes the undefined left shifts of negative
exponents reported by CRAN's sanitizers. Both the single and double precision
exponential functions now add the exponent bias before shifting. The short
interval since 0.1.12 reflects the request from Prof. Brian Ripley on
16 December to correct the issue by 11 January 2027.

## R CMD check results

The source tarball used for these checks has SHA-256
`1279700e74f21061bfd3fed8e5b10b94c2d1797faafa619b1d3015756b485f74`.

All three checks completed without errors or warnings. Each reported a NOTE
about the short interval since the previous release.

- macOS arm64, R 4.5.2 (`R CMD check --as-cran`) reported one additional
  NOTE because it could not verify the current time. The archive contains
  no future timestamps.
- Windows R-release 4.6.2 and R-devel (win-builder) reported no other notes.

The R tests passed with UndefinedBehaviorSanitizer enabled. The C suite,
including the bit-exact reference tests, passed with AddressSanitizer and
UndefinedBehaviorSanitizer enabled.

## Reverse dependencies

Both varmapack 0.2.0 and mcmcsae 0.8.2 passed `R CMD check` on macOS arm64
with the candidate installed, with no errors, warnings or notes.
