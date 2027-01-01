# Contributing to DMT on GitHub

## Issues

Start confirmed bugs and substantial proposals in an issue. Search for an existing report first. Include the DMT revision, the affected setup, reproduction steps, expected behavior, and evidence. Identify whether the affected application is native or Flatpak when relevant.

Use issue comments to resolve choices that affect scope, implementation, or testing. Keep a short summary of the accepted scope, reasoning and acceptance criteria in the issue description or link to a decision comment. A straightforward fix can go from reproduction and checklist directly to a PR.

Before implementing an issue, verify its scope against the code instead of trusting the cited line or symbol: search the whole repo for every occurrence of the symbol or pattern, and confirm how many sites are actually affected. If the issue is incomplete, correct or extend it in a comment before opening the PR, and list every site the PR touches. (For example, issue #104 cited only one unguarded `windowClass` read, but there were four.)

## Pull requests

Use a short-lived branch from `DMT-main` and link the issue in the PR description. Use `Closes #N` when the PR resolves the issue in full, or `Refs #N` for partial work. Keep the patch focused on the agreed scope.

Use inline reviews for actionable code findings and PR comments for decisions, reproducible problems and test results. Include the tested PR SHA, VM environment and the local build and test results. For changes affecting appearance or behavior, link the [Wayland test guide](wayland-testing.md) and report results for the relevant native and Flatpak cases. Record skipped and blocked checks. When a new commit changes the reviewed behavior, update the evidence for the new revision.

Base PR approval on the relevant tests run with locally built code in the Bazzite VM. Use its Distrobox environments where needed. Resolve actionable review findings before merging. After a package-worthy PR merges into `DMT-main`, GitHub Actions stamps the version and builds the Fedora RPM and Flatpak style extensions from the versioned commit. It publishes these packages with `SHA256SUMS` in a development prerelease. Verify the published packages separately from the local approval tests.

Versions use `YY.MM.DD.minor`. The date is the UTC date GitHub recorded for the merge. The first package-worthy merge that day gets `.0`. Documentation and Pages-only merges and direct pushes do not increment the counter. `GITHUB_TOKEN` pushes the version commit without triggering another workflow run.

## Stable releases

Publish a stable release manually from a tested versioned commit:

1. Merge a package-worthy PR. The stamp job records the version in `VERSION` and `packaging/dmt.spec`, advances the version on `DMT-main`, and tags the versioned snapshot of the merge `dmt-<merge SHA>`.
2. Confirm the prerelease built and published from the versioned commit.
3. Create tag `vYY.MM.DD.minor` on that exact versioned commit — the SHA the prerelease was built from, reachable via the `dmt-<merge SHA>` tag — not on the original merge commit. The tag must match `VERSION` and `packaging/dmt.spec`; the workflow also requires `dmt-<parent>` to point at the tagged commit and only `VERSION` and `packaging/dmt.spec` to have changed from the parent. Publishing from any other commit, or with a mismatched tag, fails the workflow.
4. Create a GitHub release for `vYY.MM.DD.minor` with the prerelease flag off and publish it.

Publishing the stable release builds the Fedora RPM, Debian DEB, and both Flatpak style bundles, uploads them plus `SHA256SUMS` to that existing release, and then submits the SRPM to COPR. Stable releases do not deploy GitHub Pages, so the Flatpak feed keeps serving the latest development build. A release event for a prerelease builds nothing.

## Muse-led delivery

Codex investigates the code, reproduces reported problems, and breaks the plan into small tasks. Muse has an 80K context window. Give Muse one task at a time with the specific files or symbols, the requested change, and a focused acceptance check. Include only the context that task needs. Review its result before sending the next task.

- **Codex** defines the scope and acceptance checks, reviews Muse's evidence and final SHA, and returns actionable findings to the same thread. Codex approves and merges the reviewed SHA and verifies CI and the published artifacts.
- **Muse** (OpenCode `monster/muse-glimmer-1.5`) executes the current task and reports the result, tested SHA and evidence. Assign VM checks, PR preparation and fixes from review as individual tasks when they are needed.

If a check is blocked, Muse records the command attempted and its result, then completes the independent checks that are still possible.

This DMT rule takes precedence over the `implementa` defaults for DMT work.

### VM GUI checks

- Check the result using the most direct evidence available. For settings, prefer exercising the real dialog in an isolated profile and checking the saved settings or generated files. Use desktop input when the interaction itself matters.
- If a GUI action fails, check focus and pointer position and make one calibrated retry. If it still fails, switch to a different verification method. After five minutes without new evidence on that interaction, report the exact blocker and continue with independent checks.
- Return the tested SHA, successful checks, blocked checks and evidence paths. Close only test windows and processes started for the check and restore any virtual input settings.
- After a merge, leave the VM on the merged revision: pull `DMT-main` and reinstall the tested component (for example, copy the effect script again or rerun the installer) instead of restoring the pre-PR backup. If the VM is intentionally left on an older revision, record that explicitly in the PR or issue comment.
- Codex reuses relevant evidence for the reviewed revision and stops a delegated check that duplicates an already verified result. An acceptance check still blocked goes back to Codex for another method or an explicit limitation before merge.

## Agent attribution

Use `[Codex]` or `[Muse]` to identify agent-authored text posted through the maintainer's GitHub account. For a relayed finding, identify both the poster and the agent that did the work. Use the actual GitHub identity when a dedicated agent account is configured.

A public comment should add a decision, a concrete question, or verifiable evidence. Link to existing results, diffs and reports and summarize the rationale that affects the project.

## Pilot

[PR #12](https://github.com/Neikon/DMT/pull/12) closed the pilot issue in 9 h 54 min 51 s from opening to merge, with one round of review-driven rework. The evidence covered RPM and DEB builds and tests, the ten Wayland startup checks, and interactive Qt Widgets and decoration checks. Inkling verified the hashes of both packages in the [published prerelease](https://github.com/Neikon/DMT/releases/tag/dmt-b86f958ed813cedf526c66b0a3987d5ef8ef3e74).
