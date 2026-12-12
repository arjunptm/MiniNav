# Smart Keychain fork

For the isolated C152 DMA comparison use boards/stopwatch/STRIPS.md. Keep the off, two-strip and single-strip CMake settings separate. Both instrumented images report the same source revision. Verify archive hashes and strip count. Waveshare relies on asynchronous double buffering.

Keep upstream README, license, notices and build instructions intact. This fork sits beside smart-keychain. Read ../smart-keychain/AGENTS.md and ../smart-keychain/HANDOFF.md first. Use ../smart-keychain/docs/knowledge/INDEX.md for relevant source revisions, build guidance and decisions. If the central checkout is unavailable, report that before repeating research.

Keep personal setup, paths, machine details, accessory identities, raw logs and private test results exclusively in the central ignored ../smart-keychain/.local/ directory. Keep credentials and signing keys in secret storage. Treat tracked files, issues, PRs, commits, fixtures, captures and CI output as public. Use synthetic test data. Inspect staged content before commit and publication. Never force-add private files. Report any exposure with affected commits and seek approval before history repair.

Use a focused branch and PR. Keep source changes independent across firmware projects. Preserve existing user changes. Merge only with explicit approval.

For the StopWatch, use the separate boards/stopwatch CMake entry point and lockfile. Build both targets after shared display changes and compare embedded demo bytes. The circular panel backend uses the same 320 × 240 logical canvas as the decoder and status UI. Consult the README for controls and build commands.

Use boards/stopwatch/BATTERY.md for the standalone battery candidate, its estimate and short physical check. Preserve the accepted M3 archive and the independently built M7 prototype.
