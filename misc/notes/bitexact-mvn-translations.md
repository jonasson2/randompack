# Reference BLAS and LAPACK translations for MVN

Use `src/blas.f` and the existing C translation in `src/rp_dpstrf.c` as the
references. Translate only the double-precision operations called by MVN or its
factorizations. Keep dimensions and scalar arguments as C values, retain
column-major storage and the order of reductions, and use private `rp_ref_`
names.

| Routine | Translation |
|---|---|
| DGEMM | First operand untransposed, second either untransposed or transposed. Cover the products for singular sampling and the trailing update in DPOTRF. |
| DTRSM and DSYRK | Right solve against a transposed lower nonunit triangle, and lower symmetric rank-k subtraction. |
| DPOTRF and DPOTRF2 | Lower triangle only. Use the reference block size of 64 and the same recursive factorization within each block. |
| DGEMV and DSCAL | Lower pivoted Cholesky's column update and scaling, expressed as loops in reference order. |
| DPSTRF and DPSTF2 | Lower triangle only. Use the same reference block size, first-maximum tie rule, and stopping criterion. Report the permutation in the gateway's zero-based convention. |

Use the existing flag-free swap helper. The arithmetic kernels call one
another directly. Apply the same local compiler controls as the phase-one
triangular product for separately rounded multiply and add.

Compare the translated factors against strictly compiled reference routines
on identical binary64 inputs. Include dimensions around 64, tied pivots, a
zero matrix, rank deficiency after a complete block, and pivots on either
side of the supplied tolerance. Check factorization status, rank, permutation
and entry bits. Use padded leading dimensions and sentinel entries outside
the lower triangle. Exercise both DGEMM forms, including cancellation and
padding. Keep reference expectations in the C tests so they run without
Fortran. Verify the synced sources in the Python and R packages.

The review milestone is the set of native C translations and their
reference comparisons. The runtime integration can then use those tests to
diagnose discrepancies in factorization, factor reuse, or sampling separately.

## Reference checks

The local comparison harness is `nogit/mvn-translations/compare.c` and
`compare.py`. It compares complete output buffers, including padding, plus
the pivot permutation. For ordinary Cholesky it calls the bundled Fortran
`DPOTRF`. For pivoted Cholesky it calls the original `rp_dpstrf` linked
against the same strictly compiled Fortran BLAS. Build the reference library
as described in the phase-one plan, then run from the repository root:

```sh
clang -O3 -ffp-contract=off -dynamiclib -Isrc \
  nogit/mvn-translations/compare.c src/rp_dpstrf.c \
  "$PWD/nogit/mvn-phase1/libblasref.dylib" -o nogit/mvn-translations/compare.dylib
python3 nogit/mvn-translations/compare.py
```

The suite in `tests/TestMvn.c` checks the resulting reference digests and
reconstruction residuals. The largest ordinary case has dimension 129.
The largest pivoted case has dimension 67 and rank 65, so it exercises
the blocked update before stopping in the next block.
