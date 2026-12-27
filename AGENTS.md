# DMT

Target Wayland for DMT. When implementing or verifying a change that affects UI, themes, packaging, or compositor behavior, consult [DMT visual and Flatpak testing](docs/wayland-testing.md). Report any X11-specific code you discover that could be retired.

For GitHub issues, pull requests, agent attribution, and CI handoffs, follow the [DMT collaboration workflow](docs/github-workflow.md).

For implementation or repair requests, Codex delegates by default to Muse (`monster/muse-glimmer-1.5`) under the [Muse-led delivery flow](docs/github-workflow.md#muse-led-delivery). Codex reviews the final SHA and merges only after approval; the guide covers the Inkling pre-implementation check and relay fallback.
