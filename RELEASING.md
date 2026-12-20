# Releasing Randompack

Use an up-to-date main checkout for release commands. Build packages from
a separate worktree at the release tag. **Never run the release scripts from
an old tag.** Some older wheel scripts delete successful Actions runs.

## Start or resume

Confirm the target version and channels. See [first time setup](#first-time-setup).
For a fresh clone use `git clone https://github.com/jonasson2/randompack.git`.
From the main checkout, set these variables in each new shell, replacing
the example version. Use the remote for jonasson2/randompack as `upstream`.

    version=0.1.14
    tag=v$version
    repo=jonasson2/randompack
    upstream=origin
    src="$PWD/../randompack-$version"
    out="$PWD/nogit/release-$version"
    tarball="$out/randompack_${version}.tar.gz"
    sdist="$out/randompack-$version.tar.gz"
    tools="$out/tools/bin/python"
    mkdir -p "$out"

Check the handoff, local changes, tags, release drafts, Actions runs and open
PRs before repeating any work. Verify that the remote points to the right repo.

    git remote -v
    gh auth status
    git fetch "$upstream" main --tags
    scripts/release-status.sh --version "$version"
    git ls-remote --tags "$upstream" "refs/tags/$tag" "refs/tags/$tag^{}"
    gh release list -R "$repo" --limit 20

The status command is read-only. It reports published versions, open packaging
PRs and build results. A missing local tag is normal before tagging. Resolve
unknown results before acting on that channel. Check CRAN correspondence,
TestPyPI and the shared candidate files separately. A registry can lag behind
a submission. Stop if local, upstream or recorded commits disagree.

| State | Next step |
| --- | --- |
| No release commit | [Prepare locally](#prepare-locally), resuming any interrupted bump |
| Reviewed commit on upstream main | [Tag that commit](#github) if untagged |
| Local tag only | Verify its commit and push just that tag |
| Upstream tag | Check `gh release view "$tag" -R "$repo"` before creating a release |
| Draft | Review and publish the existing draft when authorized |
| Published | [Check the source](#tagged-source) and resume outstanding channels |

## First time setup

Use Linux or macOS with a POSIX shell, Git, rsync, Python 3.10+ with venv
and the GitHub CLI. Sign in with `gh auth login`. For local checks follow
[DEVELOPMENT.md](DEVELOPMENT.md) for the Meson build, editable Python
installation, R dependencies and Julia. Keep credentials in a credential
manager or the service's secret store.

- GitHub releases and wheel dispatches require upstream write access.
- TestPyPI and PyPI require separate access and project tokens. Use
  `__token__` as the Twine username.
- The maintainer in `r-package/DESCRIPTION` receives Windows reports and
  confirms CRAN submissions.
- Use your own forks for Julia and conda-forge PRs. Wrapper registration
  requires a Randompack maintainer with JuliaRegistrator access.

## Prepare locally

For a new release start with a clean working tree on current main.

    scripts/set_version.sh "$version"

This updates the metadata, Meson files, BinaryBuilder recipe and public
header, then syncs the bundled sources. If interrupted, inspect `git diff`
and `git status`, correct the failure and repeat the same command. It accepts
fields at the original or requested version. Investigate any third version.

Set the minimum `Randompack_jll` in `Randompack.jl/Project.toml` to the first
binary providing the required API and fixes. Until that JLL is available,
[use the local build](DEVELOPMENT.md#julia) for tests. Update CHANGELOG.md
and r-package/NEWS.md. Regenerate changed R docs from r-package with
`devtools::document()` and `devtools::build_readme()`. Refresh the editable
Python install and review the diff.

    python3 scripts/release.py check
    scripts/test-all.sh -c
    git diff --check
    scripts/test-all.sh -q

Commit and push the reviewed changes. Confirm the release commit has reached
upstream main before publication. Record its full SHA in the handoff.

## GitHub

Set `commit` to the reviewed SHA (`commit=$(git rev-parse HEAD)` if still at
that commit). Check ancestry, version and notes. Stop on any failed check
or empty notes.

    git fetch "$upstream" main
    git merge-base --is-ancestor "$commit" FETCH_HEAD
    test "$(git show "$commit:VERSION")" = "$version"
    git show "$commit:CHANGELOG.md" | awk -v h="[$version]" '
      /^## / {show = ($2 == h); next} show' > "$out/notes.md"
    cat "$out/notes.md"

Run only the missing steps. For an existing tag, verify that
`git rev-parse "refs/tags/$tag^{commit}"` equals `$commit`. Never move a tag.

    git tag -a "$tag" "$commit" -m "Randompack $version"
    git push "$upstream" "refs/tags/$tag"
    gh release create "$tag" -R "$repo" --verify-tag \
      --title "Randompack $version" --notes-file "$out/notes.md"

For an existing draft use `gh release edit "$tag" -R "$repo" --draft=false --verify-tag`
in place of creation. Publication triggers all five wheel workflows.
Release fixes under a new version.

## Tagged source

Create the worktree once. Reuse it only after checking the commit, VERSION
and clean status against the handoff. Keep running commands from main.

    git worktree add --detach "$src" "refs/tags/$tag"
    git rev-parse "refs/tags/$tag^{commit}"
    git -C "$src" rev-parse HEAD
    cat "$src/VERSION"
    git -C "$src" status --short

The following channels can proceed independently. Preserve the exact files
and check results as described under [Handoff](#handoff).

## Python wheels and PyPI

    python3 -m venv "$out/tools"
    "$tools" -m pip install -U build twine
    gh run list -R "$repo" --branch "$tag" --commit "$(git -C "$src" rev-parse HEAD)"

Inspect failures with `gh run view RUN_ID -R "$repo" --log-failed` and retry
failed jobs with `gh run rerun RUN_ID -R "$repo" --failed`. For expired
artifacts or an interrupted dispatch, check the runs first and request just
the missing workflows, e.g. `scripts/wheel-build.sh --version "$version" linux-arm`.
Omitting names dispatches all five. Each successful request is printed.

For a new candidate, download and check the full set. After interruption,
reuse completed downloads and builds. If SHA256SUMS already exists, restore
the original files and manifest and go straight to verification.

    scripts/wheel-download.sh --version "$version"
    test -e "$sdist" || "$tools" -m build --sdist --outdir "$out" "$src/python"
    "$tools" -m twine check "$sdist" "$out"/wheels/*.whl &&
      python3 scripts/release.py check-dist --version "$version" --record

The latest run of each workflow must succeed at the exact tag and commit.
The downloader checks 30 wheels for CPython 3.10–3.14 on six platforms.
Keep `WORKFLOWS` and `PYTHONS` aligned with [the workflows](.github/workflows).
The scripts refuse to replace existing wheel directories or SHA256SUMS.

    python3 scripts/release.py check-dist --version "$version" &&
      "$tools" -m twine upload --repository testpypi "$sdist" "$out"/wheels/*.whl

Smoke-test on a supported platform in a fresh environment.

    python3 -m venv "$out/smoke"
    "$out/smoke/bin/python" -m pip install numpy
    "$out/smoke/bin/python" -m pip install --no-deps --only-binary=:all: \
      --index-url https://test.pypi.org/simple "randompack==$version"
    "$out/smoke/bin/python" -c \
      'import randompack as r; print(r.__version__, r.Rng().normal(3))'

After verifying the version and draws, publish the same files to PyPI.

    python3 scripts/release.py check-dist --version "$version" &&
      "$tools" -m twine upload --repository pypi "$sdist" "$out"/wheels/*.whl

For a partial upload to either index, compare filenames and SHA-256 values
against SHA256SUMS. Stop on a mismatch. Upload only missing paths explicitly.
Verify the [PyPI files](https://pypi.org/project/randompack/#files), repeat
the smoke test in a new environment with the default index and check the
version on [Read the Docs](https://randompack.readthedocs.io/).

## R and CRAN

Build once. On resume retrieve the exact candidate and verify the recorded
checksum. Rebuilding from the same tag can produce a different archive.

    test -e "$tarball" || (cd "$out" && R CMD build "$src/r-package")
    shasum -a 256 "$tarball"  # or sha256sum "$tarball"
    (cd "$out" && R CMD check --as-cran "$tarball")

Review [CRAN checks and additional issues](https://cran.r-project.org/web/checks/check_results_randompack.html).
Test affected reverse dependencies with this candidate installed. When
requested, send the checked tarball to both [win-builder](https://win-builder.r-project.org/)
queues and read both emailed reports.

    curl --fail --upload-file "$tarball" ftp://win-builder.r-project.org/R-release/
    curl --fail --upload-file "$tarball" ftp://win-builder.r-project.org/R-devel/

Record the checksum, results, platforms, explanations of notes and any reason
for a short release interval in `r-package/cran-comments.md` on main. Repeat
the checks if the candidate changes.

Upload the checked tarball and a concise summary via the [CRAN form](https://cran.r-project.org/submit.html).
Review the metadata and submit. The maintainer must follow the emailed link
before review begins. Keep that link private. Monitor the
[package page](https://cran.r-project.org/package=randompack) for publication.

## Julia

Use a separate environment with BinaryBuilder 0.6.6+ and BinaryBuilderBase
1.50+ for Git tag verification. Inspect the source SHA, tag and products
with `--meta-json` before building. On macOS start Docker for the build.
For older tags with an outdated recipe, test the pinned Yggdrasil PR
recipe instead.

    julia --project="$out/bb" -e 'using Pkg; Pkg.add("BinaryBuilder")'
    recipe="$src/packaging/build_tarballs.jl"
    julia --project="$out/bb" "$recipe" --meta-json
    (cd "$out" && julia --project="$out/bb" "$recipe")

Update or open a PR for the [Yggdrasil recipe](https://github.com/JuliaPackaging/Yggdrasil/tree/master/R/Randompack).
Pin GitSource to the full tagged commit with `tag="v$(version)"`. Keep both
library names, `librandompack` and `randompack` (Windows). The local Git lookup
only works in this repository. Reconcile the local recipe with any changes
accepted upstream.

After merge wait for the matching Randompack_jll in General. Use a clean tagged
worktree without `install/` or `Randompack.jl/Manifest.toml`. Check the resolved
JLL version and test the packaged binary.

    (unset RANDOMPACK_LIB && julia --project="$src/Randompack.jl" -e '
      using Pkg
      Pkg.Registry.update()
      Pkg.instantiate()
      Pkg.status()
      Pkg.test()')

To register the wrapper, comment `@JuliaRegistrator register subdir=Randompack.jl`
on the tagged **commit** on GitHub. Follow the resulting General PR.

## conda-forge

Check the [feedstock PRs](https://github.com/conda-forge/randompack-feedstock/pulls)
first. Update a pending PR when possible. Otherwise branch on your fork.

    python3 scripts/release.py archive --version "$version"

This checks the GitHub archive's commit against the local tag and prints
its SHA-256. In `recipe/recipe.yaml` set `context.version` and `source.sha256`.
Reset build numbers to zero for a new version. Review, push and open or
update the PR. Check the linter, Azure macOS builds and Linux Actions.
An administrator may need to approve fork workflows visible only in Actions.
After merge verify both librandompack and randompack.

## Debian packaging

On Debian, create a separate checkout of [debian/latest](https://github.com/jonasson2/randompack/tree/debian/latest).
For a new version merge the release tag there, refresh patches and update
`debian/changelog`. Install the build dependencies from `debian/control`,
xz-utils and lintian. In that checkout verify the upstream version matches
the changelog before building. Reuse an existing verified orig archive.

    git clone -b debian/latest "https://github.com/$repo.git" "../randompack-debian-$version"
    cd "../randompack-debian-$version"
    git merge "$tag"
    # Review the merge and update Debian packaging before continuing.
    git archive --prefix="randompack-$version/" --format=tar \
      -o "../randompack_${version}.orig.tar" "$tag" &&
      xz -T0 "../randompack_${version}.orig.tar"
    DEB_BUILD_OPTIONS=nocheck dpkg-buildpackage -us -uc -b
    dpkg-buildpackage -S -us -uc
    lintian --profile debian "../randompack_$(dpkg-parsechangelog -SVersion)_source.changes"

## Handoff

Run `scripts/release-status.sh --version "$version"` from main. Copy the R
candidate and logs, Python distributions and SHA256SUMS from the local
`nogit/` directory to a versioned folder in maintainer-accessible shared
storage. Verify the copies. Record the location, checksums, tag, commit,
requested channels, PR links, confirmation state and next steps in the
release issue or private handoff. Exclude credentials and private mail.

## After each release

Review [DEVELOPMENT.md](DEVELOPMENT.md), this guide and [AGENTS.md](AGENTS.md)
together against a fresh clone. Keep build steps, release procedures and
agent instructions in their respective files. Remove obsolete workarounds
and leave one-off issues in the handoff.
