# Releasing

1. Update `CHANGELOG.md` and set the matching version in `src/ioburst.c` and `CMakeLists.txt`.
2. Run the validation commands in `CONTRIBUTING.md`.
3. Create and push an annotated `vMAJOR.MINOR.PATCH` tag.
4. GitHub Actions builds and tests release artifacts, generates checksums and an SPDX SBOM, attests artifacts, and creates a draft release.
5. Verify the draft assets, checksums, tag version, and changelog before publishing.
