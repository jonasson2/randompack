# Releasing Randompack

Start at the repository root, even when resuming a release begun by someone
else. A maintainer can run these commands directly or ask Codex to follow this
guide, specifying the version and the channels to publish.

    scripts/release-status.sh

This read-only command compares the checkout with the latest public releases
on GitHub, PyPI, CRAN, Julia General and conda-forge and lists open packaging
PRs. It also reports the wheel build results for the local tag.
An unavailable service is reported as unknown. A version missing from a
registry can already be under review. Check the PRs, Actions runs and CRAN
correspondence before repeating any step.

## First time setup

Use a POSIX shell, Git, rsync, Python 3.10 or later and the GitHub CLI.
Sign in with `gh auth login`. Follow [DEVELOPMENT.md](DEVELOPMENT.md) for compilers, Meson, the
editable Python installation and R and Julia dependencies. The scripts use
the public upstream repository even when the checkout is a fork.

Arrange access for the channels you maintain. Use your own accounts and
keep credentials in a credential manager or the service's secret store.

- GitHub releases and wheel dispatches require write access to
  [Randompack](https://github.com/jonasson2/randompack). Check `gh auth status`
  and `git remote -v`. A push to a personal fork alone cannot publish a release.
- PyPI and TestPyPI have separate accounts and project permissions. Use
  project-scoped tokens for Twine, with username `__token__`.
- The maintainer named in `r-package/DESCRIPTION` receives the Windows checks
  and must confirm the CRAN submission. Coordinate with that person.
- For Julia and conda-forge, use your own forks of the packaging repositories.
  Registration requires a Randompack maintainer with JuliaRegistrator access.
  A feedstock administrator may need to approve workflows from a fork.

## Prepare locally

Start from an up-to-date checkout with a clean working tree. Choose the new
version once. For example, for a release numbered 0.1.14 run

    scripts/set_version.sh 0.1.14

This updates VERSION, the C header, both Meson files, package metadata and
the BinaryBuilder recipe, then runs both source sync scripts. Review the
minimum `Randompack_jll` in `Randompack.jl/Project.toml` separately. It must
provide the required C API and fixes. If the new binary is required, set
the minimum before tagging. While the JLL is unpublished, use the local
library for development tests. A fresh Julia environment may need a local
development copy of the JLL to resolve the new dependency.

Update CHANGELOG.md and r-package/NEWS.md. Regenerate changed R documentation
from r-package with `devtools::document()` and `devtools::build_readme()`.
Review the diff and run

    python3 scripts/release.py check
    scripts/test-all.sh -c
    git diff --check

The comprehensive checks include C sanitizers. Run the quick checks before
committing as described in [AGENTS.md](AGENTS.md). Commit and push the reviewed
release changes. When resuming, skip the bump and use the existing tag.

For the following commands, set these variables in each new shell at the
root of the checkout for the intended version.

    version=$(cat VERSION)
    tag=v$version
    repo=jonasson2/randompack
    out="$PWD/nogit/release-$version"
    mkdir -p "$out"

## GitHub

Check that the release commit is on upstream main. For a new release only,
create an annotated tag on that commit and push it to the upstream remote
(shown here as origin). Use the corresponding changelog entry for the notes.

    awk -v heading="[$version]" '/^## / {show = ($2 == heading); next} show' CHANGELOG.md > "$out/notes.md"
    cat "$out/notes.md"

Review the notes before publishing.

    git tag -a "$tag" -m "Randompack $version"
    git push origin "refs/tags/$tag"
    gh release create "$tag" -R "$repo" --verify-tag --title "Randompack $version" --notes-file "$out/notes.md"

Publishing triggers all five
wheel workflows. A published tag identifies immutable source. If a fix is
needed, make a new patch release. For subsequent packaging use a clean
checkout of the tag. If main has moved, a separate worktree avoids disturbing
ongoing development.

    git worktree add --detach "../randompack-$version" "$tag"

Run the remaining commands from the chosen checkout and reset `out` there.
The channels below can proceed independently.

## Python wheels and PyPI

    python3 -m venv "$out/tools"
    "$out/tools/bin/python" -m pip install -U build twine
    gh run list -R "$repo" --commit "$(git rev-parse "$tag^{commit}")"

Inspect failures with `gh run view RUN_ID -R "$repo" --log-failed`. Retry a
failed job with `gh run rerun RUN_ID -R "$repo" --failed`. To rebuild all
five workflows for an existing tag, e.g. after artifact expiry, use
`scripts/wheel-build.sh`. The Windows workflow selects matching GNU C and
Fortran compilers. Check the workflow environment for overrides of pyproject
settings.

    scripts/wheel-download.sh
    "$out/tools/bin/python" -m build --sdist --outdir "$out" python
    set -- "$out/randompack-$version.tar.gz" "$out"/wheels/*.whl
    "$out/tools/bin/python" -m twine check "$@"

The downloader selects runs for the tag and commit and leaves existing wheels
alone. Check coverage against .github/workflows. Currently there are 30 wheels
for CPython 3.10–3.14 across macOS Intel and ARM, manylinux x86-64 and ARM,
musllinux x86-64 and Windows AMD64. Keep the same shell and file list for upload.

    "$out/tools/bin/python" -m twine upload --repository testpypi "$@"
    python3 -m venv "$out/smoke"
    "$out/smoke/bin/python" -m pip install numpy
    "$out/smoke/bin/python" -m pip install --no-deps --index-url https://test.pypi.org/simple "randompack==$version"
    "$out/smoke/bin/python" -c 'import randompack as r; print(r.__version__, r.Rng().normal(3))'

After verifying the installed version and draws, publish the same files.

    "$out/tools/bin/python" -m twine upload "$@"

Verify the [PyPI files](https://pypi.org/project/randompack/#files) and repeat
the smoke test in a new environment using the default index. For a partial
upload, compare published filenames and SHA-256 values with the local files
and upload only missing files. PyPI does not allow replacing a file.

## R and CRAN

Build once and retain the exact candidate and check logs.

    r_source="$PWD/r-package"
    (cd "$out" && R CMD build "$r_source")
    tarball="$out/randompack_${version}.tar.gz"
    shasum -a 256 "$tarball"  # or sha256sum "$tarball"
    (cd "$out" && R CMD check --as-cran "$tarball")

Check the [current CRAN results](https://cran.r-project.org/web/checks/check_results_randompack.html),
including additional issues. Test affected reverse dependencies with this
candidate installed. Send the same tarball to both [win-builder](https://win-builder.r-project.org/)
queues when Windows checks are requested.

    curl --fail --upload-file "$tarball" ftp://win-builder.r-project.org/R-release/
    curl --fail --upload-file "$tarball" ftp://win-builder.r-project.org/R-devel/

An upload receipt only confirms transfer. Read both emailed reports. Record
the checksum, platforms, results, explanations of notes and any reason for a
short release interval in r-package/cran-comments.md. If the package changes,
rebuild and repeat the relevant checks.

Use the [CRAN form](https://cran.r-project.org/submit.html) to upload the
checked tarball with a concise summary of the checks and fixes. Review the
displayed metadata and submit. The maintainer must follow the emailed link
before review begins. Check the [package page](https://cran.r-project.org/package=randompack)
for publication. Keep email confirmation links private.

## Julia

1. Run `julia packaging/build_tarballs.jl` with BinaryBuilder installed to
   test the tagged source. Obtain its commit with `git rev-parse "$tag^{commit}"`.
2. Update the existing recipe in
   [Yggdrasil](https://github.com/JuliaPackaging/Yggdrasil/tree/master/R/Randompack).
   Set the version and pin GitSource to the full commit. Preserve the upstream
   tag check and Windows product names. The local recipe's Git lookup depends
   on this checkout and cannot be used in Yggdrasil. Update an existing PR
   if one is pending.
3. After merge, wait for the matching Randompack_jll in General. Test in a
   clean tagged worktree without an install/ directory or local Manifest.toml.

       (unset RANDOMPACK_LIB && julia --project=Randompack.jl -e 'using Pkg; Pkg.Registry.update(); Pkg.instantiate(); Pkg.status(); Pkg.test()')

4. Verify the resolved JLL version. To publish the wrapper, comment
   `@JuliaRegistrator register subdir=Randompack.jl` on the tagged **commit**
   on GitHub. Follow the resulting General PR and verify both versions with
   `scripts/release-status.sh`.

## conda-forge

Check the [feedstock PRs](https://github.com/conda-forge/randompack-feedstock/pulls)
first. Update a pending PR on your fork when possible. If no update exists,
create a branch on a fork of the feedstock. Run in the Randompack checkout

    python3 scripts/release.py archive

This verifies the GitHub source archive against the local tag and prints
its SHA-256. The CRAN and PyPI archives have different checksums. In the
feedstock's recipe/recipe.yaml update `context.version` and `source.sha256`.
Reset build numbers to zero for a new version. Review the diff, push and
open or update the PR. Check the linter, Azure macOS builds and GitHub Actions
for Linux. A workflow awaiting approval can be absent from `gh pr checks`.
Check the Actions tab too. After merge, verify both librandompack and randompack.

## Handoff

Run `scripts/release-status.sh` again. Record outstanding steps, PR links,
checksums and confirmation status in a shared release issue or maintainer
handoff. Files in nogit/ stay local. Include the tag and commit so another
maintainer can identify the source without access to your computer.

## After each release

Review [DEVELOPMENT.md](DEVELOPMENT.md), this guide and [AGENTS.md](AGENTS.md)
together. Compare the instructions with the commands that worked and the
current scripts and workflows. Correct errors, remove obsolete workarounds
and fill any gaps that would leave a new maintainer guessing.

Keep build and test instructions in DEVELOPMENT.md, release procedures here
and instructions for coding agents in AGENTS.md. Link to a procedure wherever
else it is needed. Keep one-off problems in the release record. Read the
revised sections in context and check that a maintainer starting with a
fresh clone can follow them without access to earlier conversations.

## Debian packaging

In a separate Debian packaging checkout with the release tag available,
use the upstream version and the Debian revision from debian/changelog.

    git archive --format=tar --prefix="randompack-$version/" "$tag" | xz -T0 > "../randompack_${version}.orig.tar.xz"
    DEB_BUILD_OPTIONS=nocheck dpkg-buildpackage -us -uc -b
    dpkg-buildpackage -S -us -uc
    lintian --profile debian "../randompack_$(dpkg-parsechangelog -SVersion)_source.changes"
