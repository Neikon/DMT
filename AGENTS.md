# DMT

Target Wayland for DMT. Use the host checkout for Git and editing. Run builds and graphical checks in the Bazzite VM. For a test request, start with the [SSH instructions](docs/wayland-testing.md#run-from-the-host-over-ssh) and try the VM connection before reporting a blocker. Report any X11-specific code you discover that could be retired.

For GitHub issues, pull requests, agent attribution, and CI handoffs, follow the [DMT collaboration workflow](docs/github-workflow.md).

Codex plans and verifies implementation, repair and test requests. Muse (`monster/muse-glimmer-1.5`) executes the plan using the [DMT delivery flow](docs/github-workflow.md#muse-led-delivery).

For VM GUI checks, follow the [retry and handoff rules](docs/github-workflow.md#vm-gui-checks). Reuse verified evidence for the same behavior and revision.
