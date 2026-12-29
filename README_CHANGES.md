# Changes in vscpl1drv-vector

Every change that goes into a release is listed here, newest release first.
Add each change under **Unreleased** when it is made. When a release is
tagged, rename **Unreleased** to the version and date, and start a new
**Unreleased** section above it.

## v26.12.11 - 2026-12-29

- CI: a release workflow (release.yml): pushing a version tag (v + the version in version.h) builds the Windows driver, checks the files, publishes the GitHub release with this file's section as its notes and the files and a checksum file attached, and starts the PDF manual. The Windows build builds branches only; tags are built by the release
- Docs: link to the documentation at the top of the README
- vscp library b77097bc: VSCP event dates read from JSON and XML were one month late, and the legacy JSON key `vscpObId` is read
- Rebuilt from vscpl1drv-template on the XL Driver Library of Vector
  Informatik (vxlapi64.dll / vxlapi.dll), loaded at run time. CMake and CI
  instead of the Visual Studio projects. CAN FD, listen only, own frames,
  bus state, shared channels. Windows. **The configuration string is new**
  (`channel;bitrate;data-bitrate;library;queue-size`, see
  docs/configure.md).
- The vscp submodule is replaced by CMake FetchContent.
- Updated copyright (a51163c)
- Moved from master repo. (0216578)
- Initial commit (7d8155b)

No release has been tagged yet.
