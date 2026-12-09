# ClioPlay v4.4 desktop distribution

## Architecture and platform coverage

The native desktop package contains a relocatable, private Python environment,
Osmium CLI, 7-Zip, and release-built host C++ helpers. It uses the existing Python
navigation builder, vendor checksum checks, bundle validator and transactional
card writer. The ARM vehicle programs are still built by the established ARM
release process. No stock TomTom firmware is redistributed.

Candidate targets: Windows x64, macOS x64 and arm64, Linux x64 and arm64. Linux
binaries depend on the supported runner's glibc baseline and CPU architecture;
older systems, musl distributions and Windows ARM64 are not native tested targets.
Do not describe untested configurations as supported. Windows on ARM may use x64
emulation on supported Windows versions. Linux card discovery expects a mounted
FAT32 SD card under a conventional mount directory; it does not mount or format.

The `desktop-packages.yml` workflow produces candidate archives and SHA-256 files,
then relocates the actual archive to a path containing spaces and Unicode,
verifies the packaged dependencies and runs a routing/QAD7 fixture twice. A
separate job compares the fixture hashes across all five targets. A failed target
blocks the parity job. It does not automatically upload anything to public releases.

## Build/release checklist

1. Run the version synchronizer and rebuild the ARM binaries with their reports.
2. Run host-only verification. Because this release focuses on installation,
   retain existing previews only via the documented `--reuse-previews` mechanism
   (never falsify the capture hashes). Refresh and check the publication.
3. Commit the refreshed publication. Run **Desktop installer candidates** on the
   release commit. Download all five artifacts only after the matrix and parity
   job pass. Verify archive SHA-256 values and review the environment package list.
4. Run real small and large PBF builds on clean Windows, macOS and Linux machines,
   including a multi-extract atlas. Compare sequential vs parallel output, test
   interrupted builds/resume, paths with spaces/non-ASCII, low-memory machines,
   and a failed firmware download. Check a genuine removable FAT32 card, a software
   update, and an injected write error/rollback. Test on an actual Carminat.
5. Complete the third-party distribution obligations and signing review below.
   Publish the platform archives and checksums only after all required checks.
   Update ClioPlay Link's release notice after the real release is available.

The CI fixture is deliberately network-independent after provisioning; it does
not establish real regional map equivalence, CAB compatibility, USB-card
behaviour, OS minimum-version compatibility or actual head-unit operation.

## Third-party runtime redistribution

The bundle includes third-party packages from conda-forge and PyPI. They remain
under their respective licenses, not ClioPlay's license. The archive contains
`desktop-environment.explicit.txt`, `desktop-python-lock.txt` and `runtime/conda-meta`
with the exact solved binary inputs. Preserve applicable Python distribution
license files and conda package licenses. Review all components (including
transitive native libraries, certificate data, CPython, Shapely/GEOS, PyOsmium,
Osmium Tool, psutil and 7-Zip). Osmium Tool is GPLv3; 7-Zip includes LGPL and
other terms depending on the distributed components. Before public distribution,
provide the complete corresponding source (including exact downstream patches,
recipes and applicable build scripts) for copyleft binaries, along with all
required notices and license texts, in the same release or another compliant
source-delivery arrangement. Upstream links alone are not a completed audit.

Upstream reference projects:

- https://osmcode.org/osmium-tool/ and https://github.com/conda-forge/osmium-tool-feedstock
- https://www.7-zip.org/ and https://github.com/conda-forge/7zip-feedstock
- https://github.com/conda/conda-pack
- https://github.com/conda-forge/ and https://pypi.org/

No automatic public release step is included. Release maintainers must review
redistribution, attach license/corresponding-source material and sign/notarize
where appropriate. Candidate archives are not yet signed. A checksum detects
corruption but does not replace a trusted signed distribution channel.
