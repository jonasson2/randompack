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

Find the [handoff](#handoff) in the designated private record or project
issues. Check the remote, local changes, tags, drafts, runs and open PRs.

    git remote -v
    gh auth status &&
    gh issue list -R "$repo" --state all --search "in:title Release $tag" &&
    git fetch "$upstream" main --tags &&
    scripts/release-status.sh --version "$version" &&
    git ls-remote --tags "$upstream" "refs/tags/$tag" "refs/tags/$tag^{}" &&
    gh release list -R "$repo" --limit 20

Status is read-only. A missing local tag is normal before tagging. Resolve
failed or unknown checks before acting on that channel. Restore shared files
in `$out`. Stop if local, upstream or recorded commits disagree. Check
TestPyPI, maintainer mail and [CRAN incoming](https://cran.r-project.org/incoming/)
before repeating work. Registries can lag behind submissions.

| State | Next step |
| --- | --- |
| No release commit | [Prepare locally](#prepare-locally), resuming any interrupted bump |
| Reviewed commit on upstream main | [Tag that commit](#github) if untagged |
| Local tag only | Verify its commit and push just that tag |
| Upstream tag | Check `gh release view "$tag" -R "$repo"` before creating a release |
| Draft | Review and publish the existing draft when authorized |
| Published | [Check the source](#tagged-source) and resume outstanding channels |

## First time setup

Use Linux or macOS with a POSIX shell, Git, rsync, curl, Python 3.10+ with venv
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

    git pull --ff-only "$upstream" main &&
    changes=$(git status --porcelain) && test -z "$changes" &&
    scripts/set_version.sh "$version"

This updates the metadata, Meson files, BinaryBuilder recipe and public
header, then syncs the bundled sources. If interrupted, inspect `git diff`
and `git status`, correct the failure and repeat the same command. It accepts
fields at the original or requested version. Investigate any third version.

Set the minimum `Randompack_jll` in `Randompack.jl/Project.toml` to the first
binary providing the required API and fixes. Until that JLL is available,
[use the local build](DEVELOPMENT.md#julia) for tests. Move the unreleased
notes under `## [X.Y.Z] - YYYY-MM-DD` in CHANGELOG.md and update
r-package/NEWS.md. Regenerate changed R docs from r-package with
`devtools::document()` and `devtools::build_readme()`. Refresh the editable
Python install and review the diff.

    python3 scripts/release.py check &&
    scripts/test-all.sh -c &&
    git diff --check &&
    scripts/test-all.sh -q

Commit and push the reviewed changes. Confirm the release commit has reached
upstream main before publication. Record its full SHA in the handoff.

## GitHub

Set `commit` to the reviewed SHA (`commit=$(git rev-parse HEAD)` if still at
that commit). Check ancestry, version and notes. Stop on any failed check
or empty notes.

    git fetch "$upstream" main &&
    git merge-base --is-ancestor "$commit" FETCH_HEAD &&
    candidate=$(git show "$commit:VERSION") && test "$candidate" = "$version" &&
    notes=$(git show "$commit:CHANGELOG.md") &&
    printf '%s\n' "$notes" | awk -v h="[$version]" '
      /^## / {show = ($2 == h); next} show' > "$out/notes.md" &&
    grep -q '[^[:space:]]' "$out/notes.md" &&
    cat "$out/notes.md"

Skip tag creation or push if already done. Always check both tag commits
against the tested SHA before publishing. Never move a tag.

    git tag -a "$tag" "$commit" -m "Randompack $version" &&
    tagged=$(git rev-parse "refs/tags/$tag^{commit}") && test "$tagged" = "$commit" &&
    git push --no-follow-tags "$upstream" "refs/tags/$tag" &&
    remote=$(gh api "repos/$repo/commits/refs/tags/$tag" --jq .sha) &&
    test "$remote" = "$commit" &&
    gh release create "$tag" -R "$repo" --verify-tag \
      --title "Randompack $version" --notes-file "$out/notes.md"

For a reviewed draft replace only the last command with
`gh release edit "$tag" -R "$repo" --draft=false --verify-tag`.
Publication triggers all five wheel workflows. Release fixes under a new version.

## Tagged source

Set `commit` to the full tested SHA from the handoff. Skip the first line
if the worktree exists. Run all checks from main.

    git worktree add --detach "$src" "refs/tags/$tag" &&
    tagged=$(git rev-parse "refs/tags/$tag^{commit}") && test "$tagged" = "$commit" &&
    head=$(git -C "$src" rev-parse HEAD) && test "$head" = "$commit" &&
    candidate=$(cat "$src/VERSION") && test "$candidate" = "$version" &&
    changes=$(git -C "$src" status --porcelain) && test -z "$changes"

The channels below can proceed independently. Before the first Python
or R upload, save and verify the checked files and their manifest in
shared storage and record the location in the [handoff](#handoff).

## Python wheels and PyPI

    python3 -m venv "$out/tools" &&
    "$tools" -m pip install -U build twine &&
    gh run list -R "$repo" --branch "$tag" --commit "$commit"

Inspect failures with `gh run view RUN_ID -R "$repo" --log-failed` and retry
failed jobs with `gh run rerun RUN_ID -R "$repo" --failed`. For expired
artifacts or an interrupted dispatch, check the runs first and request just
the missing workflows, e.g. `scripts/wheel-build.sh --version "$version" linux-arm`.
Omitting names dispatches all five. Each successful request is printed.

Run only missing steps. If a manifest exists, restore the original files
and skip to verification. Rebuilding may change the bytes.

    scripts/wheel-download.sh --version "$version" &&
    (test -e "$sdist" || "$tools" -m build --sdist --outdir "$out" "$src/python") &&
    "$tools" -m twine check --strict "$sdist" "$out"/wheels/*.whl &&
    scripts/smoke-python.sh "$version" sdist &&
    python3 scripts/release.py check-dist --version "$version" --record

The latest run of each workflow must succeed at the exact tag and commit.
The downloader checks 30 wheels for CPython 3.10–3.14 on six platforms.
Keep `WORKFLOWS` and `PYTHONS` aligned with [the workflows](.github/workflows).
The scripts refuse to replace existing wheel directories or SHA256SUMS.

After saving the shared copy, upload to TestPyPI using its explicit URL.

    python3 scripts/release.py check-dist --version "$version" &&
    "$tools" -m twine upload --repository-url https://test.pypi.org/legacy/ \
      "$sdist" "$out"/wheels/*.whl

Wait for TestPyPI to update. For a TestPyPI-only release, finish with
digest verification and a clean install.

    python3 scripts/release.py check-dist --version "$version" --index testpypi &&
    scripts/smoke-python.sh "$version" testpypi

For an authorized production release, run the same checks before uploading.
Smoke tests get dependencies from PyPI and Randompack from the selected index.

    python3 scripts/release.py check-dist --version "$version" --index testpypi &&
    scripts/smoke-python.sh "$version" testpypi &&
    "$tools" -m twine upload --repository-url https://upload.pypi.org/legacy/ \
      "$sdist" "$out"/wheels/*.whl

Once PyPI has updated, verify publication.

    python3 scripts/release.py check-dist --version "$version" --index pypi &&
    scripts/smoke-python.sh "$version" pypi

On resume check the target with `--index` first. For a partial upload,
replace the file arguments in that upload command with only the listed
missing paths and repeat verification. Stop on unexpected files or digest
conflicts. Never replace the manifest or use `--skip-existing`.

## R and CRAN

Read the [submission policy](https://cran.r-project.org/web/packages/policies.html#Submission)
and [CRAN checks and additional issues](https://cran.r-project.org/web/checks/check_results_randompack.html).
Set `R_RELEASE` and `R_DEVEL` to the absolute executable paths and verify
both versions. Use current R-release or R-patched for the build.

    "$R_RELEASE" --version &&
    "$R_DEVEL" --version

For a new archive only, build and record its checksum once. On resume
restore the exact archive and `R-SHA256SUMS` together.

    (test -e "$tarball" || (cd "$out" && "$R_RELEASE" CMD build "$src/r-package")) &&
    python3 scripts/release.py check-r --version "$version" --record

Verify after every transfer and before submission. Check with R-devel.

    python3 scripts/release.py check-r --version "$version" &&
    (cd "$out" && "$R_DEVEL" CMD check --as-cran "$tarball") &&
    tar -xOf "$tarball" randompack/DESCRIPTION | grep '^Packaged:'

Review `$out/randompack.Rcheck/00check.log` and `00install.out`. Test
affected reverse dependencies with this candidate installed. When requested,
have the DESCRIPTION maintainer send the checked archive to both
[Win-Builder](https://win-builder.r-project.org/) queues.

    python3 scripts/release.py check-r --version "$version" &&
    curl --fail --upload-file "$tarball" ftp://win-builder.r-project.org/R-release/ &&
    python3 scripts/release.py check-r --version "$version" &&
    curl --fail --upload-file "$tarball" ftp://win-builder.r-project.org/R-devel/

Save and review both emailed reports before submission. On resume send only
outstanding requests. Match the `Packaged` field to the source when needed.
Resolve errors, warnings and significant notes. If the archive changes,
retain the old candidate and repeat the checks. On main update
`r-package/cran-comments.md` with the checksum, platforms, results,
explanations of notes and any reason for a short release interval.

Recheck the checksum with `check-r` and upload the archive and comments via
the [CRAN form](https://cran.r-project.org/submit.html). If submitting on
the maintainer's behalf, explain why in the comments. Review the metadata and submit.
The DESCRIPTION maintainer must follow the private email confirmation link.
Monitor replies and the [package page](https://cran.r-project.org/package=randompack).
Record confirmation and publication separately.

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

Use one `Release vX.Y.Z` issue or agreed private record. Update it before
uploads and at each stopping point. Preserve paths relative to `$out` in
durable shared storage, including the Python sdist, `wheels/`, `SHA256SUMS`,
R archive, `R-SHA256SUMS` and logs. Verify copies with `check-dist` and
`check-r`. Record the location, checksums, tag, commit, requested channels,
results, PR links, confirmation state and next steps. Exclude credentials,
private mail and confirmation links.

## After each release

Run `scripts/release-status.sh --version "$version"` from main. Verify
[stable](https://randompack.readthedocs.io/en/stable/) built successfully
at the tagged SHA in [Read the Docs builds](https://app.readthedocs.org/projects/randompack/builds/).
Record the build link and any pending work in the handoff.

Review [DEVELOPMENT.md](DEVELOPMENT.md), this guide and [AGENTS.md](AGENTS.md)
together against a fresh clone. Keep build steps, release procedures and
agent instructions in their respective files. Remove obsolete workarounds
and leave one-off issues in the handoff.
