# Contributing to DMT on GitHub

## Issues

Start confirmed bugs and substantial proposals in an issue. Search for an existing report first. Include the DMT revision, the affected setup, reproduction steps, expected behavior, and evidence. Identify whether the affected application is native or Flatpak when relevant.

Use issue comments to resolve choices that affect scope, implementation, or testing. Keep a short summary of the accepted scope, reasoning and acceptance criteria in the issue description or link to a decision comment. A straightforward fix can go from reproduction and checklist directly to a PR.

## Pull requests

Use a short-lived branch from `DMT-main` and link the issue in the PR description. Use `Closes #N` when the PR resolves the issue in full, or `Refs #N` for partial work. Keep the patch focused on the agreed scope.

Use inline reviews for actionable code findings and PR comments for decisions, reproducible problems and test results. Include the tested PR SHA, VM environment and the local build and test results. For changes affecting appearance or behavior, link the [Wayland test guide](wayland-testing.md) and report results for the relevant native and Flatpak cases. Record skipped and blocked checks. When a new commit changes the reviewed behavior, update the evidence for the new revision.

Base PR approval on the relevant tests run with locally built code in the Bazzite VM. Use its Distrobox environments where needed. Resolve actionable review findings before merging. After a PR with non-documentation changes merges into `DMT-main`, GitHub Actions builds the Fedora RPM, Debian DEB, and Flatpak style extensions from that merged commit and publishes the prerelease. Verify the published packages separately from the local approval tests.

## Muse-led delivery

Codex plans implementation, repair and test requests and delegates execution to Muse. Muse starts from the plan and the project guides.

- **Codex** defines the scope and acceptance checks, reviews Muse's evidence and final SHA, and returns actionable findings to the same thread. Codex approves and merges the reviewed SHA and verifies CI and the published artifacts.
- **Muse** (OpenCode `monster/muse-glimmer-1.5`) implements or tests the plan, runs the checks in the Bazzite VM and records reproducible evidence for the tested SHA. For code changes, Muse prepares the PR and fixes review findings.

If a check is blocked, Muse records the command attempted and its result, then completes the independent checks that are still possible.

This DMT rule takes precedence over the `implementa` defaults for DMT work.

## Agent attribution

Use `[Codex]` or `[Muse]` to identify agent-authored text posted through the maintainer's GitHub account. For a relayed finding, identify both the poster and the agent that did the work. Use the actual GitHub identity when a dedicated agent account is configured.

A public comment should add a decision, a concrete question, or verifiable evidence. Link to existing results, diffs and reports and summarize the rationale that affects the project.

## Pilot

[PR #12](https://github.com/Neikon/DMT/pull/12) closed the pilot issue in 9 h 54 min 51 s from opening to merge, with one round of review-driven rework. The evidence covered RPM and DEB builds and tests, the ten Wayland startup checks, and interactive Qt Widgets and decoration checks. Inkling verified the hashes of both packages in the [published prerelease](https://github.com/Neikon/DMT/releases/tag/dmt-b86f958ed813cedf526c66b0a3987d5ef8ef3e74).
