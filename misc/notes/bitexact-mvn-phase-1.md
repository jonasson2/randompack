# Bit-exact multivariate normal sampling — phase 1

**Draft for review.** The first milestone is reproducible sampling through the C
API with a supplied, full-rank lower Cholesky factor. This exercises the normal
generator, the BLAS gateway, the in-place triangular multiplication, and the
optional addition of the mean. The caller supplies identical binary64 inputs,
engine, seed, call sizes and layout on each platform.

Using the existing `Sig = 0, L = supplied factor` entry point lets us diagnose
multiplication independently of factorization. Each of the two supported
layouts has its own expected sequence. Covariance factorization, singular
sampling and changing the draw order in any language interface are outside
phase 1. The general MVN guarantee must wait for the later phases.

## 1. Establish the expected results first

Use two small fixed lower factors. Give the first integer entries so a product
can be checked by hand. Give the second mixed signs, unequal positive diagonal
entries, and binary64 coefficients that expose rounding. Store the coefficients
as exact constants. Use a rectangular sample matrix so a mistaken transpose
cannot pass by symmetry.

For the rounding test, embed a product-plus-add for which a fused result differs
from a separately rounded result. For example, in binary64
`(1 + 2^-27) * (1 - 2^-27)` rounds to 1. Adding −1 afterwards gives zero,
whereas fusing the operations gives −2^-54. Place these operands in an actual
update of the lower-triangular multiplication. Verify the fixture detects the
difference before using it as a regression test.

Generate expected kernel results with the bundled `DTRMM` in `src/blas.f`,
compiled with strict floating-point flags. Record compiler, flags and commands.
For the end-to-end fixtures, generate the standard normal inputs using the
existing Randompack call sequence for the chosen layout, then apply the
independent reference multiplication and mean addition. Store the expected
output bits and next raw RNG word. The routine test suite can then run in a
C-only build. Never regenerate expectations merely to clear a failing test.

## 2. Decide which gateways need the flag

| Operation | Proposed treatment |
|---|---|
| Full-rank triangular multiplication | Pass `rng->bitexact` from `rand_mvn` to the gateway as a final `bool bitexact`. Dispatch once to the external `DTRMM` or to private native C. |
| Copy, swap, initialize | Keep `DCOPY`, `DSWAP`, `DLACPY` and `DLASET` flag-free. These operations move or set entries without accumulating floating-point products. |
| Add the mean | MVN uses `DAXPY` only with coefficient 1. Test with a nonzero mean. A shared loop adding two doubles is sufficient if a change here is needed. |
| Locate the last nonzero factor column | Inspect the calling helper independently of `IDAMAX`. A nonzero-column test needs no arithmetic backend switch. |
| Later factorization operations | Apply the same naming and dispatch rule at the factorization gateway. Once a private reference routine is selected, it calls private arithmetic kernels directly. |

One detail to record for the singular phase is that `LastNonzeroColumn` tests
the **signed** value picked by `IDAMAX` and returns 1 when every column is zero,
despite its comment promising 0. Add explicit cases for a negative entry of
largest magnitude and a zero factor before relying on it for rank-deficient
sampling. The full-rank fixtures in this phase use a positive last diagonal.

## 3. Implement the two triangular products

Use the `rp_ref_` prefix, with `rp_ref_dtrmm` private to Randompack. Its
arguments should express the two operations MVN actually supports. Both use a
lower triangular matrix, a nonunit diagonal and coefficient 1. The `'T'` MVN
layout computes `L * Z`; the `'N'` layout computes `Z * Lᵀ`. Update in place
and honour the leading dimension. Follow the corresponding loops in the
bundled reference routine, including traversal order and zero/one shortcuts.
Use the existing source-inclusion convention and repository C style.

Follow the same floating-point discipline as the scalar bit-exact distribution
paths. Preserve each multiply and add in its specified order and disable
contraction and reassociation for this code. Inspect the actual compilation
commands for the main library, Python extension and R package. The root Meson
C flags alone do not establish the flags used by the other builds.

## 4. Verify and report

1. **Kernel tests.** Compare the two products element by element with the
   independent reference. Exercise a singleton, a rectangular batch, zeros,
   cancellation and padded leading dimensions. Put sentinels in padding and
   NaNs in the unused upper triangle. Report the first differing index and
   the expected and actual hexadecimal bits.
2. **Sampler tests.** In `tests/TestMvn.c`, exercise supplied factors with
   zero and nonzero means in both layouts. Compare logical outputs and the next
   raw word to their fixtures. Run existing MVN correctness checks on the
   default backend, including its covariance and singular-support tests.
3. **Platform comparisons.** Extend `examples/TestBitexact.c` and
   `scripts/TestBitexact.sh` with named MVN cases. For a longer run, add an
   order-sensitive digest over logical output entries, excluding padding.
   Compare each layout with itself across builds. Treat a mismatch as a
   failing comparison and preserve the seed, case, layout and build details.
4. **Build coverage.** Run debug and optimized builds locally and compare
   available BLAS backends. Run the same fixtures on ARM and x86-64, targeting
   clang, gcc, MSVC and icx where available. Run `scripts/syncR.sh` and
   `scripts/syncpy.sh` after source changes and exercise the package builds.
   Report each configuration actually verified and any still outstanding.

**Review deliverable.** Present the short gateway diff, the private C kernel,
the provenance of expected outputs, and the platform results. A discrepancy
can then be localized to the kernel, normal draws, mean addition or packaging.
Review this phase before extending the backend to ordinary and pivoted Cholesky.

## Phase-one results

The source fixtures are in `tests/TestMvn.c`. The local generator is
`nogit/mvn-phase1/reference.py`. Run the following from the repository root
with an existing core build in `build/`:

```sh
gfortran -O3 -ffp-contract=off -fno-unsafe-math-optimizations -dynamiclib \
  src/blas.f -o nogit/mvn-phase1/libblasref.dylib
python3 nogit/mvn-phase1/reference.py
```

Core tests passed on macOS ARM64 with Clang and Accelerate in release mode,
macOS ARM64 with GCC 15 and bundled BLAS in debug mode, and macOS x86-64 with
Clang and Accelerate in release mode under Rosetta. The rebuilt Python package
passed 30 tests and the rebuilt R package passed 104 expectations.

For 100,003 vectors at seed 123 using `x256++simd`, the three core builds gave
`0x83a128f65c31eef8` for `mvn-n` and `0xa0caf84fb4331241` for `mvn-t`.
The comparison script detected a deliberate mismatch using `-x` on the
Accelerate and bundled BLAS builds. MSVC and icx are pending.

Assembly inspection found no fused multiply-add in the private kernel under
the tested optimized Clang and GCC settings. Forcing Clang's
`-ffp-contract=fast` can override the local contraction pragma. Use the
project's normal floating-point settings when checking bit-exactness.
