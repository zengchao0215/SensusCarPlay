# Vehicle build: DiPO 0x0f5d5c05

This branch follows klusekP/SensusCarPlay-Source main and adds the checksum-specific DiPO addresses, song-manager addresses and requested 60 FPS centre / 50 FPS driver-map negotiation. These frame rates are maxima requested from the phone, not measured output rates. The title/cover changes and 1.0.21 build still need testing in the car.

The public Homebrew test repository is zengchao0215/SensusCarPlay@vehicle-0f5d5c05. The index and packages are in this branch at spappstore.json and packages/. The default main branch contains the scheduled workflow and is otherwise based on upstream; it does not contain the personal store. Package ID 0x000000E9 is shared with the upstream app, so this build replaces it and must never be installed as a separate app. Avoid simultaneously offering this package ID from both stores. The first vehicle package uses ApplicationVersion 1077. Every newly packaged build of this ID must use a higher number than every prior build and the installed version. Keep a record here; the high range can prevent normal upstream packages from being offered as updates. To switch back, check Homebrew's version/downgrade support or uninstall and reinstall after backing up settings.

## Scheduled sync

The Vehicle upstream sync workflow on the default branch checks upstream daily and can also be started manually in GitHub Actions. It only publishes automatically when upstream changes are confined to documentation or repository metadata, the merge succeeds, and all tests and the store check pass. If source, QML, build, or test files change, the workflow fails with a file list and does not publish: review the vehicle addresses, requested frame rates and Chinese translations, then follow the manual process below. The workflow's manual verification option runs the tests and build without publishing. GitHub can disable schedules in inactive repositories; check Actions if scheduled runs stop. Scheduled builds are not tested in the vehicle.

## Updating

1. Preserve changes and fetch upstream: `git fetch upstream` (if upstream is not configured, add https://github.com/klusekP/SensusCarPlay-Source.git as upstream).
2. The fork's default main has a workflow commit and is not an exact copy of upstream. Preserve it; do not force-push upstream/main over it. Update main separately by merging upstream when needed.
3. On a clean vehicle-0f5d5c05 branch, run `git merge upstream/main`. Resolve conflicts carefully; recheck both DiPO checksums, title-manager and face addresses, and the FPS expression. If upstream changes code that accesses DiPO, review every use for the selected addresses; do not assume binary structures remain compatible.
4. Set app.conf Version greater than the highest known number used for package ID 0x000000E9 and update VersionName. Record the version below and commit the update. Build with Python dependencies ziglang and PySide6 using `python build.py`. This creates out/package and, when SPAppstore-SampleRepo is adjacent, an out/repo. Check the package with the repo tool before publishing.
5. In this source checkout, run `python ../SPAppstore-SampleRepo/repo-tool.py add . out/package --ihu 3.2`, then `python ../SPAppstore-SampleRepo/repo-tool.py check .`. Inspect and commit spappstore.json and packages/ with the source changes; push vehicle-0f5d5c05 and check the remote branch. This branch publishes test builds directly: test them in the car before treating them as proven. Do not merge these personal store files into the clean upstream-tracking main.

## Version record

- 1077: upstream 1.0.21-beta (f1b470d); first published vehicle build, DiPO 0x0f5d5c05 and 60/50 FPS. Not yet tested in the vehicle.

- 1078: 1.0.21-beta vehicle build with Simplified Chinese interface; not yet tested in the vehicle.

- 1079: local 1.0.22-cn-v1 trial package, not published; superseded after a layout fix.
- 1080: 1.0.22-cn-v2 candidate; not yet tested in the vehicle.
