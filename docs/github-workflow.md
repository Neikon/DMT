# Contributing to DMT on GitHub

## Issues

Start confirmed bugs and substantial proposals in an issue. Search for an existing report first. Include the DMT revision, the affected setup, reproduction steps, expected behavior, and evidence. Identify whether the affected application is native or Flatpak when relevant.

Use issue comments to resolve choices that affect scope, implementation, or testing. Keep a short summary of the accepted scope, reasoning and acceptance criteria in the issue description or link to a decision comment. A straightforward fix can go from reproduction and checklist directly to a PR.

## Pull requests

Use a short-lived branch from `DMT-main` and link the issue in the PR description. Use `Closes #N` when the PR resolves the issue in full, or `Refs #N` for partial work. Keep the patch focused on the agreed scope.

Use inline reviews for actionable code findings and PR comments for decisions, reproducible problems and test results. Include the tested PR SHA, VM environment and the local build and test results. For changes affecting appearance or behavior, link the [Wayland test guide](wayland-testing.md) and report results for the relevant native and Flatpak cases. Record skipped and blocked checks. When a new commit changes the reviewed behavior, update the evidence for the new revision.

Base PR approval on the relevant tests run with locally built code in the Bazzite VM. Use its Distrobox environments where needed. Resolve actionable review findings before merging. After a PR merges into `DMT-main`, GitHub Actions builds the Fedora RPM and Debian DEB from that merged commit and publishes the prerelease. Verify the published packages separately from the local approval tests.

## Agent attribution and handoffs

Use `[Codex]`, `[Muse]` or `[Inkling]` to identify agent-authored text posted through the maintainer's GitHub account. For a relayed finding, identify both the poster and the agent that did the work. Use the actual GitHub identity when a dedicated agent account is configured.

Muse can review design choices or handle scoped implementation tasks. Inkling follows CI and confirms the published artifacts when relevant. Codex integrates changes and summarizes decisions or blockers. A public comment should add a decision, a concrete question, or verifiable evidence. Link to existing results, diffs and reports and summarize the rationale that affects the project.

## Pilot

Use [issue #1](https://github.com/Neikon/DMT/issues/1) as the first cleanup under this workflow. After it merges, record elapsed time from PR opening to merge, any review-driven rework rounds, and whether the PR evidence covered the acceptance criteria. Use later issues with design decisions to assess whether the issue discussion avoided rework.
