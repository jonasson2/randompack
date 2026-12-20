Always obey the rules below.

---------------------------
CORE C STYLE
---------------------------
- Platform agnostic; should compile on ARM and Intel with gcc, clang,
  MSVC (cl.exe) and icx
- Indent 2 spaces
- No blank lines inside functions (allowed between code blocks outside functions)
- Stroustrup braces
- Open brace ({) on same line as function definition 
- else on a new line
- // comments.
- Pointer form: int *x. Prefer i++ in loops.  
- Max line length 90; no spaces around * or /, spaces around comparison operators
- Use bool/true/false; prefer 0 over NULL and '\0'
- Don't use any casts unless necessary
- Prefer brackets around sizeof argument
- Never use const unless absolutely necessary
- Use "size_t len" for the lengths of the drawn vectors in randompack.c and 
    distributions.c. 
- Use "int" for all other index and size variables when bounds are known to be small
- Always use int constants for whole number doubles and let C convert them to double

---------------------------
ARCHITECTURE
---------------------------
- Public header: randompack.h
- Single file build (via includes)
- Sources under src/, tests live in tests/, examples in examples/
- Use macros and helpers from randompack_config.h:
-    STRSET, STRSETF, LEN, CLEAR, ALLOC, FREE, min, max
- Do not manually edit r-package/src or python/src; they are synced from src
  via syncR.sh and syncpy.sh
- In tests, use utilities declared/defined in TestUtil.h
- Meson/Ninja drive builds

---------------------------
COMMITS AND PUSHES
---------------------------
- In the maintainer's checkout, commit and push completed work at a natural
  stopping point when five or more files have changed, four hours have elapsed
  since the last commit, or a substantial feature or fix is complete.
- Review the diff and include related edits by the user. Leave out unrelated
  changes, unfinished work and build artifacts. After C changes, run
  scripts/syncpy.sh and scripts/syncR.sh before testing.
- Run scripts/test-all.sh -q before each commit. Resolve failures before
  committing. If blocked, report what failed and leave the changes local.
- Use a descriptive commit message, push to the current branch's upstream
  without force, and briefly report the commit. No separate confirmation is
  needed unless the user requests it.

---------------------------
RELEASES
---------------------------
- Read RELEASING.md and run scripts/release-status.sh before preparing or
  resuming a release. Check pending submissions and existing PRs first.
- Keep preparation separate from publication. Only publish to the channels
  the maintainer requested. Report any pending confirmations and PR links.
- When a release requires an undocumented step, update the relevant script
  or guide if future maintainers will need it.
- After each release, review and streamline DEVELOPMENT.md, RELEASING.md and
  AGENTS.md together as described in RELEASING.md under "After each release".

---------------------------
OUTPUT
---------------------------
- Keep responses concise, technical, and style-compliant.  
- Do not restate these instructions.
- Provide concrete answers or code following the rules above.
- Stroustrup braces also on function signature lines
- Use 0 instead of NULL
- No unnecessary casts
- Prefer 0, 1, 2, 3 to 0.0, 1.0, 2.0, 3.0 in double initializations.
